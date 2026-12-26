#!/usr/bin/env python3
"""Split the single-file GRIDLOCK '02 Linux port into modules.

The split is driven by Clang ASTs rather than by regular expressions.
libclang locates and classifies the top-level declarations; a clang JSON AST
is used for complete reference collection (libclang's cursor traversal can
omit statements wrapped in ExprWithCleanups):

  * every top-level declaration is located, classified and assigned to the
    section it belongs to (out-of-line member definitions follow their class);
  * references between declarations are collected from the AST and used to
    build a header dependency graph;
  * inline member functions whose bodies would make that graph cyclic are
    moved out of their class into the module's .cpp file;
  * types, constants, function declarations and extern variable declarations
    are emitted into module headers, definitions into module .cpp files;
  * anything that cannot be placed (the CoreGraphics/CoreText shim, the core
    math used everywhere, forward declarations and global macros/includes)
    goes into base.hpp.

Run from the repository root:

    python3 tools/split_gridlock.py
    python3 tools/split_gridlock.py --ast-json /path/to/ast.json  # reuse a dump

The generated files are written to src/ (or --out-dir).
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
from collections import defaultdict
from dataclasses import dataclass, field
from typing import Dict, Iterable, List, Optional, Sequence, Set, Tuple

import clang.cindex as ci

sys.setrecursionlimit(100000)


# ---------------------------------------------------------------------------
# Module map.  Section 0 is the pre-section shim, section 1 is core math;
# both live in base.hpp.  Sections 2..24 become one module each.
# ---------------------------------------------------------------------------

MODULES: Dict[int, Tuple[str, str]] = {
    2: ("renderer", "Renderer"),
    3: ("signage", "Signage and text"),
    4: ("map", "The map"),
    5: ("world", "The world"),
    6: ("characters", "Characters"),
    7: ("vehicles", "Vehicles"),
    8: ("audio", "Audio"),
    9: ("driving", "Driving and crashing"),
    10: ("drivers", "Computer drivers"),
    11: ("street_life", "Street life"),
    12: ("police", "Police and armed people"),
    13: ("skating", "Skating"),
    14: ("player", "The player"),
    15: ("replay", "Replay and camera"),
    16: ("traffic", "Traffic"),
    17: ("pickups", "Things to find, places to go"),
    18: ("missions", "Missions"),
    19: ("ink", "Ink"),
    20: ("hud", "HUD"),
    21: ("city_plan", "City plan"),
    22: ("saves", "Saved progress"),
    23: ("frontend", "Front end"),
    24: ("game_loop", "Game loop and window"),
}

BASE_MODULE = 0

# Cursor kinds we treat as top-level declarations.
DECL_KINDS = {
    "VAR_DECL",
    "FUNCTION_DECL",
    "STRUCT_DECL",
    "CLASS_DECL",
    "UNION_DECL",
    "CXX_METHOD",
    "CONSTRUCTOR",
    "DESTRUCTOR",
    "CONVERSION_FUNCTION",
    "ENUM_DECL",
    "TYPE_ALIAS_DECL",
    "TYPEDEF_DECL",
    "FUNCTION_TEMPLATE",
    "STATIC_ASSERT",
}

FUNCTION_KINDS = {
    "FUNCTION_DECL",
    "CXX_METHOD",
    "CONSTRUCTOR",
    "DESTRUCTOR",
    "CONVERSION_FUNCTION",
    "FUNCTION_TEMPLATE",
}

METHOD_KINDS = {
    "CXX_METHOD",
    "CONSTRUCTOR",
    "DESTRUCTOR",
    "CONVERSION_FUNCTION",
}

TYPE_KINDS = {
    "STRUCT_DECL",
    "CLASS_DECL",
    "UNION_DECL",
    "ENUM_DECL",
    "TYPE_ALIAS_DECL",
    "TYPEDEF_DECL",
}

BODY_KINDS = {
    ci.CursorKind.COMPOUND_STMT,
    ci.CursorKind.CXX_TRY_STMT,
}


# ---------------------------------------------------------------------------
# Source text helpers
# ---------------------------------------------------------------------------

class Source:
    def __init__(self, text: str):
        self.text = text
        self.lines = text.splitlines(keepends=True)
        self.line_starts: List[int] = []
        off = 0
        for line in self.lines:
            self.line_starts.append(off)
            off += len(line)
        self.line_starts.append(off)

    def line_of(self, offset: int) -> int:
        # 1-based line number
        lo, hi = 0, len(self.lines)
        while lo < hi:
            mid = (lo + hi) // 2
            if self.line_starts[mid] <= offset:
                lo = mid + 1
            else:
                hi = mid
        return max(1, lo)

    def extract(self, start: int, end: int) -> str:
        return self.text[start:end]

    def line_text(self, line: int) -> str:
        return self.lines[line - 1] if 0 < line <= len(self.lines) else ""

    def apply_edits(self, start: int, end: int, edits: Sequence[Tuple[int, int, str]]) -> str:
        """Apply (abs_start, abs_end, replacement) edits inside [start, end)."""
        relevant = sorted(
            (max(start, s), min(end, e), r)
            for s, e, r in edits
            if e > start and s < end
        )
        out = []
        pos = start
        for s, e, r in relevant:
            if s < pos:
                # overlapping edits: keep the first one
                continue
            out.append(self.text[pos:s])
            out.append(r)
            pos = e
        out.append(self.text[pos:end])
        return "".join(out)


# ---------------------------------------------------------------------------
# AST declaration wrapper
# ---------------------------------------------------------------------------

@dataclass(eq=False)
class Decl:
    cursor: object
    kind: str
    name: str
    usr: str
    line: int
    end_line: int
    start: int
    end: int
    storage: str
    is_def: bool
    type_spelling: str
    section: int
    parent_name: str
    semantic_parent_usr: str
    module: int = BASE_MODULE
    cpp_only: bool = False
    moved: bool = False
    # filled in later
    header_refs: Set[str] = field(default_factory=set)
    cpp_refs: Set[str] = field(default_factory=set)
    type_refs: Set[str] = field(default_factory=set)
    # placement
    placement: str = ""  # header_def, header_extern, cpp_public, cpp_private, header_decl, cpp_only, base
    group_key: Optional[int] = None
    json_node: object = None

    @property
    def is_function(self) -> bool:
        return self.kind in FUNCTION_KINDS

    @property
    def is_method(self) -> bool:
        return self.kind in METHOD_KINDS

    @property
    def is_type(self) -> bool:
        return self.kind in TYPE_KINDS

    @property
    def is_var(self) -> bool:
        return self.kind == "VAR_DECL"


# ---------------------------------------------------------------------------
# JSON AST helpers
# ---------------------------------------------------------------------------

LIB_TO_JSON_KIND = {
    "STRUCT_DECL": {"CXXRecordDecl", "RecordDecl"},
    "CLASS_DECL": {"CXXRecordDecl", "ClassTemplateSpecializationDecl"},
    "UNION_DECL": {"CXXRecordDecl", "RecordDecl"},
    "ENUM_DECL": {"EnumDecl"},
    "FUNCTION_DECL": {"FunctionDecl"},
    "CXX_METHOD": {"CXXMethodDecl"},
    "CONSTRUCTOR": {"CXXConstructorDecl"},
    "DESTRUCTOR": {"CXXDestructorDecl"},
    "CONVERSION_FUNCTION": {"CXXConversionDecl"},
    "VAR_DECL": {"VarDecl"},
    "TYPE_ALIAS_DECL": {"TypeAliasDecl"},
    "TYPEDEF_DECL": {"TypedefDecl"},
    "FUNCTION_TEMPLATE": {"FunctionTemplateDecl"},
    "STATIC_ASSERT": {"StaticAssertDecl"},
}

JSON_FUNCTION_KINDS = {
    "FunctionDecl",
    "CXXMethodDecl",
    "CXXConstructorDecl",
    "CXXDestructorDecl",
    "CXXConversionDecl",
}

JSON_METHOD_KINDS = {
    "CXXMethodDecl",
    "CXXConstructorDecl",
    "CXXDestructorDecl",
    "CXXConversionDecl",
}

JSON_DECL_KINDS = {
    "CXXRecordDecl", "RecordDecl", "ClassTemplateSpecializationDecl",
    "EnumDecl", "EnumConstantDecl", "FieldDecl", "VarDecl", "ParmVarDecl",
    "FunctionDecl", "CXXMethodDecl", "CXXConstructorDecl", "CXXDestructorDecl",
    "CXXConversionDecl", "TypeAliasDecl", "TypedefDecl", "FunctionTemplateDecl",
    "ClassTemplateDecl", "TypeAliasTemplateDecl", "StaticAssertDecl",
    "TemplateTypeParmDecl", "NonTypeTemplateParmDecl", "TemplateTemplateParmDecl",
    "NamespaceDecl", "UsingDecl", "UsingDirectiveDecl", "FriendDecl",
}


def json_loc(node: dict) -> dict:
    loc = node.get("loc")
    if not isinstance(loc, dict):
        return {}
    if "expansionLoc" in loc and isinstance(loc["expansionLoc"], dict):
        return loc["expansionLoc"]
    if "spellingLoc" in loc and isinstance(loc["spellingLoc"], dict):
        return loc["spellingLoc"]
    return loc


def json_line(node: dict) -> int:
    loc = json_loc(node)
    if "line" in loc:
        return int(loc["line"])
    rng = node.get("range")
    if isinstance(rng, dict):
        b = rng.get("begin")
        if isinstance(b, dict) and "line" in b:
            return int(b["line"])
    return 0


def json_offset(node: dict) -> Optional[int]:
    loc = json_loc(node)
    if "offset" in loc:
        return int(loc["offset"])
    rng = node.get("range")
    if isinstance(rng, dict):
        b = rng.get("begin")
        if isinstance(b, dict) and "offset" in b:
            return int(b["offset"])
    return None


def json_range(node: dict) -> Tuple[Optional[int], Optional[int]]:
    rng = node.get("range")
    if not isinstance(rng, dict):
        return (None, None)
    b = rng.get("begin")
    e = rng.get("end")
    bs = b.get("offset") if isinstance(b, dict) else None
    es = e.get("offset") if isinstance(e, dict) else None
    if es is not None and isinstance(e, dict):
        es += int(e.get("tokLen", 0) or 0)
    return (bs, es)


def is_template_instantiation(node: dict) -> bool:
    return "TemplateInstantiationPattern" in node


def update_file_from_loc(loc, cur: Optional[str]) -> Optional[str]:
    if not isinstance(loc, dict):
        return cur
    if "file" in loc:
        cur = loc["file"]
    for k in ("spellingLoc", "expansionLoc"):
        sub = loc.get(k)
        if isinstance(sub, dict) and "file" in sub:
            cur = sub["file"]
    return cur


# ---------------------------------------------------------------------------
# Main splitter
# ---------------------------------------------------------------------------

class Splitter:
    def __init__(self, input_path: str, out_dir: str, ast_json_path: Optional[str] = None):
        self.input_path = os.path.abspath(input_path)
        self.out_dir = os.path.abspath(out_dir)
        self.ast_json_path = ast_json_path
        self.text = open(self.input_path, "r", encoding="utf-8").read()
        self.src = Source(self.text)
        self.sections: List[Tuple[int, int, str]] = []
        self.decls: List[Decl] = []
        self.by_usr: Dict[str, Decl] = {}
        self.struct_by_usr: Dict[str, Decl] = {}
        self.guard_start: Optional[int] = None
        self.guard_end: Optional[int] = None
        self.preprocessor: List[Tuple[int, int, str]] = []  # (start_line, end_line, text)
        self.includes: List[str] = []
        self.global_define: Optional[str] = None
        self.moved_methods: Set[int] = set()  # source line numbers
        self.moved_method_list: List[dict] = []
        self.header_defined_vars: Set[str] = set()
        self.header_extern_vars: Set[str] = set()
        self.cpp_private_vars: Set[str] = set()
        self.public_functions: Set[str] = set()
        self.cpp_private_functions: Set[str] = set()
        self.var_groups: Dict[int, List[Decl]] = {}
        self.func_groups: Dict[str, List[Decl]] = {}
        self.header_items: Dict[int, List[Tuple[int, str]]] = defaultdict(list)
        self.cpp_items: Dict[int, List[Tuple[int, str]]] = defaultdict(list)
        self.header_deps: Dict[int, Set[int]] = defaultdict(set)
        self.cpp_deps: Dict[int, Set[int]] = defaultdict(set)
        self.topo_order: List[int] = []
        self.unplaceable: List[Decl] = []

    # -- parsing -----------------------------------------------------------

    def parse_sections(self) -> None:
        lines = self.text.splitlines()
        for i, line in enumerate(lines):
            m = re.match(r"^//\s+(\d+)\.\s+(.*)$", line)
            if m and i > 0 and lines[i - 1].startswith("// ===="):
                self.sections.append((int(m.group(1)), i + 1, m.group(2).strip()))

    def section_of(self, line: int) -> int:
        cur = 0
        for num, start, _title in self.sections:
            if start <= line:
                cur = num
            else:
                break
        return cur

    def compile_args(self) -> List[str]:
        args = [
            "-std=c++17",
            "-D_GNU_SOURCE=1",
            "-D_REENTRANT",
            "-x",
            "c++",
        ]
        try:
            out = subprocess.check_output(
                ["pkg-config", "--cflags", "sdl2", "cairo", "freetype2", "fontconfig"],
                text=True,
            )
            args.extend(shlex.split(out))
        except Exception:
            args.extend([
                "-I/usr/include/SDL2",
                "-I/usr/include/cairo",
                "-I/usr/include/pixman-1",
                "-I/usr/include/freetype2",
                "-I/usr/include/libpng16",
            ])
        return args

    def parse_ast(self) -> None:
        index = ci.Index.create()
        tu = index.parse(self.input_path, args=self.compile_args())
        self.tu = tu
        for diag in tu.diagnostics:
            if diag.severity >= ci.Diagnostic.Error:
                # The original file triggers one harmless diagnostic about a
                # system header on some clang installations; report others.
                loc = diag.location
                if loc.file and os.path.abspath(loc.file.name) == self.input_path:
                    print(f"clang: {diag.spelling} at {loc.line}:{loc.column}", file=sys.stderr)

        raw = []
        for cur in tu.cursor.get_children():
            if not cur.location.file:
                continue
            if os.path.abspath(cur.location.file.name) != self.input_path:
                continue
            kind = cur.kind.name
            if kind not in DECL_KINDS:
                continue
            usr = cur.get_usr() or ""
            if usr == "c:":
                usr = ""
            parent = cur.semantic_parent
            parent_name = parent.spelling if parent is not None else ""
            parent_usr = parent.get_usr() if parent is not None else ""
            d = Decl(
                cursor=cur,
                kind=kind,
                name=cur.spelling,
                usr=usr,
                line=cur.location.line,
                end_line=cur.extent.end.line,
                start=cur.extent.start.offset,
                end=cur.extent.end.offset,
                storage=cur.storage_class.name if cur.storage_class else "NONE",
                is_def=cur.is_definition(),
                type_spelling=cur.type.spelling,
                section=self.section_of(cur.location.line),
                parent_name=parent_name,
                semantic_parent_usr=parent_usr or "",
            )
            raw.append(d)

        # Map USR -> definition (or first declaration).
        for d in raw:
            if not d.usr:
                continue
            if d.usr not in self.by_usr or (d.is_def and not self.by_usr[d.usr].is_def):
                self.by_usr[d.usr] = d

        # Top-level struct/enum definitions by USR.
        for d in raw:
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL") and d.is_def and d.usr:
                self.struct_by_usr[d.usr] = d

        # Assign modules.
        for d in raw:
            mod = d.section
            if d.kind in METHOD_KINDS and not d.is_def:
                # A method declaration inside a class is not top-level; top-level
                # methods are out-of-line definitions.
                pass
            if d.kind in METHOD_KINDS:
                # Out-of-line member definition: follow the class.
                enc = self.enclosing_top_struct(d.cursor)
                if enc is not None:
                    mod = enc.section
            if not d.is_def and d.usr and d.usr in self.by_usr:
                # Forward declaration follows its definition.
                mod = self.by_usr[d.usr].section
            if mod <= 1:
                mod = BASE_MODULE
            d.module = mod

        # Detect the #ifndef GAME_TEST block.
        self.find_preprocessor(raw)
        if self.guard_start is not None and self.guard_end is not None:
            for d in raw:
                if self.guard_start < d.line < self.guard_end:
                    d.cpp_only = True

        self.decls = raw

        # Group variables by source start (multi-declarator statements).
        for d in raw:
            if d.is_var:
                d.group_key = d.start
                self.var_groups.setdefault(d.start, []).append(d)

        # Group functions by USR (forward declarations + definition).
        for d in raw:
            if d.is_function and d.usr:
                self.func_groups.setdefault(d.usr, []).append(d)

        # A type declared inline in a variable declaration (for example
        # `static struct { ... } gBikeIn;`) is emitted with that variable and
        # must not also be emitted as a standalone declaration.
        self.inline_types: Set[Decl] = set()
        for t in raw:
            if t.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL") and t.is_def:
                for v in raw:
                    if v.is_var and v.start <= t.start and t.end <= v.end:
                        self.inline_types.add(t)
                        break

        # The JSON AST is complete (libclang's cursor traversal can omit
        # statements wrapped in ExprWithCleanups), so references are collected
        # from it.
        self.load_json_ast()

    # -- JSON AST ----------------------------------------------------------

    def is_main_file(self, file: Optional[str]) -> bool:
        if not file:
            return False
        if os.path.abspath(file) == self.input_path:
            return True
        return os.path.basename(file) == os.path.basename(self.input_path)

    def load_json_ast(self) -> None:
        if self.ast_json_path and os.path.exists(self.ast_json_path):
            with open(self.ast_json_path, "r", encoding="utf-8") as f:
                data = json.load(f)
        else:
            print("Generating clang JSON AST (this can take a moment)...", file=sys.stderr)
            cmd = ["clang++"] + self.compile_args() + [
                "-fsyntax-only", "-Xclang", "-ast-dump=json", self.input_path
            ]
            # Write to a temporary file: the JSON AST of the monolith is large
            # and piping it through json.load is slower.
            fd, tmp = tempfile.mkstemp(prefix="gridlock_ast_", suffix=".json")
            os.close(fd)
            try:
                with open(tmp, "w", encoding="utf-8") as out:
                    subprocess.run(cmd, stdout=out, stderr=subprocess.DEVNULL, check=True)
                with open(tmp, "r", encoding="utf-8") as f:
                    data = json.load(f)
            finally:
                try:
                    os.unlink(tmp)
                except OSError:
                    pass
        self.json_data = data
        self.json_main_top = self.collect_main_top_nodes(data)
        self.match_json_nodes()
        self.build_json_maps()
        self.analyze_json_refs()
        # The main-file nodes are referenced by Decl.json_node; release the
        # root and system-header nodes.
        self.json_data = None
        self.json_main_top = None

    def collect_main_top_nodes(self, data: dict) -> List[dict]:
        main_top: List[dict] = []
        cur: List[Optional[str]] = [None]

        def walk(node: dict, depth: int) -> None:
            loc = node.get("loc")
            cur[0] = update_file_from_loc(loc, cur[0])
            rng = node.get("range")
            if isinstance(rng, dict):
                cur[0] = update_file_from_loc(rng.get("begin"), cur[0])
                cur[0] = update_file_from_loc(rng.get("end"), cur[0])
            if depth == 1 and self.is_main_file(cur[0]):
                main_top.append(node)
            for ch in node.get("inner", []):
                if isinstance(ch, dict):
                    walk(ch, depth + 1)

        walk(data, 0)
        return main_top

    def match_json_nodes(self) -> None:
        by_key: Dict[Tuple[str, Optional[str], Optional[int]], dict] = {}
        by_line: Dict[Tuple[str, Optional[str], int], dict] = {}
        by_offset: Dict[Tuple[str, Optional[int]], dict] = {}
        by_line_only: Dict[Tuple[str, int], dict] = {}
        for node in self.json_main_top:
            kind = node.get("kind", "")
            name = node.get("name")
            off = json_offset(node)
            line = json_line(node)
            if off is not None:
                by_key[(kind, name, off)] = node
                by_offset[(kind, off)] = node
            if line:
                by_line[(kind, name, line)] = node
                by_line_only[(kind, line)] = node

        used: Set[int] = set()
        for d in self.decls:
            json_kinds = LIB_TO_JSON_KIND.get(d.kind, {d.kind})
            unnamed = not d.name or d.name.startswith("(")
            node = None
            for jk in json_kinds:
                node = by_key.get((jk, d.name, d.start))
                if node is not None and id(node) not in used:
                    break
                node = by_line.get((jk, d.name, d.line))
                if node is not None and id(node) not in used:
                    break
            if node is None and unnamed:
                # Unnamed structs/enums: match by offset/line ignoring name.
                for jk in json_kinds:
                    node = by_offset.get((jk, d.start))
                    if node is not None and id(node) not in used:
                        break
                    node = by_line_only.get((jk, d.line))
                    if node is not None and id(node) not in used:
                        break
            if node is not None:
                d.json_node = node
                used.add(id(node))

        # Prefer the JSON AST's type spelling (libclang misreports a few
        # lambda-initialised variables) and its complete source range for
        # single-declarator variables.
        for d in self.decls:
            n = d.json_node
            if n is None:
                continue
            if d.is_var:
                t = n.get("type")
                if isinstance(t, dict) and t.get("qualType"):
                    d.type_spelling = t["qualType"]
                loc = n.get("loc")
                is_macro = isinstance(loc, dict) and (
                    "spellingLoc" in loc or "expansionLoc" in loc
                )
                group = self.var_groups.get(d.group_key, [d]) if d.group_key is not None else [d]
                if len(group) == 1 and not is_macro:
                    s, e = json_range(n)
                    if s is not None and e is not None and e > s:
                        d.start, d.end = s, e

    def build_json_maps(self) -> None:
        self.json_id_to_decl: Dict[str, Decl] = {}

        def walk(node: dict, top: Decl) -> None:
            kind = node.get("kind", "")
            nid = node.get("id")
            if nid and kind in JSON_DECL_KINDS:
                self.json_id_to_decl[nid] = top
            for ch in node.get("inner", []):
                if isinstance(ch, dict):
                    walk(ch, top)

        for d in self.decls:
            if d.json_node is not None:
                walk(d.json_node, d)

        # Type name -> top-level type declaration, for scanning type strings.
        self.type_name_to_decl: Dict[str, Decl] = {}
        for d in self.decls:
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL", "TYPE_ALIAS_DECL", "TYPEDEF_DECL"):
                if d.name and not d.name.startswith("("):
                    self.type_name_to_decl[d.name] = d
        self.var_name_to_decl: Dict[str, Decl] = {}
        for d in self.decls:
            if d.kind == "VAR_DECL" and d.name:
                self.var_name_to_decl[d.name] = d
        self.func_name_to_decl: Dict[str, Decl] = {}
        for d in self.decls:
            if d.kind in FUNCTION_KINDS and d.name and d.name not in ("operator+", "operator-", "operator*", "operator/", "operator==", "operator[]", "operator()"):
                self.func_name_to_decl.setdefault(d.name, d)
        self.base_var_usrs: Set[str] = {d.usr for d in self.decls if d.is_var and d.module == BASE_MODULE}
        self._var_bounds_cache: Dict[Tuple[int, str], Optional[Tuple[int, int]]] = {}
        # Fallback name maps for declarations that clang's JSON AST omits from
        # multi-declarator statements (e.g. `static const float A = 1, B = 2;`
        # only has a JSON node for A).
        self.json_kind_name_to_decls: Dict[Tuple[str, str], List[Decl]] = defaultdict(list)
        for d in self.decls:
            if not d.name:
                continue
            for jk in LIB_TO_JSON_KIND.get(d.kind, {d.kind}):
                self.json_kind_name_to_decls[(jk, d.name)].append(d)
        self.enum_const_to_decl: Dict[str, Decl] = {}
        for d in self.decls:
            if d.kind == "ENUM_DECL" and d.json_node is not None:
                def walk_enum(n):
                    if n.get("kind") == "EnumConstantDecl" and n.get("name"):
                        self.enum_const_to_decl[n["name"]] = d
                    for ch in n.get("inner", []):
                        if isinstance(ch, dict):
                            walk_enum(ch)
                walk_enum(d.json_node)
        self._type_ref_cache: Dict[Tuple[str, Optional[Decl]], Set[str]] = {}
        self._ref_cache: Dict[Tuple[int, bool, bool, bool], Tuple[Set[str], Set[str]]] = {}
        self.nested_type_names: Dict[Decl, Set[str]] = defaultdict(set)

    def add_direct_refs(
        self,
        n: dict,
        refs: Set[str],
        const_refs: Set[str],
        const_ctx: bool,
        header_context: bool = True,
        context: Optional[Decl] = None,
    ) -> None:
        def add_decl(d: Optional[Decl]) -> None:
            if d is not None:
                refs.add(d.usr)
                if const_ctx:
                    const_refs.add(d.usr)

        def add_id(nid: Optional[str]) -> None:
            if not nid:
                return
            add_decl(self.json_id_to_decl.get(nid))

        def add_rd(rd: dict) -> None:
            nid = rd.get("id")
            if nid:
                d = self.json_id_to_decl.get(nid)
                if d is not None:
                    add_decl(d)
                    return
            kind = rd.get("kind")
            name = rd.get("name")
            if kind == "EnumConstantDecl" and name:
                add_decl(self.enum_const_to_decl.get(name))
            elif kind == "VarDecl" and name:
                candidates = self.json_kind_name_to_decls.get((kind, name), [])
                if candidates:
                    chosen = None
                    qt = (rd.get("type") or {}).get("qualType")
                    for c in candidates:
                        if c.type_spelling == qt:
                            chosen = c
                            break
                    add_decl(chosen or candidates[0])

        rd = n.get("referencedDecl")
        if isinstance(rd, dict):
            add_rd(rd)
        rmd = n.get("referencedMemberDecl")
        if isinstance(rmd, str):
            add_id(rmd)
        t = n.get("type")
        if isinstance(t, dict):
            add_id(t.get("typeAliasDeclId"))
            decl = t.get("decl")
            if isinstance(decl, dict):
                add_id(decl.get("id"))
            for s in (t.get("qualType"), t.get("desugaredQualType")):
                for u in self.type_refs_from_string(s, context):
                    refs.add(u)
                    if const_ctx:
                        const_refs.add(u)
        dtor = n.get("dtor")
        if isinstance(dtor, dict):
            add_id(dtor.get("id"))
        bases = n.get("bases")
        if isinstance(bases, list):
            for b in bases:
                if isinstance(b, dict):
                    bt = b.get("type")
                    if isinstance(bt, dict):
                        for s in (bt.get("qualType"), bt.get("desugaredQualType")):
                            for u in self.type_refs_from_string(s, context):
                                refs.add(u)
                                if const_ctx:
                                    const_refs.add(u)
        if header_context and n.get("kind") in ("FieldDecl", "VarDecl", "ParmVarDecl"):
            for u in self.array_bound_refs(n):
                refs.add(u)
                const_refs.add(u)

    def collect_all_refs(
        self,
        n: dict,
        refs: Set[str],
        const_refs: Set[str],
        const_ctx: bool = False,
        header_context: bool = True,
        context: Optional[Decl] = None,
    ) -> None:
        self.add_direct_refs(n, refs, const_refs, const_ctx, header_context, context)
        kind = n.get("kind", "")
        child_const = const_ctx
        if kind in (
            "UnaryExprOrTypeTraitExpr",
            "TemplateArgument",
            "ConstantExpr",
            "StaticAssertDecl",
            "EnumDecl",
            "EnumConstantDecl",
        ):
            child_const = True
        for ch in n.get("inner", []):
            if isinstance(ch, dict) and not is_template_instantiation(ch):
                self.collect_all_refs(ch, refs, const_refs, child_const, header_context, context)

    def collect_nested_type_names(self, top_node: dict) -> Set[str]:
        names: Set[str] = set()

        def walk(n: dict) -> None:
            for ch in n.get("inner", []):
                if not isinstance(ch, dict) or is_template_instantiation(ch):
                    continue
                k = ch.get("kind", "")
                if k in ("CompoundStmt", "CXXTryStmt"):
                    continue
                if k in ("CXXRecordDecl", "RecordDecl", "EnumDecl", "TypedefDecl", "TypeAliasDecl"):
                    name = ch.get("name")
                    if name:
                        names.add(name)
                    walk(ch)
                elif k in (
                    "FunctionDecl", "CXXMethodDecl", "CXXConstructorDecl",
                    "CXXDestructorDecl", "CXXConversionDecl", "FunctionTemplateDecl",
                ):
                    continue
                else:
                    walk(ch)

        walk(top_node)
        return names

    def analyze_json_refs(self) -> None:
        self.decl_fixed_header_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_fixed_header_const_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_header_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_header_const_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_type_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_init_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_sig_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_sig_const_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.decl_body_refs: Dict[Decl, Set[str]] = defaultdict(set)
        self.json_method_list: List[dict] = []
        self.decl_methods: Dict[Decl, List[dict]] = defaultdict(list)

        def walk_struct_children(
            n: dict,
            top: Decl,
            fixed_refs: Set[str],
            fixed_const_refs: Set[str],
        ) -> None:
            for ch in n.get("inner", []):
                if not isinstance(ch, dict) or is_template_instantiation(ch):
                    continue
                kind = ch.get("kind", "")
                if kind in JSON_METHOD_KINDS:
                    mi = {
                        "node": ch,
                        "line": json_line(ch),
                        "name": ch.get("name"),
                        "kind": kind,
                        "enclosing": top,
                        "sig_refs": set(),
                        "sig_const_refs": set(),
                        "body_refs": set(),
                        "body_const_refs": set(),
                        "all_refs": set(),
                        "all_const_refs": set(),
                        "has_body": False,
                        "movable": True,
                    }
                    self.add_direct_refs(ch, mi["sig_refs"], mi["sig_const_refs"], False, True, top)
                    for gc in ch.get("inner", []):
                        if not isinstance(gc, dict):
                            continue
                        gk = gc.get("kind", "")
                        if gk in ("CompoundStmt", "CXXTryStmt", "CXXCtorInitializer"):
                            mi["has_body"] = True
                            self.collect_all_refs(gc, mi["body_refs"], mi["body_const_refs"], False, False, top)
                        else:
                            self.collect_all_refs(gc, mi["sig_refs"], mi["sig_const_refs"], False, True, top)
                    mi["all_refs"] = mi["sig_refs"] | mi["body_refs"]
                    mi["all_const_refs"] = mi["sig_const_refs"] | mi["body_const_refs"]
                    self.json_method_list.append(mi)
                    self.decl_methods[top].append(mi)
                    fixed_refs.update(mi["sig_refs"])
                    fixed_const_refs.update(mi["sig_const_refs"])
                elif kind == "FunctionTemplateDecl":
                    # A method template stays in the header.
                    self.collect_all_refs(ch, fixed_refs, fixed_const_refs, False, True, top)
                elif kind in ("CXXRecordDecl", "RecordDecl", "ClassTemplateSpecializationDecl"):
                    self.add_direct_refs(ch, fixed_refs, fixed_const_refs, False, True, top)
                    walk_struct_children(ch, top, fixed_refs, fixed_const_refs)
                elif kind == "FieldDecl":
                    self.add_direct_refs(ch, fixed_refs, fixed_const_refs, False, True, top)
                    for gc in ch.get("inner", []):
                        if isinstance(gc, dict):
                            self.collect_all_refs(gc, fixed_refs, fixed_const_refs, False, True, top)
                elif kind == "VarDecl":
                    self.add_direct_refs(ch, fixed_refs, fixed_const_refs, False, True, top)
                    for gc in ch.get("inner", []):
                        if isinstance(gc, dict):
                            self.collect_all_refs(gc, fixed_refs, fixed_const_refs, False, True, top)
                elif kind == "EnumDecl":
                    self.collect_all_refs(ch, fixed_refs, fixed_const_refs, True, True, top)
                elif kind == "StaticAssertDecl":
                    self.collect_all_refs(ch, fixed_refs, fixed_const_refs, True, True, top)
                elif kind in ("TypedefDecl", "TypeAliasDecl"):
                    self.collect_all_refs(ch, fixed_refs, fixed_const_refs, False, True, top)
                else:
                    self.collect_all_refs(ch, fixed_refs, fixed_const_refs, False, True, top)

        for d in self.decls:
            n = d.json_node
            if n is None:
                continue
            kind = d.kind
            if kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
                self.nested_type_names[d] = self.collect_nested_type_names(n)
                fixed_refs: Set[str] = set()
                fixed_const: Set[str] = set()
                self.add_direct_refs(n, fixed_refs, fixed_const, False, True, d)
                walk_struct_children(n, d, fixed_refs, fixed_const)
                self.decl_fixed_header_refs[d] = fixed_refs
                self.decl_fixed_header_const_refs[d] = fixed_const
            elif kind == "FUNCTION_TEMPLATE":
                refs: Set[str] = set()
                crefs: Set[str] = set()
                self.collect_all_refs(n, refs, crefs, False, True, d)
                self.decl_header_refs[d] = refs
                self.decl_header_const_refs[d] = crefs
            elif kind in ("ENUM_DECL", "STATIC_ASSERT"):
                refs = set()
                crefs = set()
                self.collect_all_refs(n, refs, crefs, True, True, d)
                self.decl_header_refs[d] = refs
                self.decl_header_const_refs[d] = crefs
            elif kind in ("TYPE_ALIAS_DECL", "TYPEDEF_DECL"):
                refs = set()
                crefs = set()
                self.collect_all_refs(n, refs, crefs, False, True, d)
                self.decl_header_refs[d] = refs
                self.decl_header_const_refs[d] = crefs
            elif kind == "VAR_DECL":
                type_refs: Set[str] = set()
                t = n.get("type")
                if isinstance(t, dict):
                    for s in (t.get("qualType"), t.get("desugaredQualType")):
                        type_refs.update(self.type_refs_from_string(s, d))
                    if t.get("typeAliasDeclId"):
                        td = self.json_id_to_decl.get(t["typeAliasDeclId"])
                        if td is not None:
                            type_refs.add(td.usr)
                    decl = t.get("decl")
                    if isinstance(decl, dict) and decl.get("id"):
                        td = self.json_id_to_decl.get(decl["id"])
                        if td is not None:
                            type_refs.add(td.usr)
                type_refs.update(self.array_bound_refs(n))
                init_refs: Set[str] = set()
                init_const: Set[str] = set()
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        self.collect_all_refs(ch, init_refs, init_const, False, False, d)
                self.decl_type_refs[d] = type_refs
                self.decl_init_refs[d] = init_refs
            elif kind in FUNCTION_KINDS:
                sig_refs: Set[str] = set()
                sig_const: Set[str] = set()
                body_refs: Set[str] = set()
                body_const: Set[str] = set()
                self.add_direct_refs(n, sig_refs, sig_const, False, True, d)
                for ch in n.get("inner", []):
                    if not isinstance(ch, dict):
                        continue
                    ck = ch.get("kind", "")
                    if ck in ("CompoundStmt", "CXXTryStmt", "CXXCtorInitializer"):
                        self.collect_all_refs(ch, body_refs, body_const, False, False, d)
                    else:
                        self.collect_all_refs(ch, sig_refs, sig_const, False, True, d)
                self.decl_sig_refs[d] = sig_refs
                self.decl_sig_const_refs[d] = sig_const
                self.decl_body_refs[d] = body_refs
            else:
                refs = set()
                crefs = set()
                self.collect_all_refs(n, refs, crefs, False, True, d)
                self.decl_header_refs[d] = refs
                self.decl_header_const_refs[d] = crefs

        # Fallback for variables clang's JSON AST omits from multi-declarator
        # statements (`static const float A = 1, B = 2;` only has a node for A),
        # and for initializers of the later declarators.
        for d in self.decls:
            if not d.is_var:
                continue
            group = self.var_groups.get(d.group_key, [d]) if d.group_key is not None else [d]
            is_say = self.src.extract(min(x.start for x in group), max(x.end for x in group)).lstrip().startswith("SAY(")
            if d.json_node is None:
                type_refs = set(self.type_refs_from_string(d.type_spelling, d))
                stext = self.src.extract(min(x.start for x in group), max(x.end for x in group))
                for name in re.findall(r"\[\s*([A-Za-z_][A-Za-z0-9_]*)", stext):
                    td = self.var_name_to_decl.get(name)
                    if td is not None:
                        type_refs.add(td.usr)
                self.decl_type_refs[d] = type_refs
            if d.json_node is None or (len(group) > 1 and not is_say):
                self.decl_init_refs[d] = self.initializer_refs(d)

    def type_refs_from_string(self, s: Optional[str], context: Optional[Decl] = None) -> Set[str]:
        if not s:
            return set()
        key = (s, context)
        if key in self._type_ref_cache:
            return self._type_ref_cache[key]
        out: Set[str] = set()
        nested = self.nested_type_names.get(context, set()) if context is not None else set()
        for m in re.finditer(r"[A-Za-z_][A-Za-z0-9_]*(?:::[A-Za-z_][A-Za-z0-9_]*)*", s):
            parts = m.group(0).split("::")
            first = parts[0]
            if context is not None and first in nested:
                out.add(context.usr)
                continue
            d = self.type_name_to_decl.get(first)
            if d is not None:
                out.add(d.usr)
        self._type_ref_cache[key] = out
        return out

    def array_bound_refs(self, node: dict) -> Set[str]:
        start, end = json_range(node)
        if start is None or end is None or end <= start:
            return set()
        text = self.text[start:end]
        # Only look before the initializer.
        eq = text.find("=")
        if eq >= 0:
            text = text[:eq]
        out: Set[str] = set()
        for name in re.findall(r"\[\s*([A-Za-z_][A-Za-z0-9_]*)", text):
            d = self.var_name_to_decl.get(name)
            if d is not None:
                out.add(d.usr)
        return out

    def scan_statement_end(self, start: int) -> int:
        text = self.text
        n = len(text)
        i = start
        depth = 0
        while i < n:
            ch = text[i]
            if ch in ('"', "'"):
                quote = ch
                i += 1
                while i < n:
                    if text[i] == "\\":
                        i += 2
                        continue
                    if text[i] == quote:
                        i += 1
                        break
                    i += 1
                continue
            if ch == "/" and i + 1 < n and text[i + 1] == "/":
                while i < n and text[i] != "\n":
                    i += 1
                continue
            if ch == "/" and i + 1 < n and text[i + 1] == "*":
                i += 2
                while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                    i += 1
                i += 2
                continue
            if ch in "([{":
                depth += 1
            elif ch in ")]}":
                depth -= 1
            elif ch == ";" and depth == 0:
                return i + 1
            i += 1
        return n

    def variable_group_range(self, group: List[Decl]) -> Tuple[int, int]:
        start = min(d.start for d in group)
        stext = self.text[start:start + 32].lstrip()
        if stext.startswith("SAY("):
            open_pos = self.text.find("(", start)
            if open_pos >= 0:
                depth = 0
                i = open_pos
                n = len(self.text)
                while i < n:
                    ch = self.text[i]
                    if ch in ('"', "'"):
                        quote = ch
                        i += 1
                        while i < n:
                            if self.text[i] == "\\":
                                i += 2
                                continue
                            if self.text[i] == quote:
                                i += 1
                                break
                            i += 1
                        continue
                    if ch == "(":
                        depth += 1
                    elif ch == ")":
                        depth -= 1
                        if depth == 0:
                            return start, i + 1
                    i += 1
            return start, max(d.end for d in group)
        end = self.scan_statement_end(start)
        return start, end

    def source_refs_from_text(self, text: str, context: Optional[Decl] = None) -> Set[str]:
        out: Set[str] = set()
        # Remove string and character literals so their contents are not
        # mistaken for identifiers.
        s = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
        s = re.sub(r"'(?:\\.|[^'\\])*'", "''", s)
        nested = self.nested_type_names.get(context, set()) if context is not None else set()
        for m in re.finditer(r"[A-Za-z_][A-Za-z0-9_]*(?:::[A-Za-z_][A-Za-z0-9_]*)*", s):
            parts = m.group(0).split("::")
            first = parts[0]
            if context is not None and first in nested:
                out.add(context.usr)
                continue
            d = (
                self.var_name_to_decl.get(first)
                or self.func_name_to_decl.get(first)
                or self.type_name_to_decl.get(first)
                or self.enum_const_to_decl.get(first)
            )
            if d is not None:
                out.add(d.usr)
        return out

    def var_declarator_bounds(self, d: Decl) -> Optional[Tuple[int, int]]:
        key = (d.group_key if d.group_key is not None else d.start, d.name)
        if key in self._var_bounds_cache:
            return self._var_bounds_cache[key]
        group = self.var_groups.get(d.group_key, [d]) if d.group_key is not None else [d]
        gstart = min(x.start for x in group)
        gend = max(x.end for x in group)
        stext = self.src.extract(gstart, gend).lstrip()
        if stext.startswith("SAY("):
            self._var_bounds_cache[key] = None
            return None
        # Use the tokens of the last declarator's cursor; it covers the whole
        # statement.
        last = max(group, key=lambda x: x.end)
        toks = list(last.cursor.get_tokens())
        if not toks:
            self._var_bounds_cache[key] = None
            return None
        # Find the name token of every declarator in order.
        name_pos: Dict[str, int] = {}
        # Determine source order of group members by the position of their
        # name token.
        members_by_pos: List[Tuple[int, Decl]] = []
        pos = 0
        for tok in toks:
            for member in group:
                if member.name == tok.spelling and member.name not in name_pos:
                    name_pos[member.name] = pos
                    members_by_pos.append((pos, member))
                    break
            pos += 1
        # If we could not find all names, bail out.
        if len(name_pos) != len(group):
            self._var_bounds_cache[key] = None
            return None
        members_by_pos.sort()
        result: Optional[Tuple[int, int]] = None
        for idx, (name_i, member) in enumerate(members_by_pos):
            next_name_i = members_by_pos[idx + 1][0] if idx + 1 < len(members_by_pos) else len(toks)
            # Find the initializer start after the name, skipping array brackets.
            init_idx = None
            bracket_depth = 0
            for j in range(name_i + 1, next_name_i):
                sp = toks[j].spelling
                if sp == "[":
                    bracket_depth += 1
                elif sp == "]":
                    bracket_depth -= 1
                elif bracket_depth == 0 and sp in ("=", "{", "("):
                    init_idx = j
                    break
            if init_idx is not None:
                # Find the end of the initializer at top level.
                depth = 0
                end_idx = init_idx
                j = init_idx
                while j < next_name_i:
                    sp = toks[j].spelling
                    if sp in ("(", "[", "{"):
                        depth += 1
                    elif sp in (")", "]", "}"):
                        depth -= 1
                    end_idx = j
                    if j > init_idx and depth == 0 and sp in (",", ";"):
                        end_idx = j - 1
                        break
                    j += 1
                if end_idx >= init_idx:
                    bounds = (toks[init_idx].extent.start.offset, toks[end_idx].extent.end.offset)
                    if member is d:
                        result = bounds
        self._var_bounds_cache[key] = result
        return result

    def collect_json_refs(
        self,
        node: dict,
        *,
        include_bodies: bool = True,
        skip_moved_bodies: bool = True,
        const_ctx: bool = False,
        in_struct: bool = False,
        context: Optional[Decl] = None,
    ) -> Tuple[Set[str], Set[str]]:
        key = (id(node), include_bodies, skip_moved_bodies, const_ctx, id(context))
        cached = self._ref_cache.get(key)
        if cached is not None:
            return cached
        refs: Set[str] = set()
        const_refs: Set[str] = set()

        def add_id(nid: Optional[str], is_const: bool) -> None:
            if not nid:
                return
            d = self.json_id_to_decl.get(nid)
            if d is not None:
                refs.add(d.usr)
                if is_const:
                    const_refs.add(d.usr)

        def collect_direct(n: dict, is_const: bool) -> None:
            rd = n.get("referencedDecl")
            if isinstance(rd, dict):
                add_id(rd.get("id"), is_const)
            rmd = n.get("referencedMemberDecl")
            if isinstance(rmd, str):
                add_id(rmd, is_const)
            t = n.get("type")
            if isinstance(t, dict):
                add_id(t.get("typeAliasDeclId"), is_const)
                decl = t.get("decl")
                if isinstance(decl, dict):
                    add_id(decl.get("id"), is_const)
                for s in (t.get("qualType"), t.get("desugaredQualType")):
                    for u in self.type_refs_from_string(s, context):
                        refs.add(u)
                        if is_const:
                            const_refs.add(u)
            dtor = n.get("dtor")
            if isinstance(dtor, dict):
                add_id(dtor.get("id"), is_const)

        def walk(n: dict, in_struct_: bool, is_const: bool, force_body: bool = False) -> None:
            kind = n.get("kind", "")
            collect_direct(n, is_const)

            if kind in JSON_FUNCTION_KINDS:
                moved = json_line(n) in self.moved_methods and kind in JSON_METHOD_KINDS
                for ch in n.get("inner", []):
                    if not isinstance(ch, dict):
                        continue
                    ck = ch.get("kind", "")
                    if ck in ("CompoundStmt", "CXXTryStmt"):
                        if force_body or (include_bodies and not (skip_moved_bodies and moved)):
                            walk(ch, in_struct_, False, force_body)
                    else:
                        walk(ch, in_struct_, is_const, force_body)
                return

            if kind == "FunctionTemplateDecl":
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, is_const, True)
                return

            if kind == "CXXRecordDecl" or kind == "RecordDecl" or kind == "ClassTemplateSpecializationDecl":
                bases = n.get("bases")
                if isinstance(bases, list):
                    for b in bases:
                        if isinstance(b, dict):
                            bt = b.get("type")
                            if isinstance(bt, dict):
                                for s in (bt.get("qualType"), bt.get("desugaredQualType")):
                                    for u in self.type_refs_from_string(s, context):
                                        refs.add(u)
                                        if is_const:
                                            const_refs.add(u)
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, True, is_const, force_body)
                return

            if kind == "FieldDecl":
                for u in self.array_bound_refs(n):
                    refs.add(u)
                    const_refs.add(u)
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, is_const, force_body)
                return

            if kind == "VarDecl":
                for u in self.array_bound_refs(n):
                    refs.add(u)
                    const_refs.add(u)
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, is_const, force_body)
                return

            if kind == "ParmVarDecl":
                for u in self.array_bound_refs(n):
                    refs.add(u)
                    const_refs.add(u)
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, is_const, force_body)
                return

            if kind == "EnumDecl":
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, True, force_body)
                return

            if kind == "StaticAssertDecl":
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, True, force_body)
                return

            if kind in ("UnaryExprOrTypeTraitExpr", "TemplateArgument", "ConstantExpr"):
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, True, force_body)
                return

            if kind in ("CompoundStmt", "CXXTryStmt"):
                for ch in n.get("inner", []):
                    if isinstance(ch, dict):
                        walk(ch, in_struct_, False, force_body)
                return

            for ch in n.get("inner", []):
                if isinstance(ch, dict):
                    walk(ch, in_struct_, is_const, force_body)

        walk(node, in_struct, const_ctx)
        self._ref_cache[key] = (refs, const_refs)
        return refs, const_refs

    def enclosing_top_struct(self, cursor) -> Optional[Decl]:
        c = cursor
        while c is not None and c.kind != ci.CursorKind.TRANSLATION_UNIT:
            u = c.get_usr()
            if u in self.struct_by_usr:
                return self.struct_by_usr[u]
            c = c.semantic_parent
        return None

    def find_preprocessor(self, raw: List[Decl]) -> None:
        """Find real preprocessor directives outside top-level declarations."""
        # Build line ranges covered by declarations.
        covered: List[Tuple[int, int]] = []
        for d in raw:
            covered.append((d.line, d.end_line))
        covered.sort()

        def is_covered(line: int) -> bool:
            for a, b in covered:
                if a <= line <= b:
                    return True
                if a > line:
                    break
            return False

        lines = self.text.splitlines()
        i = 0
        while i < len(lines):
            line = lines[i]
            if line.startswith("#") and not is_covered(i + 1):
                start = i
                parts = [line]
                while parts[-1].rstrip().endswith("\\") and i + 1 < len(lines):
                    i += 1
                    parts.append(lines[i])
                end = i
                text = "\n".join(parts)
                self.preprocessor.append((start + 1, end + 1, text))
                if re.match(r"#\s*include\b", text):
                    self.includes.append(text)
                elif re.match(r"#\s*define\s+GL_GLEXT_PROTOTYPES\b", text):
                    self.global_define = text
                elif re.match(r"#\s*ifndef\s+GAME_TEST\b", text):
                    self.guard_start = start + 1
                elif re.match(r"#\s*endif\b", text) and self.guard_start is not None and self.guard_end is None:
                    self.guard_end = start + 1
            i += 1

    # -- moved-method selection -------------------------------------------

    def collect_inclass_methods(self) -> List[dict]:
        # Map libclang method cursors by (line, name, start offset) so that the
        # JSON method info can be paired with the cursor used for source
        # extraction.
        cursor_by_key: Dict[Tuple[int, str, int], object] = {}
        cursor_by_line: Dict[Tuple[int, str], object] = {}

        def walk_struct(cur, enc: Decl):
            for c in cur.get_children():
                k = c.kind
                if k in (ci.CursorKind.STRUCT_DECL, ci.CursorKind.CLASS_DECL, ci.CursorKind.UNION_DECL):
                    walk_struct(c, enc)
                elif k in (
                    ci.CursorKind.CXX_METHOD,
                    ci.CursorKind.CONSTRUCTOR,
                    ci.CursorKind.DESTRUCTOR,
                    ci.CursorKind.CONVERSION_FUNCTION,
                ):
                    cursor_by_key[(c.location.line, c.spelling, c.extent.start.offset)] = c
                    cursor_by_line[(c.location.line, c.spelling)] = c

        for d in self.decls:
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def and d.module != BASE_MODULE and not d.cpp_only:
                walk_struct(d.cursor, d)

        methods = []
        for mi in self.json_method_list:
            if not mi.get("has_body") or not mi.get("movable", True):
                continue
            enc: Decl = mi["enclosing"]
            if enc.module == BASE_MODULE or enc.cpp_only:
                continue
            node = mi["node"]
            off = json_offset(node)
            cursor = None
            if off is not None:
                cursor = cursor_by_key.get((mi["line"], mi["name"], off))
            if cursor is None:
                cursor = cursor_by_line.get((mi["line"], mi["name"]))
            if cursor is None:
                continue
            targets = set()
            for u in mi["all_refs"]:
                t = self.by_usr.get(u)
                if t is not None and t.module != BASE_MODULE and t.module != enc.module:
                    targets.add(t.module)
            methods.append({
                "cursor": cursor,
                "line": mi["line"],
                "end": cursor.extent.end.line,
                "kind": cursor.kind.name,
                "name": mi["name"],
                "enc": enc,
                "module": enc.module,
                "targets": targets,
                "info": mi,
            })
        return methods

    def compute_fixed_header_edges(self) -> Dict[int, Set[int]]:
        """Header edges that cannot be removed by moving an inline method."""
        fixed: Dict[int, Set[int]] = defaultdict(set)

        def add_refs(module: int, refs: Iterable[str]):
            for u in refs:
                t = self.by_usr.get(u)
                if t is not None and t.module != BASE_MODULE and t.module != module:
                    fixed[module].add(t.module)

        for d in self.decls:
            if d.module == BASE_MODULE or d.cpp_only:
                continue
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
                add_refs(d.module, self.decl_fixed_header_refs.get(d, set()))
            elif d.kind == "FUNCTION_TEMPLATE":
                add_refs(d.module, self.decl_header_refs.get(d, set()))
            elif d.kind in FUNCTION_KINDS:
                add_refs(d.module, self.decl_sig_refs.get(d, set()))
            elif d.kind == "VAR_DECL":
                add_refs(d.module, self.decl_type_refs.get(d, set()))
            elif d.kind in TYPE_KINDS or d.kind == "STATIC_ASSERT":
                add_refs(d.module, self.decl_header_refs.get(d, set()))
        return fixed

    def choose_moved_methods(self) -> None:
        methods = self.collect_inclass_methods()
        fixed = self.compute_fixed_header_edges()

        def build_graph(kept: List[dict]) -> Dict[int, Set[int]]:
            g = {u: set(v) for u, v in fixed.items()}
            for m in kept:
                g.setdefault(m["module"], set()).update(m["targets"])
            return g

        def find_cycle(g: Dict[int, Set[int]]) -> Optional[List[int]]:
            color: Dict[int, int] = {}
            stack: List[int] = []
            found: List[Optional[List[int]]] = [None]

            def dfs(u: int) -> bool:
                color[u] = 1
                stack.append(u)
                for v in sorted(g.get(u, ())):
                    if color.get(v, 0) == 0:
                        if dfs(v):
                            return True
                    elif color.get(v) == 1:
                        i = stack.index(v)
                        found[0] = stack[i:] + [v]
                        return True
                stack.pop()
                color[u] = 2
                return False

            for u in sorted(g):
                if color.get(u, 0) == 0 and dfs(u):
                    return found[0]
            return None

        kept = list(range(len(methods)))
        moved_lines: Set[int] = set()
        iterations = 0
        while True:
            graph = build_graph([methods[i] for i in kept])
            cycle = find_cycle(graph)
            if cycle is None:
                break
            cycle_edges = list(zip(cycle, cycle[1:]))
            edge_methods: Dict[Tuple[int, int], List[int]] = defaultdict(list)
            for i in kept:
                m = methods[i]
                for e in cycle_edges:
                    if m["module"] == e[0] and e[1] in m["targets"]:
                        edge_methods[e].append(i)
            if not edge_methods:
                raise RuntimeError(
                    "unbreakable header dependency cycle among modules "
                    f"{cycle}; move the offending declarations into base.hpp"
                )
            best_edge = min(edge_methods, key=lambda e: len(edge_methods[e]))
            for i in edge_methods[best_edge]:
                moved_lines.add(methods[i]["line"])
            kept = [i for i in kept if methods[i]["line"] not in moved_lines]
            iterations += 1
            if iterations > len(methods) + 10:
                raise RuntimeError("could not break header dependency cycles")

        self.moved_methods = moved_lines
        self.moved_method_list = [m for m in methods if m["line"] in moved_lines]
        self._ref_cache.clear()
        # Mark the corresponding top-level structs' methods?  We only need the
        # line numbers when extracting struct text and generating definitions.
        for d in self.decls:
            if d.kind in METHOD_KINDS and d.line in moved_lines:
                d.moved = True

    # -- variable placement ------------------------------------------------

    def is_const_var(self, d: Decl) -> bool:
        return d.type_spelling.startswith("const ")

    def is_scalar_type(self, d: Decl) -> bool:
        t = d.type_spelling
        if "[" in t or "(" in t:
            return False
        # Strip leading const/volatile/static.
        base = t
        for kw in ("const ", "volatile ", "static "):
            if base.startswith(kw):
                base = base[len(kw):]
        if base.endswith("*"):
            return True
        return base in {
            "bool", "char", "signed char", "unsigned char", "short", "unsigned short",
            "int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long",
            "float", "double", "long double", "size_t", "uint8_t", "uint16_t", "uint32_t",
            "uint64_t", "int8_t", "int16_t", "int32_t", "int64_t",
        }

    def is_anonymous_type(self, d: Decl) -> bool:
        return "unnamed" in d.type_spelling or "anonymous" in d.type_spelling

    def use_source_var_parsing(self, d: Decl) -> bool:
        if d.json_node is None:
            return True
        group = self.var_groups.get(d.group_key, [d]) if d.group_key is not None else [d]
        if len(group) > 1:
            stext = self.src.extract(
                min(x.start for x in group), max(x.end for x in group)
            ).lstrip()
            if not stext.startswith("SAY("):
                return True
        return False

    def initializer_refs(self, d: Decl) -> Set[str]:
        """References from a variable's initializer (not its type)."""
        if self.use_source_var_parsing(d):
            bounds = self.var_declarator_bounds(d)
            if bounds is None:
                return set()
            return self.source_refs_from_text(self.src.extract(bounds[0], bounds[1]), d)
        node = d.json_node
        if node is None:
            return set()
        refs: Set[str] = set()
        for ch in node.get("inner", []):
            if isinstance(ch, dict):
                r, _ = self.collect_json_refs(
                    ch, include_bodies=True, skip_moved_bodies=False, context=d
                )
                refs.update(r)
        return refs

    def has_initializer(self, d: Decl) -> bool:
        if self.use_source_var_parsing(d):
            return self.var_declarator_bounds(d) is not None
        node = d.json_node
        if node is None:
            return False
        return bool(node.get("inner")) or "init" in node

    def is_constant_initializable(self, d: Decl, allowed_vars: Set[str]) -> bool:
        if not self.has_initializer(d):
            return False
        if self.use_source_var_parsing(d):
            bounds = self.var_declarator_bounds(d)
            if bounds is None:
                return False
            text = self.src.extract(bounds[0], bounds[1])
            # Strip string and character literals before inspecting tokens.
            s = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
            s = re.sub(r"'(?:\\.|[^'\\])*'", "''", s)
            if "(" in s:
                return False
            if re.search(r"\b(?:new|delete)\b", s):
                return False
            nested = self.nested_type_names.get(d, set())
            for m in re.finditer(r"[A-Za-z_][A-Za-z0-9_]*(?:::[A-Za-z_][A-Za-z0-9_]*)*", s):
                first = m.group(0).split("::")[0]
                if first in nested:
                    continue
                if first in self.var_name_to_decl:
                    if self.var_name_to_decl[first].usr not in allowed_vars:
                        return False
                elif first in self.func_name_to_decl:
                    return False
            return True

        node = d.json_node
        if node is None:
            return False
        bad_kinds = {
            "CallExpr",
            "CXXMemberCallExpr",
            "CXXOperatorCallExpr",
            "CXXConstructExpr",
            "CXXTemporaryObjectExpr",
            "LambdaExpr",
            "CXXNewExpr",
            "CXXDeleteExpr",
        }
        ok = True

        def resolve_rd(rd: dict) -> Optional[Decl]:
            nid = rd.get("id")
            if nid:
                t = self.json_id_to_decl.get(nid)
                if t is not None:
                    return t
            kind = rd.get("kind")
            name = rd.get("name")
            if kind == "EnumConstantDecl" and name:
                return self.enum_const_to_decl.get(name)
            if kind == "VarDecl" and name:
                cands = self.json_kind_name_to_decls.get((kind, name), [])
                if cands:
                    qt = (rd.get("type") or {}).get("qualType")
                    for c in cands:
                        if c.type_spelling == qt:
                            return c
                    return cands[0]
            return None

        def check_decl(t: Optional[Decl]) -> None:
            nonlocal ok
            if ok and t is not None and t.is_var and t.usr not in allowed_vars:
                ok = False

        def check_id(nid: Optional[str]) -> None:
            if ok and nid:
                check_decl(self.json_id_to_decl.get(nid))

        def walk(n: dict) -> None:
            nonlocal ok
            if not ok:
                return
            if n.get("kind") in bad_kinds:
                ok = False
                return
            rd = n.get("referencedDecl")
            if isinstance(rd, dict):
                check_decl(resolve_rd(rd))
            rmd = n.get("referencedMemberDecl")
            if isinstance(rmd, str):
                check_id(rmd)
            t = n.get("type")
            if isinstance(t, dict):
                check_id(t.get("typeAliasDeclId"))
                decl = t.get("decl")
                if isinstance(decl, dict):
                    check_id(decl.get("id"))
            dtor = n.get("dtor")
            if isinstance(dtor, dict):
                check_id(dtor.get("id"))
            for ch in n.get("inner", []):
                if isinstance(ch, dict):
                    walk(ch)

        for ch in node.get("inner", []):
            if isinstance(ch, dict):
                walk(ch)
        return ok

    def header_refs_for_decl(self, d: Decl) -> Set[str]:
        if d.module == BASE_MODULE or d.cpp_only:
            return set()
        if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
            refs = set(self.decl_fixed_header_refs.get(d, set()))
            for mi in self.decl_methods.get(d, []):
                if mi["line"] not in self.moved_methods:
                    refs.update(mi["body_refs"])
            return refs
        if d.kind in METHOD_KINDS and d.is_def:
            return set()
        if d.kind == "FUNCTION_TEMPLATE":
            return set(self.decl_header_refs.get(d, set()))
        if d.kind in FUNCTION_KINDS:
            return set(self.decl_sig_refs.get(d, set()))
        if d.kind == "VAR_DECL":
            return set(self.decl_type_refs.get(d, set()))
        if d.kind in TYPE_KINDS or d.kind == "STATIC_ASSERT":
            return set(self.decl_header_refs.get(d, set()))
        return set()

    def header_const_refs_for_decl(self, d: Decl) -> Set[str]:
        if d.module == BASE_MODULE or d.cpp_only:
            return set()
        if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
            refs = set(self.decl_fixed_header_const_refs.get(d, set()))
            for mi in self.decl_methods.get(d, []):
                if mi["line"] not in self.moved_methods:
                    refs.update(mi["body_const_refs"])
            return refs
        if d.kind in METHOD_KINDS and d.is_def:
            return set()
        if d.kind == "FUNCTION_TEMPLATE":
            return set(self.decl_header_const_refs.get(d, set()))
        if d.kind in FUNCTION_KINDS:
            return set(self.decl_sig_const_refs.get(d, set()))
        if d.kind == "VAR_DECL":
            return set()
        if d.kind in TYPE_KINDS or d.kind == "STATIC_ASSERT":
            return set(self.decl_header_const_refs.get(d, set()))
        return set()

    def all_refs_for_decl(self, d: Decl) -> Set[str]:
        refs: Set[str] = set()
        refs.update(self.decl_fixed_header_refs.get(d, set()))
        refs.update(self.decl_header_refs.get(d, set()))
        refs.update(self.decl_sig_refs.get(d, set()))
        refs.update(self.decl_body_refs.get(d, set()))
        refs.update(self.decl_type_refs.get(d, set()))
        refs.update(self.decl_init_refs.get(d, set()))
        for mi in self.decl_methods.get(d, []):
            refs.update(mi["all_refs"])
        return refs

    def cpp_refs_for_decl(self, d: Decl) -> Set[str]:
        if d.module == BASE_MODULE:
            return set()
        if d.cpp_only:
            return self.all_refs_for_decl(d)
        if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
            refs: Set[str] = set()
            for mi in self.decl_methods.get(d, []):
                if mi["line"] in self.moved_methods:
                    refs.update(mi["body_refs"])
            return refs
        if d.kind in FUNCTION_KINDS:
            return set(self.decl_body_refs.get(d, set())) if d.is_def else set()
        if d.kind == "VAR_DECL":
            if d.usr in self.header_defined_vars:
                return set()
            return set(self.decl_init_refs.get(d, set()))
        return set()

    def compute_variable_placement(self) -> None:
        # 1. Base header refs (excluding variable initializers) and constant
        #    expression requirements.
        base_header_refs: Dict[str, Set[str]] = {}
        const_required: Set[str] = set()
        header_referenced: Set[str] = set()

        for d in self.decls:
            refs = self.header_refs_for_decl(d)
            const_refs = self.header_const_refs_for_decl(d)
            base_header_refs[d.usr] = refs
            for u in refs:
                t = self.by_usr.get(u)
                if t is not None and t.is_var:
                    header_referenced.add(u)
            for u in const_refs:
                t = self.by_usr.get(u)
                if t is not None and t.is_var:
                    const_required.add(u)

        # 2. Header-defined variables: scalar const referenced from a header,
        #    or a constant-expression requirement, plus transitive initializer
        #    dependencies of those variables.
        header_defined: Set[str] = set()
        for d in self.decls:
            if not d.is_var or d.module == BASE_MODULE:
                continue
            if d.usr in const_required and self.is_const_var(d):
                header_defined.add(d.usr)
            elif d.usr in header_referenced and self.is_const_var(d) and self.is_scalar_type(d):
                header_defined.add(d.usr)

        changed = True
        while changed:
            changed = False
            for d in self.decls:
                if not d.is_var or d.usr not in header_defined:
                    continue
                for u in self.decl_init_refs.get(d, set()):
                    t = self.by_usr.get(u)
                    if t is None or not t.is_var or t.usr in header_defined:
                        continue
                    if self.is_const_var(t) and self.is_constant_initializable(t, header_defined | self.base_var_usrs | {t.usr}):
                        header_defined.add(t.usr)
                        changed = True

        # Validate: a header-defined variable must be constant-initializable
        # using only header-defined variables.
        for d in self.decls:
            if d.is_var and d.usr in header_defined:
                if not self.is_const_var(d) or not self.is_constant_initializable(d, header_defined | self.base_var_usrs):
                    # Fall back to an extern declaration in the header.
                    header_defined.discard(d.usr)
                    header_referenced.add(d.usr)

        # A variable whose declaration contains an inline type (for example
        # `static const struct Plywood { ... } RAMPS[] = ...;`) must be
        # defined in the header, otherwise the type is incomplete there.
        for t in self.inline_types:
            for key, group in self.var_groups.items():
                gstart = min(x.start for x in group)
                gend = max(x.end for x in group)
                if gstart <= t.start and t.end <= gend:
                    for d in group:
                        if d.module != BASE_MODULE:
                            header_defined.add(d.usr)
                    break

        # Header-defined variable initializers are header content too.
        for d in self.decls:
            if d.is_var and d.usr in header_defined:
                for u in self.decl_init_refs.get(d, set()):
                    base_header_refs.setdefault(d.usr, set()).add(u)
                    t = self.by_usr.get(u)
                    if t is not None and t.is_var:
                        header_referenced.add(u)

        # 3. Public/private variables.  A variable is public if referenced from
        #    any header or from another module's cpp.
        cpp_refs_by_decl: Dict[str, Set[str]] = {}
        for d in self.decls:
            cpp_refs_by_decl[d.usr] = self.cpp_refs_for_decl(d)

        referenced_from_header: Dict[str, Set[int]] = defaultdict(set)
        referenced_from_cpp: Dict[str, Set[int]] = defaultdict(set)
        for d in self.decls:
            for u in base_header_refs.get(d.usr, set()):
                referenced_from_header[u].add(d.module)
            for u in cpp_refs_by_decl.get(d.usr, set()):
                referenced_from_cpp[u].add(d.module)
        # Moved in-class methods are cpp content of their class's module.
        for mi in self.json_method_list:
            if mi["line"] in self.moved_methods:
                for u in mi["body_refs"]:
                    referenced_from_cpp[u].add(mi["enclosing"].module)

        header_extern: Set[str] = set()
        cpp_private: Set[str] = set()
        for d in self.decls:
            if not d.is_var or d.module == BASE_MODULE:
                continue
            if d.usr in header_defined:
                continue
            if d.usr in header_referenced:
                header_extern.add(d.usr)
            elif any(m != d.module for m in referenced_from_cpp.get(d.usr, set())):
                header_extern.add(d.usr)
            else:
                cpp_private.add(d.usr)

        # Anonymous struct variables cannot be declared extern; if they need a
        # header declaration, define them inline in the header instead.
        for d in self.decls:
            if d.is_var and d.usr in header_extern and self.is_anonymous_type(d):
                header_extern.discard(d.usr)
                header_defined.add(d.usr)

        # Group consistency: if any member of a multi-declarator group is
        # header-defined, put the whole group in the header (all our groups
        # are homogeneous).  If a group is public, the whole definition loses
        # static linkage.
        for key, group in self.var_groups.items():
            if any(d.usr in header_defined for d in group):
                for d in group:
                    header_defined.add(d.usr)
                    header_extern.discard(d.usr)
                    cpp_private.discard(d.usr)
            elif any(d.usr in header_extern for d in group):
                for d in group:
                    if d.usr not in header_defined:
                        header_extern.add(d.usr)
                        cpp_private.discard(d.usr)

        self.header_defined_vars = header_defined
        self.header_extern_vars = header_extern
        self.cpp_private_vars = cpp_private
        self.base_header_refs = base_header_refs
        self.cpp_refs_by_decl = cpp_refs_by_decl
        self.referenced_from_header = referenced_from_header
        self.referenced_from_cpp = referenced_from_cpp

    # -- function placement ------------------------------------------------

    def compute_function_placement(self) -> None:
        public: Set[str] = set()
        private: Set[str] = set()
        for usr, group in self.func_groups.items():
            defs = [d for d in group if d.is_def]
            if not defs:
                continue
            d = defs[0]
            if d.module == BASE_MODULE:
                continue
            if d.cpp_only:
                private.add(usr)
                continue
            if d.kind == "FUNCTION_TEMPLATE":
                # Templates live in the header.
                continue
            referenced_header = bool(self.referenced_from_header.get(usr))
            referenced_other_cpp = any(
                m != d.module for m in self.referenced_from_cpp.get(usr, set())
            )
            if referenced_header or referenced_other_cpp:
                public.add(usr)
            else:
                private.add(usr)
        self.public_functions = public
        self.cpp_private_functions = private

    # -- final header/cpp references --------------------------------------

    def compute_final_refs(self) -> None:
        header_refs: Dict[str, Set[str]] = {}
        cpp_refs: Dict[str, Set[str]] = {}

        for d in self.decls:
            h: Set[str] = set()
            c: Set[str] = set()
            if d.module == BASE_MODULE:
                header_refs[d.usr] = h
                cpp_refs[d.usr] = c
                continue
            if d.cpp_only:
                c = self.all_refs_for_decl(d)
                header_refs[d.usr] = h
                cpp_refs[d.usr] = c
                continue

            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
                h = self.header_refs_for_decl(d)
                c = self.cpp_refs_for_decl(d)
            elif d.kind == "FUNCTION_TEMPLATE":
                h = set(self.decl_header_refs.get(d, set()))
            elif d.kind in FUNCTION_KINDS:
                if d.kind in METHOD_KINDS and d.is_def:
                    c = set(self.decl_body_refs.get(d, set()))
                elif d.usr in self.public_functions:
                    h = set(self.decl_sig_refs.get(d, set()))
                    c = set(self.decl_body_refs.get(d, set()))
                else:
                    c = set(self.decl_body_refs.get(d, set()))
            elif d.kind == "VAR_DECL":
                if d.usr in self.header_defined_vars:
                    h = set(self.decl_type_refs.get(d, set())) | set(self.decl_init_refs.get(d, set()))
                elif d.usr in self.header_extern_vars:
                    h = set(self.decl_type_refs.get(d, set()))
                    c = set(self.decl_init_refs.get(d, set()))
                else:
                    c = set(self.decl_type_refs.get(d, set())) | set(self.decl_init_refs.get(d, set()))
            elif d.kind in TYPE_KINDS or d.kind == "STATIC_ASSERT":
                h = set(self.decl_header_refs.get(d, set()))

            header_refs[d.usr] = h
            cpp_refs[d.usr] = c

        self.header_refs = header_refs
        self.cpp_refs = cpp_refs

        # Module dependency graphs.
        self.header_deps = defaultdict(set)
        self.cpp_deps = defaultdict(set)
        for d in self.decls:
            if d.module == BASE_MODULE:
                continue
            for u in header_refs.get(d.usr, set()):
                t = self.by_usr.get(u)
                if t is not None and t.module not in (BASE_MODULE,) and t.module != d.module:
                    self.header_deps[d.module].add(t.module)
            for u in cpp_refs.get(d.usr, set()):
                t = self.by_usr.get(u)
                if t is not None and t.module not in (BASE_MODULE,) and t.module != d.module:
                    self.cpp_deps[d.module].add(t.module)
        for mi in self.json_method_list:
            if mi["line"] in self.moved_methods:
                mod = mi["enclosing"].module
                for u in mi["body_refs"]:
                    t = self.by_usr.get(u)
                    if t is not None and t.module not in (BASE_MODULE,) and t.module != mod:
                        self.cpp_deps[mod].add(t.module)

    def topo_sort(self) -> None:
        # Topological order of modules 2..24 by header dependencies.
        nodes = sorted(MODULES)
        graph = {m: set(self.header_deps.get(m, set())) for m in nodes}
        # Remove edges to base (always included).
        for m in nodes:
            graph[m] = {v for v in graph[m] if v in graph}
        indeg = {m: 0 for m in nodes}
        for m in nodes:
            for v in graph[m]:
                indeg[v] += 1
        ready = sorted([m for m in nodes if indeg[m] == 0])
        order = []
        while ready:
            m = ready.pop(0)
            order.append(m)
            for v in sorted(graph[m]):
                indeg[v] -= 1
                if indeg[v] == 0:
                    ready.append(v)
                    ready.sort()
        if len(order) != len(nodes):
            remaining = [m for m in nodes if m not in order]
            raise RuntimeError(f"header dependency cycle among modules: {remaining}")
        self.topo_order = order

    # -- text transformation helpers --------------------------------------

    def token_edits_remove(self, cursor, spellings: Set[str], before: Optional[int] = None) -> List[Tuple[int, int, str]]:
        edits = []
        for tok in cursor.get_tokens():
            if tok.spelling in spellings and (before is None or tok.extent.start.offset < before):
                s, e = tok.extent.start.offset, tok.extent.end.offset
                # Remove one following space if present.
                if e < len(self.text) and self.text[e] == " ":
                    e += 1
                edits.append((s, e, ""))
        return edits

    def token_edits_replace(self, cursor, spelling: str, replacement: str, before: Optional[int] = None) -> List[Tuple[int, int, str]]:
        edits = []
        for tok in cursor.get_tokens():
            if tok.spelling == spelling and (before is None or tok.extent.start.offset < before):
                edits.append((tok.extent.start.offset, tok.extent.end.offset, replacement))
        return edits

    def specifier_removal_edits(self, cursor, spellings: Set[str], end: Optional[int] = None) -> List[Tuple[int, int, str]]:
        cutoff = end if end is not None else cursor.extent.end.offset
        for tok in cursor.get_tokens():
            if tok.extent.start.offset >= cutoff:
                break
            # Leading specifiers are before the declarator name or its
            # initializer/parameter list.  Do not touch `static` locals inside
            # a function body or a lambda initializer.
            if tok.spelling in ("=", "{", "(", "["):
                cutoff = tok.extent.start.offset
                break
        return self.token_edits_remove(cursor, spellings, cutoff)

    def strip_specifiers(self, cursor, start: int, end: int, spellings: Set[str], before: Optional[int] = None) -> str:
        if before is None:
            edits = self.specifier_removal_edits(cursor, spellings, end)
        else:
            edits = self.token_edits_remove(cursor, spellings, before)
        return self.src.apply_edits(start, end, edits)

    def decl_needs_semicolon(self, d: Decl) -> bool:
        if d.kind in (
            "STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL",
            "TYPE_ALIAS_DECL", "TYPEDEF_DECL", "STATIC_ASSERT",
        ):
            return True
        if d.kind == "VAR_DECL":
            text = self.src.extract(d.start, d.end).lstrip()
            return not text.startswith("SAY(")
        if d.kind == "FUNCTION_DECL":
            return not d.is_def
        return False

    def extract_decl(self, d: Decl, need_semicolon: Optional[bool] = None) -> str:
        text = self.src.extract(d.start, d.end).rstrip()
        if need_semicolon is None:
            need_semicolon = self.decl_needs_semicolon(d)
        if need_semicolon and not text.endswith(";"):
            text += ";"
        return text

    def make_inline(self, cursor, start: int, end: int) -> str:
        """Turn a base-module definition into an inline definition."""
        toks = list(cursor.get_tokens())
        if not toks:
            return self.src.extract(start, end)
        first = toks[0]
        second = toks[1] if len(toks) > 1 else None
        if first.spelling == "static" and second is not None and second.spelling == "inline":
            edits = [(first.extent.start.offset, first.extent.end.offset, "")]
            if first.extent.end.offset < len(self.text) and self.text[first.extent.end.offset] == " ":
                edits[0] = (edits[0][0], edits[0][1] + 1, "")
            return self.src.apply_edits(start, end, edits)
        if first.spelling == "static":
            edits = [(first.extent.start.offset, first.extent.end.offset, "inline")]
            return self.src.apply_edits(start, end, edits)
        if first.spelling == "inline":
            return self.src.extract(start, end)
        # Insert inline at the start (after leading whitespace).
        text = self.src.extract(start, end)
        return "inline " + text.lstrip()

    def make_header_inline_var(self, cursor, start: int, end: int) -> str:
        """Turn a static const variable definition into an inline definition."""
        toks = list(cursor.get_tokens())
        if not toks:
            return self.src.extract(start, end)
        first = toks[0]
        if first.spelling == "static":
            edits = [(first.extent.start.offset, first.extent.end.offset, "inline")]
            return self.src.apply_edits(start, end, edits)
        if first.spelling == "inline":
            return self.src.extract(start, end)
        text = self.src.extract(start, end)
        return "inline " + text.lstrip()

    def remove_static_inline(self, cursor, start: int, end: int) -> str:
        return self.strip_specifiers(cursor, start, end, {"static", "inline"})

    def remove_inline(self, cursor, start: int, end: int) -> str:
        return self.strip_specifiers(cursor, start, end, {"inline"})

    # -- function signature helpers ---------------------------------------

    def function_body_start(self, cursor) -> Optional[int]:
        for ch in cursor.get_children():
            if ch.kind in BODY_KINDS:
                return ch.extent.start.offset
        return None

    def function_signature_text(self, cursor, include_defaults: bool = True) -> str:
        start = cursor.extent.start.offset
        body = self.function_body_start(cursor)
        end = body if body is not None else cursor.extent.end.offset
        text = self.src.extract(start, end).rstrip()
        # Remove trailing ';' if present.
        if text.endswith(";"):
            text = text[:-1].rstrip()
        if not include_defaults:
            edits = self.default_arg_edits(cursor)
            text = self.src.apply_edits(start, end, edits).rstrip()
            if text.endswith(";"):
                text = text[:-1].rstrip()
        return text

    def default_arg_edits(self, cursor) -> List[Tuple[int, int, str]]:
        """Absolute-offset edits removing default arguments from a signature."""
        sig_end = self.function_body_start(cursor)
        if sig_end is None:
            sig_end = cursor.extent.end.offset
        toks = [t for t in cursor.get_tokens() if t.extent.start.offset < sig_end]
        # Find the first '(' at depth 0.
        depth = 0
        open_idx = None
        for i, t in enumerate(toks):
            if t.spelling == "(":
                if depth == 0:
                    open_idx = i
                    break
                depth += 1
            elif t.spelling == ")":
                depth -= 1
        if open_idx is None:
            return []
        # Find matching ')'.
        depth = 0
        close_idx = None
        for i in range(open_idx, len(toks)):
            if toks[i].spelling == "(":
                depth += 1
            elif toks[i].spelling == ")":
                depth -= 1
                if depth == 0:
                    close_idx = i
                    break
        if close_idx is None:
            return []
        edits: List[Tuple[int, int, str]] = []
        depth = 0
        param_start = open_idx + 1
        for i in range(open_idx + 1, close_idx + 1):
            sp = toks[i].spelling
            if sp in ("(", "[", "{", "<"):
                depth += 1
            elif sp in (")", "]", "}", ">"):
                depth -= 1
            if (sp == "," and depth == 0) or i == close_idx:
                param_end = i
                d2 = 0
                eq = None
                for j in range(param_start, param_end):
                    sj = toks[j].spelling
                    if sj in ("(", "[", "{", "<"):
                        d2 += 1
                    elif sj in (")", "]", "}", ">"):
                        d2 -= 1
                    elif sj == "=" and d2 == 0:
                        eq = j
                        break
                if eq is not None:
                    s = toks[eq].extent.start.offset
                    e = toks[param_end - 1].extent.end.offset if param_end > param_start else s
                    while e > s and self.text[e - 1].isspace():
                        e -= 1
                    edits.append((s, e, ""))
                param_start = i + 1
        return edits

    def function_declaration_text(self, group: List[Decl]) -> Tuple[int, str]:
        """Return (source_offset, declaration text) for a function group."""
        defs = [d for d in group if d.is_def]
        fwd = [d for d in group if not d.is_def]
        # Prefer a forward declaration with default arguments.
        chosen = None
        for d in sorted(fwd, key=lambda x: x.start):
            if "=" in self.src.extract(d.start, d.end):
                chosen = d
                break
        if chosen is None and fwd:
            chosen = sorted(fwd, key=lambda x: x.start)[0]
        if chosen is not None:
            text = self.src.extract(chosen.start, chosen.end).rstrip()
            if not text.endswith(";"):
                text += ";"
            text = self.strip_specifiers(chosen.cursor, chosen.start, chosen.end, {"static", "inline"})
            # strip_specifiers returns text without trailing ; maybe; ensure ;
            text = text.rstrip()
            if not text.endswith(";"):
                text += ";"
            return chosen.start, text
        d = defs[0]
        body = self.function_body_start(d.cursor)
        sig_end = body if body is not None else d.end
        text = self.src.extract(d.start, sig_end).rstrip()
        if text.endswith(";"):
            text = text[:-1].rstrip()
        text = self.strip_specifiers(d.cursor, d.start, sig_end, {"static", "inline"}).rstrip()
        if text.endswith(";"):
            text = text[:-1].rstrip()
        return d.start, text + ";"

    def function_definition_text(self, d: Decl, public: bool) -> str:
        if not public:
            return self.src.extract(d.start, d.end)
        edits: List[Tuple[int, int, str]] = []
        edits.extend(self.specifier_removal_edits(d.cursor, {"static", "inline"}, d.end))
        edits.extend(self.default_arg_edits(d.cursor))
        return self.src.apply_edits(d.start, d.end, edits)

    # -- moved method extraction ------------------------------------------

    def method_parts(self, cursor) -> Tuple[str, str]:
        """Return (in_class_declaration, out_of_line_definition)."""
        start = cursor.extent.start.offset
        end = cursor.extent.end.offset
        body = None
        for ch in cursor.get_children():
            if ch.kind == ci.CursorKind.COMPOUND_STMT:
                body = ch
                break
        if body is None:
            # = default / = delete: leave in class.
            text = self.src.extract(start, end).rstrip()
            return text, ""
        body_start = body.extent.start.offset
        body_end = body.extent.end.offset
        sig_end = body_start

        # Find the parameter list opening '(' and the method name.
        toks = [t for t in cursor.get_tokens() if t.extent.start.offset < body_start]
        # Find first '(' at depth 0.
        open_idx = None
        depth = 0
        for i, t in enumerate(toks):
            if t.spelling == "(":
                if depth == 0:
                    open_idx = i
                    break
                depth += 1
            elif t.spelling == ")":
                depth -= 1
        if open_idx is None:
            raise RuntimeError(f"cannot find parameter list for {cursor.spelling} at line {cursor.location.line}")

        # Find matching ')'.
        depth = 0
        close_idx = None
        for i in range(open_idx, len(toks)):
            if toks[i].spelling == "(":
                depth += 1
            elif toks[i].spelling == ")":
                depth -= 1
                if depth == 0:
                    close_idx = i
                    break
        if close_idx is None:
            raise RuntimeError(f"cannot find end of parameter list for {cursor.spelling} at line {cursor.location.line}")

        # Find the name start.  For simple methods the token before '(' is
        # the name; handle destructors, operators and conversion operators.
        name_end_idx = open_idx  # exclusive
        name_start_idx = open_idx - 1
        if name_start_idx < 0:
            raise RuntimeError(f"cannot find method name for {cursor.spelling} at line {cursor.location.line}")
        # Destructor: ~Name
        if name_start_idx > 0 and toks[name_start_idx - 1].spelling == "~":
            name_start_idx -= 1
        # operator() / operator[] / operator== etc.
        # Look backwards for the 'operator' keyword before the parameter list.
        op_idx = None
        for i in range(open_idx - 1, -1, -1):
            if toks[i].spelling == "operator":
                op_idx = i
                break
            if toks[i].spelling in (";", "{", "}"):
                break
        if op_idx is not None:
            # For operator(), the token before '(' is ')' of the operator name.
            if toks[open_idx - 1].spelling == ")":
                # find matching '(' backwards
                d = 0
                j = open_idx - 1
                while j >= 0:
                    if toks[j].spelling == ")":
                        d += 1
                    elif toks[j].spelling == "(":
                        d -= 1
                        if d == 0:
                            break
                    j -= 1
                name_start_idx = op_idx
            elif toks[open_idx - 1].spelling == "]":
                d = 0
                j = open_idx - 1
                while j >= 0:
                    if toks[j].spelling == "]":
                        d += 1
                    elif toks[j].spelling == "[":
                        d -= 1
                        if d == 0:
                            break
                    j -= 1
                name_start_idx = op_idx
            else:
                name_start_idx = op_idx

        name_start = toks[name_start_idx].extent.start.offset
        name_end = toks[name_end_idx - 1].extent.end.offset
        name_text = self.src.extract(name_start, name_end)

        # Qualified name from the semantic parent chain.
        parents = []
        p = cursor.semantic_parent
        while p is not None and p.kind in (ci.CursorKind.STRUCT_DECL, ci.CursorKind.CLASS_DECL, ci.CursorKind.UNION_DECL):
            parents.append(p.spelling)
            p = p.semantic_parent
        parents.reverse()
        qualified = "::".join(parents + [name_text]) if parents else name_text

        # In-class declaration: signature with specifiers removed, plus ';'.
        decl_text = self.src.extract(start, sig_end).rstrip()
        decl_text = self.strip_specifiers(cursor, start, start + len(decl_text), {"inline"})
        decl_text = decl_text.rstrip() + ";"

        # Out-of-line definition: remove specifiers that are not allowed on an
        # out-of-line definition, remove override/final, strip default args,
        # and insert the qualified name.
        edits: List[Tuple[int, int, str]] = []
        # Remove specifiers before the name.
        for t in toks:
            if t.extent.start.offset < name_start and t.spelling in {
                "inline", "static", "virtual", "explicit", "friend", "constexpr"
            }:
                s, e = t.extent.start.offset, t.extent.end.offset
                if e < len(self.text) and self.text[e] == " ":
                    e += 1
                edits.append((s, e, ""))
        # Remove override/final after the parameter list.
        for t in toks[close_idx + 1:]:
            if t.spelling in ("override", "final"):
                s, e = t.extent.start.offset, t.extent.end.offset
                if s > 0 and self.text[s - 1] == " ":
                    s -= 1
                edits.append((s, e, ""))
        # Replace the method name with its qualified name.
        edits.append((name_start, name_end, qualified))
        # Build the out-of-line signature and body separately so that the
        # signature end is known after edits.
        def_sig = self.src.apply_edits(start, body_start, edits)
        def_body = self.src.extract(body_start, end)
        def_sig = self.strip_default_args_text(def_sig, len(def_sig))
        def_text = def_sig + def_body
        return decl_text, def_text

    def strip_default_args_text(self, text: str, sig_end: int) -> str:
        """Strip default arguments from a function signature inside text."""
        # Tokenize the signature portion with a simple lexer.
        sig = text[:sig_end]
        # Find the first '(' at depth 0.
        depth = 0
        open_pos = None
        for i, ch in enumerate(sig):
            if ch == "(":
                if depth == 0:
                    open_pos = i
                    break
                depth += 1
            elif ch == ")":
                depth -= 1
        if open_pos is None:
            return text
        depth = 0
        close_pos = None
        for i in range(open_pos, len(sig)):
            if sig[i] == "(":
                depth += 1
            elif sig[i] == ")":
                depth -= 1
                if depth == 0:
                    close_pos = i
                    break
        if close_pos is None:
            return text
        # Split parameters at top-level commas, remove '= ...' parts.
        out = []
        i = open_pos + 1
        param_start = i
        depth = 0
        while i <= close_pos:
            ch = sig[i] if i < close_pos else ","
            if ch in "([{<":
                depth += 1
            elif ch in ")]}>":
                depth -= 1
            if ch == "," and depth == 0:
                param = sig[param_start:i]
                # Find top-level '='.
                d2 = 0
                eq = None
                for j, c2 in enumerate(param):
                    if c2 in "([{<":
                        d2 += 1
                    elif c2 in ")]}>":
                        d2 -= 1
                    elif c2 == "=" and d2 == 0:
                        eq = j
                        break
                if eq is not None:
                    param = param[:eq].rstrip()
                out.append(param)
                param_start = i + 1
            i += 1
        new_params = ",".join(out)
        return text[:open_pos + 1] + new_params + text[close_pos:]

    # -- preprocessor / macro handling ------------------------------------

    def modified_macro_text(self, text: str) -> str:
        if re.match(r"#\s*define\s+SAY\b", text):
            # Remove static from the variables generated by SAY.
            text = text.replace("static const char *const name##_v[]", "const char *const name##_v[]")
            text = text.replace("static const Lines name", "const Lines name")
        return text

    # -- generation --------------------------------------------------------

    def generate(self) -> None:
        os.makedirs(self.out_dir, exist_ok=True)

        # Preprocessor directives that are not includes/global define/guard.
        cpp_directives: Dict[int, List[Tuple[int, str]]] = defaultdict(list)
        for start_line, end_line, text in self.preprocessor:
            if re.match(r"#\s*include\b", text):
                continue
            if re.match(r"#\s*define\s+GL_GLEXT_PROTOTYPES\b", text):
                continue
            if re.match(r"#\s*ifndef\s+GAME_TEST\b", text):
                cpp_directives[24].append((self.src.line_starts[start_line - 1], text))
                continue
            if re.match(r"#\s*endif\b", text) and start_line == self.guard_end:
                cpp_directives[24].append((self.src.line_starts[start_line - 1], text))
                continue
            mod = self.section_of(start_line)
            if mod <= 1:
                mod = BASE_MODULE
            if mod == BASE_MODULE:
                # Unplaceable preprocessor directive: keep in base.hpp.
                self.unplaceable.append(text)  # type: ignore[arg-type]
            else:
                cpp_directives[mod].append((self.src.line_starts[start_line - 1], self.modified_macro_text(text)))

        # Build header and cpp items.
        # --- types -------------------------------------------------------
        for d in self.decls:
            if d.module == BASE_MODULE:
                continue
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL", "TYPE_ALIAS_DECL", "TYPEDEF_DECL", "STATIC_ASSERT"):
                if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL") and not d.is_def:
                    # Forward declaration: base.hpp.
                    continue
                if d in self.inline_types:
                    continue
                if d.cpp_only:
                    text = self.extract_decl(d)
                    self.cpp_items[d.module].append((d.start, text))
                else:
                    edits = []
                    if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and d.is_def:
                        # Replace moved method definitions with declarations.
                        for m in self.moved_method_list:
                            mc = m["cursor"]
                            ms, me = mc.extent.start.offset, mc.extent.end.offset
                            if d.start <= ms and me <= d.end:
                                decl_text, _ = self.method_parts(mc)
                                edits.append((ms, me, decl_text))
                    text = self.src.apply_edits(d.start, d.end, edits).rstrip()
                    if not text.endswith(";"):
                        text += ";"
                    self.header_items[d.module].append((d.start, text))

        # --- functions ---------------------------------------------------
        for usr, group in self.func_groups.items():
            defs = [d for d in group if d.is_def]
            if not defs:
                continue
            d = defs[0]
            if d.module == BASE_MODULE:
                # Base functions are emitted as inline definitions in base.hpp.
                continue
            if d.cpp_only:
                # Keep forward declarations and definition in cpp.
                for x in sorted(group, key=lambda z: z.start):
                    text = self.extract_decl(x)
                    self.cpp_items[d.module].append((x.start, text))
                continue
            if d.kind == "FUNCTION_TEMPLATE":
                # Template definition stays in the header.
                text = self.extract_decl(d)
                # Remove static from the template definition.
                text = self.strip_specifiers(d.cursor, d.start, d.start + len(text), {"static"})
                self.header_items[d.module].append((d.start, text))
                continue
            if d.kind in METHOD_KINDS:
                # Out-of-line member definition: goes to cpp, inline removed.
                text = self.remove_inline(d.cursor, d.start, d.end)
                self.cpp_items[d.module].append((d.start, text))
                continue
            # Free function.
            if usr in self.public_functions:
                off, decl_text = self.function_declaration_text(group)
                self.header_items[d.module].append((off, decl_text))
                def_text = self.function_definition_text(d, public=True)
                self.cpp_items[d.module].append((d.start, def_text))
            else:
                # cpp-private: keep forward declarations and definition as is.
                for x in sorted(group, key=lambda z: z.start):
                    text = self.extract_decl(x)
                    self.cpp_items[d.module].append((x.start, text))

        # --- variables ---------------------------------------------------
        for key, group in self.var_groups.items():
            # Skip base module variables (handled in base.hpp).
            if group[0].module == BASE_MODULE:
                continue
            mod = group[0].module
            start, end = self.variable_group_range(group)
            stext = self.src.extract(start, end).lstrip()
            is_say = stext.startswith("SAY(")
            if group[0].cpp_only:
                text = self.src.extract(start, end).rstrip()
                if not is_say and not text.endswith(";"):
                    text += ";"
                self.cpp_items[mod].append((start, text))
                continue
            if any(d.usr in self.header_defined_vars for d in group):
                # Header definition (inline variable).
                text = self.make_header_inline_var(group[0].cursor, start, end).rstrip()
                if not text.endswith(";"):
                    text += ";"
                self.header_items[mod].append((start, text))
            elif any(d.usr in self.header_extern_vars for d in group):
                # Public definition in cpp, extern declarations in header.
                if is_say:
                    # The SAY macro invocation defines both the array and the
                    # Lines object; the macro definition itself is modified.
                    text = self.src.extract(start, end).rstrip()
                else:
                    text = self.remove_static_inline(group[0].cursor, start, end).rstrip()
                    if not text.endswith(";"):
                        text += ";"
                self.cpp_items[mod].append((start, text))
                for d in group:
                    if d.usr in self.header_extern_vars:
                        decl = self.extern_declaration(d)
                        if decl:
                            self.header_items[mod].append((start, decl))
            else:
                # cpp-private: keep as is.
                text = self.src.extract(start, end).rstrip()
                if not is_say and not text.endswith(";"):
                    text += ";"
                self.cpp_items[mod].append((start, text))

        # --- moved methods ----------------------------------------------
        for m in self.moved_method_list:
            mc = m["cursor"]
            decl_text, def_text = self.method_parts(mc)
            if def_text:
                self.cpp_items[m["module"]].append((mc.extent.start.offset, def_text))

        # --- preprocessor directives in cpp ------------------------------
        for mod, items in cpp_directives.items():
            for off, text in items:
                self.cpp_items[mod].append((off, text))

        # --- base.hpp ----------------------------------------------------
        self.write_base_header()

        # --- module headers and cpps ------------------------------------
        for mod in self.topo_order:
            self.write_module(mod)

        # --- summary -----------------------------------------------------
        print(f"Wrote {len(self.topo_order)} modules to {self.out_dir}")
        print(f"Moved {len(self.moved_methods)} inline methods out of class bodies:")
        for m in self.moved_method_list:
            print(f"  {m['line']}: {m['enc'].name}::{m['name']}")

    def extern_declaration(self, d: Decl) -> Optional[str]:
        t = d.type_spelling
        if self.is_anonymous_type(d):
            return None
        name = d.name
        if "[" in t:
            idx = t.index("[")
            decl = t[:idx].rstrip() + " " + name + t[idx:]
        else:
            decl = t + " " + name
        return "extern " + decl + ";"

    def write_base_header(self) -> None:
        lines = []
        lines.append("// Generated by tools/split_gridlock.py from gridlock_linux.cpp")
        lines.append("#ifndef GRIDLOCK_BASE_HPP")
        lines.append("#define GRIDLOCK_BASE_HPP")
        lines.append("")
        if self.global_define:
            lines.append(self.global_define)
        # Includes, deduplicated preserving order.
        seen = set()
        for inc in self.includes:
            if inc not in seen:
                seen.add(inc)
                lines.append(inc)
        lines.append("")

        # Base module declarations (shim + core math), in source order.
        base_items: List[Tuple[int, str]] = []
        seen_var_groups: Set[int] = set()
        for d in self.decls:
            if d.module != BASE_MODULE:
                continue
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL", "TYPE_ALIAS_DECL", "TYPEDEF_DECL", "STATIC_ASSERT"):
                if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL", "ENUM_DECL") and not d.is_def:
                    continue
                if d in self.inline_types:
                    continue
                text = self.extract_decl(d)
                base_items.append((d.start, text))
            elif d.kind in FUNCTION_KINDS:
                if d.kind in METHOD_KINDS:
                    # Out-of-line member definition in base module: unlikely.
                    text = self.src.extract(d.start, d.end)
                    base_items.append((d.start, text))
                elif d.kind == "FUNCTION_TEMPLATE":
                    text = self.extract_decl(d)
                    base_items.append((d.start, text))
                elif d.is_def:
                    text = self.make_inline(d.cursor, d.start, d.end)
                    base_items.append((d.start, text))
                else:
                    # Forward declaration in base module: keep.
                    text = self.extract_decl(d)
                    base_items.append((d.start, text))
            elif d.kind == "VAR_DECL":
                key = d.group_key if d.group_key is not None else d.start
                if key in seen_var_groups:
                    continue
                seen_var_groups.add(key)
                group = self.var_groups.get(key, [d])
                start, end = self.variable_group_range(group)
                text = self.make_inline(group[0].cursor, start, end).rstrip()
                if not text.endswith(";"):
                    text += ";"
                base_items.append((start, text))

        # Forward struct declarations (unplaceable in a module header because
        # they may be needed before the defining module's header).
        for d in self.decls:
            if d.kind in ("STRUCT_DECL", "CLASS_DECL", "UNION_DECL") and not d.is_def:
                text = self.extract_decl(d)
                base_items.append((d.start, text))

        # Unplaceable preprocessor directives (if any).
        for item in self.unplaceable:
            if isinstance(item, str):
                base_items.append((0, item))

        base_items.sort(key=lambda x: x[0])
        for _off, text in base_items:
            lines.append(text)
            lines.append("")

        lines.append("#endif  // GRIDLOCK_BASE_HPP")
        lines.append("")
        with open(os.path.join(self.out_dir, "base.hpp"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines))

    def write_module(self, mod: int) -> None:
        name, title = MODULES[mod]
        guard = f"GRIDLOCK_{name.upper()}_HPP"
        # Header.
        hlines = []
        hlines.append(f"// {title} - generated by tools/split_gridlock.py from gridlock_linux.cpp")
        hlines.append(f"#ifndef {guard}")
        hlines.append(f"#define {guard}")
        hlines.append("")
        hlines.append('#include "base.hpp"')
        for dep in sorted(self.header_deps.get(mod, set()), key=lambda m: self.topo_order.index(m) if m in self.topo_order else 999):
            if dep in MODULES:
                hlines.append(f'#include "{MODULES[dep][0]}.hpp"')
        hlines.append("")
        items = sorted(self.header_items.get(mod, []), key=lambda x: x[0])
        for _off, text in items:
            hlines.append(text)
            hlines.append("")
        hlines.append(f"#endif  // {guard}")
        hlines.append("")
        with open(os.path.join(self.out_dir, f"{name}.hpp"), "w", encoding="utf-8") as f:
            f.write("\n".join(hlines))

        # Cpp.
        clines = []
        clines.append(f"// {title} - generated by tools/split_gridlock.py from gridlock_linux.cpp")
        clines.append(f'#include "{name}.hpp"')
        for dep in sorted(self.cpp_deps.get(mod, set()), key=lambda m: self.topo_order.index(m) if m in self.topo_order else 999):
            if dep in MODULES and dep != mod:
                clines.append(f'#include "{MODULES[dep][0]}.hpp"')
        clines.append("")
        items = sorted(self.cpp_items.get(mod, []), key=lambda x: x[0])
        for _off, text in items:
            clines.append(text)
            clines.append("")
        with open(os.path.join(self.out_dir, f"{name}.cpp"), "w", encoding="utf-8") as f:
            f.write("\n".join(clines))

    # -- driver ------------------------------------------------------------

    def run(self) -> None:
        self.parse_sections()
        self.parse_ast()
        self.choose_moved_methods()
        self.compute_variable_placement()
        self.compute_function_placement()
        self.compute_final_refs()
        self.topo_sort()
        self.generate()


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--input", default="gridlock_linux.cpp", help="input C++ file")
    ap.add_argument("--out-dir", default="src", help="output directory")
    ap.add_argument("--ast-json", default=None, help="reuse a cached clang JSON AST dump")
    args = ap.parse_args()
    Splitter(args.input, args.out_dir, args.ast_json).run()


if __name__ == "__main__":
    main()
