import argparse
import hashlib
import json
import os
import sys
import tarfile
import urllib.request

META = {".PKGINFO", ".MTREE", ".BUILDINFO", ".INSTALL"}
HERE = os.path.dirname(os.path.abspath(__file__))


def sha256_of(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def is_good(path, pkg):
    return os.path.isfile(path) and os.path.getsize(path) == pkg["size"] and sha256_of(path) == pkg["sha256"]


def fetch(url, path, pkg):
    part = path + ".part"
    with urllib.request.urlopen(url, timeout=120) as r, open(part, "wb") as out:
        while True:
            chunk = r.read(1 << 20)
            if not chunk:
                break
            out.write(chunk)
    if not is_good(part, pkg):
        os.remove(part)
        raise RuntimeError(f"checksum or size mismatch for {pkg['file']}")
    os.replace(part, path)


def safe_members(tf, name):
    members = []
    for m in tf.getmembers():
        if m.name in META:
            continue
        parts = m.name.split("/")
        if m.name.startswith("/") or ".." in parts or m.issym() or m.islnk():
            raise RuntimeError(f"refusing unsafe entry in {name}: {m.name}")
        if not (m.isfile() or m.isdir()):
            raise RuntimeError(f"refusing special entry in {name}: {m.name}")
        members.append(m)
    return members


def main():
    ap = argparse.ArgumentParser(description="Download, verify and unpack the pinned pacbrew PS4 libraries for building pPlay on Windows.")
    ap.add_argument("--dest", default=r"C:\PS4Dev\pacbrew-ps4", help="unpack root (files land under opt/pacbrew/ps4/openorbis)")
    ap.add_argument("--cache", default=r"C:\PS4Dev\dl\pacbrew\pkgs", help="folder for the downloaded .pkg.tar.xz archives")
    ap.add_argument("--lock", default=os.path.join(HERE, "ps4-libs.lock.json"), help="pinned package list")
    args = ap.parse_args()

    lock = json.load(open(args.lock, encoding="utf-8"))
    os.makedirs(args.cache, exist_ok=True)
    os.makedirs(args.dest, exist_ok=True)

    total = sum(p["size"] for p in lock["packages"])
    print(f"{len(lock['packages'])} packages, {total:,} bytes, from {lock['base_url']}")

    for p in lock["packages"]:
        path = os.path.join(args.cache, p["file"])
        if is_good(path, p):
            print(f"  cached    {p['file']}")
            continue
        print(f"  download  {p['file']} ({p['size']:,} bytes)")
        fetch(lock["base_url"] + p["file"], path, p)

    for p in lock["packages"]:
        path = os.path.join(args.cache, p["file"])
        with tarfile.open(path, "r:xz") as tf:
            tf.extractall(args.dest, members=safe_members(tf, p["file"]), filter="data")
        print(f"  unpacked  {p['name']} {p['version']}")

    sysroot = os.path.normpath(os.path.join(args.dest, "opt", "pacbrew", "ps4", "openorbis"))
    print("\nDone. In your build shell set:")
    print(f'  $env:OPENORBIS = "{sysroot}"')
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as e:
        print(f"ERROR: {e}", file=sys.stderr)
        sys.exit(1)
