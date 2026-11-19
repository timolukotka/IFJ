# project: IFJ26 Compiler
# Author: Petronela Slaninakova <xslanip00>

CC = gcc
CFLAGS = -Wall -Wextra -std=gnu11 -g
TARGET = compiler
STYLE = $(if $(wildcard .clang-format),file,GNU)

# Sources are in the archive root or in src/
SRC := $(wildcard src/*.c) $(wildcard *.c)
HDR := $(wildcard src/*.h) $(wildcard *.h)

.DEFAULT_GOAL := build
.PHONY: build all check build-check format test clean

# Default target: compiles everything into exactly one binary
build: $(TARGET)

all: build

$(TARGET): $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o $@ $(SRC) -lm

# Static analysis and format check
check:
	@if command -v cppcheck >/dev/null 2>&1; then \
    		cppcheck --enable=warning,style,performance,portability --error-exitcode=1 --quiet $(SRC); \
		else echo "cppcheck not installed, skipping"; fi
	@if command -v clang-format >/dev/null 2>&1; then \
		clang-format --style=$(STYLE) --dry-run --Werror $(SRC) $(HDR); \
	else echo "clang-format not installed, skipping"; fi

# Combined check + build target
build-check:
	$(MAKE) check
	$(MAKE) build

# Reformat all sources in place
format:
	clang-format --style=$(STYLE) -i $(SRC) $(HDR)

# Run automated E2E tests
test: build
	python3 tests/run_tests.py

# Clean build artifacts
clean:
	rm -f $(TARGET) tests/*.code tests/*.out tests/temp_out.ifjcode26
