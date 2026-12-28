#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Updates of 2wist from its GitHub releases. Started by the game list (update.c), never while a game runs.

  update.py check [auto]              -> available TAG SIZE SHA256 | current TAG | error WHY      (auto: at most one question to GitHub in 12 hours)
  update.py install TAG SIZE SHA256   -> progress N ..., verify, install, restart | error WHY
  update.py restore TAG               -> verify, install, restart | error WHY

A release is accepted only with an Ed25519 signature of a key below. The new version is unpacked beside the old one and checked whole;
then the parts change places. The tile (store/tiles/2wist.sh) brings the old parts back if that breaks off or the new list shows no picture.
Saves, memory cards, covers and settings are never touched. Derived from the updater of Peel by the same author.
"""
import base64
import binascii
import ctypes
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import time
import zipfile

HOME = Path(os.environ.get("TWIST_HOME", "/data/2wist"))
WORK = HOME / "updates"
REPO, DEVICE = "ievy3/2wist", "RG-DS"
API = f"https://api.github.com/repos/{REPO}/releases?per_page=100"
FILES = f"https://github.com/{REPO}/releases/download"
# What a release puts into /data/2wist. The tile knows the same names: a new one needs a new tile, that is an installation by hand.
PARTS = ("app", "menu", "VERSION", "FILES.txt", "LICENSE.txt", "NOTICES.txt", "INSTALL.txt", "INSTALL.ko.txt")
PROGRAMS = ("app/2wist", "app/run-2wist.sh", "menu/2wist-menu", "menu/2wist-id", "menu/2wist.sh")
MIB = 1024**2
LIMIT, EXPANDED, SPARE = 192 * MIB, 512 * MIB, 24 * MIB
TAG = re.compile(r"v([0-9]{1,6})\.([0-9]{1,6})\.([0-9]{1,6})")
# Public keys that may sign a release: the one in use and the spare. The private ones are with the owner only (docs/release-signing.md).
KEYS = (
    "0481a940289796544c31393235f276fdbd223d4af6c4b5afc9bcb06d964866d8",
    "54f5356cfea3b9fcd3578ad31ff9cfd450683427472ce8cb78871d6a26fa9dd6",
)
SIGNATURE_LIMIT = 4096


class Failure(Exception):
    pass


def emit(*parts):
    print(*parts, flush=True)


def number(tag):
    match = TAG.fullmatch(tag)
    if not match:
        raise Failure("invalid")
    return tuple(map(int, match.groups()))


def version(folder):
    """The version in a folder with the parts, as a tag."""
    try:
        tag = "v" + (folder / "VERSION").read_text().strip()
    except (OSError, UnicodeDecodeError):
        raise Failure("tile") from None                 # copied together by hand: only a whole ZIP helps
    number(tag)
    return tag


def zip_name(tag):
    return f"2wist-{tag}-BananaOS-{DEVICE}.zip"


# ---------------------------------------------------------------- the net
def get(url, limit, progress=False, offset=0, status=False):
    """The blocks of a file. curl checks the certificates, also after a redirect."""
    proto = os.environ.get("TWIST_UPDATE_PROTO", "=https")   # the tests serve files on this PC
    cmd = ["curl", "-q", "-fsSL", "--proto", proto, "--proto-redir", proto, "--max-redirs", "5", "--connect-timeout", "8", "-A", "2wist-updater"]
    if progress:
        cmd += ["--speed-limit", "1024", "--speed-time", "60"]   # slow is fine, standing still is not
        if offset:
            cmd += ["--continue-at", str(offset)]
    else:
        cmd += ["--max-time", "20"]
    if status:
        cmd += ["--write-out", "\n%{http_code}"]
        limit += 4
    try:
        p = subprocess.Popen(cmd + [url], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
    except FileNotFoundError:
        raise Failure("network") from None
    with p:
        try:
            size, last = offset, -1
            while block := p.stdout.read(128 * 1024):
                size += len(block)
                if size > limit:
                    raise Failure("invalid")
                yield block
                percent = size * 100 // limit
                if progress and percent > last:
                    emit("progress", percent)
                    last = percent
            code = p.wait()
            if offset and code == 33:
                raise Failure("range")                  # the server cannot go on in the middle
            if code:
                raise Failure("network")
        finally:
            if p.poll() is None:
                p.kill()


def newest(items):
    best = None
    for release in items:
        tag = release.get("tag_name") or ""
        if release.get("draft") or not TAG.fullmatch(tag):
            continue
        for a in release.get("assets") or []:
            digest = a.get("digest") or ""
            if (a.get("name") == zip_name(tag) and a.get("state") == "uploaded" and re.fullmatch(r"sha256:[0-9a-f]{64}", digest)
                    and type(a.get("size")) is int and 0 < a["size"] <= LIMIT and (best is None or number(tag) > number(best[0]))):
                best = (tag, a["size"], digest[7:])
    return best


def latest():
    try:
        items = json.loads(b"".join(get(os.environ.get("TWIST_UPDATE_API", API), 8 * MIB)))
    except ValueError:
        raise Failure("network") from None              # a sign-in page of a hotspot
    if not isinstance(items, list):
        raise Failure("network")
    best = newest(items)
    if best is None:
        raise Failure("changed")                        # being uploaded just now
    return best


# ---------------------------------------------------------------- the signature
def statement(tag, size, digest):
    """The exact bytes that are signed. Nothing of a signature file is read for them."""
    return f"2wist-release-v1\ntag {tag}\nasset {zip_name(tag)}\nsize {size}\nsha256 {digest}\n".encode("ascii")


def ed25519(key, signature, message):
    """With the OpenSSL 3 that BananaOS has for Python and curl."""
    try:
        try:
            lib = ctypes.CDLL("libcrypto.so.3")
        except OSError:
            lib = ctypes.CDLL("libcrypto.so")
        p, i, n, s = ctypes.c_void_p, ctypes.c_int, ctypes.c_size_t, ctypes.c_char_p
        for name, result, arguments in (("EVP_PKEY_new_raw_public_key", p, [i, p, s, n]), ("EVP_MD_CTX_new", p, []), ("EVP_DigestVerifyInit", i, [p] * 5),
                                        ("EVP_DigestVerify", i, [p, s, n, s, n]), ("EVP_MD_CTX_free", None, [p]), ("EVP_PKEY_free", None, [p])):
            f = getattr(lib, name)
            f.restype, f.argtypes = result, arguments
    except (OSError, AttributeError) as e:
        print("No usable OpenSSL:", e, file=sys.stderr)
        raise Failure("crypto") from None
    if len(key) != 32 or len(signature) != 64:
        return False                                    # OpenSSL reads exactly this many bytes
    k, c = lib.EVP_PKEY_new_raw_public_key(1087, None, key, 32), lib.EVP_MD_CTX_new()     # 1087 = NID_ED25519
    try:
        if not k or not c or lib.EVP_DigestVerifyInit(c, None, None, None, k) != 1:
            raise Failure("crypto")
        return lib.EVP_DigestVerify(c, signature, 64, message, len(message)) == 1
    finally:
        lib.EVP_MD_CTX_free(c)
        lib.EVP_PKEY_free(k)


def key_id(key):
    return hashlib.sha256(key).hexdigest()[:16]


def check_signature(data, asset, keys=None):
    """data must be the expected statement and then lines with signatures, one of them by a trusted key. Returns that key's id."""
    trusted = {key_id(k): k for k in map(bytes.fromhex, KEYS if keys is None else keys)}
    body = statement(*asset)
    if len(data) > SIGNATURE_LIMIT or not data.startswith(body):
        raise Failure("signature")
    for line in data[len(body):].split(b"\n"):
        match = re.fullmatch(rb"sig ([0-9a-f]{16}) ([A-Za-z0-9+/]{86}==)", line)
        key = match and trusted.get(match[1].decode())   # unknown keys may stand beside a trusted one, for a change of keys
        if key:
            try:
                signature = base64.b64decode(match[2], validate=True)
            except binascii.Error:
                continue
            if ed25519(key, signature, body):
                return key_id(key)
    raise Failure("signature")


def signed(asset):
    """Before a byte of the ZIP is fetched."""
    data = bytearray()
    try:
        for block in get(f"{os.environ.get('TWIST_UPDATE_FILES', FILES)}/{asset[0]}/{zip_name(asset[0])}.sig", SIGNATURE_LIMIT, status=True):
            data += block
    except Failure as e:
        if str(e) == "network" and data.endswith(b"\n404"):
            raise Failure("signature") from None         # not signed. Anything else may pass
        raise Failure("signature") if str(e) == "invalid" else e
    keys = os.environ.get("TWIST_UPDATE_KEYS") if str(HOME).startswith("/tmp/") else None      # throwaway keys of the tests, never for /data
    check_signature(bytes(data).rpartition(b"\n")[0], asset, keys.split(",") if keys else None)


# ---------------------------------------------------------------- files
def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        while block := f.read(256 * 1024):
            h.update(block)
    return h.hexdigest()


def remove(path):
    if path.is_symlink() or path.is_file():
        path.unlink()
    elif path.exists():
        shutil.rmtree(path)


def room(size):
    if shutil.disk_usage(WORK).free < size + SPARE:
        raise Failure("space")


def download(asset):
    tag, size, digest = asset
    path = WORK / f"download-{digest}.part"
    for other in WORK.glob("download-*.part"):
        if other != path:
            other.unlink()
    while True:
        offset = path.stat().st_size if path.exists() else 0
        if offset > size:
            path.unlink()
            continue
        room(size - offset)
        if offset < size:
            try:
                with path.open("ab") as f:
                    for block in get(f"{os.environ.get('TWIST_UPDATE_FILES', FILES)}/{tag}/{zip_name(tag)}", size, True, offset):
                        f.write(block)
                    f.flush()
                    os.fsync(f.fileno())
            except Failure as e:
                if str(e) in ("range", "invalid"):
                    path.unlink(missing_ok=True)
                    if offset:
                        continue                        # once more from the start
                raise
        emit("verify")
        if path.stat().st_size == size and sha(path) == digest:
            return path
        path.unlink()
        if not offset:
            raise Failure("invalid")


def unpack(archive, to):
    with zipfile.ZipFile(archive) as z:
        entries = [f for f in z.infolist() if not f.is_dir()]
        if len(entries) > 1024 or sum(f.file_size for f in entries) > EXPANDED:
            raise Failure("invalid")
        room(sum(f.file_size for f in entries))
        seen = set()
        for f in entries:
            if f.filename.startswith("store/tiles/"):
                continue                                # the tile stays as it is: it is the way back
            top, _, name = f.filename.partition("/")
            if (top != "2wist" or name.split("/")[0] not in PARTS or "\\" in name or ":" in name or stat.S_ISLNK(f.external_attr >> 16)
                    or any(not p or p in (".", "..") or p.endswith((" ", ".")) for p in name.split("/")) or name.casefold() in seen):
                raise Failure("invalid")
            seen.add(name.casefold())
            path = to / name
            path.parent.mkdir(parents=True, exist_ok=True)
            with z.open(f) as source, path.open("xb") as out:
                shutil.copyfileobj(source, out, 256 * 1024)
                out.flush()
                os.fsync(out.fileno())
            if name in PROGRAMS:
                path.chmod(0o755)


def validate(folder, tag, only=True):
    """Every file as FILES.txt says, none more (only), and the programs find their libraries on this system."""
    if version(folder) != tag or any(not (folder / p).exists() for p in PARTS + PROGRAMS):
        raise Failure("invalid")
    listed = {}
    for line in (folder / "FILES.txt").read_text().splitlines():
        match = re.fullmatch(r"([0-9a-f]{64})  ([^\\:]+)", line)
        if not match or match[2] in listed:
            raise Failure("invalid")
        listed[match[2]] = match[1]
    there = {f.relative_to(folder).as_posix() for p in PARTS for f in ([folder / p] if (folder / p).is_file() else (folder / p).rglob("*")) if f.is_file()}
    if (only and there != set(listed) | {"FILES.txt"}) or not set(listed) <= there or any(sha(folder / n) != h for n, h in listed.items()):
        raise Failure("invalid")
    if os.uname().machine == "aarch64":
        loader = "/lib/ld-linux-aarch64.so.1"
        env = {"PATH": os.environ.get("PATH", "/usr/bin:/bin"), "LD_LIBRARY_PATH": str(folder / "app/mesa")}
        for n in ("app/2wist", "app/armsx2_libretro.so", "menu/2wist-id"):
            r = subprocess.run([loader, "--list", folder / n], env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=30)
            if r.returncode or "not found" in r.stdout + r.stderr:
                print(n, r.stdout, r.stderr, file=sys.stderr)
                raise Failure("system")
        if subprocess.run([folder / "menu/2wist-menu", "--update-test"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, timeout=30).returncode:
            raise Failure("system")


def switch(new):
    """Change places: the parts in HOME go to previous/, the ones in new come to HOME. The tile finishes or undoes it."""
    previous = WORK / "previous"
    remove(previous)
    previous.mkdir()
    for name in PARTS[2:]:
        (HOME / name).touch()                           # so that every part has an old one, also where the player removed a text
    for name in ("ready", "tried", "undone"):
        (WORK / name).unlink(missing_ok=True)
    os.sync()
    (WORK / "pending").write_text(version(new) + "\n")
    os.sync()
    try:
        for name in PARTS:
            (HOME / name).rename(previous / name)
            (new / name).rename(HOME / name)
    except OSError:
        for name in PARTS:                              # the same steps as in the tile
            if (previous / name).exists():
                if (HOME / name).exists():
                    (HOME / name).rename(new / name)
                (previous / name).rename(HOME / name)
        os.sync()
        (WORK / "pending").unlink()
        raise
    os.sync()
    (WORK / "ready").touch()
    os.sync()
    shutil.rmtree(new, ignore_errors=True)


def tidy():
    """With the lock held and nothing pending: what a broken off run has left."""
    back, previous = WORK / "back", WORK / "previous"
    if back.exists():                                   # was about to be restored
        if not (previous / "app").exists():
            remove(previous)
            back.rename(previous)
        else:
            remove(back)
    remove(WORK / "new")


# ---------------------------------------------------------------- what the list asks for
def check(auto):
    current, note = version(HOME), WORK / "check.json"
    if auto:
        try:
            old = json.loads(note.read_text())
            if 0 <= time.time() - old["time"] < 12 * 3600:
                best = (str(old["tag"]), int(old["size"]), str(old["sha256"]))
                return emit("available", *best) if number(best[0]) > number(current) else emit("current", current)
        except (OSError, ValueError, KeyError, TypeError, Failure):
            pass
    best = latest()
    try:
        WORK.mkdir(exist_ok=True)
        note.write_text(json.dumps({"time": int(time.time()), "tag": best[0], "size": best[1], "sha256": best[2]}))
    except OSError:
        pass
    emit("available", *best) if number(best[0]) > number(current) else emit("current", current)


def run(args):
    if args[0] == "check":
        return check(args[1:] == ["auto"])
    tile = os.environ.get("TWIST_TILE", "")
    try:
        if "2wist-recover 1" not in Path(tile).read_text():
            raise Failure("tile")
    except (OSError, UnicodeDecodeError):
        raise Failure("tile") from None                 # an old tile could not bring the old version back
    WORK.mkdir(exist_ok=True)
    with (WORK / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if (WORK / "pending").exists():
            raise Failure("busy")
        tidy()
        current = version(HOME)
        if args[0] == "install":
            asset = latest()                            # once more, after the player's yes
            if [str(x) for x in asset] != args[1:] or number(asset[0]) <= number(current):
                raise Failure("changed")
            signed(asset)
            archive, new = download(asset), WORK / "new"
            new.mkdir()
            unpack(archive, new)
            validate(new, asset[0])
            archive.unlink()
        elif args[0] == "restore":
            previous, new = WORK / "previous", WORK / "back"
            emit("verify")
            validate(previous, args[1], False)            # playing leaves a copy of the options in app/
            previous.rename(new)
        else:
            raise Failure("invalid")
        emit("install")
        switch(new)
        emit("restart")


if __name__ == "__main__":
    try:
        run(sys.argv[1:])
    except Failure as e:
        emit("error", e)
    except BlockingIOError:
        emit("error", "busy")
    except OSError as e:
        print(e, file=sys.stderr)
        emit("error", "space" if e.errno == 28 else "storage")
    except Exception as e:
        print(type(e).__name__, e, file=sys.stderr)
        emit("error", "invalid")
