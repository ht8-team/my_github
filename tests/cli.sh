#!/usr/bin/env bash
set -euo pipefail
app=$(realpath "$1")
version=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
for flag in --version --verison -V; do
  [[ "$("$app" "$flag")" == "MyGitHub $version" ]]
done
"$app" -h > help
grep -q -- '--account' help
grep -q -- '--new-password' help
grep -q -- 'forget-password' help
if "$app" --new-password status; then exit 1; fi
git init -q -b demo
echo base > tracked
git add tracked
git -c user.name=demo -c user.email=ci@example.invalid commit -qm 'Test CLI history'
echo new >> tracked
for flag in -d -debug --debug -v; do
  "$app" "$flag" -color status > status.json 2>log
  grep -q '\[DEBUG\]' log
  if grep -Ev '^[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2} ' log || grep -q $'\033' log; then exit 1; fi
  jq -e '.version.branch=="demo" and any(.rows[]; .path=="tracked")' status.json
done
"$app" history | grep -F 'Test CLI history'
if "$app" --invalid || "$app" status missing; then exit 1; fi

for address in http://host:0 socks5://host:65536 http://example.invalid:80/path http://user:mock-password@host:8080; do
  if "$app" --proxy "$address" probe > out 2> log; then exit 1; fi
  if grep -q mock-password out log; then exit 1; fi
done
if "$app" --account 123 --proxy http://localhost:1234 probe; then exit 1; fi
