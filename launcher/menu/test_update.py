#!/usr/bin/env python3
"""Tests of update.py and of the way back in the tile, against a stand-in for GitHub on this computer. Linux, OpenSSL 3, curl.
Usage: test_update.py [path of the tile]      Works only in a new folder under /tmp, with keys made for this run."""
import base64, functools, hashlib, http.server, importlib.util, json, os, re, shutil, subprocess, sys, tempfile, threading, time, unittest, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TILE = Path(sys.argv.pop(1)).resolve() if len(sys.argv) > 1 and sys.argv[1].endswith(".sh") else HERE.parent.parent / "device/tile/2wist.sh"
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("u", HERE / "update.py"); u = importlib.util.module_from_spec(spec); spec.loader.exec_module(u)
USER = {"save/slot.ps2": "my save", "menu.cfg": "theme=navy\n", "options.txt": "half\n", "covers/got/a.jpg": "cover", "system/pcsx2/bios/b.bin": "bios", "log/menu.log": "x"}


class GitHub(http.server.BaseHTTPRequestHandler):
    files, cut, ranges, asked = {}, 0, True, []
    def log_message(self, *a): pass
    def do_GET(self):
        S = type(self); S.asked.append((self.path, self.headers.get("Range"))); data = S.files.get(self.path)
        if data is None: self.send_response(404); self.end_headers(); return
        start = 0; r = self.headers.get("Range")
        if r and S.ranges: start = int(re.match(r"bytes=(\d+)-", r)[1]); self.send_response(206); self.send_header("Content-Range", f"bytes {start}-{len(data) - 1}/{len(data)}")
        else: self.send_response(200)
        self.send_header("Content-Length", str(len(data) - start)); self.end_headers()
        end = S.cut if S.cut and self.path.endswith(".zip") else len(data); self.wfile.write(data[start:end])


class Update(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), GitHub); threading.Thread(target=cls.server.serve_forever, daemon=True).start()
        cls.url = f"http://127.0.0.1:{cls.server.server_port}"

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="2wist-update-", dir="/tmp")); self.addCleanup(shutil.rmtree, self.tmp)
        self.home = self.tmp / "2wist"; self.tile = self.tmp / "tile.sh"; shutil.copy(TILE, self.tile)
        self.keys = [self.key("a"), self.key("b")]; self.other = self.key("c")
        for n, d in self.parts("1.0.0").items(): self.put(self.home / n, d)
        for n, d in USER.items(): self.put(self.home / n, d.encode())
        GitHub.files, GitHub.cut, GitHub.ranges, GitHub.asked = {}, 0, True, []
        self.env = {**os.environ, "TWIST_HOME": str(self.home), "TWIST_TILE": str(self.tile), "TWIST_UPDATE_PROTO": "=http", "TWIST_UPDATE_API": self.url + "/api",
                    "TWIST_UPDATE_FILES": self.url + "/dl", "TWIST_UPDATE_KEYS": ",".join(k[1] for k in self.keys)}

    def key(self, name):
        p = self.tmp / (name + ".pem"); subprocess.run(["openssl", "genpkey", "-algorithm", "ed25519", "-out", p], check=True, capture_output=True)
        return p, subprocess.run(["openssl", "pkey", "-in", p, "-pubout", "-outform", "DER"], check=True, capture_output=True).stdout[-32:].hex()

    def put(self, p, d): p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(d)

    def parts(self, v, start="echo started $TWIST_V >>$TWIST_HOME/log/starts"):
        prog = lambda n: f"#!/bin/sh\n# {n} {v}\n".encode()
        r = {n: prog(n) for n in u.PROGRAMS}; r["menu/2wist.sh"] = f"#!/bin/sh\nTWIST_V={v}\n{start}\n".encode()
        r |= {"app/armsx2_libretro.so": v.encode() * 200000, "app/mesa/x.so": b"m" + v.encode(), "menu/fonts/f.otf": b"f", "VERSION": (v + "\n").encode(),
              "LICENSE.txt": b"l", "NOTICES.txt": b"n", "INSTALL.txt": b"i", "INSTALL.ko.txt": b"k"}
        r["FILES.txt"] = "".join(f"{hashlib.sha256(d).hexdigest()}  {n}\n" for n, d in sorted(r.items())).encode(); return r

    def release(self, v="1.1.0", sign=0, change=None, extra=None, draft=False, listed=True):
        parts = self.parts(v); change and change(parts); tag = "v" + v; name = u.zip_name(tag); z = self.tmp / name
        with zipfile.ZipFile(z, "w", zipfile.ZIP_STORED) as f:
            for n, d in parts.items(): f.writestr("2wist/" + n, d)
            f.writestr("store/tiles/2wist.sh", "new tile"); [f.writestr(n, d) for n, d in (extra or {}).items()]
        data = z.read_bytes(); digest = hashlib.sha256(data).hexdigest(); GitHub.files[f"/dl/{tag}/{name}"] = data
        if sign is not None:
            key = self.other if sign == "other" else self.keys[sign]; body = u.statement(tag, len(data), digest); (self.tmp / "m").write_bytes(body)
            sig = subprocess.run(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", key[0], "-in", self.tmp / "m"], check=True, capture_output=True).stdout
            GitHub.files[f"/dl/{tag}/{name}.sig"] = body + f"sig {u.key_id(bytes.fromhex(key[1]))} {base64.b64encode(sig).decode()}\n".encode()
        items = json.loads(GitHub.files.get("/api", b"[]"))
        if listed: items.append({"tag_name": tag, "draft": draft, "prerelease": True, "assets": [{"name": name, "state": "uploaded", "size": len(data), "digest": "sha256:" + digest}]})
        GitHub.files["/api"] = json.dumps(items).encode(); return [tag, str(len(data)), digest]

    def run_it(self, *a, env=None):
        r = subprocess.run([sys.executable, "-I", HERE / "update.py", *a], env=env or self.env, capture_output=True, text=True, timeout=60); self.err = r.stderr; return r.stdout.splitlines()

    def state(self): return {p.relative_to(self.home).as_posix(): p.read_bytes() for p in self.home.rglob("*") if p.is_file() and p.relative_to(self.home).parts[0] != "updates" and p.name != "starts"}
    def expect(self, v, **more):
        want = {**self.parts(v), **{n: d.encode() for n, d in USER.items()}, **more}; got = self.state(); self.assertEqual({k: hash(x) for k, x in got.items()}, {k: hash(x) for k, x in want.items()})
    def start(self): subprocess.run(["sh", self.tile], env=self.env, check=True, timeout=20)
    def proved(self): [(self.home / "updates" / n).unlink(missing_ok=True) for n in ("pending", "tried", "ready")]      # update_shown() in update.c
    def refused(self, why, asset): self.assertEqual(self.run_it("install", *asset)[-1], "error " + why, self.err); self.expect("1.0.0"); self.start(); self.expect("1.0.0")

    def test_check(self):
        a = self.release(); self.release("2.0.0", draft=True); self.release("0.9.0"); self.assertEqual(self.run_it("check"), ["available " + " ".join(a)])
        n = len(GitHub.asked); self.assertEqual(self.run_it("check", "auto"), ["available " + " ".join(a)]); self.assertEqual(len(GitHub.asked), n)    # remembered for 12 hours
        (self.home / "VERSION").write_text("1.1.0\n"); self.assertEqual(self.run_it("check"), ["current v1.1.0"])
        self.assertEqual(self.run_it("check", env={**self.env, "TWIST_UPDATE_API": "http://127.0.0.1:9/"}), ["error network"])
        GitHub.files["/api"] = b"<html>sign in</html>"; self.assertEqual(self.run_it("check"), ["error network"]); self.expect("1.0.0", VERSION=b"1.1.0\n")

    def test_install_and_restore(self):
        a = self.release(sign=1); out = self.run_it("install", *a); self.assertEqual(out[-3:], ["verify", "install", "restart"], self.err); self.expect("1.1.0")
        self.assertEqual(self.tile.read_bytes(), TILE.read_bytes()); self.start(); self.proved(); self.start(); self.expect("1.1.0")
        self.put(self.home / "updates/previous/app/menu-noskip.cfg", b"left by playing"); (self.home / "save/slot.ps2").write_text("newer save")
        self.assertEqual(self.run_it("restore", "v1.0.0")[-1], "restart", self.err); self.start(); self.proved()
        self.expect("1.0.0", **{"app/menu-noskip.cfg": b"left by playing", "save/slot.ps2": b"newer save"}); self.assertEqual((self.home / "updates/previous/VERSION").read_text(), "1.1.0\n")

    def test_refusals(self):
        self.refused("signature", self.release("1.1.0", sign=None)); self.assertFalse([p for p, _ in GitHub.asked if p.endswith(".zip")])      # nothing fetched before the signature is good
        GitHub.files = {}; self.refused("signature", self.release("1.1.0", sign="other")); self.assertFalse([p for p, _ in GitHub.asked if p.endswith(".zip")])
        a = self.release("1.2.0"); b = self.release("1.3.0"); GitHub.files[f"/dl/v1.3.0/{u.zip_name('v1.3.0')}.sig"] = GitHub.files[f"/dl/v1.2.0/{u.zip_name('v1.2.0')}.sig"]
        self.refused("signature", b); self.refused("changed", a)                # the signature of another version; not the newest any more
        self.assertEqual(self.run_it("install", *b, env={**self.env, "TWIST_TILE": "/nowhere"}), ["error tile"])
        self.tile.write_text("#!/bin/sh\n"); self.assertEqual(self.run_it("install", *b), ["error tile"]); self.expect("1.0.0")

    def test_bad_zip(self):
        def edit(n, d): return lambda p: p.__setitem__(n, d)
        for i, kw in enumerate([{"change": edit("app/2wist", b"changed")}, {"change": lambda p: p.pop("app/mesa/x.so")}, {"change": edit("VERSION", b"9.9.9\n")}, {"change": lambda p: p.pop("app/2wist")},
                                {"extra": {"2wist/app/more": b"x"}}, {"extra": {"2wist/app/../../out": b"x"}}, {"extra": {"2wist/save/slot.ps2": b"x"}}, {"extra": {"other/file": b"x"}}, {"extra": {"2wist/APP/2WIST": b"x"}}]):
            with self.subTest(i): GitHub.files = {}; self.refused("invalid", self.release(f"1.{i + 1}.0", **kw)); self.assertFalse((self.tmp / "out").exists())

    def test_download(self):
        a = self.release(); GitHub.cut = 500000; self.assertEqual(self.run_it("install", *a)[-1], "error network"); part = self.home / f"updates/download-{a[2]}.part"; self.assertEqual(part.stat().st_size, 500000)
        GitHub.cut = 0; GitHub.asked.clear(); self.assertEqual(self.run_it("install", *a)[-1], "restart", self.err); self.assertIn("bytes=500000-", [r for _, r in GitHub.asked]); self.expect("1.1.0"); self.assertFalse(part.exists())

    def test_download_damaged_or_without_ranges(self):
        a = self.release(); part = self.home / f"updates/download-{a[2]}.part"; self.put(part, b"z" * 400000); self.assertEqual(self.run_it("install", *a)[-1], "restart", self.err); self.expect("1.1.0")     # once more from the start
        a = self.release("1.2.0"); name = f"/dl/v1.2.0/{u.zip_name('v1.2.0')}"; good = GitHub.files[name]; GitHub.files[name] = b"y" + good[1:]; self.start(); self.proved()
        self.assertEqual(self.run_it("install", *a)[-1], "error invalid"); self.expect("1.1.0"); GitHub.files[name] = good; part = self.home / f"updates/download-{a[2]}.part"
        self.put(part, b"z" * 400000); GitHub.ranges = False; self.assertEqual(self.run_it("install", *a)[-1], "restart", self.err); self.expect("1.2.0")

    def test_full_card(self):
        a = self.release(); code = f"import sys,runpy,shutil,collections;shutil.disk_usage=lambda p:collections.namedtuple('U','free')(10**6);sys.argv=['u','install',*{a!r}];runpy.run_path({str(HERE / 'update.py')!r},run_name='__main__')"
        r = subprocess.run([sys.executable, "-c", code], env=self.env, capture_output=True, text=True); self.assertEqual(r.stdout.splitlines(), ["error space"], r.stderr); self.expect("1.0.0")

    def test_new_version_does_not_start(self):
        a = self.release(); self.assertEqual(self.run_it("install", *a)[-1], "restart"); self.start(); self.expect("1.1.0"); self.start(); self.expect("1.0.0")       # no first picture in between
        self.assertTrue((self.home / "updates/undone").exists()); self.assertEqual(self.run_it("install", *a)[-1], "restart", self.err); self.start(); self.proved(); self.expect("1.1.0")

    def test_power_cut_at_every_step(self):
        """Stop switch() before its n-th change of the card, and the way back in the tile likewise."""
        a = self.release(); clean = self.tmp / "clean"; shutil.copytree(self.home, clean); done = 0
        code = """import os,sys,runpy
from pathlib import Path
n=int(sys.argv[1])
def count(f):
    def g(*a,**k):
        global n
        if '/updates' in str(a[0]) or '/updates' in str(a[1:2]): 
            if n==0: os._exit(9)
            n-=1
        return f(*a,**k)
    return g
Path.rename=count(Path.rename); Path.write_text=count(Path.write_text); Path.touch=count(Path.touch); Path.unlink=count(Path.unlink)
sys.argv=['u','install',*sys.argv[2:]]; runpy.run_path(%r,run_name='__main__')""" % str(HERE / "update.py")
        for n in range(60):
            shutil.rmtree(self.home); shutil.copytree(clean, self.home); r = subprocess.run([sys.executable, "-c", code, str(n), *a], env=self.env, capture_output=True, text=True)
            pending = (self.home / "updates/pending").exists(); ready = (self.home / "updates/ready").exists()
            if r.returncode == 0: done = n; break
            self.assertEqual(r.returncode, 9, r.stderr); self.start(); self.expect("1.1.0" if pending and ready else "1.0.0")
            if pending and ready: self.start(); self.expect("1.0.0")
            self.assertEqual(self.run_it("install", *a)[-1], "restart", self.err)
        self.assertGreater(done, 18)
        for n in range(1, 40):                                                  # the tile, stopped before its n-th mv, rm or sync
            shutil.rmtree(self.home); shutil.copytree(clean, self.home); self.run_it("install", *a); (self.home / "updates/tried").touch(); c = self.tmp / "count"; c.write_text(str(n)); b = self.tmp / "bin"; b.mkdir(exist_ok=True)
            for t in ("mv", "rm", "sync"): (b / t).write_text(f'#!/bin/sh\nn=$(($(cat {c})-1)); echo $n >{c}; [ $n = 0 ] && kill -9 $PPID; [ $n -le 0 ] && exit 1\nexec /bin/{t} "$@"\n'); (b / t).chmod(0o755)
            r = subprocess.run(["sh", self.tile], env={**self.env, "PATH": f"{b}:{self.env['PATH']}"}, capture_output=True)
            self.start(); self.expect("1.0.0")
            if r.returncode == 0: break
        self.assertGreater(n, 15)

    def test_two_at_once(self):
        a = self.release(); (self.home / "updates").mkdir(); import fcntl
        with (self.home / "updates/lock").open("a") as f: fcntl.flock(f, fcntl.LOCK_EX); self.assertEqual(self.run_it("install", *a), ["error busy"])
        self.expect("1.0.0")

    def test_keys(self):
        self.assertEqual(len(set(u.KEYS)), 2); env = dict(self.env); self.release(); a = self.release("1.2.0"); del env["TWIST_UPDATE_KEYS"]
        self.assertEqual(self.run_it("install", *a, env=env), ["error signature"]); self.expect("1.0.0")            # the real keys do not know the throwaway ones


if __name__ == "__main__": unittest.main()
