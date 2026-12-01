#!/usr/bin/env python3
"""Root installer for the trusted, prebuilt Games payload. No downloads or apt."""
from pathlib import Path
import argparse
import json
import os
import shutil
import socket
import subprocess
import time

parser=argparse.ArgumentParser();parser.add_argument('--stage',type=Path,required=True);parser.add_argument('--add',action='store_true');args=parser.parse_args()
assert os.geteuid()==0
assert subprocess.check_output(['dpkg','--print-architecture'],text=True).strip()=='arm64'
stage=args.stage.resolve();manifest=json.loads((stage/'catalogue.json').read_text())
assert manifest['version']==1 and len(manifest['games'])<=13
ids=[g['id'] for g in manifest['games']]
arcade={'dariusg','rayforce','uopoko','goldnaxe'}
assert len(set(ids))==len(ids) and set(ids)<=set(['hcl','ccleste','pinball','opengw','ascentdx','gunroar','deadcells','wipeoutxl','neverball'])|arcade
needs_mame=bool(arcade.intersection(ids))
if 'ascentdx' in ids:assert Path('/usr/bin/love').is_file(),'Install the documented LÖVE runtime first'
with socket.socket(socket.AF_UNIX) as s:
    s.settimeout(5);s.connect('/run/thinksmart-ui/control.sock');s.sendall(b'status\n');status=json.loads(s.makefile().readline())
assert not any(status.get(k,{}).get('busy') for k in ['games','calls','cast'])
assert not status.get('assistant',{}).get('active')
for binary in [stage/'thinksmart-gamepad']+[stage/g/'game' for g in ids]+[stage/g/'engine' for g in ['pinball','wipeoutxl','neverball'] if g in ids]+([stage/'mame/engine',stage/'mame/core.so'] if needs_mame else []):
    assert not binary.is_symlink() and binary.is_file()
    elf=binary.read_bytes()[:20];assert elf[:4]==b'\x7fELF' and int.from_bytes(elf[18:20],'little')==183
    binary.chmod(0o755)
    deps=subprocess.run(['ldd',str(binary)],capture_output=True,text=True)
    assert deps.returncode==0 and 'not found' not in deps.stdout,'Install the documented game runtime packages first'
destination=Path('/usr/local/share/thinksmart/games');destination.parent.mkdir(parents=True,exist_ok=True)
destination.parent.chmod(0o755)
backup=Path('/opt/thinksmart/backups')/time.strftime('%Y%m%d-%H%M%S-games');backup.mkdir(parents=True,mode=0o700)
existed=destination.exists()
if args.add:
    assert not needs_mame, 'Install shared arcade engines with the complete selection'
    assert existed and (destination/'catalogue.json').is_file(), 'Install the Games base first'
    previous=json.loads((destination/'catalogue.json').read_text())
    assert previous['version']==1
    rows={row['id']:row for row in previous['games']}
    rows.update({row['id']:row for row in manifest['games']})
    assert len(rows)<=13
    shutil.copy2(destination/'catalogue.json',backup/'catalogue.json')
    # Only selected games are replaced; unrelated binaries, assets and helpers stay in place.
    for name in ids:
        if (destination/name).exists():shutil.copytree(destination/name,backup/name)
    (backup/'selection.json').write_text(json.dumps(ids))
    rollback=backup/'rollback.py'
    rollback.write_text('''#!/usr/bin/env python3
from pathlib import Path
import json,shutil
base=Path(__file__).resolve().parent;root=Path('/usr/local/share/thinksmart/games')
for name in json.loads((base/'selection.json').read_text()):
 target=root/name
 if target.exists():shutil.rmtree(target)
 if (base/name).exists():shutil.copytree(base/name,target)
temp=root/'catalogue.rollback';shutil.copy2(base/'catalogue.json',temp);temp.replace(root/'catalogue.json')
print('Selected games restored; other games and writable saves preserved. Reopen Games.')
''');rollback.chmod(0o700)
    try:
        for name in ids:
            temporary=destination/(name+'.new')
            assert not temporary.exists(), 'Inspect an unfinished game installation first'
            shutil.copytree(stage/name,temporary)
            if name=='wipeoutxl' and not (temporary/'data').exists() and (destination/name/'data').is_dir():
                shutil.copytree(destination/name/'data',temporary/'data')
            for p in temporary.rglob('*'):
                assert not p.is_symlink()
                p.chmod(0o755 if p.is_dir() or p.name in ['game','engine'] else 0o644)
            temporary.chmod(0o755)
            if (destination/name).exists():shutil.rmtree(destination/name)
            temporary.replace(destination/name)
        temporary=destination/'catalogue.new'
        temporary.write_text(json.dumps({'version':1,'games':list(rows.values())},indent=2)+'\n')
        temporary.chmod(0o644);temporary.replace(destination/'catalogue.json')
    except BaseException:
        subprocess.run(['python3',str(rollback)],check=True)
        raise
    print(json.dumps({'installed':ids,'path':str(destination),'additive':True,'packagesChanged':False,
                      'modulesChanged':False,'savesPreserved':True,'rollback':str(rollback)}))
    raise SystemExit(0)
if existed:shutil.copytree(destination,backup/'games')
(backup/'rollback.py').write_text('''#!/usr/bin/env python3
from pathlib import Path
import shutil
base=Path(__file__).resolve().parent;target=Path('/usr/local/share/thinksmart/games')
if target.exists():shutil.rmtree(target)
if (base/'games').exists():shutil.copytree(base/'games',target)
print('Games restored. Restart the dashboard after stopping any active game.')
''');(backup/'rollback.py').chmod(0o700)
temporary=destination.with_name('games.new')
if temporary.exists():shutil.rmtree(temporary)
temporary.mkdir(mode=0o755)
temporary.chmod(0o755)
if destination.exists():
    for old in destination.iterdir():
        if old.is_dir() and old.name not in ids:shutil.copytree(old,temporary/old.name)
for name in ['catalogue.json','thinksmart-gamepad','gamecontrollerdb.txt','LICENSE.controller-db']:
    shutil.copy2(stage/name,temporary/name)
for name in ids:
    shutil.copytree(stage/name,temporary/name)
    if name=='wipeoutxl' and not (temporary/name/'data').exists() and (destination/name/'data').is_dir():
        shutil.copytree(destination/name/'data',temporary/name/'data')
    # Original Pinball files are supplied separately and must survive engine updates.
    if name=='pinball' and (destination/name).exists():
        for old in (destination/name).iterdir():
            if old.is_file() and old.suffix.lower() in ['.dat','.mid','.mds','.wav','.bmp'] and not (temporary/name/old.name).exists():shutil.copy2(old,temporary/name/old.name)
            if old.is_dir() and old.name.lower()=='sound':
                for asset in old.rglob('*'):
                    if not asset.is_file():continue
                    target=temporary/name/old.name/asset.relative_to(old)
                    if not target.exists():target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(asset,target)
if needs_mame:
    if (temporary/'mame').exists():shutil.rmtree(temporary/'mame')
    shutil.copytree(stage/'mame',temporary/'mame')
for p in temporary.rglob('*'):
    assert not p.is_symlink()
    p.chmod(0o755 if p.is_dir() or p.name in ['game','thinksmart-gamepad','engine'] else 0o644)
try:
    if destination.exists():shutil.rmtree(destination)
    temporary.replace(destination)
except BaseException:
    if existed and not destination.exists():shutil.copytree(backup/'games',destination)
    raise
print(json.dumps({'installed':ids,'path':str(destination),'packagesChanged':False,'modulesChanged':False,'savesPreserved':True,'rollback':str(backup/'rollback.py')}))
