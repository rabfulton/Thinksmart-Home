#!/usr/bin/env python3
"""Focused launcher checks, using only a local stub engine and no ROMs."""
from pathlib import Path
import importlib.util
import json
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]

class ArcadeLauncherTests(unittest.TestCase):
    def test_compiled_system_fixed_paths_and_private_working_directory(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder);game=root/'dariusg';game.mkdir();(game/'roms').mkdir()
            engine=root/'mame';engine.mkdir();profile=root/'saves';profile.mkdir()
            stub=engine/'engine';stub.write_text('#!/usr/bin/python3\nimport json,os,sys\njson.dump({"arguments":sys.argv[1:],"cwd":os.getcwd()},open("argv.json","w"))\n');stub.chmod(0o755)
            subprocess.run(['gcc','-O2','-DTHINKSMART_MAME_SYSTEM="dariusg"',str(ROOT/'app/games/mame-launcher.c'),'-o',str(game/'game')],check=True)
            subprocess.run([str(game/'game'),'-rompath','/tmp/untrusted','rayforce'],cwd=profile,check=True)
            result=json.loads((profile/'argv.json').read_text());args=result['arguments']
            self.assertEqual(args,[str(engine/'core.so'),str(game/'roms/dariusg.zip')])
            self.assertNotIn('/tmp/untrusted',args)
            self.assertEqual(result['cwd'],str(profile))

    def test_unapproved_arcade_system_cannot_be_packaged(self):
        spec=importlib.util.spec_from_file_location('mame_build',ROOT/'tools/build-mame.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        with self.assertRaisesRegex(ValueError,'Unsupported curated'):
            module.package_game({'id':'../../bin/sh'},'native',ROOT/'build/unused')

if __name__=='__main__':unittest.main()
