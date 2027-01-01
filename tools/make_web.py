#!/usr/bin/env python3
"""Put a release's files and a manifest beside the update page in web/.

    python tools/make_web.py --dist dist --tag v1.56.38-Uber --out site

`dist` holds the release's files. The result is the whole site, ready to
publish. .github/workflows/pages.yml runs it; `python -m http.server -d site`
shows it on a PC (browsers allow USB from localhost).
"""
import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path

ENV = "cyd32c"
# As in the esptool command in the README. NVS (0x9000 to 0xdfff), where the
# settings are, lies between the second and the third.
PARTS = [("bootloader", 0x1000), ("partitions", 0x8000), ("boot_app0", 0xE000), ("firmware", 0x10000)]
ROOT = Path(__file__).resolve().parent.parent


def notes(tag):
    f = ROOT / ".github/release-notes" / (tag + ".md")
    if not f.exists():
        return []
    text = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", f.read_text(encoding="utf-8"))
    return [re.sub(r"[*`]", "", m).strip() for m in re.findall(r"^- (.*)$", text, re.M)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dist", required=True, type=Path)
    ap.add_argument("--tag", required=True)
    ap.add_argument("--out", required=True, type=Path)
    a = ap.parse_args()

    shutil.copytree(ROOT / "web", a.out, dirs_exist_ok=True)
    fw = a.out / "firmware"
    fw.mkdir(exist_ok=True)
    parts = []
    for name, address in PARTS:
        src = a.dist / f"uberwatch-{ENV}-{name}.bin"
        data = src.read_bytes()
        if name == "firmware" and (data[:1] != b"\xe9" or a.tag.encode() not in data):
            raise SystemExit(f"{src} is not {a.tag}")
        if len(data) % 4:
            raise SystemExit(f"{src}: esptool-js would pad it, and its md5 would not match")
        (fw / src.name).write_bytes(data)
        parts.append({"file": src.name, "address": address, "sha256": hashlib.sha256(data).hexdigest(),
                      "md5": hashlib.md5(data).hexdigest()})   # the board answers with this one
    manifest = {"version": a.tag, "board": ENV, "parts": parts, "notes": notes(a.tag)}
    (fw / "manifest.json").write_text(json.dumps(manifest, indent=1), encoding="utf-8")
    print(f"{a.out}: {a.tag}, {len(parts)} files")


if __name__ == "__main__":
    main()
