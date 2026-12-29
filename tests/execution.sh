#!/usr/bin/env bash
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
mnt=$(mktemp -d)
trap 'rmdir "$mnt"' EXIT
"$1" --units=2 "$mnt"
trap 'fusermount3 -u "$mnt" && rmdir "$mnt"' EXIT

for id in 0 1; do
    printf '\377\000\200\000\000' > "$mnt/unit$id/lram"
    cat "$root/examples/sort3.pram" > "$mnt/unit$id/pram"
    echo "$id" > "$mnt/ctrl"
done
printf '0\n1\n' | diff - "$mnt/ctrl"
cmp "$mnt/unit0/lram" "$mnt/unit1/lram"
printf '\000\200\377\000\000' | cmp - "$mnt/unit0/lram"

echo 0 > "$mnt/ctrl"
echo stop 0 > "$mnt/ctrl"
result=$(cat "$mnt/ctrl")
test -z "$result"
echo '[u8:0:1]not(u8:0)' > "$mnt/unit0/pram"
echo reset 0 > "$mnt/ctrl"
echo step 0 > "$mnt/ctrl"
printf '\377\200\377\000\000' | cmp - "$mnt/unit0/lram"
