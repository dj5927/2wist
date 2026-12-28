#!/usr/bin/env bash
# Write the patched sources of one part into a new folder. Everything is pinned in <part>/sources.lock.
# Usage: source.sh <part folder: core or drivers/mesa> <new folder>
# SOURCE_GIT=<url or local repository> fetches from another place; commit and tree must still match.
set -euo pipefail
part=$(realpath "${1:?part folder}") out=$(realpath -m "${2:?new folder}") lock=$part/sources.lock
[[ ! -e $out ]] || { echo "$out already exists" >&2; exit 1; }
pin() { awk -v k="$1" '$1 == k { print $2; n++ } END { exit n != 1 }' "$lock"; }
url=${SOURCE_GIT:-$(pin url)} commit=$(pin commit) tree=$(pin tree) patched=$(pin patched)
(cd "$part" && awk '$1 == "patch" { print $2 "  " $3 }' sources.lock | sha256sum --strict --quiet -c -)
mkdir -p "$(dirname "$out")"; git init -q "$out"; cd "$out"
git config core.autocrlf false; git config core.fileMode true
git fetch -q --no-tags --depth 1 "$url" "$commit"
[[ $(git rev-parse 'FETCH_HEAD^{tree}') == "$tree" ]] || { echo "Wrong source tree" >&2; exit 1; }
git checkout -q --detach FETCH_HEAD
while read -r _ _ name; do git apply --index --whitespace=nowarn "$part/$name"; echo "applied $name"; done < <(grep '^patch ' "$lock")
got=$(git write-tree); [[ $got == "$patched" ]] || { echo "Wrong result: $got, expected $patched" >&2; exit 1; }
rm -rf .git   # the version texts of the build come from the files, not from this repository
echo "$commit with our patch: $out"
