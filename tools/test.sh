#!/bin/sh
# Runs the test files side by side, four at a time, and fails if any does.
# With arguments, runs just those files.
cd "$(dirname "$0")/.." || exit 1

python3 tools/gen_bindings.py --check || exit 1

[ $# -gt 0 ] || set -- tests/[a-z]*.flow
logs=$(mktemp -d)
trap 'rm -rf "$logs"' EXIT

printf '%s\n' "$@" | EACP_HEADLESS=1 LOGS="$logs" xargs -P 4 -I{} sh -c '
    log="$LOGS/$(basename "$1").log"
    flow test "$1" >"$log" 2>&1 || echo "$1" >>"$LOGS/failed"
' sh {}

# The first few lines are enough to say why a case failed.
cat "$logs"/*.log | awk '
    /^test result/ { next }
    /^test / { print; shown = 0; next }
    /error|expect failed|exit code|signal|eacp:/ && shown < 4 { print; shown++ }'
if [ -f "$logs/failed" ]; then
    echo "failed: $(tr '\n' ' ' <"$logs/failed")"
    exit 1
fi
echo "all files passed"
