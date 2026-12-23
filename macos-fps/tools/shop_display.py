"""Convert a small, untrusted JSON display proposal into C++ data on stdout. No generated code is executed."""
import json
import math
import re
import sys
from pathlib import Path


def display(path):
    if path.stat().st_size > 32768:
        raise ValueError("display exceeds 32 KiB")
    boxes = json.loads(path.read_text())
    if not isinstance(boxes, list) or not 1 <= len(boxes) <= 24:
        raise ValueError("expected 1 to 24 boxes")
    bounds = []
    lines = []
    for index, box in enumerate(boxes, 1):
        if not isinstance(box, list) or len(box) != 7:
            raise ValueError(f"part {index}: expected [x,y,z,width,height,depth,hex]")
        if any(type(x) not in (int, float) or not math.isfinite(x) for x in box[:6]):
            raise ValueError(f"part {index}: invalid measurement")
        if not isinstance(box[6], str) or not re.fullmatch("[0-9A-Fa-f]{6}", box[6]):
            raise ValueError(f"part {index}: invalid color")
        span = []
        for x, size, (lo, hi) in zip(box[:3], box[3:6], [(-.78, .78), (0, .60), (-.28, .28)]):
            if size < .006 or x-size/2 < lo-1e-6 or x+size/2 > hi+1e-6:
                raise ValueError(f"part {index}: outside the display or too small")
            span.append((x-size/2, x+size/2))
        for j, other in enumerate(bounds, 1):
            if all(min(b, d)-max(a, c) > .0001 for (a, b), (c, d) in zip(span, other)):
                raise ValueError(f"parts {index} and {j} intersect")
        bounds.append(span)
        def triple(v):
            return "{" + ", ".join(f"{n:.6f}f" for n in v) + "}"
        lines.append("  {" + triple(box[:3]) + ", " + triple(box[3:6]) + ", 0x" + box[6].lower() + "},")
    # Reachability through touching faces also permits a label attached to a box.
    connected = {i for i, b in enumerate(bounds) if b[1][0] <= .0001}
    while True:
        n = len(connected)
        for i, box in enumerate(bounds):
            for j in list(connected):
                gaps = [min(b,d)-max(a,c) for (a,b),(c,d) in zip(box,bounds[j])]
                if min(gaps) >= -.0001 and sum(g > .0001 for g in gaps) >= 2:
                    connected.add(i)
                    break
        if n == len(connected):
            break
    if n < len(boxes):
        raise ValueError(f"floating parts: {[i+1 for i in range(len(boxes)) if i not in connected]}")
    return "\n".join(lines)


if __name__ == "__main__":
    print(display(Path(sys.argv[1])))
