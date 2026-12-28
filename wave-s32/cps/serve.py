#!/usr/bin/env python3
"""Serve the offline WaveX CPS on 127.0.0.1 and open it in the default browser.

No internet connection is needed. Run from the repository root (or anywhere):
  python3 cps/serve.py
Stop it with Ctrl+C.
"""
import argparse
import http.server
import os
import socketserver
import webbrowser

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)  # repository root: keeps ../index.html, ../link.html and ../chirp/ working


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def do_GET(self):
        if self.path == "/":
            self.send_response(302)
            self.send_header("Location", "/cps/")
            self.end_headers()
            return
        super().do_GET()

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, fmt, *args):
        pass


class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main():
    ap = argparse.ArgumentParser(description="Run the offline WaveX CPS on localhost.")
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--no-open", action="store_true")
    args = ap.parse_args()
    with Server(("127.0.0.1", args.port), Handler) as srv:
        url = f"http://127.0.0.1:{args.port}/cps/"
        print(f"WaveX CPS (offline) is at {url}")
        print("Press Ctrl+C to stop.")
        if not args.no_open:
            webbrowser.open(url)
        try:
            srv.serve_forever()
        except KeyboardInterrupt:
            print()


if __name__ == "__main__":
    main()
