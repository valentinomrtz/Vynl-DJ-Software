"""Imita lo justo de Spotify y SoundCloud y ejecuta contra él las pruebas de servicios.

Uso: python servidor_falso.py ruta/vynl_service_tests [carpeta para capturas]
"""
import base64
import hashlib
import json
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlencode, urlparse

codes = {}
state = {"refresh": 0, "valid": set(), "revoked": False, "expired_once": False}


def song(name, **extra):
    return {"type": "track", "name": name, "duration_ms": 201500, "external_urls": {"spotify": "https://open.spotify.com/track/x"},
            "artists": [{"name": "Polígono"}, {"name": "Ana"}], **extra}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def send(self, status, data=None, headers=()):
        body = json.dumps(data).encode() if data is not None else b""
        self.send_response(status)
        for name, value in headers:
            self.send_header(name, value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def token(self):
        state["refresh"] += 1
        state["revoked"] = False
        access = f"acceso{state['refresh']}"
        state["valid"] = {access}
        refresh = f"refresco{state['refresh']}"
        state["current"] = refresh
        self.send(200, {"access_token": access, "refresh_token": refresh, "expires_in": 3600})

    def do_POST(self):
        form = {k: v[0] for k, v in parse_qs(self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()).items()}
        path = urlparse(self.path).path
        if path == "/sc/disconnect":
            return self.send(204)
        cloud = path == "/sca/oauth/token"
        if form.get("client_id") != "id-bueno" or (cloud and form.get("client_secret") != "secreto"):
            return self.send(400, {"error": "invalid_client"})
        if form.get("grant_type") == "refresh_token":
            # De un solo uso: reutilizar uno antiguo es un error.
            if state["revoked"] or form.get("refresh_token") != state.get("current"):
                return self.send(400, {"error": "invalid_grant"})
            return self.token()
        saved = codes.pop(form.get("code"), None)
        digest = hashlib.sha256(form.get("code_verifier", "").encode()).digest()
        challenge = base64.urlsafe_b64encode(digest).decode().rstrip("=")
        if not saved or saved != (challenge, form.get("redirect_uri")) or not 43 <= len(form["code_verifier"]) <= 128:
            return self.send(400, {"error": "invalid_grant"})
        self.token()

    def do_GET(self):
        url = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(url.query).items()}
        if url.path in ("/spa/authorize", "/sca/authorize"):
            assert q["code_challenge_method"] == "S256" and q["response_type"] == "code"
            code = f"codigo+{len(codes)}/&="
            codes[code] = (q["code_challenge"], q["redirect_uri"])
            return self.send(302, headers=[("Location", q["redirect_uri"] + "?" + urlencode({"code": code, "state": q["state"]}))])
        scheme, _, access = self.headers.get("Authorization", "").partition(" ")
        if access not in state["valid"] or scheme != ("OAuth" if url.path.startswith("/sc/") else "Bearer"):
            return self.send(401, {})
        base = f"http://{self.headers['Host']}"
        offset, limit = int(q.get("offset", 0)), int(q.get("limit", 20))
        if url.path in ("/sp/v1/me/playlists", "/sp2/v1/me/playlists"):
            every = [{"id": f"lista{i}", "name": f"Lista {i}", "items": {"total": 3}} for i in range(52)]
            return self.send(200, {"items": every[offset:offset + limit], "next": "x" if offset + limit < 52 else None})
        if url.path.startswith("/sp2/v1/playlists/"):  # para el panel: exacta, otra versión y ausente
            names = ("Relé", "Relé - Vera Lux Remix", "Subsuelo")
            items = [{"item": song(n, artists=[{"name": "A & B"}])} for n in names]
            return self.send(200, {"items": items, "next": None})
        if url.path == "/sp2/v1/me/tracks":
            return self.send(200, {"items": [{"track": song("Relé", artists=[{"name": "A & B"}])}], "next": None})
        if url.path == "/sp/v1/me/tracks":
            return self.send(200, {"items": [{"track": song("Gusta")}], "next": None})
        if url.path == "/sp/v1/playlists/limite/items":
            return self.send(429, {}, [("Retry-After", "7")])
        if url.path == "/sp/v1/playlists/revocada/items":
            state["revoked"], state["valid"] = True, set()
            return self.send(401, {})
        if url.path == "/sp/v1/playlists/caduca/items" and not state["expired_once"]:
            state["expired_once"], state["valid"] = True, set()
            return self.send(401, {})
        if url.path.startswith("/sp/v1/playlists/"):
            return self.send(200, {"items": [{"item": song("Relé")}, {"item": None}, {"item": {"type": "episode", "name": "Podcast"}}], "next": None})
        track = {"title": "Relé", "duration": 200000, "permalink_url": "https://soundcloud.com/x", "user": {"username": "Cuenta"}}
        if url.path == "/sc/tracks":
            assert q["q"] == "relé & más", q
            return self.send(200, {"collection": [{**track, "metadata_artist": "Sello", "access": "playable"}, {**track, "access": "preview"}]})
        if url.path == "/sc/me/playlists":
            return self.send(200, {"collection": [{"urn": "soundcloud:playlists:1", "title": "Mía", "track_count": 4}]})
        if url.path == "/sc/me/likes/tracks":
            if "cursor" in q:
                return self.send(200, {"collection": [track]})
            return self.send(200, {"collection": [track, track], "next_href": f"{base}/sc/me/likes/tracks?cursor=1"})
        if url.path == "/sc/playlists/trampa/tracks":
            return self.send(200, {"collection": [], "next_href": "http://ejemplo.invalid/robar"})
        self.send(404, {})


server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
sys.exit(subprocess.run([sys.argv[1], f"http://127.0.0.1:{server.server_port}", *sys.argv[2:]], timeout=90).returncode)
