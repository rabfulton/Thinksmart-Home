#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Socket-activated, single-session Miracast supervisor with a Wi-Fi lease."""
import fcntl
import json
import os
from pathlib import Path
import pwd
import re
import selectors
import signal
import socket
import struct
import subprocess
import time
from recovery import LOCK,Lease,config,module_enabled,clean_stale_control

BASE=Path('/usr/local/libexec/thinksmart-cast')
STREAM=Path('/run/thinksmart-cast/stream.json')

class Session:
    def __init__(self,connection):
        self.connection=connection;self.selector=selectors.DefaultSelector();self.selector.register(connection,selectors.EVENT_READ,'client')
        self.input=b'';self.output={};self.processes=[];self.lease=Lease();self.started=False;self.sink=None
        self.last_ping=time.monotonic();self.deadline=0;self.stream=False;self.ready=False;self.paired=False;self.cfg=config();self.diagnostic='';self.errors=[]
    def send(self,state,message):
        value={'state':state,'message':message,'name':self.cfg['name'],'port':7236}
        if value!=self.output:
            self.output=value;self.connection.sendall(json.dumps(value).encode()+b'\n')
    def spawn(self,args,tag):
        env={'PATH':str(BASE/'bin')+':/usr/sbin:/usr/bin:/sbin:/bin','LANG':'C','MIRACLE_CONFIG':'/etc/thinksmart/cast-receiver.conf'}
        p=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,start_new_session=True)
        os.set_blocking(p.stdout.fileno(),False);self.selector.register(p.stdout,selectors.EVENT_READ,tag);self.processes.append(p);return p
    def start(self):
        if self.started:return
        if not module_enabled():raise ValueError('Screen Cast is disabled')
        if any(not (BASE/'bin'/name).is_file() for name in ['miracle-wifid','miracle-sinkctl','miracle-dhcp']):raise ValueError('Receiver is not installed')
        self.started=True;self.send('preparing','Preparing Wi-Fi Direct…');STREAM.unlink(missing_ok=True)
        self.lease.acquire(self.cfg);self.deadline=time.monotonic()+self.cfg['discoverySeconds']
        index=socket.if_nametoindex(self.cfg['interface'])
        clean_stale_control(Path('/run/miracle/wifi')/(self.cfg['interface']+'-'+str(index)+'.global'))
        self.wifi=self.spawn([str(BASE/'bin/miracle-wifid'),'--interface',self.cfg['interface'],'--log-level','3','--wpa-loglevel','3'],'wifi')
        self.startup_deadline=time.monotonic()+25
    def line(self,tag,line):
        text=re.sub(r'\x1b\[[0-9;]*m','',line.decode(errors='replace'))
        if tag=='wifi' and text.startswith('THINKSMART_SUPPLICANT_READY '):
            if 'p2p=1 wfd=1' not in text:raise ValueError('Wi-Fi Direct display capabilities unavailable')
            self.ready=True
            # Native RTP listener starts before phone negotiation can finish.
            self.send('advertising','Waiting for your phone · open Smart Connect')
        if re.search(r'error|failed|failure|fatal|could not|not supported|busy|ctrl_iface|nl80211|invalid|denied',text,re.I) and not re.search(r'pin|password|psk|secret|key',text,re.I):
            self.errors.append(text.strip()[:240])
            if len(self.errors)>20:self.errors.pop(10)
        if tag=='sink':
            if 'now running on peer ' in text:self.paired=True
            if ('GO NEG' in text or 'PROV' in text or 'SINK connected' in text):self.send('pairing','Connecting to your phone…')
            if 'SINK disconnected' in text or ('no longer running on peer' in text and (self.paired or self.stream)):return False
            if 'SINK set resolution ' in text:
                match=re.search(r'SINK set resolution (\d+)x(\d+)',text)
                if match and tuple(map(int,match.groups())) not in [(1280,720),(640,480)]:raise ValueError('Phone selected an unsupported video size')
        return True
    def serve(self):
        self.send('idle','Ready to receive a screen')
        buffers={}
        while True:
            now=time.monotonic()
            if now-self.last_ping>15:break
            if self.started and not self.stream and now>self.deadline:break
            if self.started and not self.ready and now>self.startup_deadline:raise ValueError('Wi-Fi Direct startup timed out')
            if self.started and self.ready and not self.sink:
                self.sink=self.spawn([str(BASE/'bin/miracle-sinkctl'),'--log-level','5','--log-journal-level','0','--external-player',str(BASE/'viewer.py'),'--res','21,0,0','bind',self.cfg['interface']],'sink')
            if self.started:
                for p in self.processes:
                    if p.poll() is not None:
                        # A quick startup failure can exit before selector dispatch.
                        data=p.stdout.read(16384) or b''
                        for line in data.splitlines():self.line('exit',line)
                        self.errors.append(Path(p.args[0]).name+' exited '+str(p.returncode))
                        raise ValueError('Miracast receiver stopped')
                if STREAM.exists() and not self.stream:
                    metadata=json.loads(STREAM.read_text());assert metadata['port']==7236
                    assert (metadata['width'],metadata['height']) in [(1280,720),(640,480)]
                    self.stream=True;self.send('streaming','Receiving your phone screen')
            for key,_ in self.selector.select(.25):
                if key.data=='client':
                    data=self.connection.recv(4096)
                    if not data:return
                    self.input+=data
                    if len(self.input)>4096:raise ValueError('Oversized cast request')
                    while b'\n' in self.input:
                        line,self.input=self.input.split(b'\n',1);request=json.loads(line)
                        if set(request)!={'action'} or request['action'] not in ['start','stop','ping']:raise ValueError('Invalid cast action')
                        self.last_ping=time.monotonic()
                        if request['action']=='start':self.start()
                        elif request['action']=='stop':return
                else:
                    data=os.read(key.fd,4096)
                    if not data:self.selector.unregister(key.fileobj);continue
                    buffers[key.data]=buffers.get(key.data,b'')+data
                    if len(buffers[key.data])>16384:buffers[key.data]=buffers[key.data][-8192:]
                    while b'\n' in buffers[key.data]:
                        line,buffers[key.data]=buffers[key.data].split(b'\n',1)
                        if not self.line(key.data,line):return
    def close(self):
        if self.started:
            try:self.send('restoring','Restoring normal Wi-Fi…')
            except OSError:pass
        for p in reversed(self.processes):
            try:os.killpg(p.pid,signal.SIGTERM)
            except ProcessLookupError:pass
        for p in self.processes:
            try:p.wait(timeout=3)
            except subprocess.TimeoutExpired:
                try:os.killpg(p.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                p.wait(timeout=2)
        STREAM.unlink(missing_ok=True)
        self.lease.restore()
        result=Path('/run/thinksmart-cast/last-result.json');result.write_text(json.dumps({'receiverReady':self.ready,'streamStarted':self.stream,'recovered':True,'error':self.diagnostic,'backendErrors':self.errors})+'\n');result.chmod(0o600)
        try:self.send('error' if self.diagnostic else 'idle',self.diagnostic or 'Normal Wi-Fi restored')
        except OSError:pass

def main():
    os.umask(0o077)
    connection=socket.socket(fileno=os.dup(0));connection.settimeout(2)
    _,uid,_=struct.unpack('3i',connection.getsockopt(socket.SOL_SOCKET,socket.SO_PEERCRED,12))
    if os.geteuid()!=0 or uid not in [0,pwd.getpwnam('thinksmart').pw_uid]:return
    LOCK.parent.mkdir(parents=True,exist_ok=True,mode=0o750)
    with LOCK.open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        session=Session(connection)
        def stop(*_):raise InterruptedError()
        signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop)
        try:session.serve()
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            session.diagnostic='Screen casting failed; try reconnecting your phone'
            session.errors.append(type(error).__name__)
        except InterruptedError:pass
        finally:session.close()

if __name__=='__main__':main()
