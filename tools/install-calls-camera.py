#!/usr/bin/env python3
"""Prepare or select the optional upstream camera stack. Never flashes partitions.

Run prepare, trial, reboot separately, verify capture, then commit. A trial boot
restores the original boot config before the blacklisted sensor is probed manually.
"""
import argparse
import io
import pathlib
import shlex
import subprocess
import tarfile

root=pathlib.Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('action',choices=['prepare','trial','commit'])
parser.add_argument('--ssh-wrapper',default=str(root/'tools/thinksmart-ssh'))
args=parser.parse_args()
payload=io.BytesIO()
with tarfile.open(fileobj=payload,mode='w') as tar:
    for path,name in [(root/'app/deploy/calls/camera-install.py','install.py'),(root/'build/calls-camera/driver/s5kc505a.ko','s5kc505a.ko'),(root/'build/calls-camera/apq8053-lenovo-cd-18781y-camera.dtb','apq8053-lenovo-cd-18781y-camera.dtb')]:
        tar.add(path,arcname=name,recursive=False)
remote='''import io,os,pathlib,subprocess,sys,tarfile
os.umask(0o077)
stage=pathlib.Path('/opt/thinksmart/staging/calls-camera');stage.mkdir(parents=True,exist_ok=True,mode=0o700)
with tarfile.open(fileobj=io.BytesIO(sys.stdin.buffer.read())) as tar:tar.extractall(stage,filter='data')
subprocess.run(['python3',str(stage/'install.py'),ACTION],check=True)
'''.replace('ACTION',repr(args.action))
result=subprocess.run([args.ssh_wrapper,'python3 -c '+shlex.quote(remote)],input=payload.getvalue(),capture_output=True)
if result.returncode:raise SystemExit('Camera setup failed; inspect device staging privately. No configuration content printed.')
print(result.stdout.decode())
