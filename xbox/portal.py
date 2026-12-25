#!/usr/bin/env python3
"""Talks to an Xbox in developer mode (its Device Portal): installs, starts and stops the game, sends it songs, reads its
log.

The console's address and login are read from ~/.config/refall/xbox.json, outside the repository:
    {"host": "192.168.1.50", "user": "...", "password": "..."}

    portal.py info | packages | install <files...> | stop | log | shot <out.png>
    portal.py start [-- NAME=VALUE... <the game's arguments>]
    portal.py songs [campaign | all]     this computer's downloaded songs the console does not have yet (they go
                                         straight from here to the game's own folder there, never in the package)
    portal.py ls [folder] | put <file> <folder> | get <folder/file>
"""
import base64, json, os, pathlib, re, ssl, sys, time, urllib.error, urllib.parse, urllib.request, uuid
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

    # The game's own folder on the console (LocalState), its files and folders by their path in it.
    def _where(self, folder):
        if not hasattr(self, "name"):
            self.name = self.package()["PackageFullName"]
        return {"knownfolderid": "LocalAppData", "packagefullname": self.name,
                "path": "\\LocalState" + "".join("\\" + d for d in folder.split("/") if d)}

    def ls(self, folder=""):
        code, out = self.call("GET", "/api/filesystem/apps/files", self._where(folder))
        return {i["Name"]: i.get("FileSize", 0) for i in json.loads(out)["Items"]} if code == 200 else None

    def read(self, path):
        folder, _, name = path.rpartition("/")
        return self.call("GET", "/api/filesystem/apps/file", {**self._where(folder), "filename": name}, timeout=300)

    def mkdir(self, folder):
        parent = ""
        for d in folder.split("/"):
            if d not in (self.ls(parent) or {}):
                self.call("POST", "/api/filesystem/apps/folder", {**self._where(parent), "newfoldername": d})
            parent = f"{parent}/{d}".strip("/")

    def put(self, name, data, folder):
        edge = uuid.uuid4().hex
        body = (f'--{edge}\r\nContent-Disposition: form-data; name="{name}"; filename="{name}"\r\n'
                "Content-Type: application/octet-stream\r\n\r\n").encode() + data + f"\r\n--{edge}--\r\n".encode()
        code, out = self.call("POST", "/api/filesystem/apps/file", self._where(folder), body,
                              {"Content-Type": f"multipart/form-data; boundary={edge}"}, 600)
        if code >= 300:
            sys.exit(f"{name}: {code} {out[:300]!r}")

    def songs(self, which):
        home = pathlib.Path.home()
        cache = pathlib.Path(os.environ.get("LOCALAPPDATA", home) if os.name == "nt" else home / "Library/Caches" if sys.platform == "darwin"
                             else os.environ.get("XDG_CACHE_HOME") or home / ".cache") / "refall/youtube"
        files = sorted(cache.glob("*.mp3"))
        if which == "campaign":
            here = pathlib.Path(__file__).resolve().parent  # (beside it in a release's zip)
            tsv = next(p for p in (here / "campaign.tsv", here.parent / "data/campaign.tsv") if p.exists()).read_text(encoding="utf-8")
            ids = set(re.findall(r"^\d+\t\d+\t([\w-]{11})\t", tsv, re.M))
            files = [f for f in files if f.stem in ids]
            for i in sorted(ids - {f.stem for f in files}):
                print("not downloaded here:", i)
        self.mkdir("refall/youtube/lists")
        there = self.ls("refall/youtube") or {}
        todo = [f for f in files if there.get(f.name) != f.stat().st_size]
        print(f"{len(files)} songs, {len(todo)} to send ({sum(f.stat().st_size for f in todo) / 1e6:.0f} MB)")
        t = time.time()
        for n, f in enumerate(todo):
            self.put(f.name, f.read_bytes(), "refall/youtube")
            print(f"  {n + 1}/{len(todo)} {f.name}", flush=True)
        for f in cache.glob("lists/*.tsv"):  # (their titles)
            self.put(f.name, f.read_bytes(), "refall/youtube/lists")
        if (cache / "durations.tsv").exists():
            self.put("durations.tsv", (cache / "durations.tsv").read_bytes(), "refall/youtube")
        print(f"done in {time.time() - t:.0f} s")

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
        if rest[:1] == ["--"]:
            p.mkdir("refall")
            p.put("start.txt", "".join(a + "\n" for a in rest[1:]).encode(), "refall")
        print(p.call("POST", "/api/taskmanager/app", {"appid": b64(k["PackageRelativeId"]), "package": b64(k["PackageFullName"])}))
    elif what == "stop":
        print(p.call("DELETE", "/api/taskmanager/app", {"package": b64(p.package()["PackageFullName"])}))
    elif what == "log":
        print(p.read("refall/refall.log")[1].decode(errors="replace"))
    elif what == "songs":
        p.songs(rest[0] if rest else "campaign")
    elif what == "ls":
        print(p.ls(rest[0] if rest else ""))
    elif what == "put":
        p.put(pathlib.Path(rest[0]).name, pathlib.Path(rest[0]).read_bytes(), rest[1])
    elif what == "get":
        sys.stdout.buffer.write(p.read(rest[0])[1])
    elif what == "shot":
        pathlib.Path(rest[0]).write_bytes(p.get("/ext/screenshot", {"download": "true"}))
    else:
        sys.exit(__doc__)


main()
