#!/usr/bin/env python3
# Static file server that sends the COOP/COEP headers browsers require to expose
# SharedArrayBuffer. Emscripten pthreads (Web Workers) need SharedArrayBuffer, so
# a plain `python3 -m http.server` is NOT enough for anything using threads.
#
# Serves the current working directory. Run it from the build output dir, e.g.:
#   cd build/web && python3 /path/to/web-spike/serve.py
# then open http://localhost:8000/core_test.html

import http.server
import socketserver

PORT = 8000


class Handler(http.server.SimpleHTTPRequestHandler):
	def end_headers(self):
		self.send_header("Cross-Origin-Opener-Policy", "same-origin")
		self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
		# Never cache: otherwise Chrome serves stale .wasm/.data across rebuilds,
		# so shader/code changes silently don't take effect on reload.
		self.send_header("Cache-Control", "no-store, no-cache, must-revalidate")
		self.send_header("Pragma", "no-cache")
		self.send_header("Expires", "0")
		super().end_headers()


if __name__ == "__main__":
	with socketserver.TCPServer(("", PORT), Handler) as httpd:
		print(f"cross-origin-isolated server on http://localhost:{PORT}/")
		httpd.serve_forever()
