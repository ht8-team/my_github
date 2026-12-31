"""Two isolated loopback proxy fixtures. No live tokens or external services."""
import base64
import hashlib
import json
import os
import socketserver
import ssl
import subprocess
import sys
import tempfile
import threading
from urllib.parse import parse_qs

def exact(sock, n):
    data = b""
    while len(data) < n:
        chunk = sock.recv(n-len(data))
        assert chunk
        data += chunk
    return data

def headers(sock):
    buf = b""
    while not buf.endswith(b"\r\n\r\n"):
        buf += exact(sock, 1)
        assert len(buf) < 16384
    return buf.split(b"\r\n")

class Proxy(socketserver.BaseRequestHandler):
    def handle(self):
        s = self.request
        s.settimeout(8)
        i = self.server.account
        if i == 1:
            connect = headers(s)
            target = connect[0].split()[1].split(b":")[0]
            assert connect[0] == b"CONNECT "+target+b":443 HTTP/1.1"
            assert not any(b"authorization:" in line.lower() for line in connect)
            s.sendall(b"HTTP/1.1 200 OK\r\n\r\n")
        else:
            assert exact(s, 1) == b"\x05"
            assert 0 in exact(s, exact(s, 1)[0])
            s.sendall(b"\x05\x00")
            assert exact(s, 4) == b"\x05\x01\x00\x03"
            target=exact(s, exact(s, 1)[0])
            assert exact(s, 2) == b"\x01\xbb"
            s.sendall(b"\x05\x00\x00\x01\x7f\x00\x00\x01\x01\xbb")
        with context.wrap_socket(s, server_side=True) as tls:
            request = headers(tls)
            assert target in (b"github.com", b"api.github.com", b"login.example.test", b"fixture.blob.core.windows.net", b"release-assets.githubusercontent.com")
            status=b"200 OK"
            extra=b""
            if target==b"release-assets.githubusercontent.com":
                assert not any(line.lower().startswith(b"authorization:") for line in request)
                assert request[0].startswith(b"GET /fixture?sig=example ")
                body=b"a\x00b"
            elif request[0].startswith(b"GET /repos/example/testing/releases/assets/"):
                assert b"Accept: application/octet-stream" in request
                if b"/assets/1 " in request[0]:
                    body=b"abc"
                else:
                    host=b"release-assets.githubusercontent.com" if b"/assets/2 " in request[0] else b"untrusted.example"
                    status=b"302 Found"
                    extra=b"Location: https://"+host+b"/fixture?sig=example\r\n"
                    body=b"ignored"
            elif request[0].startswith(b"GET /user/starred/example/testing "):
                status,body=b"204 No Content",b""
            elif request[0].startswith(b"GET /repos/example/testing/subscription "):
                status,body=b"404 Not Found",b"{}"
            elif request[0].startswith(b"DELETE /user/starred/example/testing "):
                status,body=b"204 No Content",b""
            elif target==b"fixture.blob.core.windows.net":
                assert not any(line.lower().startswith(b"authorization:") for line in request)
                assert request[0].startswith(b"GET /fixture?sig=example ")
                body=b"test log line"
            elif target == b"login.example.test":
                assert request[0].startswith(b"POST /exchange ")
                assert not any(x.lower().startswith(b"authorization:") for x in request)
                length = next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                payload=json.loads(exact(tls,length))
                assert set(payload)=={"code","code_verifier","redirect_uri"}
                verifier = payload["code_verifier"].encode("ascii")
                expected = base64.urlsafe_b64encode(hashlib.sha256(verifier).digest()).rstrip(b"=")
                assert len(verifier)==43 and payload["code"].encode("ascii")==expected
                assert payload["redirect_uri"].startswith("http://127.0.0.1:")
                self.server.exchanges += 1
                body=b'{"access_token":"mock-browser"}'
            elif request[0].startswith(b"GET /user/repos?sort=full_name&direction=asc&per_page=100&page=2 "):
                body=json.dumps([dict(full_name=f"user{i}/private-demo",private=True,fork=i==2,archived=False)]).encode()
            elif request[0].startswith(b"GET /user/orgs?per_page=100 "):
                body=json.dumps([dict(id=80+i,login=f"org{i}")]).encode()
            elif request[0].startswith((b"POST /user/repos ",b"POST /orgs/")):
                length=next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                params=json.loads(exact(tls,length))
                name=params["name"]
                assert name in ("demo","denied","wrong","taken","changed","existing","race","limited")
                personal=i==1
                assert request[0].split()[1]==(b"/user/repos" if personal else b"/orgs/org2/repos")
                assert params==dict(name=name,description="Publish fixture",private=personal,auto_init=False)
                owner=dict(id=i if personal else 80+i,login=f"user{i}" if personal else f"org{i}")
                full=owner["login"]+"/"+name
                assert full not in published
                data=dict(id=100+len(published),full_name=full,owner=owner,private=personal,
                          visibility="private" if personal else "public")
                if name=="limited":
                    status,body=b"403 Forbidden",b"{}"
                elif name=="taken":
                    status,body=b"422 Unprocessable Entity",b"{}"
                else:
                    if name=="wrong": data["private"]=not personal
                    published[full]=data
                    status,body=b"201 Created",json.dumps(data).encode()
                    if name=="changed": data["id"]+=999
                    if name=="race":
                        git("remote","add","origin","https://github.com/example/intervening.git",cwd=tmp+"/race")
                    if name=="existing":
                        git("clone","--bare","seed",full+".git")
                    elif name in ("demo","denied"):
                        git("init","--bare","-b","main",full+".git")
                        if name=="denied":
                            git("config","http.receivepack","false",cwd=tmp+"/"+full+".git")
            elif request[0].startswith((b"GET /repos/user1/",b"GET /repos/org2/")):
                body=json.dumps(published[request[0].split()[1].decode()[7:]]).encode()
            elif target == b"github.com" and b".git/" in request[0]:
                auth = base64.b64encode(f"x-access-token:test{i}".encode())
                assert b"Authorization: Basic " + auth in request
                # Fail one read from a disposable checkout, before serving
                # any pack. The remote UI must never display the server body.
                marker = tmp + "/fetch-error"
                if os.path.exists(marker) and request[0].startswith(b"GET /example/testing.git/info/refs?service=git-upload-pack "):
                    with open(marker) as fixture:
                        code = fixture.read().strip().encode()
                    os.unlink(marker)
                    assert code in (b"401", b"403", b"404", b"429", b"503", b"302")
                    tls.sendall(b"HTTP/1.1 "+code+b" Fixture\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nprivate-fixture-body")
                    return
                method, url, _ = request[0].decode().split()
                path, _, query = url.partition("?")
                fields = dict(line.decode().split(": ", 1) for line in request[1:] if b": " in line)
                length = fields.get("Content-Length", "0")
                env = dict(os.environ, GIT_PROJECT_ROOT=tmp, GIT_HTTP_EXPORT_ALL="1", REMOTE_USER="fixture",
                           REQUEST_METHOD=method, PATH_INFO=path, QUERY_STRING=query, CONTENT_LENGTH=length,
                           CONTENT_TYPE=fields.get("Content-Type", ""))
                reply = subprocess.run(["git", "http-backend"], env=env, input=exact(tls, int(length)),
                                       stdout=subprocess.PIPE, check=True).stdout
                marker = tmp + "/switch-origin"
                if path.endswith("/git-upload-pack") and os.path.exists(marker):
                    os.unlink(marker)
                    git("remote","set-url","origin","https://github.com/example/changed.git",cwd=tmp+"/linked")
                head, body = reply.split(b"\r\n\r\n", 1)
                tls.sendall(b"HTTP/1.1 200 OK\r\n"+head+b"\r\nConnection: close\r\nContent-Length: "
                            + str(len(body)).encode() + b"\r\n\r\n" + body)
                self.server.git_count += 1
                return
            elif target == b"github.com":
                assert not any(line.lower().startswith(b"authorization:") for line in request)
                length = next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                form = parse_qs(exact(tls, length).decode())
                assert form["client_id"] == ["localfixture"]
                if request[0].startswith(b"POST /login/device/code "):
                    assert form["scope"] == ["read:user"]
                    body = json.dumps(dict(user_code="TEST-CODE",device_code="local-example",
                                           verification_uri="https://github.com/login/device")).encode()
                else:
                    assert request[0].startswith(b"POST /login/oauth/access_token ")
                    assert form["device_code"] == ["local-example"]
                    assert form["grant_type"] == ["urn:ietf:params:oauth:grant-type:device_code"]
                    body = b'{"access_token":"test-only"}'
            elif request[0].startswith(b"POST /graphql "):
                length=next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                query=json.loads(exact(tls,length))
                if "query PullChecks" in query["query"]:
                    self.server.pull_checks += 1
                    assert query["variables"]==dict(owner="studio",name="parent",number=42)
                    assert "steps(first:100)" in query["query"] and "mutation" not in query["query"]
                    steps=[dict(name="Checkout",number=1,status="COMPLETED",conclusion="SUCCESS",secondsToCompletion=63),
                           dict(name="Build",number=2,status="COMPLETED",conclusion="FAILURE",secondsToCompletion=None)]
                    nodes=[dict(id="A",name="Native",status="COMPLETED",conclusion="FAILURE",url="ignored",
                                checkSuite=dict(app=dict(slug="github-actions")),
                                detailsUrl="https://github.com/studio/parent/actions/runs/52493376973/job/162396878586",
                                steps=dict(totalCount=102,nodes=steps)),dict(id="B",context="lint",state="PENDING")]
                    checks=dict(state="FAILURE",contexts=dict(totalCount=103,nodes=nodes))
                    head=dict(oid="a"*40,statusCheckRollup=checks)
                    pr=dict(number=42,state="OPEN",headRepository=dict(nameWithOwner="Example/Testing"),headRefName="topic/nav",
                            headRefOid=head["oid"],commits=dict(nodes=[dict(commit=head)]))
                    body=json.dumps(dict(data=dict(repository=dict(pullRequest=pr)))).encode()
                elif "CommitCoauthor" in query["query"]:
                    assert query["variables"]==dict(login="guest")
                    assert "viewer{databaseId}" in query["query"] and "user(login:$login)" in query["query"]
                    assert not any(word in str(query) for word in ("private-draft","email","mutation","studio/parent"))
                    body=json.dumps(dict(data=dict(viewer=dict(databaseId=i),
                        user=dict(login="Guest",name="Guest User",databaseId=200+i)))).encode()
                elif "CommitMentions" in query["query"]:
                    assert query["variables"]==dict(owner="studio",name="parent")
                    assert "mentionableUsers(first:100)" in query["query"] and "private-draft" not in str(query)
                    assert "nodes{login name databaseId}" in query["query"] and "email" not in query["query"]
                    people=[dict(login=f"user{i}",name=None,databaseId=i),dict(login=f"member-{i}",name="Sam",databaseId=100+i)]
                    body=json.dumps(dict(data=dict(repository=dict(mentionableUsers=dict(nodes=people))))).encode()
                else:
                    assert query["variables"]==dict(owner="example",name="testing",c0="a"*40,c1="b"*40)
                    assert "statusCheckRollup" in query["query"] and "mutation" not in query["query"]
                    nodes=[dict(name="Native",status="COMPLETED",conclusion="SUCCESS"),dict(context="legacy",state="PENDING")]
                    checks=dict(state="FAILURE",contexts=dict(totalCount=17,nodes=nodes))
                    body=json.dumps(dict(data=dict(repository=dict(c0=dict(oid="a"*40,statusCheckRollup=checks),c1=None)))).encode()
            elif request[0].startswith(b"GET /repos/studio/parent/actions/jobs/162396878586 "):
                body=json.dumps(dict(id=162396878586,run_id=52493376973,node_id="A",run_attempt=1,
                                     head_sha="a"*40,status="completed")).encode()
            elif request[0].startswith(b"GET /repos/studio/parent/actions/runs/52493376973 "):
                self.server.run_reads+=1
                body=json.dumps(dict(id=52493376973,run_attempt=2 if self.server.run_reads==4 else 1,
                                     head_sha="a"*40,status="completed",conclusion="failure")).encode()
            elif request[0].startswith(b"POST /repos/studio/parent/actions/"):
                length=next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                assert json.loads(exact(tls,length))=={}
                self.server.reruns.append(request[0].split()[1].decode().split("/actions/")[1])
                status,body=(b"201 Created" if len(self.server.reruns)<=3 else b"200 OK"),b"{}"
            elif request[0].startswith(b"GET /repos/studio/parent/issues?"):
                assert request[0].split()[1]==b"/repos/studio/parent/issues?state=all&sort=updated&direction=desc&per_page=100"
                body=json.dumps([dict(number=i,title="Test",body="not a suggestion"),dict(number=123,title="Review",pull_request={})]).encode()
            elif request[0].startswith(b"GET /rate_limit "):
                assert not any(x.lower().startswith(b"authorization:") for x in request)
                body=b'{"resources":{}}'
            elif request[0].startswith(b"GET /repos/example/testing/actions/jobs/"):
                status=b"302 Found"
                host=b"fixture.blob.core.windows.net" if b"/jobs/8/logs " in request[0] else b"untrusted.example"
                extra=b"Location: https://"+host+b"/fixture?sig=example\r\n"
                body=b""
            elif request[0].startswith(b"PATCH /notifications/threads/19 "):
                status,body=b"403 Forbidden",b"{}"
            elif request[0].startswith((b"PATCH /notifications/threads/17 ",b"PATCH /notifications/threads/18 ")):
                status=b"205 Reset Content"
                body=b""
            elif request[0].startswith(b"GET /repos/example/testing "):
                body=json.dumps(dict(id=101,full_name="example/testing",fork=True,
                    parent=dict(id=202,full_name="studio/parent",default_branch="main"))).encode()
            elif request[0].startswith(b"GET /repos/studio/parent/pulls/42 "):
                body=json.dumps(parent_fixture).encode()
            elif request[0].startswith(b"GET /repos/studio/parent/pulls?") and b"&head=" in request[0]:
                assert request[0].split()[1]==b"/repos/studio/parent/pulls?state=open&sort=updated&direction=desc&head=example%3Atopic%2Fnav%26%23&per_page=30&page=2"
                def source(number, full_name, ref):
                    return dict(parent_fixture,number=number,head=dict(parent_fixture["head"],ref=ref,repo=dict(full_name=full_name)))
                body=json.dumps([parent_fixture,source(61,"example/another","topic/nav&#"),
                                 source(62,"Example/Testing","topic/Nav&#"),source(63,"Example/Testing","topic/nav&#")]).encode()
            elif request[0].startswith(b"GET /repos/studio/parent/pulls?"):
                body=json.dumps([parent_fixture]).encode()
            elif request[0].startswith(b"GET /repos/example/testing/pulls?"):
                assert request[0].split()[1].endswith(b"?state=open&sort=updated&direction=desc&per_page=30&page=1")
                body=json.dumps([pull_fixture]).encode()
            elif request[0].startswith(b"GET /repos/example/testing/pulls/4"):
                number=int(request[0].split()[1].split(b"/")[-1])
                result=dict(pull_fixture, number=number)
                if number==43:
                    result["head"]=dict(result["head"], sha="b"*40)
                if number==44:
                    result["state"]="closed"
                body=json.dumps(result).encode()
            elif request[0].startswith(b"GET /repos/example/testing/pulls/8/files?"):
                body=b'[{"filename":"one.cpp","patch":"@@ -1 +1 @@\\n-old\\n+test"}]'
            elif request[0].startswith((b"POST /repos/example/testing/pulls/8/comments ",
                                        b"POST /repos/example/testing/actions/workflows/8/dispatches ",
                                        b"PUT /repos/example/testing/contents/a%20b.txt ")):
                length=next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                data=json.loads(exact(tls,length))
                if b"/comments " in request[0]:
                    assert data==dict(path="one.cpp",side="RIGHT",line=1,commit_id="a"*40,body="review")
                    body=b'{"id":123}'
                elif b"/dispatches " in request[0]:
                    assert data==dict(ref="dev/test",inputs=dict(mode="test"))
                    status,body=b"204 No Content",b""
                else:
                    assert data["message"]=="fixture" and data["branch"]=="dev/test"
                    assert base64.b64decode(data["content"])==b"  hi\n"
                    if "sha" in data:
                        assert data["sha"]=="a"*40
                        status,body=b"409 Conflict",b"{}"
                    else:
                        body=json.dumps(dict(commit=dict(sha="b"*40))).encode()
            elif request[0].startswith(b"GET /repos/example/testing/pulls/8 "):
                body=json.dumps({"state":"open","head":{"sha":"a"*40}}).encode()
            elif request[0].startswith(b"PUT /repos/example/testing/pulls/8/merge "):
                length=next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                assert json.loads(exact(tls,length))=={"sha":"a"*40}
                body=b'{"merged":true}'
            elif request[0].startswith(b"POST /repos/example/testing/issues "):
                length = next(int(x.split(b":")[1]) for x in request if x.lower().startswith(b"content-length:"))
                assert json.loads(exact(tls,length)) == {"title":"Fixture","body":"UI test"}
                body = b'{"html_url":"fixture"}'
            else:
                assert request[0].startswith(b"GET /user ")
                body = json.dumps(dict(id=i, login=f"user{i}")).encode()
            if target == b"api.github.com" and b"/rate_limit " not in request[0]: assert f"Authorization: Bearer test{i}".encode() in request
            tls.sendall(b"HTTP/1.1 "+status+b"\r\n"+extra+b"Content-Type: application/json\r\nConnection: close\r\nContent-Length: "
                        + str(len(body)).encode() + b"\r\n\r\n" + body)
            self.server.count += 1

with tempfile.TemporaryDirectory() as tmp:
    crt, key = tmp+"/test.crt", tmp+"/test.key"
    subprocess.run(["openssl", "req", "-newkey", "rsa:2048", "-nodes", "-x509", "-days", "1",
                    "-subj", "/CN=api.github.com", "-addext", "subjectAltName=DNS:api.github.com,DNS:github.com,DNS:login.example.test,DNS:fixture.blob.core.windows.net,DNS:release-assets.githubusercontent.com",
                    "-keyout", key, "-out", crt], check=True, stderr=subprocess.DEVNULL)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(crt, key)
    servers = [socketserver.TCPServer(("127.0.0.1", 0), Proxy) for _ in range(2)]
    for i, server in enumerate(servers, 1):
        server.account, server.count, server.exchanges, server.pull_checks = i, 0, 0, 0
        server.reruns, server.run_reads = [], 0
        threading.Thread(target=server.serve_forever, daemon=True).start()
    subprocess.run([sys.argv[1], *(str(s.server_address[1]) for s in servers), crt],
                   env=dict(os.environ, NO_PROXY="*", no_proxy="*"), check=True, timeout=35)
    for server in servers:
        server.git_count = 0
        # One initial inspection, four stale plans and five full preflights.
        assert server.pull_checks == 10 and server.run_reads == 5, (server.account, server.pull_checks, server.run_reads)
        assert server.reruns == ["jobs/162396878586/rerun", "runs/52493376973/rerun-failed-jobs",
                                 "runs/52493376973/rerun", "runs/52493376973/rerun"]
        expected=51 + server.exchanges + server.pull_checks + 9 + 2*server.run_reads + len(server.reruns)
        assert server.count == expected, (server.account, server.count, expected)
        if os.environ.get("MYGH_EXCHANGE_ORIGIN"): assert server.exchanges == (1 if server.account==1 else 0)

    def git(*args, cwd=tmp):
        return subprocess.check_output(["git", *args], cwd=cwd)

    published={}
    git("init", "-b", "main", "seed")
    with open(tmp+"/seed/test.txt", "w") as initial:
        initial.write("original\n")
    git("add", ".", cwd=tmp+"/seed")
    git("-c", "user.name=Fixture", "-c", "user.email=test@example.invalid", "commit", "-m", "initial", cwd=tmp+"/seed")
    git("clone", "--bare", "seed", "example/testing.git")
    with open(tmp+"/seed/test.txt", "w") as updated:
        updated.write("pull request\n")
    git("-c", "user.name=Fixture", "-c", "user.email=test@example.invalid", "commit", "-am", "Review", cwd=tmp+"/seed")
    pull_sha=git("rev-parse", "HEAD", cwd=tmp+"/seed").decode().strip()
    for number in (42,43,44):
        git("push", "../example/testing.git", f"HEAD:refs/pull/{number}/head", cwd=tmp+"/seed")
    pull_fixture=dict(number=42,state="open",user=dict(login="fork-owner"),title="Review a fork",draft=True,
                      created_at="2026-12-28T09:00:00Z",body=None,base=dict(ref="main"),
                      head=dict(sha=pull_sha,ref="change",label="fork-owner:change",repo=None))
    git("clone","--bare","seed","studio/parent.git")
    git("clone","seed","upstream-seed")
    with open(tmp+"/upstream-seed/test.txt","w") as updated:
        updated.write("upstream pull request\n")
    git("-c","user.name=Fixture","-c","user.email=test@example.invalid","commit","-am","Parent review",cwd=tmp+"/upstream-seed")
    parent_sha=git("rev-parse","HEAD",cwd=tmp+"/upstream-seed").decode().strip()
    git("push","../studio/parent.git","HEAD:refs/pull/42/head",cwd=tmp+"/upstream-seed")
    parent_fixture=dict(pull_fixture,head=dict(pull_fixture["head"],sha=parent_sha))
    hook = tmp+"/example/testing.git/hooks/update"
    with open(hook, "w") as script:
        script.write('#!/bin/sh\n[ "$1" != "refs/heads/protected" ] && [ "$1" != "refs/tags/protected" ]\n')
    os.chmod(hook, 0o700)
    for name in ("publish1","publish2","denied","existing","pushonly","ssh-origin","race"):
        git("clone","seed",name)
        git("remote","remove","origin",cwd=tmp+"/"+name)
    git("config","remote.origin.pushurl","https://github.com/example/other.git",cwd=tmp+"/pushonly")
    git("config","remote.origin.url","git@github.com:example/other.git",cwd=tmp+"/ssh-origin")
    subprocess.run([sys.argv[2], *(str(s.server_address[1]) for s in servers), crt, tmp],
                   env=dict(os.environ, NO_PROXY="*", no_proxy="*"), check=True, timeout=45)
    for server in servers:
        server.shutdown()
        assert server.git_count >= 4
    assert set(published)=={"user1/demo","org2/demo","user1/denied","user1/wrong","user1/changed","user1/existing","user1/race"}
    for i,owner in enumerate(("user1","org2"),1):
        path=tmp+f"/publish{i}"
        assert git("rev-parse","@{upstream}",cwd=path)==git("rev-parse","main",cwd=tmp+"/"+owner+"/demo.git")
        assert git("remote","get-url","origin",cwd=path).strip()==f"https://github.com/{owner}/demo.git".encode()
        assert git("ls-tree","--name-only","main",cwd=tmp+"/"+owner+"/demo.git")==b"test.txt\n"
    assert git("rev-parse","main",cwd=tmp+"/user1/existing.git").decode().strip()==pull_sha
    assert not git("branch","--list",cwd=tmp+"/user1/denied.git")
    assert git("remote","get-url","origin",cwd=tmp+"/race").strip()==b"https://github.com/example/intervening.git"
    for folder in ("alice", "bob", "publish1", "publish2", "denied", "existing"):
        with open(tmp+"/"+folder+"/.git/config") as config:
            contents = config.read()
            assert "test1" not in contents and "test2" not in contents and "127.0.0.1" not in contents
    for folder in ("alice","bob"):
        checkout=tmp+"/"+folder
        assert git("rev-parse", "refs/heads/pr-42", cwd=checkout).decode().strip()==pull_sha
        assert git("show", "pr-42:test.txt", cwd=checkout)==b"pull request\n"
        assert git("for-each-ref", "--format=%(refname)", "refs/mygithub", cwd=checkout).splitlines()==[
            b"refs/mygithub/parents/101-202/heads/main",b"refs/mygithub/pulls/42",b"refs/mygithub/pulls/parents/101-202/42"]
        assert git("rev-parse","refs/mygithub/parents/101-202/heads/main",cwd=checkout).decode().strip()==pull_sha
        assert git("rev-parse","refs/heads/from-parent",cwd=checkout).decode().strip()==pull_sha
        assert git("for-each-ref","--format=%(upstream)","refs/heads/from-parent",cwd=checkout).strip()==b""
        assert git("rev-parse","refs/mygithub/pulls/42",cwd=checkout).decode().strip()==pull_sha
        assert git("rev-parse","refs/mygithub/pulls/parents/101-202/42",cwd=checkout).decode().strip()==parent_sha
        assert git("show","upstream-pr-42:test.txt",cwd=checkout)==b"upstream pull request\n"
        for source,branch,tip,body in (("origin","from-parent",pull_sha,b"pull request\n"),
                                       ("parent","tree-upstream-42",parent_sha,b"upstream pull request\n")):
            tree=checkout+"-"+source+"-42"
            assert git("rev-parse","HEAD",cwd=tree).decode().strip()==tip
            assert git("branch","--show-current",cwd=tree).decode().strip()==branch
            assert git("show",":test.txt",cwd=tree)==body
            assert not git("status","--porcelain",cwd=tree)
            assert git("remote",cwd=tree).strip()==b"origin"
            assert not git("for-each-ref","--format=%(upstream)","refs/heads/"+branch,cwd=tree).strip()
        for branch,base in (("origin-picked",pull_sha),("parent-picked",parent_sha)):
            assert git("rev-parse",branch+"^",cwd=checkout).decode().strip()==base
            assert git("diff","--name-only",base,branch,cwd=checkout)==b"extra.txt\n"
            assert git("show",branch+":extra.txt",cwd=checkout)==b"extra\n"
            assert git("log","-1","--format=%an|%cn",branch,cwd=checkout)==b"Alice|Reviewer\n"
            assert not git("branch","--list",branch,cwd=tmp+"/example/testing.git")
        assert git("remote", cwd=checkout).strip()==b"origin"
    assert git("show", "main:test.txt", cwd=tmp+"/example/testing.git") == b"second\n"
    assert git("rev-parse", "feature/topic", cwd=tmp+"/example/testing.git") == git("rev-parse", "HEAD", cwd=tmp+"/alice")
    remote = tmp+"/example/testing.git"
    assert not git("branch", "--list", "work/*", "missing", cwd=remote)
    assert git("show", "feature/topic:test.txt", cwd=remote) == b"from bob\n"
    for folder in ("alice", "bob"):
        path = tmp+"/"+folder
        assert git("branch", "--show-current", cwd=path).strip() == ("work/"+folder).encode()
        assert git("rev-parse", "--abbrev-ref", "@{upstream}", cwd=path).strip() == b"origin/feature/topic"
        assert git("rev-parse", "HEAD", cwd=path) == git("rev-parse", "feature/topic", cwd=remote)
        assert git("rev-parse", "feature/topic", cwd=path) == git("rev-parse", "main", cwd=remote)
        assert not git("status", "--porcelain", cwd=path)
    assert not git("branch", "--list", "protected", cwd=tmp+"/example/testing.git")
    assert git("show", "refs/tags/release/v1:test.txt", cwd=tmp+"/example/testing.git") == b"first\n"
    release = "refs/tags/release/v1"
    assert git("cat-file", "-t", release, cwd=tmp+"/example/testing.git").strip() == b"tag"
    assert git("rev-parse", release, cwd=tmp+"/example/testing.git") == git("rev-parse", release, cwd=tmp+"/alice")
    assert git("cat-file", "tag", release, cwd=tmp+"/example/testing.git").rstrip().endswith(b"First stable release")
    assert git("cat-file", "-t", "refs/tags/old-tip", cwd=tmp+"/example/testing.git").strip() == b"commit"
    assert git("show", "refs/tags/old-tip:test.txt", cwd=tmp+"/example/testing.git") == b"original\n"
    assert not git("tag", "--list", "protected", cwd=tmp+"/example/testing.git")
    for folder in ("alice", "bob"):
        assert git("config", "branch.feature/topic.remote", cwd=tmp+"/"+folder).strip() == b"origin"
        assert git("config", "branch.feature/topic.merge", cwd=tmp+"/"+folder).strip() == b"refs/heads/feature/topic"
