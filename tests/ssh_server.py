"""Local Git advertisement and two fixed loopback proxy fixtures. No external traffic."""
import asyncio
import sys
from pathlib import Path
import asyncssh

key = asyncssh.read_public_key(sys.argv[2] + ".pub")
issuer = asyncssh.read_public_key(Path(sys.argv[2]).parent / "issuer.pub")
auth = []
requests = []

class Server(asyncssh.SSHServer):
    def begin_auth(self, username):
        assert username == "git"
        auth.append(username)
        print("fixture: SSH authentication", len(auth), flush=True)
        return True

    def public_key_auth_supported(self):
        return True

    def validate_public_key(self, username, offered):
        print("fixture: public key", flush=True)
        return len(auth) == 2 and offered == key

    def validate_ca_key(self, username, offered):
        print("fixture: user certificate", flush=True)
        return len(auth) == 1 and offered == issuer

async def advertise(process):
    assert process.command == "git-upload-pack 'example/repo.git'"
    requests.append(process.command)
    for oid, name in (("a","HEAD\0multi_ack"), ("a","refs/heads/main"),
                      ("b","refs/heads/dev"), ("c","refs/tags/v1")):
        line = (oid*40 + " " + name + "\n").encode()
        process.stdout.write(f"{len(line)+4:04x}".encode() + line)
    process.stdout.write(b"0000")
    await process.stdin.read(4)
    process.exit(0)

async def relay(reader, writer):
    try:
        while data := await reader.read(16384):
            writer.write(data)
            await writer.drain()
    except ConnectionError:
        pass
    finally:
        writer.close()

async def proxy(reader, writer, port, socks):
    if socks:
        version, count = await reader.readexactly(2)
        assert version == 5 and count > 0
        methods = await reader.readexactly(count)
        assert 0 in methods
        writer.write(b"\x05\x00")
        target = b"\x05\x01\x00\x03\x0essh.github.com\x01\xbb"
        assert await reader.readexactly(len(target)) == target
        writer.write(b"\x05\x00\x00\x01\x7f\x00\x00\x01\x01\xbb")
    else:
        headers = await reader.readuntil(b"\r\n\r\n")
        assert headers.startswith(b"CONNECT ssh.github.com:443 HTTP/1.1\r\n")
        assert b"Bearer" not in headers
        writer.write(b"HTTP/1.1 200 OK\r\n\r\n")
    upstream, output = await asyncio.open_connection("127.0.0.1", port)
    await asyncio.gather(relay(reader,output),relay(upstream,writer))

async def main():
    host = asyncssh.generate_private_key("ssh-ed25519")
    async with asyncssh.listen("127.0.0.1", 0, server_factory=Server, server_host_keys=[host],
                               process_factory=advertise, encoding=None) as server:
        proxies = [await asyncio.start_server(
            lambda r,w,s=socks: proxy(r,w,server.sockets[0].getsockname()[1],s),"127.0.0.1",0)
            for socks in (False,True)]
        ports = [str(p.sockets[0].getsockname()[1]) for p in proxies]
        child = await asyncio.create_subprocess_exec(*sys.argv[1:], *ports, host.get_fingerprint())
        try:
            assert await asyncio.wait_for(child.wait(),45) == 0
            assert len(requests) == len(auth) == 2
        finally:
            if child.returncode is None:
                child.kill()
            for p in proxies:
                p.close()

asyncio.run(main())
