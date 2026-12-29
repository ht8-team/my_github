"""Drive a real native push into a disposable Git HTTP backend behind local TLS proxies."""
import base64
from contextlib import ExitStack
import hashlib
import json
import os
from pathlib import Path
import shutil
import socketserver
import ssl
import subprocess
import sys
import tempfile
import threading
from lfs_https import headers, read, tunnel

payload = bytes(range(256))*3001
oid = hashlib.sha256(payload).hexdigest()
known = hashlib.sha256(b"already present").hexdigest()
old = hashlib.sha256(b"previous commit").hexdigest()
host = b"github-cloud.githubusercontent.com"


def pointer(key, size):
    return f"version https://git-lfs.github.com/spec/v1\noid sha256:{key}\nsize {size}\n".encode()


def git(*args, cwd=None):
    return subprocess.check_output(["git", *args], cwd=cwd or repo)


def reply(tls, data, status=b"200 OK", mime=b"application/json"):
    if not isinstance(data, bytes):
        data = json.dumps(data).encode()
    tls.sendall(b"HTTP/1.1 "+status+b"\r\nConnection: close\r\nContent-Type: "+mime+
                b"\r\nContent-Length: "+str(len(data)).encode()+b"\r\n\r\n"+data)


class Proxy(socketserver.BaseRequestHandler):
    def handle(self):
        try:
            s = self.request
            target = tunnel(s, mode)
            assert target in (b"github.com", b"api.github.com", host)
            with context.wrap_socket(s,server_side=True) as tls:
                self.serve(target,tls)
        except Exception as e:
            self.server.errors.append(repr(e))
            raise

    def serve(self,target,tls):
        req = headers(tls)
        method, url, _ = req[0].decode().split()
        fields = dict(line.decode().split(": ",1) for line in req[1:] if b": " in line)
        data = read(tls, int(fields.get("Content-Length","0")))
        auth = [h for h in req if h.lower().startswith(b"authorization:")]
        seen = self.server.seen
        if target == b"api.github.com":
            assert auth == [b"Authorization: Bearer fixture-"+mode.encode()]
            if url == "/user":
                reply(tls,dict(login="example",id=41))
                return
            assert scenario in ("publish","publish-decline")
            if method=="POST":
                assert url=="/user/repos" and json.loads(data)["private"]
                git("init","--bare","-b","main",str(dest))
            else:
                assert url=="/repos/example/testing" and dest.exists()
            reply(tls,dict(id=51,full_name="example/testing",owner=dict(login="example",id=41),
                           private=True,visibility="private"),b"201 Created" if method=="POST" else b"200 OK")
            return
        if target == host:
            assert not auth and url=="/art?sig=signed-fixture" and method=="PUT"
            assert fields["Content-Type"]=="application/octet-stream" and data==payload
            seen.append("put")
            reply(tls,b"",b"302 Found" if scenario=="redirect" else b"200 OK")
            return
        if url=="/example/testing.git/info/lfs/objects/"+oid+"/verify":
            assert method=="POST" and auth==[b"Authorization: RemoteAuth signed-fixture"]
            assert json.loads(data)==dict(oid=oid,size=len(payload)) and seen[-1]=="put"
            seen.append("verify")
            reply(tls,{},b"403 Forbidden" if scenario=="verify" else b"200 OK")
            return
        assert auth==[b"Authorization: Basic "+base64.b64encode(b"x-access-token:fixture-"+mode.encode())]
        if url=="/example/testing.git/info/lfs/objects/batch":
            assert method=="POST" and fields["Content-Type"]=="application/vnd.git-lfs+json"
            query=json.loads(data)
            assert query["operation"]=="upload" and query["transfers"]==["basic"] and query["hash_algo"]=="sha256"
            assert query["ref"]==dict(name=ref)
            expected={oid:len(payload)}
            if scenario!="tag":
                expected[known]=len(b"already present")
            if scenario in ("publish","publish-decline"):
                expected[old]=len(b"previous commit")
            assert query["objects"]==[dict(oid=k,size=expected[k]) for k in sorted(expected)]
            seen.append("batch")
            rows=list(reversed(query["objects"]))
            for row in rows:
                if row["oid"]==oid and scenario!="exists":
                    put="https://github-cloud.githubusercontent.com/art?sig=signed-fixture"
                    if scenario=="host":
                        put="https://example.invalid/art"
                    row["actions"]=dict(upload=dict(href=put),verify=dict(
                        href="https://github.com/example/testing.git/info/lfs/objects/"+oid+"/verify",
                        header={"Authorization":"RemoteAuth signed-fixture"}))
                    if scenario=="error":
                        row["error"]=dict(code=403,message="signed-fixture")
            reply(tls,dict(objects=rows),mime=b"application/vnd.git-lfs+json")
            return
        path,_,query=url.partition("?")
        assert path in ("/example/testing.git/info/refs","/example/testing.git/git-receive-pack")
        if method=="POST":
            assert seen==(["batch"] if scenario=="exists" else ["batch","put","verify"])
            seen.append("git")
        env=dict(os.environ,GIT_PROJECT_ROOT=root.as_posix(),GIT_HTTP_EXPORT_ALL="1",REMOTE_USER="fixture",
                 REQUEST_METHOD=method,PATH_INFO=path,QUERY_STRING=query,CONTENT_LENGTH=str(len(data)),
                 CONTENT_TYPE=fields.get("Content-Type",""))
        raw=subprocess.run(["git","http-backend"],input=data,stdout=subprocess.PIPE,env=env,cwd=root,check=True).stdout
        head,body=raw.split(b"\r\n\r\n",1)
        tls.sendall(b"HTTP/1.1 200 OK\r\n"+head+b"\r\nConnection: close\r\nContent-Length: "+
                    str(len(body)).encode()+b"\r\n\r\n"+body)


with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    crt,key=root/"server.pem",root/"server.key"
    subprocess.run(["openssl","req","-newkey","rsa:2048","-x509","-nodes","-days","1","-subj","/CN=github.com",
                    "-addext","subjectAltName=DNS:github.com,DNS:api.github.com,DNS:"+host.decode(),
                    "-keyout",key,"-out",crt],check=True,stderr=subprocess.PIPE)
    context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(crt,key)
    seed=root/"seed"
    seed.mkdir()
    repo=seed
    git("init","-b","main")
    git("config","user.name","LFS fixture")
    git("config","user.email","test@example.invalid")
    git("config","core.autocrlf","false")
    (repo/".gitattributes").write_bytes(b"*.bin filter=lfs -text\n")
    (repo/"old.bin").write_bytes(pointer(old,len(b"previous commit")))
    git("add",".")
    git("commit","-m","Existing history")
    base=git("rev-parse","HEAD")
    git("clone","--bare","--no-local",str(seed),str(root/"base.git"))
    for filename in ("a.bin","b.bin"):
        (repo/filename).write_bytes(pointer(oid,len(payload)))
    git("add",".")
    git("commit","-m","Duplicate pointer")
    historic=git("rev-parse","HEAD").decode().strip()
    git("tag","-a","sample","-m","Asset snapshot")
    tag=git("rev-parse","sample").decode().strip()
    git("rm","a.bin","b.bin")
    (repo/"current.bin").write_bytes(pointer(known,len(b"already present")))
    git("add",".")
    git("commit","-m","Remove historic art")
    head=git("rev-parse","HEAD")
    dest=root/"example"/"testing.git"
    dest.parent.mkdir()
    for mode in ("http","socks5"):
        with socketserver.TCPServer(("127.0.0.1",0),Proxy) as server, ExitStack() as cleanup:
            threading.Thread(target=server.serve_forever,daemon=True).start()
            cleanup.callback(server.shutdown)
            for scenario in ("ok","tag","publish","publish-decline","exists","decline","cancel","unattended","corrupt","missing",
                             "changed","host","error","verify","redirect","custom"):
                print(mode,scenario,flush=True)
                repo=root/(mode+"-"+scenario)
                shutil.copytree(seed,repo)
                if dest.exists():
                    dest.rename(root/("used-"+mode+"-"+scenario))
                if scenario not in ("publish","publish-decline"):
                    shutil.copytree(root/"base.git",dest)
                    git("remote","add","origin","https://github.com/example/testing.git")
                if scenario=="custom":
                    git("config","lfs.pushurl","https://example.invalid/other")
                if scenario not in ("missing","exists"):
                    cache=repo/".git"/"lfs"/"objects"/oid[:2]/oid[2:4]/oid
                    cache.parent.mkdir(parents=True,exist_ok=True)
                    cache.write_bytes(payload if scenario!="corrupt" else b"X"+payload[1:])
                ref="refs/tags/sample" if scenario=="tag" else "refs/heads/main"
                server.errors,server.seen=[],[]
                result=subprocess.run([sys.argv[1],repo,mode,str(server.server_address[1]),crt,scenario,oid,historic,tag],
                                      env=dict(os.environ,NO_PROXY="*",no_proxy="*"),timeout=25)
                assert not server.errors,server.errors
                result.check_returncode()
                wanted=[] if scenario=="custom" else ["batch"]
                if scenario in ("ok","tag","publish","verify","redirect"):
                    wanted.append("put")
                    if scenario!="redirect":
                        wanted.append("verify")
                if scenario in ("ok","tag","publish","exists"):
                    wanted.append("git")
                    assert git("rev-parse",ref,cwd=dest)==(tag.encode()+b"\n" if scenario=="tag" else head)
                    assert git("show",historic+":a.bin",cwd=dest)==pointer(oid,len(payload))
                elif scenario=="publish-decline":
                    assert not git("for-each-ref",cwd=dest)
                    assert git("remote","get-url","origin").strip()==b"https://github.com/example/testing.git"
                else:
                    assert git("rev-parse","main",cwd=dest)==base
                assert server.seen==wanted,(server.seen,wanted)
                assert git("rev-parse","HEAD")==head
        print("PASS LFS push",mode,"history, tags, publication, stale approval, integrity, verify and Git update ordering")
