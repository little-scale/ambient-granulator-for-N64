#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
version="${1:-v0.12}"
release_dir="$project_dir/build/release"
version_number="${version#v}"

if [[ ! "$version" =~ ^v0\.[0-9]+$ ]]; then
  echo "Version must use the family form v0.1, v0.11, v0.12, ..." >&2
  exit 1
fi

recorded_version="$(tr -d '[:space:]' < "$project_dir/VERSION")"
if [[ "$recorded_version" != "$version_number" ]]; then
  echo "VERSION contains $recorded_version, expected $version_number." >&2
  exit 1
fi

cd "$project_dir"
if [[ -n "$(git status --short)" ]]; then
  echo "Release builds require a clean committed working tree." >&2
  exit 1
fi

scripts/build.sh
scripts/test-host.sh
npm --prefix browser-patcher test

mkdir -p "$release_dir"
cp n64_ambient_granulator.z64 \
  "$release_dir/ambient-granulator-for-n64-$version.z64"
cp browser-patcher/standalone/n64-granulator-patcher.html \
  "$release_dir/ambient-granulator-n64-patcher-$version.html"
cp LICENSE "$release_dir/LICENSE"
cp samples/LICENSE.md "$release_dir/SAMPLE_LICENSE.md"

(
  cd "$release_dir"
  shasum -a 256 \
    "ambient-granulator-for-n64-$version.z64" \
    "ambient-granulator-n64-patcher-$version.html" \
    > SHA256SUMS.txt
  shasum -a 256 -c SHA256SUMS.txt
)

printf 'Release artifacts: %s\n' "$release_dir"
