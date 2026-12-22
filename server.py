#!/usr/bin/env python3
"""
MIT HOSPITAL - Python Backend Server
Bridges the HTML/CSS/JavaScript frontend with the compiled C engine (hospital_engine.c).
Zero external dependencies required (uses Python standard library only).
"""

import json
import os
import platform
import shutil
import subprocess
import sys
from datetime import datetime
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BACKEND_DIR = os.path.join(BASE_DIR, "backend")
FRONTEND_DIR = os.path.join(BASE_DIR, "frontend")
DATA_DIR = os.path.join(BASE_DIR, "data")

IS_WINDOWS = platform.system() == "Windows"
C_SOURCE = os.path.join(BACKEND_DIR, "hospital_engine.c")
C_BINARY = os.path.join(BACKEND_DIR, "hospital_engine.exe" if IS_WINDOWS else "hospital_engine")


def ensure_c_binary():
    """Compile hospital_engine.c automatically if the binary doesn't exist yet."""
    os.makedirs(DATA_DIR, exist_ok=True)
    if os.path.exists(C_BINARY):
        src_mtime = os.path.getmtime(C_SOURCE)
        bin_mtime = os.path.getmtime(C_BINARY)
        if bin_mtime >= src_mtime:
            return True

    compiler = shutil.which("gcc") or shutil.which("clang") or shutil.which("cc")
    if not compiler:
        print("[MIT HOSPITAL] Warning: GCC/Clang compiler not found in PATH.")
        print("               Please install MinGW (Windows) or GCC (Linux/Mac) to run the C engine.")
        return False

    print(f"[MIT HOSPITAL] Compiling C engine with {compiler}...")
    result = subprocess.run(
        [compiler, C_SOURCE, "-O2", "-o", C_BINARY],
        cwd=BASE_DIR,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        print("[MIT HOSPITAL] Compilation error:\n", result.stderr)
        return False
    print("[MIT HOSPITAL] C engine compiled successfully:", C_BINARY)
    return True


def run_c_engine(args):
    """Execute the compiled C binary and parse its JSON response."""
    if not os.path.exists(C_BINARY):
        if not ensure_c_binary():
            return {
                "ok": False,
                "message": "C engine binary is not compiled. Install GCC and restart server.py.",
                "patients": [],
                "history": [],
            }

    try:
        proc = subprocess.run(
            [C_BINARY] + [str(a) for a in args],
            cwd=BASE_DIR,
            capture_output=True,
            text=True,
            timeout=10,
        )
        if proc.returncode != 0:
            return {
                "ok": False,
                "message": f"Engine error: {proc.stderr.strip() or 'Unknown error'}",
                "patients": [],
                "history": [],
            }
        return json.loads(proc.stdout.strip())
    except Exception as exc:
        return {
            "ok": False,
            "message": f"Backend communication error: {exc}",
            "patients": [],
            "history": [],
        }


class MITHospitalHandler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=FRONTEND_DIR, **kwargs)

    def _send_json(self, payload, status=200):
        body = json.dumps(payload).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _read_json_body(self):
        length = int(self.headers.get("Content-Length", 0))
        if length <= 0:
            return {}
        raw = self.rfile.read(length).decode("utf-8")
        return json.loads(raw)

    def do_GET(self):
        parsed = urlparse(self.path)
        if parsed.path == "/api/state":
            qs = parse_qs(parsed.query)
            q = qs.get("q", [""])[0].strip()
            data = run_c_engine(["search", q] if q else ["list"])
            return self._send_json(data)

        if parsed.path == "/":
            self.path = "/index.html"
        return super().do_GET()

    def do_POST(self):
        parsed = urlparse(self.path)
        try:
            body = self._read_json_body()
        except Exception:
            return self._send_json({"ok": False, "message": "Invalid JSON payload"}, 400)

        now_str = datetime.now().strftime("%I:%M %p")

        if parsed.path == "/api/register":
            name = str(body.get("name", "")).strip()
            age = str(body.get("age", "0")).strip()
            gender = str(body.get("gender", "Other")).strip()
            dept = str(body.get("department", "General Medicine")).strip()
            symptoms = str(body.get("symptoms", "General consultation")).strip() or "General consultation"
            priority = str(body.get("priority", 3)).strip()
            arrival = str(body.get("arrival_time", "")).strip() or now_str

            if not name:
                return self._send_json({"ok": False, "message": "Patient name is required"}, 400)

            data = run_c_engine(["add", name, age, gender, dept, symptoms, priority, arrival])
            return self._send_json(data)

        if parsed.path == "/api/call-next":
            data = run_c_engine(["call_next", now_str])
            return self._send_json(data)

        if parsed.path == "/api/undo":
            data = run_c_engine(["undo"])
            return self._send_json(data)

        if parsed.path == "/api/remove":
            pid = str(body.get("id", "")).strip()
            data = run_c_engine(["remove", pid])
            return self._send_json(data)

        if parsed.path == "/api/priority":
            pid = str(body.get("id", "")).strip()
            prio = str(body.get("priority", 3)).strip()
            data = run_c_engine(["update_priority", pid, prio])
            return self._send_json(data)

        if parsed.path == "/api/sort":
            mode = str(body.get("mode", "priority")).strip()
            data = run_c_engine(["sort", mode])
            return self._send_json(data)

        if parsed.path == "/api/reset":
            data = run_c_engine(["reset"])
            return self._send_json(data)

        return self._send_json({"ok": False, "message": "Endpoint not found"}, 404)

    def log_message(self, format, *args):
        sys.stdout.write("[MIT HOSPITAL] %s\n" % (format % args))


def main():
    port = int(os.environ.get("PORT", "5050"))
    ensure_c_binary()
    server = ThreadingHTTPServer(("127.0.0.1", port), MITHospitalHandler)
    print("=======================================================")
    print("  MIT HOSPITAL - Patient Management Portal Running")
    print(f"  Open in browser: http://127.0.0.1:{port}")
    print("  Press Ctrl+C to stop the server.")
    print("=======================================================")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[MIT HOSPITAL] Server stopped.")
        server.server_close()


if __name__ == "__main__":
    main()
