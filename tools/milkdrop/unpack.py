import sys, tarfile, time, os
src, dst, strip = sys.argv[1], sys.argv[2], int(sys.argv[3])
keep = sys.argv[4:]
t = time.time(); n = skipped = 0
with tarfile.open(src, "r|*") as tf:
    for m in tf:
        parts = m.name.split("/")[strip:]
        if not parts: continue
        name = "/".join(parts)
        if keep and not any(name == k or name.startswith(k + "/") for k in keep): continue
        if m.issym() or m.islnk():
            skipped += 1
            print("link", name, "->", m.linkname); continue
        m.name = name
        tf.extract(m, dst, filter="data"); n += 1
print(os.path.basename(src), n, "entries", skipped, "links skipped", round(time.time() - t), "s")
