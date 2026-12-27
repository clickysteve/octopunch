#!/usr/bin/env bash
# Runs every test there is, each on its own core:  tools/check.sh [build folder]
cd "$(dirname "$0")/.." || exit 1
B="${1:-build}"; OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT; bad=0; pids=(); names=()
start() { local name="$1"; shift; "$@" > "$OUT/$name" 2>&1 & pids+=($!); names+=("$name"); }
for part in timing notes variations dynamics matching choking overlap shaping rates holding routing knobs mixing punishment manners; do start "$part" "$B/EngineTests" "$part"; done
start processor "$B/ProcessorTests" "$OUT/kit"
[ -x "$B/GridTheoryTests" ] && start gridtheory "$B/GridTheoryTests"
HOST="$(ls -d "$B"/HostTests_artefacts/*/HostTests "$B"/HostTests_artefacts/HostTests 2>/dev/null | head -1)"
VST3="$(ls -d "$B"/OctoPunch_artefacts/*/VST3/*.vst3 "$B"/OctoPunch_artefacts/VST3/*.vst3 2>/dev/null | head -1)"
[ -x "$HOST" ] && [ -d "$VST3" ] && start host "$HOST" "$VST3"
for i in "${!pids[@]}"; do wait "${pids[$i]}" || { bad=1; echo "FAILED: ${names[$i]}"; }; cat "$OUT/${names[$i]}"; done
# Slop Factory's own reader opens a kit that we wrote, and we needn't take our word for it.
CORE="${OP_SLOPFACTORY_CORE:-../slopfactory-core}"
if [ -f "$CORE/dist/kits.js" ] && command -v node >/dev/null; then node tools/check-kit.mjs "$CORE/dist/kits.js" "$OUT/kit/octo.kit.zip" "$OUT/back.kit.zip" && "$B/ProcessorTests" "$OUT" "$OUT/back.kit.zip" || bad=1; else echo "(no slopfactory-core at $CORE: kit check left out)"; fi
"$B/EngineTests" speed || bad=1      # by itself, because it measures time
exit $bad
