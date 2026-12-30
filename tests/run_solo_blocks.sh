#!/usr/bin/env bash
# Builds the solo server natively, outside of the repository, and plays with blocks on the maps of
# the demo: tests/run_solo_blocks.sh [folder for the build]
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-${TMPDIR:-/tmp}/solo-blocks}"
mkdir -p "$out/obj"
export out
sources=$(make -s -f makefile_server -f - sources <<'EOF'
.PHONY: sources
sources:
	@echo $(SRCS)
EOF
)
compile() {
  local source=$1 object="$out/obj/${1//\//_}.o" compiler=(clang++ -std=c++20) extra=()
  if [ -f "$object" ] && [ -z "$(find server engine platform editor tests -newer "$object" \
      \( -name '*.h' -o -path "$source" -o -path server/solo_web.cpp \) | head -1)" ]; then return; fi
  [[ $source == *.c ]] && compiler=(clang)
  [[ $source == server/game_svr.cpp ]] && extra=(-Dmain=SoloMain)
  "${compiler[@]}" -O1 -w -pthread -DSERVER -DASCIICKER_SOLO_WEB ${extra[@]+"${extra[@]}"} -Itests/native -I. -Iengine \
    -Iengine/render -Ieditor -Iplatform -Iserver -c "$source" -o "$object"
}
export -f compile
printf '%s\n' $sources tests/test_solo_blocks.cpp | xargs -P 6 -I{} bash -c 'set -e; compile {}'
libraries=(-lutil -pthread)
[ "$(uname)" = Darwin ] && libraries+=(-framework AudioToolbox -framework CoreFoundation -framework CoreAudio -framework CoreServices)
[ "$(uname)" = Linux ] && libraries+=(-lpulse)
objects=()
for source in $sources tests/test_solo_blocks.cpp; do objects+=("$out/obj/${source//\//_}.o"); done
clang++ "${objects[@]}" -o "$out/test_solo_blocks" "${libraries[@]}"

town=numabe/.run/fl4876_builds/live_numabe/output.a3d
failed=0
run() {
  local log="$out/$1.log"; shift
  if "$out/test_solo_blocks" "$@" > "$log" 2>&1; then tail -1 "$log"; else echo "FAILED: $*"; tail -5 "$log"; return 1; fi
}
pids=()
run moon assets/a3d/game_map_y8.a3d & pids+=($!)
run sbu assets/a3d/sbu_work.a3d & pids+=($!)
run garden assets/a3d/sculpture_garden.a3d & pids+=($!)
# The same town under a name that the demo does not have.
[ -f "$town" ] && { run other other "$town" & pids+=($!); }
[ -f "$town" ] && { run numabe assets/a3d/numabe_town/output.a3d "$town" & pids+=($!); }
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
exit $failed
