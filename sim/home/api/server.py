"""Loopback-only, stateless API. No paths, commands or persistent data from HTTP."""
from functools import lru_cache
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
from threading import BoundedSemaphore
from urllib.parse import urlsplit, parse_qs
import webbrowser

from sim.home import __version__, layout, retention, BUILD, SCHEMA, demo, apply, inspect, run, batch, pair_report, public_catalog, validate, reseed
from sim.home.core.engine import ASSUMPTIONS
from sim.home.core.state import require

WEB = Path(__file__).parents[1] / "web"
MIME = {"recovery.js": "text/javascript", "retention.js": "text/javascript", "visitors.js": "text/javascript", "story.js": "text/javascript", "collars.js": "text/javascript", "quests.js": "text/javascript", "trips.js": "text/javascript", "index.html": "text/html", "home.js": "text/javascript", "home.css": "text/css"}
MIME.update({"blueprint.js":"text/javascript", "blueprint.css":"text/css"})
LIMIT = 4*1024*1024
jobs = BoundedSemaphore(2)


def encode(data):
    return json.dumps(data, ensure_ascii=False, allow_nan=False, separators=(",", ":")).encode()


@lru_cache(maxsize=1)
def catalog_bytes():
    return encode(public_catalog())


def dispatch(op, payload):
    require(isinstance(payload, dict), "需要 JSON 对象")
    s = validate(payload["state"])
    for key in ("seed", "aux_seed"):
        if key in payload:
            require(type(payload[key]) is int, "种子须为整数")
    s = reseed(s, seed=payload.get("seed"), aux_seed=payload.get("aux_seed"))
    if op == "trip":
        from sim.home.household.trips import plan_trip
        return plan_trip(s,payload["day"],payload["members"],loot=payload.get("loot"),
                         adventures=payload.get("adventures"), chapters=payload.get("chapters"),victory=payload.get("victory",False),
                           failure=payload.get("failure"),casualties=payload.get("casualties"),
                           final_chapter=payload.get("final_chapter"))
    if op == "apply":
        return apply(s, payload["actions"])
    if op == "inspect":
        return inspect(s)
    if op == "blueprint":
        from sim.home.furniture.blueprint import blueprint
        return blueprint(s,example=payload.get("example",""),step=payload.get("step",0),
                         probe=payload.get("probe",""),reflow=payload.get("reflow",False),
                         optimized=payload.get("optimized",False))
    if op == "layout":
        return layout(s, payload["room"], payload.get("anchors"))
    if op == "retention":
        return retention(s, payload["candidates"], payload.get("exempt", 0))
    if op == "pair":
        return pair_report(s, payload["first"], payload["second"], study=payload.get("study"))
    n = payload.get("nights", 1)
    require(type(n) is int and n > 0, "晚数无效")
    if op == "batch":
        seeds = payload["seeds"]
        require(isinstance(seeds, list) and 0 < len(seeds) <= 512 and n*len(seeds) <= 2000,
                "网页批跑限 512 组，共 2000 个模拟夜")
        return batch(s, seeds, n, stream=payload.get("stream","main"))
    if op in ("run", "step"):
        detail = payload.get("detail", True)
        trace = payload.get("trace", False)
        require(n <= (7 if trace else 90 if detail else 365), "超出本机 HTTP 单批上限")
        return run(s, 1 if op == "step" else n, actions=payload.get("actions", []),
                   trace=trace, detail=detail, snapshots=payload.get("snapshots", False))
    raise ValueError("未知接口")


class Handler(BaseHTTPRequestHandler):
    def send(self, status, body, mime="application/json"):
        self.send_response(status)
        self.send_header("Content-Type", mime+"; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy", "default-src 'self'; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'; object-src 'none'")
        self.end_headers()
        self.wfile.write(body)

    def handle_request(self, post):
        url = urlsplit(self.path)
        port = self.server.server_port
        hosts = (f"127.0.0.1:{port}", f"localhost:{port}")
        try:
            require(self.headers.get("Host") in hosts and
                    self.headers.get("Origin") in (None, *("http://"+h for h in hosts)), "仅允许本机同源访问")
            key = url.path[1:] or "index.html"
            if not post and key in MIME:
                return self.send(200, (WEB/key).read_bytes(), MIME[key])
            if key == "favicon.ico":
                return self.send(204, b"", "image/x-icon")
            if not key.startswith("api/v1/"):
                return self.send(404, encode({"error": "接口不存在"}))
            op = key[7:]
            if not post:
                if op == "catalog":
                    return self.send(200, catalog_bytes())
                if op == "demo":
                    return self.send(200, encode(demo(int(parse_qs(url.query).get("seed", ["42"])[0]))))
                if op == "info":
                    return self.send(200, encode({"version": __version__, "build": BUILD, "schema": SCHEMA,
                                                  "assumptions": ASSUMPTIONS}))
                return self.send(404, encode({"error": "接口不存在"}))
            require(self.headers.get_content_type() == "application/json", "需要 application/json")
            size = int(self.headers.get("Content-Length", 0))
            require(0 < size <= LIMIT, "请求为空或超过 4 MiB")
            payload = json.loads(self.rfile.read(size))
            if not jobs.acquire(blocking=False):
                return self.send(429, encode({"error": "模拟任务繁忙，请稍后再试"}))
            try:
                answer = encode(dispatch(op, payload))
            finally:
                jobs.release()
            self.send(200, answer)
        except (ValueError, KeyError, FileNotFoundError, IndexError, TypeError, AttributeError, ArithmeticError,
                RecursionError, StopIteration) as exc:
            self.send(400, encode({"error": str(exc) or "输入无效"}))

    def do_GET(self):
        self.handle_request(False)

    def do_POST(self):
        self.handle_request(True)


def serve(port, launch):
    if launch:
        from http.client import HTTPConnection
        existing = HTTPConnection("127.0.0.1", port, timeout=2)
        try:
            existing.request("GET", "/api/v1/info")
            banner = json.loads(existing.getresponse().read(32768))
            if banner.get("schema") == SCHEMA and banner.get("build") == BUILD:
                webbrowser.open(f"http://127.0.0.1:{port}/")
                return
        except (OSError, ValueError):
            pass
        finally:
            existing.close()
    catalog_bytes()
    with ThreadingHTTPServer(("127.0.0.1", port), Handler) as server:
        url = f"http://127.0.0.1:{server.server_port}/"
        print(url, flush=True)
        if launch:
            webbrowser.open(url)
        server.serve_forever()
