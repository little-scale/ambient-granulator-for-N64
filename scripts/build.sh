#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"

scripts/setup-toolchain.sh
scripts/test-host.sh
docker exec n64-ambient-granulator-toolchain \
  bash -lc 'cd /work && N64_INST=/n64_toolchain make -j2'

test -s n64_ambient_granulator.z64
shasum -a 256 n64_ambient_granulator.z64
