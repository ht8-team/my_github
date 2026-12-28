"""Require review when vcpkg introduces another package or drops a notice."""
from pathlib import Path
import json
import sys

triplet = sys.argv[1]
root = Path("vcpkg_installed")
libraries = {"curl", "http-parser", "libgit2", "libssh", "libzip", "nlohmann-json",
             "openssl", "pcre2", "zlib"}
tools = {"vcpkg-cmake", "vcpkg-cmake-config", "vcpkg-cmake-get-vars"}
installed = set()
manifest = json.loads(Path("vcpkg.json").read_text())
for record in (root / "vcpkg" / "status").read_text().split("\n\n"):
    fields = dict(line.split(": ", 1) for line in record.splitlines()
                  if not line.startswith(" ") and ": " in line)
    if not fields or fields.get("Feature") or fields.get("Status") != "install ok installed":
        continue
    package = fields["Package"]
    if package in tools:
        continue
    if package not in libraries or fields["Architecture"] != triplet:
        sys.exit(f"Review the source and license of {package} for {fields['Architecture']}")
    notice = root / triplet / "share" / package / "copyright"
    if not notice.is_file() or not notice.stat().st_size:
        sys.exit(f"Missing copyright for {package}")
    installed.add(package)
    print(package, fields.get("Version", ""), triplet)
if libraries != installed:
    sys.exit(f"Dependency inventory changed: {sorted(libraries ^ installed)}")
print("Reviewed vcpkg baseline", manifest["builtin-baseline"])
