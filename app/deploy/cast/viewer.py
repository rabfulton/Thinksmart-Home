#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""MiracleCast's external-player hook: metadata only, no root media player."""
import argparse
import json
import os
from pathlib import Path
import re
import signal
import time

parser=argparse.ArgumentParser();parser.add_argument('-a',action='store_true');parser.add_argument('-p',type=int,required=True);parser.add_argument('-r',default='1280x720');parser.add_argument('-d');parser.add_argument('-s');args=parser.parse_args()
if os.geteuid()!=0 or args.p!=7236:raise SystemExit(1)
match=re.fullmatch(r'(\d{1,4})x(\d{1,4})',args.r)
if not match:raise SystemExit(1)
width,height=map(int,match.groups())
if (width,height) not in [(1280,720),(640,480)]:raise SystemExit(1)
path=Path('/run/thinksmart-cast/stream.json');temporary=path.with_suffix('.new')
temporary.write_text(json.dumps({'port':args.p,'width':width,'height':height})+'\n');temporary.chmod(0o600);temporary.replace(path)
while True:signal.pause()
