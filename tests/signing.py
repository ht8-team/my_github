"""Verify the native signer's output with Git and OpenSSH on a disposable runner."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    repo = base / "repo"
    repo.mkdir()
    env = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
    subprocess.run([sys.argv[1]], check=True, cwd=repo, env=env)
    bundled = Path(os.environ["ProgramFiles"]) / "Git/usr/bin/ssh-keygen.exe"
    ssh = bundled if bundled.exists() else Path(shutil.which("ssh-keygen"))
    env["PATH"] = str(ssh.parent) + os.pathsep + env["PATH"]
    fp = subprocess.check_output([ssh, "-lf", base / "fixture.pub"], text=True)
    assert (base / "fp").read_text() in fp

    def git(*args):
        return subprocess.check_output(
            ["git", "-c", "gpg.ssh.allowedSignersFile=../allowed",
             "-c", "gpg.ssh.program=ssh-keygen", *args],
            cwd=repo, env=env, text=True, encoding="utf-8").strip()

    for ref in ["HEAD", "HEAD^", "HEAD~2", "HEAD~3"]:
        git("verify-commit", ref)
    assert git("rev-list", "--count", "HEAD") == "4"
    assert git("rev-parse", "HEAD^{tree}") == git("rev-parse", "HEAD~1^{tree}")
    assert git("log", "-1", "--format=%B") == "Marker\n\nSigned-off-by: Fixture <fixture@example.invalid>"
    assert git("log", "-1", "--format=%an|%ae|%ce", "HEAD^") == "Original Author|original@example.invalid|fixture@example.invalid"
    assert git("log", "-1", "--format=%s", "ORIG_HEAD") == "before amend"
    assert git("rev-parse", "ORIG_HEAD^") == git("rev-parse", "HEAD~2")
    assert git("diff", "--cached", "--name-only") == "pending.txt"
    assert git("ls-tree", "--name-only", "HEAD").splitlines() == ["root.txt", "second.txt", "third.txt"]
    for name, expected in {"root.txt": b"one\n", "second.txt": b"selected\n",
                           "third.txt": b"third\n", "pending.txt": b"keep staged\r\n"}.items():
        assert (repo / name).read_bytes() == expected, name
        indexed = subprocess.check_output(["git", "show", ":" + name], cwd=repo, env=env)
        assert indexed == expected, (name, indexed)
    changes = git("diff", "--name-only")
    assert changes == "", (changes, git("diff", "--summary"))
    print("PASS Git verify-commit and OpenSSH fingerprint on all four commits")
