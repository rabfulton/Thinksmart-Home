#!/usr/bin/env python3
"""Root-only, atomic peer allowlist. This is not a general firewall manager."""
import argparse
import hashlib
import fcntl
import os
import ipaddress
import json
import pathlib
import subprocess

COMMENT='ThinkSmart private calls'
def build_rules(config,listing,remove=False):
    tailnet=ipaddress.ip_network('100.64.0.0/10')
    peers=[str(ipaddress.ip_address(p['address'])) for p in config['peers']]
    assert len(peers)<=16 and len(set(peers))==len(peers) and all(ipaddress.ip_address(p) in tailnet for p in peers)
    items=listing.get('nftables',[]);commands=[]
    for item in items:
        rule=item.get('rule',{})
        if rule.get('comment')==COMMENT:
            assert (rule['family'],rule['table'],rule['chain'])==('inet','filter','input')
            commands.append(f"delete rule inet filter input handle {int(rule['handle'])}")
    exists=any(item.get('table',{}).get('family')=='inet' and item.get('table',{}).get('name')=='thinksmart_calls' for item in items)
    if exists:commands.append('delete table inet thinksmart_calls')
    if remove:return '\n'.join(commands)+'\n'
    allowed='iifname "tailscale0" ip saddr { '+', '.join(peers)+' } udp dport { 5060, 40000-40015 }'
    # An accept in our base chain cannot override a later base-chain drop policy.
    # Add one narrow, labelled exception to the inspected upstream appliance chain.
    for item in items:
        chain=item.get('chain',{})
        if chain.get('hook')=='input' and chain.get('policy')=='drop':
            assert (chain['family'],chain['table'],chain['name'])==('inet','filter','input'), 'Inspect custom input firewall before enabling calls'
            if peers:commands.append(f'insert rule inet filter input {allowed} accept comment "{COMMENT}"')
    commands.append('''table inet thinksmart_calls {
 chain input {
  type filter hook input priority -5; policy accept;
  ALLOWED accept
  udp dport { 5060, 40000-40015 } drop
  ct state established,related accept
 }
}'''.replace('ALLOWED accept',allowed+' accept' if peers else ''))
    return '\n'.join(commands)+'\n'

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--remove',action='store_true');args=parser.parse_args()
    # Boot and the on-demand path unit can overlap; serialize their atomic batches.
    lock=open('/run/thinksmart-calls-firewall.lock','a')
    os.chmod(lock.name,0o600);fcntl.flock(lock,fcntl.LOCK_EX)
    ready=pathlib.Path('/run/thinksmart-calls-firewall.ready');ready.unlink(missing_ok=True)
    config_path=pathlib.Path('/var/lib/thinksmart-home/.config/ThinkSmart/Home/calls.json')
    with config_path.open('rb') as source:
        raw=source.read(16385)
    assert len(raw)<=16384
    config=json.loads(raw)
    listing=json.loads(subprocess.check_output(['/usr/sbin/nft','-j','list','ruleset']))
    rules=build_rules(config,listing,args.remove)
    if rules.strip():subprocess.run(['/usr/sbin/nft','-f','-'],input=rules.encode(),check=True)
    if not args.remove:
        # Atomic acknowledgement of exactly the configuration used above.
        temp=ready.with_suffix('.new')
        temp.unlink(missing_ok=True)
        with temp.open('x') as target:json.dump({'configSha256':hashlib.sha256(raw).hexdigest()},target)
        temp.chmod(0o644);temp.replace(ready)
if __name__=='__main__':main()
