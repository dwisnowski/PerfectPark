#!/usr/bin/env python3
"""Serve the PerfectPark dashboard with a fake /api/status for local demos.

Works on Windows and macOS. From the repo root:

  python scripts/mock-status-server.py
  python3 scripts/mock-status-server.py

Then open http://127.0.0.1:8080/
"""

from __future__ import annotations

import argparse
import json
import time
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB_DIR = ROOT / "web"

SAMPLE_SPOTS = [
    {
        "id": 1,
        "label": "Spot 1",
        "state": "parked",
        "occupied": True,
        "valid": True,
        "distance_cm": 94.2,
        "distance_ft": 3.1,
    },
    {
        "id": 2,
        "label": "Spot 2",
        "state": "approaching",
        "occupied": True,
        "valid": True,
        "distance_cm": 152.4,
        "distance_ft": 5.0,
    },
    {
        "id": 3,
        "label": "Spot 3",
        "state": "empty",
        "occupied": False,
        "valid": True,
        "distance_cm": 400.0,
        "distance_ft": 13.1,
    },
]


class Handler(SimpleHTTPRequestHandler):
    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path == "/api/status":
            now = int(time.time() * 1000)
            payload = {
                "device": "PerfectPark",
                "version": "1.0.0-mock",
                "spot_count": len(SAMPLE_SPOTS),
                "detect_ft": 7.0,
                "park_target_ft": 3.0,
                "spots": [{**spot, "updated_at": now} for spot in SAMPLE_SPOTS],
            }
            body = json.dumps(payload).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if path.startswith("/api/"):
            self.send_error(404, "Mock server only implements GET /api/status")
            return

        super().do_GET()

    def log_message(self, fmt: str, *args):
        print("[%s] %s" % (self.log_date_time_string(), fmt % args))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8080)
    args = parser.parse_args()

    if not WEB_DIR.is_dir():
        raise SystemExit(f"Missing dashboard folder: {WEB_DIR}")

    handler = partial(Handler, directory=str(WEB_DIR))
    server = ThreadingHTTPServer((args.host, args.port), handler)
    print(f"Serving PerfectPark dashboard from {WEB_DIR}")
    print(f"Open http://{args.host}:{args.port}/")
    print("Press Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")


if __name__ == "__main__":
    main()
