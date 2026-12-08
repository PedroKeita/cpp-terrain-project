# Thin wrapper over the CMake presets so the common tasks are one short command.
# Linux/macOS: make <target>. Windows: run from Git Bash with mingw32-make (ships with Qt's MinGW).
# Lint tools are pinned in requirements-dev.txt: pip install -r requirements-dev.txt

CLANG_FORMAT ?= clang-format
CLANG_TIDY   ?= clang-tidy
TIDY_ARGS    ?=
APP          := out/app/cpp-terrain-project

CORE_SOURCES := $(wildcard src/generation/*.cpp src/life/*.cpp src/output/*.cpp src/sandbox/*.cpp tests/*/*.cpp)
# make's own wildcard, not a shell command: same file list on Linux, macOS and Windows, with or without .git
ALL_SOURCES  := main.cpp $(wildcard include/terrain-generator/*/*.h src/*/*.cpp src/*/*.h tests/*/*.cpp)

.PHONY: help test build app run lint format format-check tidy coverage docker-test docker-coverage clean

help: ## List the targets
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  %-16s %s\n", $$1, $$2}'

test: ## Build the core library and run every test (no Qt needed)
	cmake --workflow --preset core

build: ## Build the core library and tests without running them
	cmake --preset core && cmake --build --preset core

app: ## Build the desktop app (needs Qt 5.15+ or 6)
	cmake --preset app && cmake --build --preset app

run: app ## Build and start the desktop app
	./$(APP)

lint: format-check tidy ## Formatting check + static analysis

format-check: ## Fail if any file is not clang-formatted
	@test -n "$(filter %.cpp,$(ALL_SOURCES))" || { echo "format-check: no sources found" >&2; exit 1; }
	$(CLANG_FORMAT) --dry-run --Werror $(ALL_SOURCES)

format: ## Reformat every C++ file in place
	$(CLANG_FORMAT) -i $(ALL_SOURCES)

tidy: build ## clang-tidy on the core and the tests (rules in .clang-tidy)
	$(CLANG_TIDY) -p out/core --quiet --warnings-as-errors='*' $(TIDY_ARGS) $(CORE_SOURCES)

coverage: ## Line coverage with an 80% gate (Linux + GCC; elsewhere use docker-coverage)
	./scripts/coverage.sh

docker-test: ## Build and test inside Docker: nothing to install but Docker
	docker compose run --rm --build test

docker-coverage: ## Coverage report inside Docker, written to out/coverage-report
	docker compose run --rm --build coverage

clean: ## Remove the preset build trees
	rm -rf out
