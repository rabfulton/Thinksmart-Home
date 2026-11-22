#!/usr/bin/env python3
"""Run on an inspected Debian ThinkSmart as root, after staging verified files."""
import argparse
import hashlib
import ipaddress
import json
import os
import pathlib
import pwd
import shutil
import socket
import subprocess
import time

parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--stage',type=pathlib.Path,required=True)
stage=parser.parse_args().stage
assert os.geteuid()==0
if pathlib.Path('/run/thinksmart-ui/control.sock').exists():
    with socket.socket(socket.AF_UNIX) as client:
        client.settimeout(4);client.connect('/run/thinksmart-ui/control.sock');client.sendall(b'status\n');data=b''
        while b'\n' not in data:data+=client.recv(65536)
    assert not json.loads(data).get('calls',{}).get('busy'),'Call in progress; update deferred'
saved=pathlib.Path('/var/lib/thinksmart-home/.config/ThinkSmart/Home/calls.json')
# Touch-edited contacts/preferences belong to the user. A backend upgrade never
# replaces them with a stale host copy.
config=json.loads((saved if saved.exists() else stage/'calls.json').read_text());tailnet=ipaddress.ip_network('100.64.0.0/10')
local=ipaddress.ip_address(config['localAddress']);assert local in tailnet
interfaces=json.loads(subprocess.check_output(['ip','-j','address','show','tailscale0']))
assert str(local) in [a['local'] for interface in interfaces for a in interface['addr_info']], 'Local address is not assigned to this device'
peers=config['peers'];assert len(peers)<=16
ids=set();addresses=set()
for peer in peers:
    address=ipaddress.ip_address(peer['address']);assert address in tailnet and address!=local and address not in addresses
    port=peer.get('port',5060);assert type(port) is int and 1<=port<=65535
    addresses.add(address)
    assert isinstance(peer['name'],str) and 0<len(peer['name'].strip())<=80
    assert isinstance(peer['id'],str) and 0<len(peer['id'])<=64 and peer['id'] not in ids
    ids.add(peer['id'])
assert 'not found' not in subprocess.check_output(['ldd',str(stage/'baresip')],text=True)
destinations={
    'baresip':pathlib.Path('/usr/local/libexec/thinksmart-calls/baresip'),
    'calls.json':pathlib.Path('/var/lib/thinksmart-home/.config/ThinkSmart/Home/calls.json'),
    'firewall.py':pathlib.Path('/usr/local/libexec/thinksmart-calls-firewall'),
    'service':pathlib.Path('/etc/systemd/system/thinksmart-calls-firewall.service'),
    'update-service':pathlib.Path('/etc/systemd/system/thinksmart-calls-update.service'),
    'update-path':pathlib.Path('/etc/systemd/system/thinksmart-calls-update.path'),
    'LICENSE.baresip':pathlib.Path('/usr/local/share/thinksmart/calls/LICENSE.baresip'),
    'LICENSE.libre':pathlib.Path('/usr/local/share/thinksmart/calls/LICENSE.libre'),
    'SOURCE.json':pathlib.Path('/usr/local/share/thinksmart/calls/SOURCE.json'),
}
backup=pathlib.Path('/opt/thinksmart/backups')/time.strftime('%Y%m%d-%H%M%S-calls-backend');backup.mkdir(parents=True,mode=0o700)
existed={name:path.exists() for name,path in destinations.items()}
for name,path in destinations.items():
    if path.exists():shutil.copy2(path,backup/name)
(backup/'manifest.json').write_text(json.dumps({'paths':{n:str(p) for n,p in destinations.items()},'existed':existed}))
(backup/'rollback.py').write_text('''#!/usr/bin/env python3
import json,pathlib,shutil,subprocess
base=pathlib.Path(__file__).resolve().parent;data=json.loads((base/'manifest.json').read_text())
subprocess.run(['systemctl','stop','thinksmart-home'],check=True)
subprocess.run(['systemctl','disable','--now','thinksmart-calls-update.path','thinksmart-calls-firewall'],check=False)
subprocess.run(['systemctl','stop','thinksmart-calls-update.service'],check=False)
subprocess.run(['python3','/usr/local/libexec/thinksmart-calls-firewall','--remove'],check=False)
pathlib.Path('/run/thinksmart-calls-firewall.ready').unlink(missing_ok=True)
for name,path in data['paths'].items():
 p=pathlib.Path(path)
 if data['existed'][name]:shutil.copy2(base/name,p)
 else:p.unlink(missing_ok=True)
subprocess.run(['systemctl','daemon-reload'],check=True)
if data['existed']['service']:subprocess.run(['systemctl','enable','--now','thinksmart-calls-firewall'],check=True)
if data['existed']['update-path']:subprocess.run(['systemctl','enable','--now','thinksmart-calls-update.path'],check=True)
subprocess.run(['systemctl','start','thinksmart-home'],check=True)
''');(backup/'rollback.py').chmod(0o700)
try:
    for name in ['baresip','calls.json','firewall.py','LICENSE.baresip','LICENSE.libre','SOURCE.json']:
        if name=='calls.json' and saved.exists():continue
        path=destinations[name];path.parent.mkdir(parents=True,exist_ok=True)
        temp=path.with_name(path.name+'.calls-new');shutil.copy2(stage/name,temp);temp.chmod(0o600 if name=='calls.json' else 0o644 if name.startswith('LICENSE.') or name=='SOURCE.json' else 0o755);temp.replace(path)
    destinations['baresip'].parent.chmod(0o755)
    destinations['LICENSE.baresip'].parent.chmod(0o755)
    account=pwd.getpwnam('thinksmart');os.chown(destinations['calls.json'],account.pw_uid,account.pw_gid)
    destinations['service'].write_text('''[Unit]
Description=ThinkSmart private calling peer firewall
Before=thinksmart-home.service
After=tailscaled.service nftables.service
[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/usr/bin/python3 /usr/local/libexec/thinksmart-calls-firewall
[Install]
WantedBy=multi-user.target
''')
    destinations['update-service'].write_text('[Unit]\nDescription=Apply edited ThinkSmart calling contacts\nAfter=tailscaled.service nftables.service\n[Service]\nType=oneshot\nExecStart=/usr/bin/python3 /usr/local/libexec/thinksmart-calls-firewall\n')
    destinations['update-path'].write_text('[Unit]\nDescription=Watch ThinkSmart calling contacts for edits\n[Path]\nPathChanged=/var/lib/thinksmart-home/.config/ThinkSmart/Home/calls.json\nUnit=thinksmart-calls-update.service\n[Install]\nWantedBy=multi-user.target\n')
    subprocess.run(['systemctl','daemon-reload'],check=True)
    subprocess.run(['systemctl','enable','thinksmart-calls-firewall'],check=True,stdout=subprocess.DEVNULL)
    subprocess.run(['systemctl','restart','thinksmart-calls-firewall'],check=True)
    subprocess.run(['systemctl','enable','--now','thinksmart-calls-update.path'],check=True,stdout=subprocess.DEVNULL)
except BaseException:
    subprocess.run(['python3',str(backup/'rollback.py')],check=True);raise
print(json.dumps({'installed':True,'cameraChanged':False,'backup':str(backup),'backendSha256':hashlib.sha256(destinations['baresip'].read_bytes()).hexdigest()}))
