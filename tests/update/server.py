"""An imitation of GitHub for test.cpp: server.py <folder> <port> <certificate> <case>"""
import hashlib, http.server, json, os, ssl, sys
folder, port, cert, case = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
data = open(os.path.join(folder, "good.bin"), "rb").read()
base = "https://localhost:%d" % port

def release():
    digest = "sha256:" + hashlib.sha256(data).hexdigest()
    asset = {"url": "x", "id": 2, "name": "elma-test.bin", "label": None,
             "uploader": {"login": "1ex0", "url": "x"}, "size": len(data), "digest": digest,
             "browser_download_url": base + "/download/v9.00/elma-test.bin"}
    other = dict(asset, name="elma-other.bin", digest="sha256:" + "0" * 64)
    r = {"tag_name": "v9.00", "name": "v9.00", "assets": [other, asset, other],
         "body": 'A "name": "elma-test.bin" in the text, "tag_name": "v0.01"'}
    if case == "same": r["tag_name"] = "v1.00"
    if case == "older": r["tag_name"] = "v0.99"
    if case == "nofile": r["assets"] = [other]
    if case == "nodigest": asset["digest"] = None
    if case == "badurl": asset["browser_download_url"] = "https://example.org/elma-test.bin"
    if case == "badtag": r["tag_name"] = "latest"
    return json.dumps(r, indent=2 if case == "spaces" else None).encode()

class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def reply(self, code, body, **headers):
        self.send_response(code)
        for k, v in headers.items(): self.send_header(k, v)
        if case == "chunked":
            self.send_header("Transfer-Encoding", "chunked"); self.end_headers()
            for i in range(0, len(body), 5000):
                part = body[i:i + 5000]
                self.wfile.write(b"%x\r\n" % len(part) + part + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
        else:
            self.send_header("Content-Length", str(len(body))); self.end_headers()
            self.wfile.write(body[:len(body) // 2] if case == "cut" and len(body) > 9000 else body)
        self.close_connection = True
    def do_GET(self):
        if self.path == "/latest":
            if case == "norelease": return self.reply(404, b"{}")
            if case == "busy": return self.reply(403, b"{}")
            return self.reply(200, release())
        if self.path.startswith("/download/"):
            to = "http://localhost/plain" if case == "http" else "/loop" if case == "loop" else base + "/storage"
            return self.reply(302, b"", Location=to)
        if self.path == "/loop": return self.reply(302, b"", Location="/loop")
        body = data
        if case == "tampered": body = data[:-1] + b"?"
        if case == "longer": body = data + b"more"
        self.reply(200, body)

s = http.server.ThreadingHTTPServer(("localhost", port), Handler)
c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
c.load_cert_chain(os.path.join(folder, cert + ".pem"), os.path.join(folder, "key.pem"))
s.socket = c.wrap_socket(s.socket, server_side=True)
s.serve_forever()
