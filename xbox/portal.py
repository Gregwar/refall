#!/usr/bin/env python3
"""Talks to an Xbox in developer mode (its Device Portal): installs, starts and stops the test, reads its log.

The console's address and login are read from ~/.config/refall/xbox.json, outside the repository:
    {"host": "192.168.1.50", "user": "...", "password": "..."}

    portal.py info | packages | install <files...> | start | stop | log | shot <out.png>
"""
import base64, json, pathlib, ssl, sys, time, urllib.error, urllib.parse, urllib.request, uuid
from http.cookiejar import CookieJar

NAME = "Refall.XboxTest"
CONF = pathlib.Path.home() / ".config/refall/xbox.json"


class Portal:
    def __init__(self):
        if not CONF.exists():
            sys.exit(f"{CONF} is missing: {__doc__}")
        c = json.loads(CONF.read_text())
        self.base = f"https://{c['host']}:{c.get('port', 11443)}"
        self.auth = None
        if c.get("user"):
            self.auth = "Basic " + base64.b64encode(f"{c['user']}:{c['password']}".encode()).decode()
        ctx = ssl.create_default_context()  # the console signs its own certificate
        ctx.check_hostname = False
        ctx.verify_mode = ssl.CERT_NONE
        self.jar = CookieJar()
        self.http = urllib.request.build_opener(urllib.request.HTTPSHandler(context=ctx),
                                                urllib.request.HTTPCookieProcessor(self.jar))

    def call(self, method, path, query=None, data=None, headers=None, timeout=60):
        url = self.base + path + ("?" + urllib.parse.urlencode(query) if query else "")
        r = urllib.request.Request(url, data=data, method=method, headers=dict(headers or {}))
        if self.auth:
            r.add_header("Authorization", self.auth)
        if method != "GET":  # (the portal's token against forged requests: its cookie, sent back)
            if not any(k.name == "CSRF-Token" for k in self.jar):
                self.call("GET", "/api/os/info")
            for k in self.jar:
                if k.name == "CSRF-Token":
                    r.add_header("X-CSRF-Token", k.value)
        try:
            with self.http.open(r, timeout=timeout) as a:
                return a.status, a.read()
        except urllib.error.HTTPError as e:
            return e.code, e.read()

    def get(self, path, query=None):
        code, body = self.call("GET", path, query)
        if code != 200:
            sys.exit(f"{path}: {code} {body[:300]!r}")
        return body

    def package(self):
        for p in json.loads(self.get("/api/app/packagemanager/packages"))["InstalledPackages"]:
            if NAME in p.get("PackageFullName", ""):
                return p
        sys.exit(f"{NAME} is not installed")

    def install(self, files):
        files = [pathlib.Path(f) for f in files]
        main = next(f for f in files if f.name.startswith("refall"))
        edge = uuid.uuid4().hex
        body = b""
        for f in [main] + [f for f in files if f != main]:
            body += (f'--{edge}\r\nContent-Disposition: form-data; name="{f.name}"; filename="{f.name}"\r\n'
                     "Content-Type: application/octet-stream\r\n\r\n").encode() + f.read_bytes() + b"\r\n"
        body += f"--{edge}--\r\n".encode()
        code, out = self.call("POST", "/api/app/packagemanager/package", {"package": main.name}, body,
                              {"Content-Type": f"multipart/form-data; boundary={edge}"}, 600)
        print("sent:", code, out[:300].decode(errors="replace"))
        if code >= 300:
            sys.exit(1)
        for _ in range(150):
            time.sleep(2)
            code, out = self.call("GET", "/api/app/packagemanager/state")
            if code != 204:  # (204: still installing)
                print("installed:" if code == 200 else "failed:", code, out[:600].decode(errors="replace"))
                sys.exit(0 if code == 200 and b'"Success" : false' not in out and b'"Success":false' not in out else 1)
        sys.exit("the installation did not end")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    p, what, rest = Portal(), sys.argv[1], sys.argv[2:]
    b64 = lambda s: base64.b64encode(s.encode()).decode()
    if what == "info":
        print(p.get("/api/os/info").decode())
    elif what == "packages":
        for k in json.loads(p.get("/api/app/packagemanager/packages"))["InstalledPackages"]:
            print(k.get("PackageFullName"))
    elif what == "install":
        p.install(rest)
    elif what == "start":
        k = p.package()
        print(p.call("POST", "/api/taskmanager/app", {"appid": b64(k["PackageRelativeId"]), "package": b64(k["PackageFullName"])}))
    elif what == "stop":
        print(p.call("DELETE", "/api/taskmanager/app", {"package": b64(p.package()["PackageFullName"])}))
    elif what == "log":
        print(p.get("/api/filesystem/apps/file", {"knownfolderid": "LocalAppData", "packagefullname": p.package()["PackageFullName"],
                                                  "path": "\\LocalState", "filename": "refall.log"}).decode(errors="replace"))
    elif what == "shot":
        pathlib.Path(rest[0]).write_bytes(p.get("/ext/screenshot", {"download": "true"}))
    else:
        sys.exit(__doc__)


main()
