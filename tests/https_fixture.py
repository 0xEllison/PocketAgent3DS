#!/usr/bin/env python3
"""Offline HTTPS contract tests; uses temporary fixture-only credentials/CA.
Does not call any commercial API or print Authorization headers.
"""
import http.server
import json
import os
from pathlib import Path
import secrets
import ssl
import subprocess
import sys
import tempfile
import threading
import time

driver = str(Path(sys.argv[1]).resolve())
token = secrets.token_hex(24)
requests = []
failures = []
class Handler(http.server.BaseHTTPRequestHandler):
    def setup(self):
        if getattr(self.server, "slow_tls", False):
            time.sleep(18)
            self.request.do_handshake()
        super().setup()
    def log_message(self, *_): pass
    def do_POST(self):
        requests.append(self.path)
        data = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if self.headers.get("Authorization") != "Bearer " + token: failures.append("authorization")
        if data.get("stream") is not False or data.get("model") != "fixture-model": failures.append("protocol")
        if [m["content"] for m in data.get("messages", [])] != ["上一问", "上一答", "请用中文回答：你好"]: failures.append("context")
        if self.path=="/delayed": time.sleep(23)
        if self.path in ("/slow", "/cancel"): time.sleep(12)
        code = int(self.path[1:]) if self.path[1:].isdigit() else 200
        if self.path == "/redirect": code = 302
        if self.path == "/badjson": body = b"<html>invalid</html>"
        elif self.path == "/oversize": body = b"x" * 140000
        elif code >= 400: body = json.dumps({"error": {"message": token}}).encode()
        else: body = json.dumps({"choices": [{"message": {"content": "你好，掌机！"}}]}).encode()
        try:
            self.send_response(code)
            if code == 302: self.send_header("Location", "/should-not-follow")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.end_headers()
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError, ssl.SSLError): pass

with tempfile.TemporaryDirectory(prefix="pocketagent-tls-") as tmp:
    d = Path(tmp)
    def cert(name):
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost", "-keyout", str(d/(name+".key")), "-out", str(d/(name+".pem"))], check=True, capture_output=True)
    cert("trusted");cert("untrusted")
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(d/"trusted.pem", d/"trusted.key")
    server.socket = ctx.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"https://localhost:{server.server_port}"
    env = dict(os.environ, POCKET_TEST_TOKEN=token)
    def run(path, ca="trusted", host=base):
        start = time.monotonic()
        result = subprocess.run([driver, host+path, str(d/(ca+".pem")), {"/slow":"timeout","/cancel":"cancel","/delayed":"delayed","/slow-tls":"slow-tls"}.get(path,"normal")], env=env, capture_output=True, text=True, timeout=50, check=True)
        assert token not in result.stdout + result.stderr
        return tuple(map(int, result.stdout.split())), time.monotonic()-start
    result, _ = run("/ok");assert result == (1,200,0,1), result
    print("PASS HTTPS + Unicode escapes + multi-turn request + Bearer header")
    for code in (400,401,403,404,429,500):
        result,_=run(f"/{code}");assert result[:3]==(0,code,0), result
    print("PASS HTTP 400/401/403/404/429/500 + no raw server-error disclosure")
    result,_=run("/redirect");assert result[:3]==(0,302,0) and "/should-not-follow" not in requests
    print("PASS redirects refused")
    result,_=run("/badjson");assert result[:3]==(0,200,0), result
    result,_=run("/oversize");assert result[0]==0 and result[2]!=0, result
    print("PASS malformed JSON + response size cap")
    result,_=run("/ok",ca="untrusted");assert result[0]==0 and result[2]==60, result
    result,_=run("/ok",host=f"https://127.0.0.1:{server.server_port}");assert result[0]==0 and result[2]==60, result
    print("PASS untrusted CA + hostname mismatch rejected")
    result,elapsed=run("/cancel");assert result[0]==0 and result[2]!=0 and elapsed<5, (result,elapsed)
    print("PASS active request cancellation")
    result,elapsed=run("/slow");assert result[0]==0 and result[2]==28 and 9<=elapsed<15, (result,elapsed)
    print("PASS 10-second total timeout")
    result,elapsed=run("/delayed");assert result==(1,200,0,1) and elapsed>=23
    print("PASS non-streaming response after 23 seconds of silence")
    slow = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    slow.slow_tls = True
    slow.socket = ctx.wrap_socket(slow.socket, server_side=True, do_handshake_on_connect=False)
    threading.Thread(target=slow.serve_forever, daemon=True).start()
    result,elapsed=run("/slow-tls", host=f"https://localhost:{slow.server_port}")
    assert result==(1,200,0,1) and 18<=elapsed<45, (result,elapsed)
    slow.shutdown()
    print("PASS verified HTTPS POST after an 18-second TLS handshake delay")
    assert not failures, failures
    server.shutdown()
print("HTTPS fixture: all checks passed (host libcurl; not 3DS TLS execution)")
