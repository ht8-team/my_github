"""Windows Git LFS end-to-end tests with local HTTPS over both account proxy types."""
import base64
import hashlib
import json
import os
from pathlib import Path
import socketserver
import ssl
import subprocess
import sys
import tempfile
import threading
import time

payload = bytes(range(256)) * 3001
oid = hashlib.sha256(payload).hexdigest()
pointer = f"version https://git-lfs.github.com/spec/v1\noid sha256:{oid}\nsize {len(payload)}\n".encode()
host = b"github-cloud.githubusercontent.com"


def read(s, n):
    buf = bytearray()
    while len(buf) < n:
        data = s.recv(n-len(buf))
        assert data
        buf.extend(data)
    return bytes(buf)


def headers(s):
    buf = bytearray()
    while not buf.endswith(b"\r\n\r\n"):
        buf.extend(read(s, 1))
        assert len(buf) < 16384
    return bytes(buf).split(b"\r\n")


class Proxy(socketserver.BaseRequestHandler):
    def handle(self):
        try:
            self.transfer()
        except Exception as error:
            self.server.errors.append(repr(error))
            raise

    def transfer(self):
        s = self.request
        s.settimeout(10)
        if mode == "http":
            request = headers(s)
            target = request[0].split()[1].split(b":")[0]
            assert request[0] == b"CONNECT " + target + b":443 HTTP/1.1"
            assert not any(b"authorization:" in h.lower() for h in request)
            s.sendall(b"HTTP/1.1 200 OK\r\n\r\n")
        else:
            assert read(s, 1) == b"\x05" and 0 in read(s, read(s, 1)[0])
            s.sendall(b"\x05\x00")
            assert read(s, 4) == b"\x05\x01\x00\x03"
            target = read(s, read(s, 1)[0])
            assert read(s, 2) == b"\x01\xbb"
            s.sendall(b"\x05\x00\x00\x01\x7f\x00\x00\x01\x01\xbb")
        assert target in (b"github.com", host)
        with context.wrap_socket(s, server_side=True) as tls:
            req = headers(tls)
            self.server.seen.append(target)
            auth = [line for line in req if line.lower().startswith(b"authorization:")]
            if target == b"github.com":
                assert req[0] == b"POST /example/testing.git/info/lfs/objects/batch HTTP/1.1"
                assert auth == [b"Authorization: Basic " + base64.b64encode(b"x-access-token:fixture-" + mode.encode())]
                assert b"Content-Type: application/vnd.git-lfs+json" in req
                length = next(int(h.split(b":")[1]) for h in req if h.lower().startswith(b"content-length:"))
                query = json.loads(read(tls, length))
                assert query == dict(operation="download", hash_algo="sha256", transfers=["basic"],
                                     objects=[dict(oid=oid, size=len(payload))])
                action = dict(href="https://github-cloud.githubusercontent.com/art?sig=signed-fixture")
                if scenario == "host":
                    action["href"] = "https://github-cloud.githubusercontent.com.example.invalid/art"
                if scenario == "header":
                    action["header"] = {"Host": "example.invalid"}
                row = dict(oid=oid, size=len(payload), actions=dict(download=action), authenticated=True)
                if scenario == "oid":
                    row["oid"] = "0" * 64
                if scenario == "error":
                    row["error"] = dict(code=404, message="signed-fixture")
                data = json.dumps(dict(objects=[row], transfer="basic")).encode()
                mime = b"application/vnd.git-lfs+json"
            else:
                assert req[0] == b"GET /art?sig=signed-fixture HTTP/1.1" and not auth
                mime = b"application/octet-stream"
                data = payload
                if scenario == "corrupt":
                    data = b"X"+payload[1:]
                if scenario == "short":
                    data = payload[:-1]
                if scenario == "oversize":
                    data = payload+b"!"
                if scenario == "redirect":
                    tls.sendall(b"HTTP/1.1 302 Found\r\nLocation: https://example.invalid/art\r\nContent-Length: 0\r\n\r\n")
                    return
            tls.sendall(b"HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: "+mime+
                        b"\r\nContent-Length: "+str(len(data)).encode()+b"\r\n\r\n")
            if scenario == "cancel" and target == host:
                tls.sendall(data[:32768])
                time.sleep(1.5)
                return
            tls.sendall(data)


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    crt, key = root/"server.pem", root/"server.key"
    subprocess.run(["openssl", "req", "-newkey", "rsa:2048", "-x509", "-nodes", "-days", "1",
                    "-subj", "/CN=github.com", "-addext", "subjectAltName=DNS:github.com,DNS:"+host.decode(),
                    "-keyout", key, "-out", crt], check=True, stderr=subprocess.PIPE)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(crt, key)
    for mode in ("http", "socks5"):
        with socketserver.TCPServer(("127.0.0.1", 0), Proxy) as server:
            threading.Thread(target=server.serve_forever, daemon=True).start()
            for scenario in ("ok", "host", "oid", "header", "error", "corrupt", "short", "oversize", "redirect", "cancel"):
                print(mode, scenario, flush=True)
                server.errors, server.seen = [], []
                repo = root/(mode+"-"+scenario)
                repo.mkdir()

                def git(*args):
                    return subprocess.check_output(["git", *args], cwd=repo)

                git("init", "-b", "main")
                git("config", "core.autocrlf", "false")
                git("lfs", "install", "--local", "--skip-repo")
                (repo/".gitattributes").write_bytes(b"*.bin filter=lfs -text\n")
                for name in ("a.bin", "b.bin"):
                    (repo/name).write_bytes(pointer)
                git("add", ".")
                git("-c", "user.name=Fixture", "-c", "user.email=test@example.invalid", "commit", "-m", "Pointers")
                git("remote", "add", "origin", "https://github.com/example/testing.git")
                result = subprocess.run([sys.argv[1], repo, mode, str(server.server_address[1]), crt, scenario],
                                        env=dict(os.environ, NO_PROXY="*", no_proxy="*"), timeout=25)
                assert not server.errors, server.errors
                result.check_returncode()
                assert server.seen == ([b"github.com"] if scenario in ("host","oid","header","error") else [b"github.com",host])
                cache = repo/".git"/"lfs"/"objects"/oid[:2]/oid[2:4]/oid
                assert not list((repo/".git").rglob("*.download-*"))
                if scenario == "ok":
                    assert cache.read_bytes() == payload
                else:
                    assert not cache.exists()
                for name in ("a.bin", "b.bin"):
                    assert (repo/name).read_bytes() == (payload if scenario == "ok" else pointer)
                    assert git("show", ":"+name) == pointer
                assert not git("--no-optional-locks", "status", "--porcelain")
            server.shutdown()
        print("PASS Git LFS HTTPS", mode, "deduplication, credentials, cancellation, integrity and native Git status")
