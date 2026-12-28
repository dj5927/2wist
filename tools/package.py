#!/usr/bin/env python3
"""Pack the results of a build into the ZIP for the handheld. Usage: package.py <work folder> [output folder]
Never packs a game, a BIOS, a cover, a save or a setting of a player."""
import ast, hashlib, re, sys, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = (ROOT / "VERSION").read_text().strip()
EXEC = {"2wist/app/2wist", "2wist/app/run-2wist.sh", "2wist/menu/2wist-menu", "2wist/menu/2wist-id", "2wist/menu/2wist.sh", "store/tiles/2wist.sh"}
STAMP = tuple(int(x) for x in (ROOT / "RELEASE_DATE").read_text().strip().split("-")) + (0, 0, 0)


def notices(work):
    """The licence texts of everything that is linked into the core and the driver, each text once."""
    out, seen = [], {}
    roots = [("Mesa", work / "mesa" / "licenses"), ("core", work / "core" / "3rdparty"), ("libraries", work / "deps-src")]
    for title, root in roots:
        for f in sorted(root.rglob("*")):
            if not f.is_file() or len(f.relative_to(root).parts) > 4: continue
            if title != "Mesa" and not re.match(r"(licen[sc]e|copying|copyright|notice|ftl)([._-].*)?$", f.name, re.I): continue
            if f.suffix.lower() in (".c", ".h", ".cpp", ".py", ".png", ".html"): continue
            text = f.read_text(encoding="utf8", errors="replace").strip()
            name = f"{title}: {f.relative_to(root).as_posix()}"
            if text in seen: out[seen[text]][0].append(name)
            elif text: seen[text] = len(out); out.append([[name], text])
    if len(out) < 20: raise SystemExit(f"Only {len(out)} licence texts found in {work}")
    line = "=" * 78
    return ("Licence texts of the parts that 2wist is made with. Overview: THIRD_PARTY.md in the source.\n"
            + "".join(f"\n{line}\n" + "\n".join(n) + f"\n{line}\n{t}\n" for n, t in out)).encode("utf8")


def constant(source, name):
    """The value of a constant in update.py, without running it."""
    for n in ast.parse(source).body:
        if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") == name: return ast.literal_eval(n.value)
    raise SystemExit(f"update.py has no {name}")


def release_keys(source): return constant(source, "KEYS")


def files(work):
    r = {}
    def add(name, path): r[name] = Path(path).read_bytes()
    for f in sorted((ROOT / "device/app").iterdir()): add("2wist/app/" + f.name, f)
    add("2wist/app/2wist", work / "launcher/app/2wist"); add("2wist/app/armsx2_libretro.so", work / "armsx2_libretro.so")
    for base, to in ((work / "mesa-out", "2wist/app/mesa/"), (work / "launcher/menu", "2wist/menu/")):
        for f in sorted(base.rglob("*")):
            if f.is_file(): add(to + f.relative_to(base).as_posix(), f)
    add("2wist/LICENSE.txt", ROOT / "LICENSE"); r["2wist/NOTICES.txt"] = notices(work)
    add("2wist/INSTALL.txt", ROOT / "docs/INSTALL.txt"); add("2wist/INSTALL.ko.txt", ROOT / "docs/INSTALL.ko.txt")
    r["2wist/VERSION"] = (VERSION + "\n").encode()
    keys = release_keys(r["2wist/menu/update.py"])
    if len(set(keys)) != 2 or any(not re.fullmatch("[0-9a-f]{64}", k) for k in keys): raise SystemExit("update.py needs two public keys, see docs/release-signing.md")
    parts = constant(r["2wist/menu/update.py"], "PARTS"); own = [n[6:] for n in r if n.startswith("2wist/")]
    if {n.split("/")[0] for n in own} | {"FILES.txt"} != set(parts): raise SystemExit("The parts of the release and PARTS in update.py differ")
    if " ".join(parts) + ";" not in (ROOT / "device/tile/2wist.sh").read_text(encoding="utf8"): raise SystemExit("The tile does not know the same parts as update.py")
    r["2wist/FILES.txt"] = "".join(f"{hashlib.sha256(r['2wist/' + n]).hexdigest()}  {n}\n" for n in sorted(own)).encode()      # checked by update.py
    add("store/tiles/2wist.sh", ROOT / "device/tile/2wist.sh")
    for kind in ("box", "label"): add(f"store/tiles/media/{kind}/2wist.png", ROOT / "device/tile/2wist.png")
    return r


def main():
    work = Path(sys.argv[1]).resolve(); out = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else work
    r = files(work); assert EXEC <= r.keys(), EXEC - r.keys()
    for name, data in r.items():
        if name.endswith((".sh", ".env", ".cfg")): assert b"\r" not in data, name
        if name.endswith((".chd", ".iso", ".cso", ".bin", ".img", ".jpg", ".ps2", ".state")): raise SystemExit("Does not belong here: " + name)
        if data[:4] == b"\x7fELF": assert data[18:20] == b"\xb7\0", "not for arm64: " + name
    target = out / f"2wist-v{VERSION}-BananaOS-RG-DS.zip"
    with zipfile.ZipFile(target, "w") as z:
        for name, data in sorted(r.items()):
            i = zipfile.ZipInfo(name, STAMP); i.create_system = 3; i.external_attr = (0o100755 if name in EXEC else 0o100644) << 16
            z.writestr(i, data, zipfile.ZIP_DEFLATED, 9)
    print(hashlib.sha256(target.read_bytes()).hexdigest(), target.name, target.stat().st_size, len(r), "files")


if __name__ == "__main__": main()
