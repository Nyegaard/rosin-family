#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Runs parts of a test program side by side and says how each one went: check.sh <program> <part> [<part>...]
# KEEP=folder: what they said and drew ends up there
program="$1"; shift; to="${KEEP:-$(mktemp -d)}"; mkdir -p "$to/pictures"; status=0; running=()
for part in "$@"; do "$program" "$part" "$to/pictures" > "$to/$part.txt" 2>&1 & running+=($!); done
i=0
for part in "$@"; do
    wait "${running[$i]}"; code=$?; i=$((i + 1))
    echo "== $part: $(grep -c '^ok' "$to/$part.txt") ok, $(grep -c '^FAIL' "$to/$part.txt") failed, exit $code"
    if [ $code -ne 0 ]; then status=1; cut -c1-400 "$to/$part.txt"; else grep '^ok' "$to/$part.txt" | cut -c1-200; fi
done
exit $status
