#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"

if ! docker system info >/dev/null 2>&1; then
  echo "Docker Desktop is not running. Start it, then rerun this script." >&2
  exit 1
fi

image_digest="$(tr -d '[:space:]' < tools/libdragon-image.txt)"
image="ghcr.io/dragonminded/libdragon@$image_digest"
container="n64-ambient-granulator-toolchain"
revision="$(tr -d '[:space:]' < tools/libdragon-revision.txt)"

if ! docker image inspect "$image" >/dev/null 2>&1; then
  docker pull --platform linux/amd64 "$image"
fi

if [[ ! -d libdragon/.git ]]; then
  mkdir -p libdragon
  git -C libdragon init
  git -C libdragon remote add origin \
    https://github.com/DragonMinded/libdragon.git
  git -C libdragon fetch --depth 1 origin "$revision"
  git -C libdragon checkout --detach FETCH_HEAD
elif [[ "$(git -C libdragon rev-parse HEAD)" != "$revision" ]]; then
  echo "libdragon/ is at an unexpected revision." >&2
  echo "Expected $revision; remove the generated directory and rerun setup." >&2
  exit 1
fi

if ! docker container inspect "$container" >/dev/null 2>&1; then
  docker create \
    --platform linux/amd64 \
    --name "$container" \
    --volume "$project_dir:/work" \
    --workdir /work \
    "$image" sleep infinity >/dev/null
fi

if [[ "$(docker inspect -f '{{.State.Running}}' "$container")" != "true" ]]; then
  docker start "$container" >/dev/null
fi

installed_revision="$(docker exec "$container" bash -lc \
  'test -f /n64_toolchain/.ambient_libdragon_revision && cat /n64_toolchain/.ambient_libdragon_revision || true')"
if [[ "$installed_revision" != "$revision" ]]; then
  docker exec "$container" bash -lc \
    "cd /work/libdragon && ./build.sh && printf '%s' '$revision' > /n64_toolchain/.ambient_libdragon_revision"
fi

docker exec "$container" bash -lc \
  'test -x /n64_toolchain/bin/mips64-elf-gcc && test -f /n64_toolchain/include/n64.mk'

echo "libdragon revision: $revision"
echo "container digest: $image_digest"
echo "Toolchain ready. Run scripts/build.sh."
