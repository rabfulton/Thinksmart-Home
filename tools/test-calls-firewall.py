#!/usr/bin/env python3
"""No network/root access: check the exact peer firewall transactions."""
import importlib.util
import pathlib
import unittest
spec=importlib.util.spec_from_file_location('calls_firewall',pathlib.Path(__file__).resolve().parents[1]/'app/deploy/calls/firewall.py')
firewall=importlib.util.module_from_spec(spec);spec.loader.exec_module(firewall)
class FirewallTests(unittest.TestCase):
    config={'peers':[{'address':'100.64.0.2'}]}
    base={'chain':{'family':'inet','table':'filter','name':'input','hook':'input','policy':'drop'}}
    def test_adds_narrow_exception_to_default_drop_chain(self):
        rules=firewall.build_rules(self.config,{'nftables':[self.base]})
        self.assertIn('insert rule inet filter input iifname "tailscale0" ip saddr { 100.64.0.2 } udp dport { 5060, 40000-40015 } accept',rules)
        self.assertIn('udp dport { 5060, 40000-40015 } drop',rules)
        self.assertIn('ct state established,related accept',rules)
        self.assertNotIn('22',rules);self.assertNotIn('flush ruleset',rules)
    def test_replaces_only_owned_rules_in_same_transaction(self):
        listing={'nftables':[self.base,{'rule':{'family':'inet','table':'filter','chain':'input','handle':12,'comment':firewall.COMMENT}},{'rule':{'family':'inet','table':'filter','chain':'input','handle':13,'comment':'SSH'}},{'table':{'family':'inet','name':'thinksmart_calls'}}]}
        rules=firewall.build_rules(self.config,listing)
        self.assertIn('delete rule inet filter input handle 12',rules);self.assertNotIn('handle 13',rules);self.assertIn('delete table inet thinksmart_calls',rules)
        remove=firewall.build_rules(self.config,listing,True);self.assertNotIn('insert rule',remove);self.assertNotIn('policy',remove)
    def test_empty_contacts_close_call_ports(self):
        rules=firewall.build_rules({'peers':[]},{'nftables':[self.base]})
        self.assertNotIn('insert rule',rules);self.assertNotIn('ip saddr',rules)
        self.assertIn('udp dport { 5060, 40000-40015 } drop',rules)
        self.assertLess(rules.index('udp dport'),rules.index('ct state established'))
    def test_remote_sip_port_does_not_open_extra_local_ports(self):
        rules=firewall.build_rules({'peers':[{'address':'100.64.0.2','port':50600}]},{'nftables':[self.base]})
        self.assertEqual(rules,firewall.build_rules(self.config,{'nftables':[self.base]}))
    def test_duplicate_and_malformed_addresses_are_rejected(self):
        with self.assertRaises(AssertionError):firewall.build_rules({'peers':[{'address':'100.64.0.2'},{'address':'100.64.0.2'}]},{'nftables':[]})
        with self.assertRaises(ValueError):firewall.build_rules({'peers':[{'address':'100.64.0.2; accept'}]},{'nftables':[]})
    def test_refuses_public_peers_and_unknown_drop_chains(self):
        with self.assertRaises(AssertionError):firewall.build_rules({'peers':[{'address':'203.0.113.2'}]},{'nftables':[]})
        with self.assertRaises(AssertionError):firewall.build_rules(self.config,{'nftables':[{'chain':{'family':'inet','table':'custom','name':'input','hook':'input','policy':'drop'}}]})
if __name__=='__main__':unittest.main()
