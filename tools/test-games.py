#!/usr/bin/env python3
"""Focused launcher checks, using only a local stub engine and no ROMs."""
from pathlib import Path
import importlib.util
import json
import math
import shutil
import struct
import subprocess
import tempfile
import unittest
import wave
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]

class WipeoutTests(unittest.TestCase):
    def preparation(self):
        spec=importlib.util.spec_from_file_location('wipeout_prepare',ROOT/'tools/prepare-wipeout.py')
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        return module

    @unittest.skipUnless(shutil.which('ffmpeg') and shutil.which('ffprobe'),'FFmpeg required')
    def test_compact_single_bin_preserves_data_and_encodes_every_song(self):
        prepare=self.preparation()
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);cue=base/'owned.cue';image=base/'owned.bin'
            data=b'D'*2352*4;gap=b'\0'*2352*2
            def tone(hz):
                return b''.join(struct.pack('<hh',int(8000*math.sin(i*hz*2*math.pi/44100)),0) for i in range(44100))
            original=data+gap+tone(440)+gap+tone(880)
            image.write_bytes(original)
            cue.write_text('FILE "owned.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n TRACK 02 AUDIO\n INDEX 00 00:00:04\n INDEX 01 00:00:06\n TRACK 03 AUDIO\n INDEX 00 00:01:06\n INDEX 01 00:01:08\n')
            result=prepare.prepare(cue,base/'prepared')
            self.assertEqual((base/'prepared/data.bin').read_bytes(),data)
            self.assertEqual(image.read_bytes(),original)
            self.assertEqual(result['musicTracks'],2);self.assertEqual(result['bitrateKbps'],128)
            for name in ['02.mp3','03.mp3']:
                info=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',str(base/'prepared/music'/name)]))['streams'][0]
                self.assertEqual(info['codec_name'],'mp3');self.assertEqual(int(info['bit_rate']),128000)
                self.assertAlmostEqual(float(info['duration']),1,delta=.1)
            self.assertNotIn('owned.bin',result['files'])
            with self.assertRaisesRegex(ValueError,'already exists'):prepare.prepare(cue,base/'prepared')

    def test_cue_rejects_missing_outside_or_reversed_tracks(self):
        prepare=self.preparation()
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);cue=base/'owned.cue';image=base/'owned.bin';image.write_bytes(b'\0'*2352*4)
            for content in [
                'FILE "../outside.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n',
                'FILE "missing.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n',
                'FILE "owned.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:03\n TRACK 02 AUDIO\n INDEX 01 00:00:02\n']:
                cue.write_text(content)
                with self.assertRaises(ValueError):prepare.tracks(cue)

    @unittest.skipUnless(shutil.which('ffmpeg'),'FFmpeg required')
    def test_split_wave_tracks_keep_only_data_and_mp3(self):
        prepare=self.preparation()
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);cue=base/'owned.cue';data=b'D'*2048*4
            (base/'data.bin').write_bytes(data)
            with wave.open(str(base/'music.wav'),'wb') as audio:
                audio.setparams((2,2,44100,0,'NONE','not compressed'));audio.writeframes(b'\0'*44100*4)
            cue.write_text('FILE "data.bin" BINARY\n TRACK 01 MODE1/2048\n INDEX 01 00:00:00\nFILE "music.wav" WAVE\n TRACK 02 AUDIO\n INDEX 01 00:00:00\n')
            result=prepare.prepare(cue,base/'prepared')
            self.assertEqual(result['musicTracks'],1);self.assertEqual((base/'prepared/data.bin').read_bytes(),data)
            self.assertTrue((base/'prepared/music/02.mp3').is_file());self.assertFalse((base/'prepared/music.wav').exists())

    def test_launcher_seeds_widescreen_preserves_preferences_and_fixes_data_paths(self):
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);game=base/'wipeoutxl';(game/'data/music').mkdir(parents=True)
            (game/'data/game.cue').write_text('private fixture');profile=base/'profile';profile.mkdir()
            engine=game/'engine';engine.write_text('#!/usr/bin/python3\nimport json,os,sys\njson.dump({"args":sys.argv[1:],"data":os.environ["XDG_DATA_HOME"],"music":os.environ["WIPEOUT_MUSIC"]},open("launch.json","w"))\n');engine.chmod(0o755)
            subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror',str(ROOT/'app/games/wipeout-launcher.c'),'-o',str(game/'game')],check=True)
            subprocess.run([str(game/'game'),'--disc','untrusted'],cwd=profile,check=True)
            result=json.loads((profile/'launch.json').read_text())
            self.assertEqual(result['args'],['--disc',str(game/'data/game.cue'),'--save-dir',str(profile),'--fullscreen'])
            self.assertEqual(result['data'],str(profile));self.assertEqual(result['music'],str(game/'data/music'))
            ini=profile/'Psygnosis/WipeoutXL/wipeoutxl.ini'
            self.assertIn('widescreen = 1',ini.read_text());self.assertIn('render_scale = 2',ini.read_text())
            ini.write_text('render_scale = 3\n')
            subprocess.run([str(game/'game')],cwd=profile,check=True)
            self.assertEqual(ini.read_text(),'render_scale = 3\n')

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
