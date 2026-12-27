"""Serves the real page from the real clock code on a PC: python3 page_server.py, then open http://localhost:8080.
Wi-Fi, the place search and the weather are pretend; everything else is the code that runs on the board."""
import ctypes, os, re, subprocess, sys, tempfile, threading, time, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
HERE = os.path.dirname(os.path.abspath(__file__))
LIB = os.path.join(tempfile.mkdtemp(), "libclock.so")
subprocess.run([os.path.join(HERE, "build_sim.sh"), LIB], check=True)
L = ctypes.CDLL(LIB)
L.sim_draw.argtypes = [ctypes.c_int64] * 2; L.sim_begin.argtypes = [ctypes.c_int64]; L.sim_reply.restype = ctypes.c_char_p
L.sim_weather.argtypes = [ctypes.c_float] * 4 + [ctypes.c_int] * 2 + [ctypes.c_int64]
page = open(os.path.join(HERE, "..", "MatrixClock", "page.h")).read()
def array(name): return bytes(map(int, re.search(name + r"\[\] PROGMEM = \{(.*?)\};", page, re.S)[1].replace("\n", "").strip(" ,").split(",")))
HTML, FONT = array("PAGE_HTML"), array("PAGE_FONT")
lock, start = threading.Lock(), time.time()
ms = lambda: int((time.time() - start) * 1000)
home = {"known": "--fresh" not in sys.argv, "online_at": None}
PLACES = b'{"results":[{"id":1,"name":"Kathmandu","latitude":27.70169,"longitude":85.3206,"country":"Nepal","admin1":"Bagmati Province","timezone":"Asia/Kathmandu"},{"id":2,"name":"Montr\xc3\xa9al","latitude":45.50884,"longitude":-73.58781,"country":"Canada","admin1":"Quebec","timezone":"America/Toronto"}]}'

def run():
    L.sim_begin(0)
    if home["known"]: L.sim_net(1, b"Maple House", b""); home["online_at"] = 3
    shift = 0
    while True:
        with lock:
            now = time.time() - start
            if L.sim_wants(0): home["online_at"] = now + 3
            if home["online_at"] and now > home["online_at"]:
                L.sim_net(2, b"", b"192.168.1.40"); home["online_at"] = None; shift = 1
            if L.sim_wants(3): shift = 1
            if shift == 1: L.sim_weather(-12.4, -18.2, -8, -15, 71, 0, int(time.time())); shift = 2
            u = L.sim_wants(5)
            if u == 1: threading.Timer(1.0, lambda: L.sim_update(0, 0, 12, b"")).start()
            if u == 2:
                for i in range(11): threading.Timer(0.5 + i * 0.3, lambda p=i * 10: L.sim_update(2 if p < 100 else 3, p, 12, b"")).start()
                threading.Timer(5.5, lambda: L.sim_update(0, 0, 0, b"x")).start()
            if L.sim_wants(4) >= 0: threading.Timer(0.5, lambda: L.sim_sound(int(os.environ.get("SOUND", "0")))).start()
            if L.sim_wants(1): threading.Timer(1.5, lambda: L.sim_networks("Maple House\nGuest café\nTELUS2841\n<b>Neighbour & co</b>".encode())).start()
            if L.sim_wants(2): threading.Timer(1.2, lambda: L.sim_places(PLACES)).start()
            L.sim_draw(ms(), int(time.time()) if shift else 0)
        time.sleep(0.033)

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, status, kind, body, **headers):
        self.send_response(status); self.send_header("Content-Type", kind); self.send_header("Content-Length", str(len(body)))
        for k, v in headers.items(): self.send_header(k.replace("_", "-"), v)
        self.end_headers(); self.wfile.write(body)
    def api(self, post, fields):
        with lock:
            packed = b"\2".join(k.encode() + b"\1" + v.encode() for k, v in fields)
            status = L.sim_api(post, self.path.split("?")[0].encode(), packed, self.headers.get("X-Clock") == "1")
            body = L.sim_reply()
        self.send(status, "application/json", body)
    def do_GET(self):
        if self.path.startswith("/api/"): self.api(0, [])
        elif self.path == "/": self.send(200, "text/html; charset=utf-8", HTML, Content_Encoding="gzip")
        elif self.path == "/font.woff2": self.send(200, "font/woff2", FONT)
        else: self.send(302, "text/plain", b"", Location="/")
    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        if self.path.startswith("/api/firmware"):              # pretend: takes anything that starts like a program
            ok = b"\r\n\r\n\xe9" in body
            return self.send(200 if ok else 400, "application/json", b"{}" if ok else b'{"error":"That isn\'t MatrixClock.bin."}')
        body = body.decode()
        self.api(1, urllib.parse.parse_qsl(body, keep_blank_values=True))

threading.Thread(target=run, daemon=True).start()
print("http://localhost:8080")
ThreadingHTTPServer(("127.0.0.1", 8080), Handler).serve_forever()
