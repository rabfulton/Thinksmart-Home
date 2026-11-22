#!/usr/bin/env python3
"""Offline recovery/firewall checks. Never takes a real interface offline."""
import importlib.util
import json
from pathlib import Path
import subprocess
import socket
import sys
import sys
from unittest.mock import patch
import tempfile
import unittest

spec=importlib.util.spec_from_file_location('cast_recovery',Path(__file__).resolve().parents[1]/'app/deploy/cast/recovery.py')
recovery=importlib.util.module_from_spec(spec);spec.loader.exec_module(recovery)
sys.modules['recovery']=recovery
sys.modules['recovery']=recovery
spec=importlib.util.spec_from_file_location('cast_receiver',Path(__file__).resolve().parents[1]/'app/deploy/cast/receiver.py')
receiver=importlib.util.module_from_spec(spec);spec.loader.exec_module(receiver)

class CastRecoveryTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.path=Path(self.temp.name)/'recovery.json';self.commands=[];self.fail_unmanage=False;self.fail_connect=False
        self.cfg={'interface':'wlan0','name':'Demo Screen','discoverySeconds':180}
        self.uuid='11111111-2222-3333-4444-555555555555'
    def fake_run(self,args,**kwargs):
        self.commands.append((args,kwargs))
        if 'GENERAL.NM-MANAGED' in args:return 'yes'
        if 'GENERAL.CON-UUID' in args:return self.uuid
        if args[:4]==['nmcli','device','set','wlan0'] and args[-1]=='no':
            self.assertTrue(self.path.exists(),'Recovery must be persisted before Wi-Fi changes')
            self.assertEqual(self.path.stat().st_mode&0o777,0o600)
            if self.fail_unmanage:raise subprocess.CalledProcessError(1,args)
        if self.fail_connect and 'connection' in args:raise subprocess.CalledProcessError(1,args)
        if args[:3]==['/usr/sbin/nft','-j','list']:return json.dumps({'nftables':[{'chain':{'family':'inet','table':'filter','name':'input','hook':'input','policy':'drop'}}]})
        return ''
    def test_restores_the_actual_connection_without_editing_credentials(self):
        lease=recovery.Lease(self.path,self.fake_run);lease.acquire(self.cfg);lease.restore();self.assertFalse(self.path.exists())
        commands=[x[0] for x in self.commands];self.assertIn(['nmcli','--wait','15','connection','up','uuid',self.uuid,'ifname','wlan0'],commands)
        self.assertTrue(all('modify' not in c and 'delete' not in c and 'password' not in c for c in commands))
    def test_failed_handoff_retains_a_recoverable_record(self):
        lease=recovery.Lease(self.path,self.fake_run);self.fail_unmanage=True
        with self.assertRaises(subprocess.CalledProcessError):lease.acquire(self.cfg)
        self.assertTrue(self.path.exists());self.fail_unmanage=False;lease.restore();self.assertFalse(self.path.exists())
    def test_missing_access_point_returns_ownership_to_networkmanager(self):
        lease=recovery.Lease(self.path,self.fake_run);lease.acquire(self.cfg);self.fail_connect=True;lease.restore();self.assertFalse(self.path.exists())
        self.assertIn(['nmcli','device','set','wlan0','managed','yes'],[x[0] for x in self.commands])
    def test_recovery_is_idempotent(self):
        lease=recovery.Lease(self.path,self.fake_run);lease.restore();self.assertEqual(self.commands,[])
    def test_refuses_a_second_lease(self):
        lease=recovery.Lease(self.path,self.fake_run);lease.acquire(self.cfg);before=len(self.commands)
        with self.assertRaises(RuntimeError):lease.acquire(self.cfg)
        self.assertEqual(len(self.commands),before)
    def test_invalid_recovery_cannot_run_commands(self):
        self.path.write_text(json.dumps({'version':1,'interface':'wlan0; reboot','managed':True,'uuid':''}))
        with self.assertRaises(ValueError):recovery.Lease(self.path,self.fake_run).restore()
        self.assertEqual(self.commands,[])
    def test_stale_control_is_removed_but_live_listener_and_files_are_preserved(self):
        path=Path(self.temp.name)/'control.sock'
        with socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM) as listener:
            listener.bind(str(path))
            with self.assertRaises(ValueError):recovery.clean_stale_control(path)
            self.assertTrue(path.exists())
        recovery.clean_stale_control(path);self.assertFalse(path.exists())
        path.write_text('keep')
        with self.assertRaises(ValueError):recovery.clean_stale_control(path)
        self.assertEqual(path.read_text(),'keep')
        path.unlink();path.symlink_to('/tmp')
        with self.assertRaises(ValueError):recovery.clean_stale_control(path)
    def test_advertising_waits_for_real_p2p_and_display_readiness(self):
        session=receiver.Session.__new__(receiver.Session)
        session.ready=False;session.errors=[];states=[]
        session.send=lambda state,message:states.append(state)
        session.line('wifi',b'initialising radio')
        self.assertFalse(session.ready);self.assertEqual(states,[])
        with self.assertRaises(ValueError):session.line('wifi',b'THINKSMART_SUPPLICANT_READY p2p=1 wfd=0')
        self.assertFalse(session.ready);self.assertEqual(states,[])
        session.line('wifi',b'THINKSMART_SUPPLICANT_READY p2p=1 wfd=1')
        self.assertTrue(session.ready);self.assertEqual(states,['advertising'])
    def test_phone_disconnect_ends_even_before_media_starts(self):
        session=receiver.Session.__new__(receiver.Session)
        session.paired=False;session.stream=False;session.errors=[];session.send=lambda *_:None
        self.assertTrue(session.line('sink',b'now running on peer test-peer'))
        self.assertTrue(session.paired)
        self.assertFalse(session.line('sink',b'no longer running on peer test-peer'))
        self.assertFalse(session.line('sink',b'SINK disconnected'))
    def test_firewall_exceptions_are_interface_and_port_scoped(self):
        base={'nftables':[{'chain':{'family':'inet','table':'filter','name':'input','hook':'input','policy':'drop'}}]}
        rules=recovery.firewall(self.cfg,base);self.assertIn('iifname "p2p-wlan0-*"',rules);self.assertIn('67, 68, 7236, 7237',rules);self.assertNotIn('flush',rules);self.assertNotIn('22',rules)
        unknown={'nftables':[{'chain':{'family':'inet','table':'custom','name':'input','hook':'input','policy':'drop'}}]}
        with self.assertRaises(AssertionError):recovery.firewall(self.cfg,unknown)
    def test_firewall_removal_only_touches_our_label(self):
        listing={'nftables':[{'rule':{'family':'inet','table':'filter','chain':'input','handle':12,'comment':recovery.COMMENT}},{'rule':{'family':'inet','table':'filter','chain':'input','handle':13,'comment':'SSH'}}]}
        self.assertEqual(recovery.firewall(self.cfg,listing,True),'delete rule inet filter input handle 12\n')

if __name__=='__main__':unittest.main()
