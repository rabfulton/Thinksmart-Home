#!/usr/bin/env python3
"""Optional, exact-kernel camera setup. Trial boot restores normal boot before probing.

Prepare installs libcamera and verified artifacts, but does not select the DTB.
Trial selects it for one boot with sensor autoload blacklisted. Commit is separate.
"""
import argparse
import hashlib
import grp
import json
import os
import pathlib
import platform
import re
import shutil
import socket
import subprocess
import time

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('action',choices=['prepare','trial','commit'])
parser.add_argument('--stage',type=pathlib.Path,default=pathlib.Path('/opt/thinksmart/staging/calls-camera'))
args=parser.parse_args();os.umask(0o077)
assert os.geteuid()==0 and platform.release()=='7.1.3-msm8953'
assert 'Lenovo ThinkView Smart' in pathlib.Path('/proc/device-tree/model').read_text()
boot=pathlib.Path('/boot');ext=boot/'extlinux/extlinux.conf'
assert hashlib.sha256((boot/'apq8053-lenovo-cd-18781y.dtb').read_bytes()).hexdigest()=='ead9ca8f68522e29a5a0e39c140545c0b6b21f4496fc48afa310346c8f13aa2e'
state=pathlib.Path('/opt/thinksmart/camera-install.json')
blacklist=pathlib.Path('/etc/modprobe.d/thinksmart-camera-trial.conf')
if args.action=='prepare':
    stage=args.stage;dtb=stage/'apq8053-lenovo-cd-18781y-camera.dtb';module=stage/'s5kc505a.ko'
    assert hashlib.sha256(dtb.read_bytes()).hexdigest()=='b30f9bd1d216b5293b24340b8f5ae963cfe73329aa49d88d6579f88d30e74e08'
    assert subprocess.check_output(['modinfo','-F','vermagic',str(module)],text=True).startswith('7.1.3-msm8953 SMP preempt mod_unload aarch64')
    assert not state.exists(),'Camera setup already exists; inspect it before replacing'
    backup=pathlib.Path('/opt/thinksmart/backups')/time.strftime('%Y%m%d-%H%M%S-camera');backup.mkdir(mode=0o700,parents=True)
    shutil.copy2(ext,backup/'extlinux-original.conf')
    source=pathlib.Path('/etc/apt/sources.list.d/thinksmart-camera.sources')
    if not source.exists():source.write_text('Types: deb\nURIs: http://deb.debian.org/debian\nSuites: trixie-backports\nComponents: main\nSigned-By: /usr/share/keyrings/debian-archive-keyring.gpg\n')
    # Refuse transactions changing any installed package, particularly Mesa/kernel.
    subprocess.run(['apt-get','update','-o','Acquire::Retries=1','-o','Acquire::http::Timeout=25'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,check=True)
    packages=['libcamera0.7/trixie-backports','libcamera-ipa/trixie-backports','gstreamer1.0-libcamera/trixie-backports','gstreamer1.0-tools']
    command=['apt-get','--no-remove','--no-install-recommends','install']+packages
    plan=subprocess.check_output(command[:1]+['-s']+command[1:],text=True)
    for line in plan.splitlines():
        if line.startswith('Inst '):assert not re.match(r'^Inst \S+ \[',line),'Camera installation would upgrade an existing package'
    env=dict(os.environ,DEBIAN_FRONTEND='noninteractive')
    subprocess.run(command[:1]+['-y']+command[1:],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=env,check=True)
    destination=pathlib.Path('/usr/lib/modules/7.1.3-msm8953/extra/s5kc505a.ko');assert not destination.exists()
    destination.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(module,destination);destination.chmod(0o644)
    shutil.copy2(dtb,boot/dtb.name);(boot/dtb.name).chmod(0o644)
    blacklist.write_text('blacklist s5kc505a\n');blacklist.chmod(0o644)
    subprocess.run(['depmod','-a','7.1.3-msm8953'],check=True)
    rule=pathlib.Path('/etc/udev/rules.d/70-thinksmart-calls-camera.rules')
    assert not rule.exists(),'Inspect existing camera permissions before replacing'
    rule.write_text('SUBSYSTEM=="dma_heap", KERNEL=="reserved|default_cma_region", GROUP="video", MODE="0660"\n');rule.chmod(0o644)
    subprocess.run(['udevadm','control','--reload-rules'],check=True)
    for node in pathlib.Path('/dev/dma_heap').glob('*'):
        if node.name in ['reserved','default_cma_region']:os.chown(node,0,grp.getgrnam('video').gr_gid);node.chmod(0o660)
    state.write_text(json.dumps({'backup':str(backup),'hostname':socket.gethostname(),'driverSha256':hashlib.sha256(module.read_bytes()).hexdigest()},indent=2)+'\n')
    (backup/'rollback.py').write_text('''#!/usr/bin/env python3
import pathlib,shutil,os,subprocess
base=pathlib.Path(__file__).resolve().parent
shutil.copy2(base/'extlinux-original.conf','/boot/extlinux/extlinux.conf')
pathlib.Path('/etc/modprobe.d/thinksmart-camera-trial.conf').write_text('blacklist s5kc505a\\n')
pathlib.Path('/etc/udev/rules.d/70-thinksmart-calls-camera.rules').unlink(missing_ok=True)
subprocess.run(['udevadm','control','--reload-rules'],check=True)
for node in pathlib.Path('/dev/dma_heap').glob('*'):
 if node.name in ['reserved','default_cma_region']:os.chown(node,0,0);node.chmod(0o600)
os.sync()
print('Original boot restored; reboot to return to the original camera-disabled DTB.')
''');(backup/'rollback.py').chmod(0o700)
    print(json.dumps({'prepared':True,'bootChanged':False,'backup':str(backup)}))
else:
    data=json.loads(state.read_text());assert data['hostname']==socket.gethostname();backup=pathlib.Path(data['backup'])
    if args.action=='trial':
        # Do not interrupt a conversation, media or a call while arranging a reboot.
        with socket.socket(socket.AF_UNIX) as client:
            client.settimeout(4);client.connect('/run/thinksmart-ui/control.sock');client.sendall(b'status\n');response=b''
            while b'\n' not in response:response+=client.recv(65536)
        status=json.loads(response);assert not status.get('assistant',{}).get('active') and not status.get('calls',{}).get('busy') and status.get('state') not in ['playing','connecting','paused']
        text=ext.read_text();assert text==(backup/'extlinux-original.conf').read_text()
        text,count=re.subn(r'(?m)^(\s*)fdtdir /\s*$',r'\1fdt /apq8053-lenovo-cd-18781y-camera.dtb',text);assert count==1
        assert not re.search(r'\bcma=',text)
        text,count=re.subn(r'(?m)^(\s*append [^\n]*)$',r'\1 cma=128M',text);assert count==1
        (backup/'extlinux-camera.conf').write_text(text)
        helper=pathlib.Path('/usr/local/libexec/thinksmart-camera-trial-revert')
        helper.write_text('#!/usr/bin/env python3\nimport shutil,os\nshutil.copy2('+repr(str(backup/'extlinux-original.conf'))+',"/boot/extlinux/extlinux.conf")\nos.sync()\n')
        helper.chmod(0o700)
        unit=pathlib.Path('/etc/systemd/system/thinksmart-camera-trial-revert.service')
        unit.write_text('''[Unit]
Description=Restore original boot before the one-time camera probe
DefaultDependencies=no
RequiresMountsFor=/boot
After=local-fs.target boot.mount
Before=sysinit.target thinksmart-home.service
[Service]
Type=oneshot
ExecStart=/usr/local/libexec/thinksmart-camera-trial-revert
[Install]
WantedBy=sysinit.target
''')
        subprocess.run(['systemctl','daemon-reload'],check=True)
        subprocess.run(['systemctl','enable','thinksmart-camera-trial-revert'],check=True,stdout=subprocess.DEVNULL)
        ext.write_text(text);os.sync();print(json.dumps({'trialPrepared':True,'automaticBootRollback':True,'rebootRequired':True}))
    else:
        assert pathlib.Path('/sys/bus/i2c/drivers/s5kc505a').exists(),'Probe the camera driver before committing'
        ext.write_text((backup/'extlinux-camera.conf').read_text());blacklist.unlink(missing_ok=True)
        unit=pathlib.Path('/etc/systemd/system/thinksmart-camera-trial-revert.service')
        if unit.exists():
            subprocess.run(['systemctl','disable','thinksmart-camera-trial-revert'],check=True,stdout=subprocess.DEVNULL)
            unit.unlink()
        pathlib.Path('/usr/local/libexec/thinksmart-camera-trial-revert').unlink(missing_ok=True)
        subprocess.run(['systemctl','daemon-reload'],check=True)
        subprocess.run(['systemctl','reset-failed','thinksmart-camera-trial-revert'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,check=False)
        os.sync();print(json.dumps({'committed':True,'rollback':str(backup/'rollback.py')}))
