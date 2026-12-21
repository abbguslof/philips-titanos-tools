#!/usr/bin/env python3
"""Evaluate one expression in a DevTools page target and print the result (stdlib only).
Usage: cdp_eval.py HOST PORT TARGET_ID EXPRESSION"""
import base64, json, os, socket, struct, sys

host, port, target, expression = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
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
    header = b"\x81" + (bytes([0x80 | n]) if n < 126 else b"\xfe" + struct.pack(">H", n) if n < 65536 else b"\xff" + struct.pack(">Q", n))
    s.sendall(header + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

def need(n):
    global rest
    while len(rest) < n:
        chunk = s.recv(65536)
        if not chunk:
            sys.exit("connection closed")
        rest += chunk
    out, rest = rest[:n], rest[n:]
    return out

def recv():
    message = b""
    while True:
        b0, b1 = need(2)
        n = b1 & 0x7f
        if n == 126: n = struct.unpack(">H", need(2))[0]
        elif n == 127: n = struct.unpack(">Q", need(8))[0]
        payload = need(n)
        if b0 & 0x0f in (0, 1, 2):
            message += payload
            if b0 & 0x80:
                return message.decode("utf-8", "replace")

send({"id": 1, "method": "Runtime.evaluate", "params": {"expression": expression, "returnByValue": True}})
while True:
    msg = json.loads(recv())
    if msg.get("id") == 1:
        result = msg.get("result", {}).get("result", {})
        print(result.get("value") if "value" in result else json.dumps(msg)[:2000])
        break
