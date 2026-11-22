#!/usr/bin/env python3
"""Fetch the exact BSD-licensed SIP sources; never vendor binaries or credentials."""
import hashlib
import pathlib
import tarfile
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCES = {
    "re": "3e62b66cb833f22561ec3351647efb3c488766978d72f56de1039a7e5ddf70a9",
    "baresip": "688dbb92844340c2dd8dab7d93aaebccb3aa433af9215bb099ca598fafc0e0a2",
}
for name, digest in SOURCES.items():
    archive = ROOT / "upstream/calls" / f"{name}-4.13.0.tar.gz"
    archive.parent.mkdir(parents=True, exist_ok=True)
    if not archive.exists():
        archive.write_bytes(urllib.request.urlopen(
            f"https://codeload.github.com/baresip/{name}/tar.gz/refs/tags/v4.13.0",
            timeout=60).read())
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Checksum mismatch: {archive.name}")
    with tarfile.open(archive) as source:
        source.extractall(archive.parent, filter="data")
    print(f"Verified {name} 4.13.0")
