#!/usr/bin/env bash
# Builds the single player demo for GitHub Pages into .web. It needs no server:
# the authoritative server is compiled to WebAssembly and runs in the page.
#   scripts/build-pages.sh          everything
#   scripts/build-pages.sh --server only the in-page server, after a full build
set -euo pipefail
cd "$(dirname "$0")/.."

python3 scripts/check_actor_visual_sources.py

if [ "${1:-}" != --server ]; then
  WATCHDOG_ALLOW_MISSING_SERVER=1 ./build-web.sh
fi
if [ -f "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" ]; then
  # shellcheck disable=SC1091
  . "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" >/dev/null
fi
export TMPDIR="$PWD/.tmp-ems"
mkdir -p "$TMPDIR"

# The files of the server, as in makefile_server.
sources=$(make -s -f makefile_server -f - solo-sources <<'EOF'
.PHONY: solo-sources
solo-sources:
	@echo $(SRCS)
EOF
)
flags=(-O2 -Wno-everything -DSERVER -DASCIICKER_SOLO_WEB
  -I. -Iengine -Iengine/render -Ieditor -Iplatform -Iserver)
inputs=(server/solo_web.cpp)
for source in $sources; do
  if [[ $source == *.c ]]; then
    object="$TMPDIR/solo_$(basename "$source" .c).o"
    emcc "${flags[@]}" -c "$source" -o "$object"
    inputs+=("$object")
  else
    inputs+=("$source")
  fi
done
em++ "${flags[@]}" -std=c++20 -fno-exceptions "${inputs[@]}" \
  -o .web/solo-server.js \
  -s ENVIRONMENT=worker \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s INITIAL_MEMORY=134217728 \
  -s STACK_SIZE=4194304 \
  -s NO_EXIT_RUNTIME=1 \
  -s FORCE_FILESYSTEM=1 \
  -s EXPORTED_FUNCTIONS=_main,_malloc,_free \
  -s EXPORTED_RUNTIME_METHODS=HEAPU8,ENV,FS,addRunDependency,removeRunDependency

cp web/solo.js web/solo-worker.js .web/
python3 scripts/solo_pages.py .web
touch .web/.nojekyll
du -sh .web
