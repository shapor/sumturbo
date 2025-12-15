#!/bin/bash
# AWK implementation - the classic Unix approach
# Usage: ./sum.sh <filename>

if [ -z "$1" ]; then
    echo "Usage: $0 <filename>" >&2
    exit 1
fi

awk '{s1+=$1; s2+=$2} END {print s1, s2}' "$1"
