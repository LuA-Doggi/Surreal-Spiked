#!/usr/bin/env python3

import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


class IsolatedHandler(SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def guess_type(self, path):
        if path.endswith(".wasm"):
            return "application/wasm"
        if path.endswith(".data"):
            return "application/octet-stream"
        return super().guess_type(path)


def main():
    parser = argparse.ArgumentParser(description="Serve the SurrealEngine WebAssembly testbench")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()

    root = Path(__file__).resolve().parent
    handler = partial(IsolatedHandler, directory=str(root))
    server = ThreadingHTTPServer((args.host, args.port), handler)
    display_host = "localhost" if args.host in ("0.0.0.0", "::") else args.host
    print(f"Serving {root} at http://{display_host}:{args.port}/ (listening on {args.host})")
    print("COOP/COEP headers enabled; press Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopping testbench server.")
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
