#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
for metric in euclidean rounded manhattan; do
  for initial in random nn; do
    for move in 2opt oropt; do
      ./tsp examples/square.tsp "$metric" "$initial" "$move" 5 | awk -F, '/^RESULT,/ { found=1; if ($7 > $6 || $7 != 40 || $10 != "local_optimum") exit 1 } END { if (!found) exit 1 }'
    done
  done
done
if ./tsp examples/square.tsp invalid nn 2opt >/dev/null 2>&1; then
  echo 'Invalid metric was accepted' >&2; exit 1
fi
for limit in inf -inf nan 0 -1; do
  if ./tsp examples/square.tsp rounded nn 2opt "$limit" >/dev/null 2>&1; then
    echo "Invalid deadline was accepted: $limit" >&2; exit 1
  fi
done
test_binary=$(mktemp)
trap 'rm -f "$test_binary"' EXIT
"${CC:-gcc}" -Wall -Wextra -Werror -std=c99 -D_POSIX_C_SOURCE=200809L -Iinclude tests/deadline.c libtsp.a -lm -o "$test_binary"
"$test_binary"
echo 'All smoke tests passed.'
