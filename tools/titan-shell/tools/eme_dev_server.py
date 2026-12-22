#!/usr/bin/env python3
"""LAN dev server for the EME smoke page: static files plus a licence relay.

The TV-side WPE build has no TLS backend, so the page posts its licence
request to /license here and this process relays it over HTTPS to one fixed
upstream. Only sizes and status codes are logged, never bodies.
"""
import functools
import http.server
import re
import sys
import urllib.error
import urllib.request

UPSTREAM = "https://cwip-shaka-proxy.appspot.com/no_auth"
MEDIA_UPSTREAM = "https://storage.googleapis.com/shaka-demo-assets/angel-one-widevine/"
MEDIA_NAME = re.compile(r"^[A-Za-z0-9._-]+$")
MAX_BODY = 64 * 1024


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        """/media/<file> passes one file of the fixed test asset through."""
        if not self.path.startswith("/media/"):
            return super().do_GET()
        name = self.path[len("/media/"):]
        if not MEDIA_NAME.match(name) or name.startswith("."):
            self.send_error(404)
            return
        try:
            with urllib.request.urlopen(MEDIA_UPSTREAM + name, timeout=30) as response:
                data = response.read()
                content_type = response.headers.get("Content-Type", "application/octet-stream")
        except urllib.error.HTTPError as error:
            self.send_error(error.code)
            return
        except Exception as error:
            sys.stderr.write("media relay: upstream failed: %s\n" % type(error).__name__)
            self.send_error(502)
            return
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)
        sys.stderr.write("media relay: %s, %d B\n" % (name, len(data)))

    def do_POST(self):
        if self.path != "/license":
            self.send_error(404)
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            length = 0
        if length <= 0 or length > MAX_BODY:
            self.send_error(400)
            return
        body = self.rfile.read(length)
        request = urllib.request.Request(
            UPSTREAM, data=body, method="POST",
            headers={"Content-Type": "application/octet-stream"})
        try:
            with urllib.request.urlopen(request, timeout=20) as response:
                status, data = response.status, response.read()
        except urllib.error.HTTPError as error:
            status, data = error.code, error.read()
        except Exception as error:  # network failure towards the upstream
            sys.stderr.write("licence relay: upstream failed: %s\n" % type(error).__name__)
            self.send_error(502)
            return
        self.send_response(status)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)
        sys.stderr.write("licence relay: %d B up, HTTP %d, %d B down\n" % (length, status, len(data)))


def main():
    bind, port, directory = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    handler = functools.partial(Handler, directory=directory)
    with http.server.ThreadingHTTPServer((bind, port), handler) as server:
        sys.stderr.write("serving %s on http://%s:%d (licence relay -> %s)\n" % (directory, bind, port, UPSTREAM))
        server.serve_forever()


if __name__ == "__main__":
    main()
