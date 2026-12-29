"""Shared local HTTP CONNECT and SOCKS5 handshakes for LFS CI fixtures."""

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


def tunnel(s, mode):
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
    return target
