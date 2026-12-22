#!/usr/bin/env python3
"""Print the console messages a DevTools page target has collected (and those arriving for a
few seconds), optionally only those containing a substring. Read-only; stdlib only.
Usage: cdp_console.py HOST PORT TARGET_ID [SUBSTRING [SECONDS]]"""
import base64, json, os, socket, struct, sys, time

host, port, target = sys.argv[1], int(sys.argv[2]), sys.argv[3]
needle = sys.argv[4] if len(sys.argv) > 4 else ""
seconds = float(sys.argv[5]) if len(sys.argv) > 5 else 3.0
s = socket.create_connection((host, port), timeout=10)
key = base64.b64encode(os.urandom(16)).decode()
s.sendall((f"GET /devtools/page/{target} HTTP/1.1\r\nHost: {host}:{port}\r\nUpgrade: websocket\r\n"
           f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n").encode())
buf = b""
while b"\r\n\r\n" not in buf:
    buf += s.recv(4096)
head, rest = buf.split(b"\r\n\r\n", 1)
if b" 101 " not in head.split(b"\r\n")[0]:
    sys.exit("handshake failed: " + head.split(b"\r\n")[0].decode())

def send(obj):
    data = json.dumps(obj).encode()
    mask = os.urandom(4)
    n = len(data)
    header = b"\x81" + (bytes([0x80 | n]) if n < 126 else b"\xfe" + struct.pack(">H", n))
    s.sendall(header + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

def frames(deadline):
    global rest
    s.settimeout(0.5)
    message = b""
    while time.time() < deadline:
        try:
            chunk = s.recv(65536)
            if not chunk:
                return
            rest += chunk
        except socket.timeout:
            pass
        while True:
            if len(rest) < 2: break
            b0, b1 = rest[0], rest[1]
            n, off = b1 & 0x7f, 2
            if n == 126:
                if len(rest) < 4: break
                n, off = struct.unpack(">H", rest[2:4])[0], 4
            elif n == 127:
                if len(rest) < 10: break
                n, off = struct.unpack(">Q", rest[2:10])[0], 10
            if len(rest) < off + n: break
            payload, rest = rest[off:off + n], rest[off + n:]
            if b0 & 0x0f in (0, 1, 2):
                message += payload
                if b0 & 0x80:
                    yield message.decode("utf-8", "replace")
                    message = b""

send({"id": 1, "method": "Console.enable"})
send({"id": 2, "method": "Runtime.enable"})
for text in frames(time.time() + seconds):
    msg = json.loads(text)
    line = None
    if msg.get("method") == "Console.messageAdded":
        line = msg["params"]["message"].get("text", "")
    elif msg.get("method") == "Runtime.consoleAPICalled":
        line = " ".join(str(a.get("value", a.get("description", ""))) for a in msg["params"].get("args", []))
    if line is not None and needle in line:
        print(line[:400])
