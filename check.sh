#!/bin/bash
# Builds everything that needs no board: the previews of all starters,
# demos and benchmarks, and their web builds when Emscripten (emcc) is installed. Run it
# after a change of the library's API or of starter/common/.
#
#   ./check.sh            # previews (and web builds) of everything
#   ./check.sh --no-web   # previews only
set -u
cd "$(dirname "$0")"
: "${SHAPOGFX_PATH:?set SHAPOGFX_PATH to a clone of https://github.com/shapoco/shapo-gfx}"
web=1
[ "${1:-}" = --no-web ] && web=
command -v emcc > /dev/null || web=
failed=()
starter/sync.sh --check || failed+=("starter/sync.sh --check")
out=$(mktemp -d)
for dir in starter/*/ demo/*/ bench/*/; do
  [ -f "$dir/host/CMakeLists.txt" ] || continue
  dir="${dir%/}"
  [ -x "$dir/preview.sh" ] || continue
  if "$dir/preview.sh" -t 1 "$out/preview.png" > "$out/log" 2>&1; then
    echo "ok      $dir preview"
  else
    echo "FAILED  $dir preview"; tail -n 20 "$out/log"; failed+=("$dir preview")
  fi
  if [ -n "$web" ] && [ -f "$dir/web/Makefile" ]; then
    if make -C "$dir/web" all check > "$out/log" 2>&1; then
      echo "ok      $dir web"
    else
      echo "FAILED  $dir web"; tail -n 20 "$out/log"; failed+=("$dir web")
    fi
  fi
done
rm -rf "$out"
[ -n "$web" ] || echo "(web builds skipped)"
if [ ${#failed[@]} -gt 0 ]; then
  printf 'failed: %s\n' "${failed[@]}"
  exit 1
fi
echo "all built"
