#!/bin/bash
# Copy the files of common/ into every starter and demo (see common/README.md), or
# with --check only tell which copies differ (exit status 1 if any).
#
#   ./sync.sh [--check] [STARTER ...]    # all starters when none is named
set -eu
cd "$(dirname "$0")"
check=
if [ "${1:-}" = --check ]; then check=1; shift; fi
if [ $# -gt 0 ]; then dirs=("$@"); else dirs=(*/); fi
FILES=(LICENSE app/app.hpp app/pointer_events.hpp app/app.cpp host/main.cpp preview.sh web/main.cpp web/web.mk web/viewer.js web/index.html web/check.js)
status=0
for dir in "${dirs[@]}"; do
  dir="${dir%/}"
  [ "$dir" = common ] && continue
  for f in "${FILES[@]}"; do
    if ! cmp -s "common/$f" "$dir/$f"; then
      if [ -n "$check" ]; then
        echo "differs: $dir/$f"
        status=1
      else
        mkdir -p "$(dirname "$dir/$f")"
        cp -p "common/$f" "$dir/$f"
        echo "updated: $dir/$f"
      fi
    fi
  done
done
# The demos (../demo/NAME/) take the same files except the sample application
# and LICENSE (the repository's covers them)
DEMO_FILES=(app/app.hpp app/pointer_events.hpp host/main.cpp preview.sh web/main.cpp web/web.mk web/viewer.js web/index.html web/check.js)
if [ $# -eq 0 ]; then
  for dir in ../demo/*/; do
    dir="${dir%/}"
    [ -d "$dir/app" ] || continue
    for f in "${DEMO_FILES[@]}"; do
      if ! cmp -s "common/$f" "$dir/$f"; then
        if [ -n "$check" ]; then
          echo "differs: $dir/$f"
          status=1
        else
          mkdir -p "$(dirname "$dir/$f")"
          cp -p "common/$f" "$dir/$f"
          echo "updated: $dir/$f"
        fi
      fi
    done
  done
fi
# The demo pages (../docs/) use the same viewer
if [ $# -eq 0 ] && [ -d ../docs ] && ! cmp -s common/web/viewer.js ../docs/viewer.js; then
  if [ -n "$check" ]; then
    echo "differs: ../docs/viewer.js"
    status=1
  else
    cp -p common/web/viewer.js ../docs/viewer.js
    echo "updated: ../docs/viewer.js"
  fi
fi
# The repository's own LICENSE
if [ $# -eq 0 ] && ! cmp -s common/LICENSE ../LICENSE; then
  if [ -n "$check" ]; then
    echo "differs: ../LICENSE"
    status=1
  else
    cp -p common/LICENSE ../LICENSE
    echo "updated: ../LICENSE"
  fi
fi
exit $status
