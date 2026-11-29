#!/usr/bin/env python3
"""Focused launcher checks, using only a local stub engine and no ROMs."""
from pathlib import Path
import importlib.util
import json
import subprocess
import tempfile
import unittest
from unittest.mock import patch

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

class DeadCellsLauncherTests(unittest.TestCase):
    def test_fixed_engine_private_libraries_and_profile_without_extra_arguments(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder);game=root/'deadcells';game.mkdir();(game/'lib').mkdir()
            profile=root/'profile';profile.mkdir();(game/'res.pak').write_bytes(b'owned fixture')
            (profile/'res.pak').symlink_to(game/'res.pak')
            engine=game/'engine';engine.write_text('#!/usr/bin/python3\nimport json,os,sys\njson.dump({"args":sys.argv[1:],"cwd":os.getcwd(),"lib":os.environ["LD_LIBRARY_PATH"],"gc":os.environ["HL_GC_THRESHOLD"],"save":os.path.isdir("save")},open("launch.json","w"))\n');engine.chmod(0o755)
            subprocess.run(['gcc','-O2',str(ROOT/'app/games/deadcells-launcher.c'),'-o',str(game/'game')],check=True)
            subprocess.run([str(game/'game'),'untrusted'],cwd=profile,check=True)
            result=json.loads((profile/'launch.json').read_text())
            self.assertEqual(result['args'],[]);self.assertEqual(result['cwd'],str(profile));self.assertEqual(result['lib'],str(game/'lib'));self.assertEqual(result['gc'],'0.05');self.assertTrue(result['save'])
            (profile/'save/slot1').write_text('saved')
            subprocess.run([str(game/'game')],cwd=profile,check=True)
            self.assertEqual((profile/'save/slot1').read_text(),'saved')

class PinballTests(unittest.TestCase):
    def test_private_data_is_normalised_and_executables_are_not_packaged(self):
        spec=importlib.util.spec_from_file_location('games_build',ROOT/'tools/build-games.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);data=base/'private/pinball';(data/'sound').mkdir(parents=True);out=base/'out';out.mkdir()
            (data/'cadet.dat').write_bytes(b'original data fixture');(data/'sound/effect.wav').write_bytes(b'wave fixture');(data/'CADet.exe').write_bytes(b'not needed')
            with patch.object(module,'ROOT',base):result=module.package_pinball_data(out)
            self.assertTrue(result['userSupplied']);self.assertEqual((out/'CADET.DAT').read_bytes(),b'original data fixture');self.assertTrue((out/'SOUND/EFFECT.WAV').exists());self.assertFalse((out/'CADET.EXE').exists());self.assertTrue((data/'cadet.dat').exists())
            (data/'cadet.dat').unlink();outside=base/'outside';outside.write_bytes(b'private fixture');(data/'cadet.dat').symlink_to(outside)
            with patch.object(module,'ROOT',base),self.assertRaisesRegex(ValueError,'Symlink'):module.package_pinball_data(base/'other')

    def test_fixed_wrapper_selects_table_and_ignores_arguments(self):
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);game=base/'pinball';game.mkdir();profile=base/'profile';profile.mkdir()
            engine=game/'engine';engine.write_text('#!/usr/bin/python3\nimport json,os,sys\njson.dump({"args":sys.argv[1:],"cwd":os.getcwd()},open("argv.json","w"))\n');engine.chmod(0o755)
            subprocess.run(['gcc','-O2',str(ROOT/'app/games/pinball-launcher.c'),'-o',str(game/'game')],check=True)
            for table in ['3dpb','cadet']:
                if table=='cadet':(game/'CADET.DAT').write_text('fixture')
                subprocess.run([str(game/'game'),'untrusted','-table=dragon'],cwd=profile,check=True)
                result=json.loads((profile/'argv.json').read_text());self.assertEqual(result['args'],['-table='+table,'-fullscreen']);self.assertEqual(result['cwd'],str(profile))

if __name__=='__main__':unittest.main()
