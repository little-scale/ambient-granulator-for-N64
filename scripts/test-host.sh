#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"

node tools/build-sample-bank.mjs
mkdir -p build/host-tests

cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
  src/parameters.c \
  src/startup.c \
  src/granular_engine.c \
  src/effects.c \
  src/sample_bank.c \
  tests/host_tests.c \
  -lm -o build/host-tests/host_tests

build/host-tests/host_tests filesystem/sample_bank.bin
