SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c
.DEFAULT_GOAL := pre-commit

BUILD_DIR ?= build
JOBS ?= $(shell nproc 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)
Q ?=

CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy
FORMAT_EXTS := -name '*.cpp' -o -name '*.cc' -o -name '*.cxx' -o -name '*.c' -o -name '*.h' -o -name '*.hh' -o -name '*.hpp' -o -name '*.hxx'
SRC_DIRS := src include

.PHONY: all configure build run clean format format-check lint lint-fix pre-commit help

all: build

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

build: configure
	cmake --build $(BUILD_DIR) --parallel $(JOBS)

run: build
	./$(BUILD_DIR)/gridlock

clean:
	rm -rf $(BUILD_DIR)

format: ## Format C/C++ sources in place with clang-format
	$(Q)files=$$(find $(SRC_DIRS) -type f \( $(FORMAT_EXTS) \) 2>/dev/null || true); \
	if [ -n "$$files" ]; then \
		echo "$$files" | xargs $(CLANG_FORMAT) -i; \
		echo "✓ Formatted C/C++ sources."; \
	else \
		echo "No C/C++ source files found in: $(SRC_DIRS)"; \
	fi

format-check: ## Verify formatting without modifying files (CI-friendly)
	$(Q)files=$$(find $(SRC_DIRS) -type f \( $(FORMAT_EXTS) \) 2>/dev/null || true); \
	if [ -n "$$files" ]; then \
		echo "$$files" | xargs $(CLANG_FORMAT) --dry-run --Werror; \
		echo "✓ Format check passed."; \
	else \
		echo "No C/C++ source files found in: $(SRC_DIRS)"; \
	fi

lint: configure ## Run clang-tidy using compile_commands.json
	$(Q)if [ ! -f "$(BUILD_DIR)/compile_commands.json" ]; then \
		echo "Missing $(BUILD_DIR)/compile_commands.json" >&2; \
		exit 1; \
	fi
	$(Q)files=$$(find $(SRC_DIRS) -type f \( -name '*.cpp' -o -name '*.cc' -o -name '*.cxx' -o -name '*.c' \) 2>/dev/null || true); \
	if [ -n "$$files" ]; then \
		echo "$$files" | xargs -P $(JOBS) $(CLANG_TIDY) -p $(BUILD_DIR); \
		echo "✓ Lint checks passed."; \
	else \
		echo "No C/C++ translation units found in: $(SRC_DIRS)"; \
	fi

lint-fix: configure ## Run clang-tidy with automatic fix-its
	$(Q)files=$$(find $(SRC_DIRS) -type f \( -name '*.cpp' -o -name '*.cc' -o -name '*.cxx' -o -name '*.c' \) 2>/dev/null || true); \
	if [ -n "$$files" ]; then \
		echo "$$files" | xargs -P $(JOBS) $(CLANG_TIDY) -p $(BUILD_DIR) --fix; \
		echo "✓ Applied clang-tidy fixes."; \
	else \
		echo "No C/C++ translation units found in: $(SRC_DIRS)"; \
	fi

pre-commit: format-check lint build ## Run format check, clang-tidy, and build
	$(Q)echo "✓ All checks passed. Ready to commit."

help: ## Show targets with descriptions
	$(Q)grep -E '^[a-zA-Z0-9_-]+:.*?## .*$$' $(MAKEFILE_LIST) | awk 'BEGIN {FS = ":.*?## "}; {printf "  %-16s %s\n", $$1, $$2}'