#!/usr/bin/env python3
"""A stand-in for gowithme.club's ingest API, for testing sleepless's sync
without touching the real site.

    python3 tools/gowithme_mock.py [port]          (default 8099)

Desktop preview: SL_GWM_HOST=127.0.0.1 SL_GWM_PORT=8099.
On a PS4: put "host = <this computer's IP>" and "port = 8099" in
/data/sleepless/gowithme.cfg.

Pairing is accepted on the second poll. Every request is printed, with the
Authorization header shortened.
"""
import json
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer

KEY = "mock-secret-123"
polls = 0
PLATFORMS = {"ps4-cfw", "ps5-cfw", "ps3"}


class H(BaseHTTPRequestHandler):
    def _send(self, code, obj):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        global polls
        n = int(self.headers.get("Content-Length", 0))
        raw = self.rfile.read(n)
        try:
            body = json.loads(raw or b"{}")
        except ValueError:
            print("BAD JSON", raw[:200])
            return self._send(400, {"error": "bad json"})
        auth = self.headers.get("Authorization", "")
        print(f"{self.path}  ua={self.headers.get('User-Agent')}  auth={'yes' if auth else 'no'}")
        print("   ", json.dumps(body)[:600])
        if self.path == "/ingest/v1/pair":
            if body.get("platform") not in PLATFORMS:
                return self._send(400, {"error": "unknown platform"})
            polls = 0
            return self._send(200, {"code": "123456", "secret": KEY, "interval": 2,
                                    "expiresAt": "2099-01-01T00:00:00Z"})
        if self.path == "/ingest/v1/pair/poll":
            polls += 1
            return self._send(200, {"status": "paired" if polls >= 2 else "pending"})
        if auth != "Bearer " + KEY:
            return self._send(401, {"error": "unauthorized"})
        if self.path == "/ingest/v1/heartbeat":
            return self._send(200, {"profileUrl": "https://gowithme.club/player/test"})
        if self.path == "/ingest/v1/sessions":
            return self._send(200, {"accepted": len(body.get("sessions", []))})
        if self.path == "/ingest/v1/playtimes":
            return self._send(200, {"accepted": len(body.get("playtimes", []))})
        return self._send(404, {"error": "not found"})

    def log_message(self, *a):
        pass


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8099
    print(f"mock gowithme.club on port {port}")
    HTTPServer(("0.0.0.0", port), H).serve_forever()
