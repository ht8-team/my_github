#!/usr/bin/env bash
set -euo pipefail
file=$1
size=$(wc -c < "$file")
echo "$file $size bytes"
if (( size <= 20 * 1024 * 1024 )); then exit 0; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
base=https://github.com/upx/upx/releases/download/v5.3.1
if [[ $file == *.exe ]]; then
  name=upx-5.3.1-win64
  curl --retry 3 -fsSL "$base/$name.zip" -o "$tmp/upx.zip"
  echo "9ff51d1646153b33e8c595b02a4f042fe76be6e7f0abcb752918373ac1f9af04  $tmp/upx.zip" | sha256sum -c -
  unzip -q "$tmp/upx.zip" -d "$tmp"
  upx="$tmp/$name/upx.exe"
else
  name=upx-5.3.1-amd64_linux
  curl --retry 3 -fsSL "$base/$name.tar.xz" -o "$tmp/upx.tar.xz"
  echo "a559745c9de96101f77cab4a71c396556181b748fcade73e51cc5a6268dcecad  $tmp/upx.tar.xz" | sha256sum -c -
  tar -xf "$tmp/upx.tar.xz" -C "$tmp"
  upx="$tmp/$name/upx"
fi
"$upx" --best "$file"
"$upx" -t "$file"
