#!/usr/bin/env python3
"""Sign a release's firmware for updates over WiFi.

    OTA_SIGNING_KEY="$(cat key.pem)" python tools/sign_release.py --dist dist

Makes uberwatch-<env>-firmware.sig beside each uberwatch-<env>-firmware.bin, and
checks it against the public key the boards have (include/ota_pubkey.h). With no
key there yet it does nothing. With one there, a missing or a wrong private key is
an error: that release could never be installed over WiFi.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "include/ota_pubkey.h"
# What comes before the 65 bytes of a P-256 public key in DER.
DER = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d030107034200")


def header_key():
    """The public key in the header, in DER; None while there is none."""
    text = HEADER.read_text(encoding="utf-8")
    if not re.search(r"^#define OTA_KEY_SET 1\b", text, re.M):
        return None
    point = bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})\b", text.split("OTA_PUBKEY_POINT[65]")[1]))
    if len(point) != 65 or point[0] != 4:
        raise SystemExit(f"{HEADER}: the key is not 65 bytes that start with 0x04")
    return DER + point


def signed_by_header(env, image, sig):
    key = header_key()
    if key is None:
        return False
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        (d / "pub.der").write_bytes(key)
        (d / "msg").write_bytes(b"SQWOTA1\n" + env.encode() + b"\n" + image)
        (d / "sig").write_bytes(sig)
        r = subprocess.run(["openssl", "dgst", "-sha256", "-verify", d / "pub.der", "-keyform", "DER",
                            "-signature", d / "sig", d / "msg"], capture_output=True)
    return r.returncode == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dist", required=True, type=Path)
    a = ap.parse_args()
    if header_key() is None:
        print("include/ota_pubkey.h has no key yet: this release updates over USB only")
        return
    pem = os.environ.get("OTA_SIGNING_KEY", "").strip()
    if not pem:
        raise SystemExit("::error::include/ota_pubkey.h has a key, but the OTA_SIGNING_KEY secret is missing. "
                         "Add it under Settings > Secrets and variables > Actions, then run this again.")
    images = sorted(a.dist.glob("uberwatch-*-firmware.bin"))
    if not images:
        raise SystemExit(f"::error::no firmware in {a.dist}")
    fd, path = tempfile.mkstemp(suffix=".pem")      # only its owner can read it
    try:
        with os.fdopen(fd, "w", newline="\n") as f:
            f.write(pem.replace("\r\n", "\n") + "\n")
        for b in images:
            env = b.name[len("uberwatch-"):-len("-firmware.bin")]
            sig = b.with_suffix(".sig")
            subprocess.run([sys.executable, ROOT / "tools/sign_firmware.py", "--key", path, "--env", env,
                            "--bin", b, "--out", sig], check=True)
            if not signed_by_header(env, b.read_bytes(), sig.read_bytes()):
                raise SystemExit("::error::OTA_SIGNING_KEY is not the other half of the key in include/ota_pubkey.h")
    finally:
        os.remove(path)


if __name__ == "__main__":
    main()
