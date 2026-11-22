#!/usr/bin/env python3
"""Fetch the pinned LGPL-2.1-or-later MiracleCast source; no receiver binaries."""
from pathlib import Path
import hashlib
import tarfile
import urllib.request

ROOT=Path(__file__).resolve().parents[1]
COMMIT='0b7f1f1f6586dc65ff480f3cda5c2170a70aa020'
SHA256='114b0ffe462d3a4c158b0dd40df6bead4aca9dae495d7c506497f4ee8edb10d8'

def fetch():
    base=ROOT/'upstream/miraclecast';base.mkdir(parents=True,exist_ok=True)
    archive=base/(COMMIT+'.tar.gz')
    if not archive.exists():
        with urllib.request.urlopen('https://codeload.github.com/albfan/miraclecast/tar.gz/'+COMMIT,timeout=60) as source:
            archive.write_bytes(source.read())
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=SHA256:raise ValueError('MiracleCast source checksum mismatch')
    with tarfile.open(archive) as source:source.extractall(base,filter='data')
    print('Verified MiracleCast '+COMMIT)

if __name__=='__main__':fetch()
