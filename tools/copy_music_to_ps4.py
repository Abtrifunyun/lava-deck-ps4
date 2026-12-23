import argparse
import ftplib
import os
import sys
import time
import unicodedata

MUSIC = (".mp3", ".flac", ".m4a", ".aac", ".ogg", ".opus", ".wav", ".wma", ".aif", ".aiff", ".ape", ".wv", ".alac")
PICTURES = (".jpg", ".jpeg", ".png")
BLOCK = 1024 * 1024


def plain(name):
    text = unicodedata.normalize("NFKD", name)
    return "".join(c for c in text if ord(c) < 128).strip() or "unnamed"


class Console:
    def __init__(self, host, port):
        self.host = host
        self.port = port
        self.ftp = None
        self.made = set()

    def connect(self):
        self.close()
        self.ftp = ftplib.FTP(encoding="utf-8")
        self.ftp.connect(self.host, self.port, timeout=60)
        self.ftp.login()
        self.ftp.voidcmd("TYPE I")

    def close(self):
        if self.ftp:
            try:
                self.ftp.quit()
            except Exception:
                pass
        self.ftp = None

    def size(self, path):
        try:
            return self.ftp.size(path)
        except ftplib.error_perm:
            return None

    def make_folder(self, path):
        if path in self.made:
            return
        parts = [p for p in path.split("/") if p]
        for i in range(1, len(parts) + 1):
            folder = "/" + "/".join(parts[:i])
            if folder in self.made:
                continue
            try:
                self.ftp.cwd(folder)
            except ftplib.error_perm:
                self.ftp.mkd(folder)
            self.made.add(folder)
        self.ftp.cwd("/")

    def send(self, local, remote):
        with open(local, "rb") as source:
            self.ftp.storbinary("STOR " + remote, source, blocksize=BLOCK)


def find_files(root, match):
    found = []
    for folder, folders, files in os.walk(root):
        folders[:] = sorted(f for f in folders if not f.startswith("."))
        for name in sorted(files):
            if name.startswith(".") or not name.lower().endswith(MUSIC + PICTURES):
                continue
            path = os.path.join(folder, name)
            if match and match.lower() not in path.lower():
                continue
            found.append((path, os.path.getsize(path)))
    return found


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("source")
    parser.add_argument("host", help="the PS4's network address")
    parser.add_argument("--to", default="/data/Music")
    parser.add_argument("--port", type=int, default=2121)
    parser.add_argument("--match", default="")
    parser.add_argument("--first", type=int, default=0)
    parser.add_argument("--only", default="", help="a text file with one path per line, relative to the source")
    args = parser.parse_args()

    files = find_files(args.source, args.match)
    if args.only:
        with open(args.only, encoding="utf-8") as listed:
            wanted = {line.strip().replace("\\", "/") for line in listed if line.strip()}
        files = [f for f in files if os.path.relpath(f[0], args.source).replace("\\", "/") in wanted]
    if args.first:
        files = files[:args.first]
    total = sum(size for _, size in files)
    print(f"{len(files)} files, {total / 2**30:.2f} GB, from {args.source} to {args.host}:{args.to}", flush=True)

    console = Console(args.host, args.port)
    console.connect()
    done = sent = skipped = 0
    failed, renamed = [], []
    started = time.time()

    for index, (local, size) in enumerate(files, 1):
        relative = os.path.relpath(local, args.source).replace("\\", "/")
        remote = args.to.rstrip("/") + "/" + relative
        result = "FAILED"
        for attempt in range(1, 4):
            try:
                if console.size(remote) == size:
                    result = "already there"
                    skipped += 1
                    break
                console.make_folder(remote.rsplit("/", 1)[0])
                console.send(local, remote)
                if console.size(remote) == size:
                    result = "ok"
                    sent += size
                    break
                result = "FAILED: size on the console differs"
            except Exception as error:
                result = f"FAILED: {type(error).__name__}: {error}"
                if attempt == 2 and plain(relative) != relative:
                    remote = args.to.rstrip("/") + "/" + plain(relative)
                    renamed.append((relative, plain(relative)))
                time.sleep(2)
                try:
                    console.connect()
                except Exception as again:
                    result += f" (reconnect: {again})"
        if result.startswith("FAILED"):
            failed.append((relative, result))
        done += size
        elapsed = max(time.time() - started, 0.001)
        print(f"[{index:4d}/{len(files)}] {done / 2**30:6.2f} of {total / 2**30:.2f} GB, "
              f"{sent / 2**20 / elapsed:5.1f} MB/s  {result}  {relative.encode('ascii', 'backslashreplace').decode()}",
              flush=True)
        if len(failed) >= 25:
            print("STOPPED: too many failures", flush=True)
            break

    console.close()
    print(f"DONE: {len(files) - len(failed) - skipped} copied, {skipped} already there, {len(failed)} failed, "
          f"{sent / 2**30:.2f} GB sent in {(time.time() - started) / 60:.1f} minutes", flush=True)
    for old, new in renamed:
        print("RENAMED:", old.encode("ascii", "backslashreplace").decode(), "->", new, flush=True)
    for name, why in failed:
        print("FAILED FILE:", name.encode("ascii", "backslashreplace").decode(), "|", why, flush=True)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
