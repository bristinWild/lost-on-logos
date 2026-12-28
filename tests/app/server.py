"""Stand-in for a Logos Storage node and for Geofabrik, on one local port.

usage: server.py <map.osm.pbf> <registry.json to write> <photo lists folder>   (prints the port)
  switzerland  registered and stored        denmark  registered, not stored
  austria      only on Geofabrik            belgium  checksum doesn't match
  poland       the map site answers, but has no such file
  norway       the map site hangs up without an answer
"""
import hashlib, http.server, json, os, sys

data = open(sys.argv[1], "rb").read()
md5 = hashlib.md5(data).hexdigest()
json.dump({
    "switzerland": {"cid": "zStored", "checksum": md5, "version": 20261222},
    "denmark": {"cid": "zGone", "checksum": "0" * 32, "version": 20261201},
}, open(sys.argv[2], "w"))



def panorama():
    """A test photo: N, E, S, W and a grid, 4096 x 2048."""
    from io import BytesIO
    from PIL import Image, ImageDraw, ImageFont
    im = Image.new("RGB", (4096, 2048), "#9cc4e4")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 1024, 4096, 2048), fill="#8a8a80")
    for i in range(24):
        d.line((i * 4096 / 24, 0, i * 4096 / 24, 2048), fill="#ffffff", width=3)
    for i in range(12):
        d.line((0, i * 2048 / 12, 4096, i * 2048 / 12), fill="#ffffff", width=3)
    f = ImageFont.load_default(220)
    for name, x in (("MIDDLE", 2048), ("RIGHT", 3072), ("BACK", 4070), ("BACK", -26), ("LEFT", 1024)):
        d.rectangle((x - 300, 700, x + 300, 1200), fill="#c05030")
        d.text((x, 950), name, font=f if len(name) < 6 else ImageFont.load_default(150), fill="#ffffff", anchor="mm")
    exif = im.getexif()
    exif[0x010E] = "SECRETPLACE"
    out = BytesIO()
    im.save(out, "JPEG", quality=88, exif=exif)
    return out.getvalue()


PANO = panorama()
os.makedirs(sys.argv[3], exist_ok=True)
photo = lambda i, kind="ok": {"id": f"00000000-0000-4000-8000-{i:012d}", "url": f"https://photos.example/pano/{kind}{i}.jpg", "lat": 43.73 + i / 2000,
                              "lon": 7.41 + i / 2000, "az": 90, "by": "Test Person", "licence": "CC-BY-SA-4.0", "from": "test", "day": "2025-05-01", "bytes": len(PANO)}
json.dump({"region": "switzerland", "photos": [photo(i) for i in range(7)] + [photo(7, "gone"), photo(8, "bad")]}, open(sys.argv[3] + "/switzerland.json", "w"))
json.dump({"region": "denmark", "photos": [photo(i, "gone") for i in range(6)]}, open(sys.argv[3] + "/denmark.json", "w"))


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
        if p.startswith("/pano/"):  # street photos: "gone" is taken down, "bad" is not a photo
            return self.reply(404) if "gone" in p else self.reply(200, b"not a photo") if "bad" in p else self.reply(200, PANO)
        if "zStall" in p:
            import time
            time.sleep(60)
            return self.reply(404)
        if p.startswith("/api/storage/v1/data"):
            return self.reply(200, data) if "/zStored" in p else self.reply(200, b'{"content":[]}') if p.split("?")[0].endswith("/data") else self.reply(404)
        if "austria" in p and "/moved/" not in p:  # Geofabrik redirects some regions
            self.send_response(301)
            self.send_header("Location", "/moved" + p)
            self.send_header("Content-Length", "0")
            return self.end_headers()
        if "poland" in p: return self.reply(404)
        if "norway" in p:
            self.close_connection = True
            return
        if p.endswith(".md5"): return self.reply(200, (("f" * 32 if "belgium" in p else md5) + "  x.osm.pbf\n").encode())
        if p.endswith(".osm.pbf"): return self.reply(200, data)
        self.reply(404)
    do_HEAD = do_GET


s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
print(s.server_port, flush=True)
s.serve_forever()
