"""Stand-in for a Logos Storage node and for Geofabrik, on one local port.

usage: server.py <map.osm.pbf> <registry.json to write>   (prints the port)
  switzerland  registered and stored        denmark  registered, not stored
  austria      only on Geofabrik            belgium  checksum doesn't match
  poland       nowhere
"""
import hashlib, http.server, json, sys

data = open(sys.argv[1], "rb").read()
md5 = hashlib.md5(data).hexdigest()
json.dump({
    "switzerland": {"cid": "zStored", "checksum": md5, "version": 20261222},
    "denmark": {"cid": "zGone", "checksum": "0" * 32, "version": 20261201},
}, open(sys.argv[2], "w"))


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass

    def reply(self, code, body=b""):
        self.send_response(code)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Last-Modified", "Tue, 22 Dec 2026 02:00:00 GMT")
        self.end_headers()
        if self.command != "HEAD": self.wfile.write(body)

    def do_GET(self):
        p = self.path
        if p.startswith("/api/storage/v1/data"):
            return self.reply(200, data) if "/zStored" in p else self.reply(200, b'{"content":[]}') if p.split("?")[0].endswith("/data") else self.reply(404)
        if "austria" in p and "/moved/" not in p:  # Geofabrik redirects some regions
            self.send_response(301)
            self.send_header("Location", "/moved" + p)
            self.send_header("Content-Length", "0")
            return self.end_headers()
        if "poland" in p: return self.reply(404)
        if p.endswith(".md5"): return self.reply(200, (("f" * 32 if "belgium" in p else md5) + "  x.osm.pbf\n").encode())
        if p.endswith(".osm.pbf"): return self.reply(200, data)
        self.reply(404)
    do_HEAD = do_GET


s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
print(s.server_port, flush=True)
s.serve_forever()
