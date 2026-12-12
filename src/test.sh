#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d -p .)
trap 'rm -rf -- "$tmp"' EXIT
for t in test test_layout test_split test_startup; do
    gcc -std=c11 -Wall -Wextra -Wno-unused-parameter -Werror -fshort-wchar -O1 -ffunction-sections -Wl,--gc-sections -fsanitize=address,undefined -no-pie "$t.c" -o "$tmp/$t"
    ASAN_OPTIONS=detect_leaks=0 "$tmp/$t" "$tmp"
done
