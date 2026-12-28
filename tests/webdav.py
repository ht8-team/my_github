"""Real TLS/HTTP round trips with temporary CA, encrypted ZIP and synthetic profiles."""
import base64
import http.server
import json
from pathlib import Path
import ssl
import subprocess
import sys
import tempfile
import threading

class Dav(http.server.BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass

    def respond(self,status,data=b""):
        self.send_response(status)
        if self.path=="/redirect.zip":
            self.send_header("Location","/forbidden.zip")
        if data and self.path=="/weak.zip":
            self.send_header("ETag",'W/"weak"')
        elif data and self.path!="/missing-etag.zip":
            self.send_header("ETag",f'"{self.server.revision}"')
        self.send_header("Content-Length",str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def authorized(self):
        return self.headers.get("Authorization")=="Basic "+base64.b64encode(b"alice:dav-only").decode()

    def do_GET(self):
        if not self.authorized():
            return self.respond(401)
        if self.path=="/redirect.zip":
            return self.respond(302)
        if self.path=="/forbidden.zip":
            self.server.redirected=True
        self.respond(200 if self.server.data else 404,self.server.data)

    def do_PUT(self):
        body=self.rfile.read(int(self.headers["Content-Length"]))
        if not self.authorized():
            return self.respond(401)
        if self.server.data:
            if self.headers.get("If-Match")!=f'"{self.server.revision}"' or self.path=="/conflict.zip":
                return self.respond(412)
        elif self.headers.get("If-None-Match")!="*":
            return self.respond(412)
        assert body.startswith(b"PK")
        assert not any(s in body for s in (b"mock-token",b"mock-route-secret",b"fixture-zip-only",b"dav-only"))
        self.server.data=body
        self.server.revision+=1
        self.respond(201 if self.server.revision==1 else 204)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)
    key,cert,archive=[path/name for name in ("key","cert","vault.zip")]
    subprocess.run(["openssl","req","-nodes","-newkey","rsa:2048","-x509","-days","1",
                    "-subj","/CN=localhost","-addext","subjectAltName=IP:127.0.0.1",
                    "-keyout",key,"-out",cert],check=True,stderr=subprocess.DEVNULL)
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert,key)
    with http.server.HTTPServer(("127.0.0.1",0),Dav) as server:
        server.socket=ctx.wrap_socket(server.socket,server_side=True)
        server.revision,server.data,server.redirected=0,b"",False
        threading.Thread(target=server.serve_forever,daemon=True).start()
        subprocess.run([sys.argv[1],f"https://127.0.0.1:{server.server_port}",cert,archive],check=True)
        server.shutdown()
        assert not server.redirected and server.revision==3

    def cli(vault,args,pw="fixture-zip-only",success=True):
        run=subprocess.run([sys.argv[2],"--debug","--vault",vault,*args],input=pw+"\n",text=True,capture_output=True)
        assert (run.returncode==0)==success,run.stderr
        assert not any(s in run.stdout+run.stderr for s in ("mock-token","mock-route-secret","fixture-zip-only"))
        if success:
            return json.loads(run.stdout)
    assert len(cli(archive,["accounts"]))==2
    cli(archive,["repos"],success=False)
    cli(archive,["accounts"],"wrong",False)
    copy=path/"one.zip"
    cli(archive,["--account","1","export",copy],"fixture-zip-only\nx\nx")
    assert copy.stat().st_mode & 0o777 == 0o600
    assert cli(copy,["accounts"],"x")==[dict(id="1",login="first",mode="socks5")]
    cli(copy,["import",archive],"fixture-zip-only\ny\ny",False)
    assert len(cli(path/"new.zip",["import",copy],"x\nz\nz"))==1

    # The disposable CI login session is the only place this test stores a key.
    import os
    if os.environ.get("GITHUB_ACTIONS")=="true":
        import pty, select
        def interactive(args, answer=None):
            master, slave=pty.openpty()
            try:
                with subprocess.Popen([sys.argv[2],"--vault",archive,*args],stdin=slave,
                                      stdout=subprocess.PIPE,stderr=subprocess.PIPE) as proc:
                    try:
                        initial=b""
                        if answer is not None:
                            while "备份密码".encode() not in initial:
                                assert select.select([proc.stderr],[],[],8)[0],"missing interactive password prompt"
                                chunk=os.read(proc.stderr.fileno(),4096)
                                assert chunk,"unexpected interactive exit"
                                initial+=chunk
                            os.write(master,answer.encode()+b"\n")
                        out,err=proc.communicate(timeout=12)
                        assert proc.returncode==0 and b"fixture-zip-only" not in initial+out+err
                        return initial+err
                    finally:
                        if proc.poll() is None: proc.kill()
            finally:
                os.close(master)
                os.close(slave)
        result=interactive(["accounts"],"fixture-zip-only")
        if "密钥环不可用".encode() not in result:
            try:
                interactive(["accounts"])
                interactive(["export",path/"session.zip"])
                assert len(cli(path/"session.zip",["accounts"]))==2
            finally:
                subprocess.run([sys.argv[2],"forget-password"],check=True)
