set -eu
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
ssh-keygen -q -t ed25519 -N fixture-only -f "$dir/fixture"
ssh-keygen -q -t ed25519 -N '' -f "$dir/issuer"
ssh-keygen -q -s "$dir/issuer" -I ci -n git -V +1h "$dir/fixture.pub"
/usr/bin/python3 "$(dirname "$0")/ssh_server.py" "$1" "$dir/fixture" "$dir/fixture-cert.pub"
