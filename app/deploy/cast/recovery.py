#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Narrow Wi-Fi lease/recovery. Never reads or rewrites network passwords."""
import fcntl
import errno
import ipaddress
import json
import os
from pathlib import Path
import re
import subprocess
import socket
import stat
import sys

STATE=Path('/var/lib/thinksmart-cast/recovery.json')
LOCK=Path('/run/thinksmart-cast/lease.lock')
COMMENT='ThinkSmart screen cast'

def clean_stale_control(path):
    """Remove only a root-owned, provably listenerless UNIX datagram socket."""
    path=Path(path)
    try:info=path.lstat()
    except FileNotFoundError:return
    if not stat.S_ISSOCK(info.st_mode) or info.st_uid!=os.geteuid():raise ValueError('Unexpected receiver control path')
    with socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM) as probe:
        probe.settimeout(.2)
        try:probe.connect(str(path))
        except OSError as error:
            if error.errno!=errno.ECONNREFUSED:raise
        else:raise ValueError('Receiver control socket already has a listener')
    # Do not unlink a path replaced since the probe.
    current=path.lstat()
    if (current.st_dev,current.st_ino)!=(info.st_dev,info.st_ino):raise ValueError('Receiver control socket changed')
    path.unlink()

def run(args,**kwargs):
    return subprocess.run(args,capture_output=True,text=True,timeout=25,check=True,**kwargs).stdout.strip()

def valid_interface(value):
    return isinstance(value,str) and re.fullmatch(r'[A-Za-z0-9_.-]{1,15}',value) is not None

def config(path='/etc/thinksmart/cast.json'):
    value=json.loads(Path(path).read_text())
    if set(value)-{'interface','name','discoverySeconds'}:raise ValueError('Unknown cast setting')
    if not valid_interface(value.get('interface')):raise ValueError('Invalid cast interface')
    name=value.get('name','ThinkSmart Screen')
    if not isinstance(name,str) or not name.strip() or len(name)>64 or any(ord(c)<32 for c in name):raise ValueError('Invalid receiver name')
    seconds=value.get('discoverySeconds',180)
    if type(seconds) is not int or not 30<=seconds<=600:raise ValueError('Invalid discovery timeout')
    return {'interface':value['interface'],'name':name,'discoverySeconds':seconds}

def module_enabled():
    enabled=False
    for path in ['/etc/thinksmart/device.json','/var/lib/thinksmart-home/.config/ThinkSmart/Home/dashboard.json']:
        p=Path(path)
        if p.exists():
            data=json.loads(p.read_text());modules=data.get('modules',{})
            if 'cast' in modules:
                if type(modules['cast']) is not bool:return False
                enabled=modules['cast']
    return enabled

def firewall(config,listing,remove=False):
    """Touch only labelled exceptions in the inspected appliance input chain."""
    interface=config['interface'];assert valid_interface(interface)
    commands=[]
    for item in listing.get('nftables',[]):
        rule=item.get('rule',{})
        if rule.get('comment')==COMMENT:
            assert (rule['family'],rule['table'],rule['chain'])==('inet','filter','input')
            commands.append('delete rule inet filter input handle '+str(int(rule['handle'])))
    if not remove:
        for item in listing.get('nftables',[]):
            chain=item.get('chain',{})
            if chain.get('hook')!='input' or chain.get('policy')!='drop':continue
            assert (chain['family'],chain['table'],chain['name'])==('inet','filter','input'),'Inspect custom input firewall first'
            for pattern in [interface,'p2p-'+interface+'-*']:
                commands.append(f'insert rule inet filter input iifname "{pattern}" udp dport {{ 67, 68, 7236, 7237 }} accept comment "{COMMENT}"')
                commands.append(f'insert rule inet filter input iifname "{pattern}" tcp dport 7236 accept comment "{COMMENT}"')
    return '\n'.join(commands)+'\n' if commands else ''

class Lease:
    def __init__(self,state=STATE,runner=run):self.state=Path(state);self.run=runner
    def rules(self,cfg,remove=False):
        listing=json.loads(self.run(['/usr/sbin/nft','-j','list','ruleset']))
        text=firewall(cfg,listing,remove)
        if text:self.run(['/usr/sbin/nft','-f','-'],input=text)
    def acquire(self,cfg):
        if self.state.exists():raise RuntimeError('Previous Wi-Fi lease needs recovery')
        interface=cfg['interface']
        managed=self.run(['nmcli','-g','GENERAL.NM-MANAGED','device','show',interface])
        if managed not in ['yes','no']:raise ValueError('Cannot determine Wi-Fi ownership')
        # Taking a radio already managed elsewhere would break that owner.
        if managed!='yes':raise ValueError('Wi-Fi is not currently managed by NetworkManager')
        uuid=self.run(['nmcli','-g','GENERAL.CON-UUID','device','show',interface])
        if uuid in ['','--']:uuid=''
        if uuid and not re.fullmatch(r'[a-fA-F0-9-]{36}',uuid):raise ValueError('Invalid active connection identity')
        self.state.parent.mkdir(parents=True,exist_ok=True,mode=0o700)
        temporary=self.state.with_suffix('.new');temporary.write_text(json.dumps({'version':1,'interface':interface,'managed':True,'uuid':uuid})+'\n');temporary.chmod(0o600);temporary.replace(self.state)
        # Persist the recovery intent before the only disruptive operation.
        with self.state.open('rb') as stream:os.fsync(stream.fileno())
        descriptor=os.open(self.state.parent,os.O_DIRECTORY)
        try:os.fsync(descriptor)
        finally:os.close(descriptor)
        self.run(['nmcli','device','set',interface,'managed','no'])
        self.rules(cfg)
    def restore(self):
        if not self.state.exists():return True
        saved=json.loads(self.state.read_text())
        if saved.get('version')!=1 or not valid_interface(saved.get('interface')) or saved.get('managed') is not True:raise ValueError('Invalid recovery record')
        uuid=saved.get('uuid','')
        if not isinstance(uuid,str) or (uuid and not re.fullmatch(r'[a-fA-F0-9-]{36}',uuid)):raise ValueError('Invalid recovery connection')
        self.rules(saved,True)
        self.run(['nmcli','device','set',saved['interface'],'managed','yes'])
        if uuid:
            try:self.run(['nmcli','--wait','15','connection','up','uuid',uuid,'ifname',saved['interface']])
            except subprocess.CalledProcessError:
                # Ownership is restored; NM can use existing autoconnect priorities
                # if the old AP has gone away. Never rewrite that profile.
                pass
        self.state.unlink();return True

def main():
    if os.geteuid()!=0:raise SystemExit('Recovery requires root')
    LOCK.parent.mkdir(parents=True,exist_ok=True,mode=0o750)
    with LOCK.open('a') as lock:
        try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:return
        Lease().restore()

if __name__=='__main__':
    try:main()
    except Exception:raise SystemExit('Screen cast Wi-Fi recovery needs attention')
