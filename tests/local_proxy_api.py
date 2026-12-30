"""Use real loopback HTTP. These tests never open a GitHub connection."""
import http.server
import json
import os
import subprocess
import sys
import threading

seen = []
case = "normal"


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        seen.append((self.path, self.headers.get("Authorization"), self.headers.get("Cookie"),
                     self.headers.get("Proxy-Authorization")))
        item = dict(source="multiPort", indexId="demo", protocol="socks5", port=21030, listening=True)
        if case in ("mixed", "local", "bare", "unverified"):
            item.pop("protocol")
            item.update(http="http://127.0.0.1:21030", socks5="socks5://127.0.0.1:21030",
                        listenerPort=21030, publicIPv4=None, publicIPv6=None, remotePort=443)
        if case == "local":
            item.update(http="  localhost:21030 ", socks5="SOCKS5H://LOCALHOST:21030/")
        if case == "bare":
            item.update(http="127.0.0.1:21030", socks5="127.0.0.1:21030")
        if case == "unverified":
            item.update(http="http://example.invalid:21030", socks5="127.0.0.1:21031")
        if self.path == "/api/listeners":
            item = dict(indexId="demo", listenerPort=21030, listening=True, publicIPv4=None)
        if case == "redirect":
            self.send_response(302)
            self.send_header("Location", "/must-not-follow")
            self.end_headers()
            return
        rows = [] if case == "empty" else [item]
        body = json.dumps(dict(count=len(rows), items=rows)).encode()
        if case == "invalid":
            body = b"not json"
        if case == "deep":
            body = b"[" * 64 + b"]" * 64
        self.send_response(400 if case == "error" else 200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


with http.server.HTTPServer(("127.0.0.1", 0), Handler) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    env = dict(os.environ, http_proxy="http://127.0.0.1:1", no_proxy="", NO_PROXY="")
    for case in ("normal", "mixed", "local", "bare", "unverified", "empty", "redirect", "error", "invalid", "deep"):
        seen.clear()
        run = subprocess.run([sys.argv[1], str(server.server_port)], env=env, capture_output=True,
                             text=True, timeout=10)
        paths = ["/api/proxies/available"]
        if case == "normal":
            paths.append("/api/listeners")
        assert seen == [(path, None, None, None) for path in paths], (case, seen)
        assert run.returncode == (0 if case in ("normal", "empty", "mixed", "local", "bare") else 3), (case, run)
        expected = {"normal": "socks5 21030", "mixed": "http 21030\nsocks5 21030"}
        expected["bare"] = expected["local"] = expected["mixed"]
        assert run.stdout.strip() == expected.get(case, ""), (case, run)
    server.shutdown()
