#!/usr/bin/env python3
"""Install the optional calling backend/peer firewall using the chosen SSH wrapper.

Does not install the dashboard, change its layout, enable Assistant, or alter boot.
"""
import argparse
import hashlib
import io
import json
import pathlib
import shlex
import subprocess
import tarfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--config', type=pathlib.Path, required=True)
parser.add_argument('--ssh-wrapper', default=str(ROOT/'tools/thinksmart-ssh'))
args = parser.parse_args()
binary = ROOT/'build/calls-baresip/baresip'
payload = io.BytesIO()
with tarfile.open(fileobj=payload, mode='w') as tar:
    for name, data, mode in [('baresip', binary.read_bytes(), 0o755),
                             ('LICENSE.baresip', (ROOT/'upstream/calls/baresip-4.13.0/LICENSE').read_bytes(), 0o644),
                             ('LICENSE.libre', (ROOT/'upstream/calls/re-4.13.0/LICENSE').read_bytes(), 0o644),
                             ('SOURCE.json', json.dumps({'baresip':'4.13.0','libre':'4.13.0','sources':'https://github.com/baresip','hashes':'tools/fetch-calls.py','bridgeLicence':'MIT','systemCodecLicences':'/usr/share/doc/libavcodec61/copyright'}).encode(), 0o644),
                             ('calls.json', args.config.read_bytes(), 0o600),
                             ('install.py', (ROOT/'app/deploy/calls/install.py').read_bytes(), 0o700),
                             ('firewall.py', (ROOT/'app/deploy/calls/firewall.py').read_bytes(), 0o700)]:
        entry=tarfile.TarInfo(name);entry.size=len(data);entry.mode=mode
        tar.addfile(entry,io.BytesIO(data))
data=payload.getvalue();digest=hashlib.sha256(data).hexdigest()
remote='''import hashlib,io,os,pathlib,subprocess,sys,tarfile
os.umask(0o077)
data=sys.stdin.buffer.read()
assert hashlib.sha256(data).hexdigest()==DIGEST
stage=pathlib.Path('/opt/thinksmart/staging/calls')
stage.mkdir(parents=True,exist_ok=True,mode=0o700)
with tarfile.open(fileobj=io.BytesIO(data)) as tar:tar.extractall(stage,filter='data')
subprocess.run(['python3',str(stage/'install.py'),'--stage',str(stage)],check=True)
'''.replace('DIGEST',repr(digest))
result=subprocess.run([args.ssh_wrapper,'python3 -c '+shlex.quote(remote)],input=data,capture_output=True)
if result.returncode:
    raise SystemExit('Calling backend installation failed; inspect device staging privately. No credentials printed.')
print(result.stdout.decode())
