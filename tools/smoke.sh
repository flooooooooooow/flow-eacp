#!/bin/sh
# Starts every example with no window, gives each a few seconds, and fails if
# one stops early or reports an error.
set -u
cd "$(dirname "$0")/.."

if [ $# -eq 1 ]; then
    name=$(basename "$1" .flow)
    out=$(mktemp -d)
    flow compile "$1" >"$out/log" 2>&1
    program=$(sed 's/.\[[0-9;]*m//g; s/.*Ready to run: //' "$out/log" | tail -1)
    if [ ! -x "$program" ]; then
        echo "$name: does not build"
        grep error "$out/log" | head -4
        rm -r "$out"
        exit 1
    fi
    EACP_HEADLESS=1 "$program" >"$out/log" 2>&1 &
    pid=$!
    sleep 4
    state=0
    if kill -0 "$pid" 2>/dev/null; then
        kill "$pid"
        wait "$pid" 2>/dev/null
        if grep -q 'eacp_' "$out/log"; then
            echo "$name: reported an error"
            state=1
        else
            echo "$name: ok"
        fi
    else
        wait "$pid"
        echo "$name: stopped early with $?"
        state=1
    fi
    cat "$out/log"
    rm -r "$out"
    exit $state
fi

printf '%s\n' examples/*.flow | xargs -P 3 -n 1 "$0"
