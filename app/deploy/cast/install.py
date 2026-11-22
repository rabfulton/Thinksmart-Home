#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Guarded optional backend deployment. Does not enable casting or alter Wi-Fi."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import os
import shutil
import socket
import subprocess
import time

parser=argparse.ArgumentParser();parser.add_argument('--stage',type=Path,required=True);args=parser.parse_args();stage=args.stage.resolve()
assert os.geteuid()==0
spec=importlib.util.spec_from_file_location('cast_recovery',stage/'recovery.py');helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
with socket.socket(socket.AF_UNIX) as client:
    client.settimeout(5);client.connect('/run/thinksmart-ui/control.sock');client.sendall(b'status\n');status=json.loads(client.makefile().readline())
assert not status.get('calls',{}).get('busy') and not status.get('cast',{}).get('busy'),'End the active call/cast first'
assert not Path('/var/lib/thinksmart-cast/recovery.json').exists(),'Recover the existing Wi-Fi lease before updating'
base=Path('/usr/local/libexec/thinksmart-cast');config=Path('/etc/thinksmart/cast.json')
cfg=helper.config(config if config.exists() else stage/'cast.json')
assert (Path('/sys/class/net')/cfg['interface']/'phy80211').exists(),'Configured interface is not Wi-Fi'
for executable in ['nmcli','wpa_supplicant','iw','nft','busctl']:
    assert shutil.which(executable),'Missing runtime dependency: '+executable
for name in ['miracle-wifid','miracle-sinkctl','miracle-dhcp']:
    linked=subprocess.check_output(['ldd',str(stage/'bin'/name)],text=True);assert 'not found' not in linked,'Missing backend library'
destinations={
    **{name:base/'bin'/name for name in ['miracle-wifid','miracle-sinkctl','miracle-dhcp']},
    **{name:base/name for name in ['receiver.py','viewer.py','recovery.py']},
    **{name:Path('/etc/systemd/system')/name for name in ['thinksmart-cast.socket','thinksmart-cast@.service','thinksmart-cast-recover.service']},
    'dbus.conf':Path('/etc/dbus-1/system.d/thinksmart-cast.conf'),
    'LICENSE.MiracleCast':Path('/usr/local/share/thinksmart/cast/LICENSE.MiracleCast'),
    'cast.json':config,
}
backup=Path('/opt/thinksmart/backups')/time.strftime('%Y%m%d-%H%M%S-cast-backend');backup.mkdir(parents=True,mode=0o700)
existed={name:p.exists() for name,p in destinations.items()}
for name,path in destinations.items():
    if path.exists():shutil.copy2(path,backup/name)
ini=Path('/etc/thinksmart/cast-receiver.conf')
if ini.exists():shutil.copy2(ini,backup/'cast-receiver.conf')
manifest={'paths':{k:str(v) for k,v in destinations.items()},'existed':existed,'iniExisted':ini.exists()};(backup/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(backup/'rollback.py').write_text('''#!/usr/bin/env python3
from pathlib import Path
import json,shutil,subprocess
base=Path(__file__).resolve().parent;data=json.loads((base/'manifest.json').read_text())
subprocess.run(['systemctl','disable','--now','thinksmart-cast.socket'],check=False)
subprocess.run(['python3','/usr/local/libexec/thinksmart-cast/recovery.py'],check=True)
for name,destination in data['paths'].items():
 p=Path(destination)
 if data['existed'][name]:shutil.copy2(base/name,p)
 else:p.unlink(missing_ok=True)
p=Path('/etc/thinksmart/cast-receiver.conf')
if data['iniExisted']:shutil.copy2(base/'cast-receiver.conf',p)
else:p.unlink(missing_ok=True)
subprocess.run(['systemctl','daemon-reload'],check=True)
subprocess.run(['systemctl','reload','dbus'],check=True)
if data['existed']['thinksmart-cast.socket']:subprocess.run(['systemctl','enable','--now','thinksmart-cast.socket'],check=True)
''');(backup/'rollback.py').chmod(0o700)
for name,path in destinations.items():
    if name=='cast.json' and path.exists():continue
    source=stage/('bin/'+name if name in ['miracle-wifid','miracle-sinkctl','miracle-dhcp'] else name)
    path.parent.mkdir(parents=True,exist_ok=True);temporary=path.with_name(path.name+'.cast-new');shutil.copy2(source,temporary);temporary.chmod(0o600 if name=='cast.json' else 0o755 if name.endswith('.py') or name.startswith('miracle-') else 0o644);temporary.replace(path)
name=cfg['name'].replace('\\','\\\\')
ini.write_text('[sinkctl]\nname='+name+'\nextends.wfd_video_formats=28 00 01 01 00000021 00000000 00000000 00 0000 0000 00 none none\nextends.wfd_audio_codecs=LPCM 00000002 00, AAC 00000001 00\n');ini.chmod(0o644)
Path('/var/lib/thinksmart-cast').mkdir(mode=0o700,exist_ok=True)
subprocess.run(['systemctl','daemon-reload'],check=True);subprocess.run(['systemctl','reload','dbus'],check=True)
subprocess.run(['systemctl','enable','thinksmart-cast-recover.service'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
subprocess.run(['systemctl','enable','--now','thinksmart-cast.socket'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
print(json.dumps({'installed':True,'networkChanged':False,'moduleEnabledByInstaller':False,'backup':str(backup),'rollback':str(backup/'rollback.py'),'backendSha256':{n:hashlib.sha256((base/'bin'/n).read_bytes()).hexdigest() for n in ['miracle-wifid','miracle-sinkctl','miracle-dhcp']}}))
