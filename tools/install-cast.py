#!/usr/bin/env python3
"""Install only the optional Miracast backend/helpers; preserve modules and layout."""
from pathlib import Path
import argparse
import hashlib
import io
import json
import shlex
import subprocess
import tarfile

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--config',type=Path,required=True);parser.add_argument('--ssh-wrapper',default=str(ROOT/'tools/thinksmart-ssh'));args=parser.parse_args()
source=ROOT/'upstream/miraclecast/miraclecast-0b7f1f1f6586dc65ff480f3cda5c2170a70aa020'
files={
    'bin/miracle-wifid':ROOT/'build/cast-arm64/src/wifi/miracle-wifid',
    'bin/miracle-sinkctl':ROOT/'build/cast-arm64/src/ctl/miracle-sinkctl',
    'bin/miracle-dhcp':ROOT/'build/cast-arm64/src/dhcp/miracle-dhcp',
    'LICENSE.MiracleCast':source/'COPYING',
    'dbus.conf':source/'res/org.freedesktop.miracle.conf',
    'cast.json':args.config,
}
for p in (ROOT/'app/deploy/cast').glob('*'):
    if p.suffix in ['.py','.service','.socket']:files[p.name]=p
payload=io.BytesIO()
with tarfile.open(fileobj=payload,mode='w') as tar:
    for name,p in files.items():
        entry=tarfile.TarInfo(name);data=p.read_bytes();entry.size=len(data);entry.mode=0o600 if name=='cast.json' else 0o755 if name.startswith('bin/') or p.suffix=='.py' else 0o644;tar.addfile(entry,io.BytesIO(data))
data=payload.getvalue();digest=hashlib.sha256(data).hexdigest()
remote='''import hashlib,io,pathlib,sys,tarfile,subprocess,os
os.umask(0o077)
data=sys.stdin.buffer.read();assert hashlib.sha256(data).hexdigest()==DIGEST
stage=pathlib.Path('/opt/thinksmart/staging/cast');stage.mkdir(parents=True,exist_ok=True,mode=0o700)
with tarfile.open(fileobj=io.BytesIO(data)) as tar:tar.extractall(stage,filter='data')
subprocess.run(['python3',str(stage/'install.py'),'--stage',str(stage)],check=True)
'''.replace('DIGEST',repr(digest))
r=subprocess.run([args.ssh_wrapper,'python3 -c '+shlex.quote(remote)],input=data,capture_output=True)
if r.returncode:raise SystemExit('Screen Cast installation failed; inspect device staging privately. No credentials printed.')
print(r.stdout.decode())
