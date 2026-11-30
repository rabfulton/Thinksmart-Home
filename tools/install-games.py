#!/usr/bin/env python3
"""Install selected prebuilt games; does not change modules, layout or packages."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import io
import json
import shlex
import subprocess
import tarfile

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--config',type=Path,required=True)
parser.add_argument('--ssh-wrapper',required=True)
parser.add_argument('--add',action='store_true',help='Add native games while preserving the installed catalogue and shared helpers')
args=parser.parse_args()
spec=importlib.util.spec_from_file_location('games_build',ROOT/'tools/build-games.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
selected=[g['id'] for g in module.selection(args.config)]
needs_mame=any(g.get('backend')=='mame' for g in module.selection(args.config))
dist=ROOT/'build/games-dist-arm64'
manifest=json.loads((dist/'catalogue.json').read_text())
if selected!=[g['id'] for g in manifest['games']]:
    raise SystemExit('Build this selection before installing it')
files={name:dist/name for name in ['catalogue.json','thinksmart-gamepad','gamecontrollerdb.txt','LICENSE.controller-db']}
for name in selected:
    for p in (dist/name).rglob('*'):
        if p.is_file():
            if p.is_symlink():raise ValueError('Unexpected symlink in game payload')
            files[p.relative_to(dist).as_posix()]=p
if needs_mame:
    for p in (dist/'mame').rglob('*'):
        if p.is_file():
            if p.is_symlink():raise ValueError('Unexpected symlink in MAME payload')
            files[p.relative_to(dist).as_posix()]=p
files['install.py']=ROOT/'app/deploy/games/install.py'
payload=io.BytesIO()
with tarfile.open(fileobj=payload,mode='w:gz') as tar:
    for name,p in files.items():
        entry=tarfile.TarInfo(name);data=p.read_bytes();entry.size=len(data);entry.mode=0o755 if name.endswith('/game') or name in ['thinksmart-gamepad','mame/engine'] else 0o644;tar.addfile(entry,io.BytesIO(data))
data=payload.getvalue();digest=hashlib.sha256(data).hexdigest()
remote='''import hashlib,io,pathlib,sys,tarfile,subprocess,os,shutil
os.umask(0o077)
data=sys.stdin.buffer.read();assert hashlib.sha256(data).hexdigest()==DIGEST
stage=pathlib.Path('/opt/thinksmart/staging/games')
if stage.exists():shutil.rmtree(stage)
stage.mkdir(parents=True,mode=0o700)
with tarfile.open(fileobj=io.BytesIO(data)) as tar:tar.extractall(stage,filter='data')
subprocess.run(['python3',str(stage/'install.py'),'--stage',str(stage)]+ADD,check=True)
'''.replace('DIGEST',repr(digest))
remote=remote.replace('ADD',repr(['--add'] if args.add else []))
r=subprocess.run([args.ssh_wrapper,'python3 -c '+shlex.quote(remote)],input=data,capture_output=True)
if r.returncode:
    raise SystemExit('Games installation failed. Inspect /opt/thinksmart/staging/games privately; configuration was not changed.')
print(r.stdout.decode())
