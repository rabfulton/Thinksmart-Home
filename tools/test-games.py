#!/usr/bin/env python3
"""Focused launcher checks, using only a local stub engine and no ROMs."""
from pathlib import Path
import importlib.util
import io
import json
import math
import runpy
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

    @unittest.skipUnless(shutil.which('ffmpeg') and shutil.which('xorriso'),'FFmpeg and xorriso required')
    def test_pc_copy_becomes_data_iso_and_mp3_without_windows_runtime(self):
        prepare=self.preparation()
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);pc=base/'pc';pc.mkdir()
            for name in ['COMMON','TRACK01','SOUND','TEXTURES','PICS','Music']:(pc/name).mkdir()
            (pc/'COMMON/VECTO.PRM').write_bytes(b'owned mesh fixture');(pc/'TRACK01/TRACK.WAD').write_bytes(b'owned track fixture')
            (pc/'setup.exe').write_bytes(b'not executed or included')
            (pc/'PICS/HI-RES').mkdir();(pc/'PICS/HI-RES/2097LOGO.TGA').write_bytes(b'owned logo fixture')
            with wave.open(str(pc/'SOUND/VOICE.WAV'),'wb') as audio:
                audio.setparams((1,2,22050,0,'NONE','not compressed'));audio.writeframes(b'\0'*22050*2)
            with wave.open(str(pc/'Music/Track02.wav'),'wb') as audio:
                audio.setparams((2,2,44100,0,'NONE','not compressed'));audio.writeframes(b'\0'*44100*4)
            result=prepare.prepare_pc(pc,base/'prepared')
            self.assertEqual(result['format'],'pc');self.assertEqual(result['musicTracks'],1)
            subprocess.run(['xorriso','-osirrox','on','-indev',str(base/'prepared/data.bin'),'-extract','/COMMON/VECTO.PRM',str(base/'mesh')],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
            self.assertEqual((base/'mesh').read_bytes(),b'owned mesh fixture')
            listing=subprocess.check_output(['xorriso','-indev',str(base/'prepared/data.bin'),'-ls','/'],stderr=subprocess.DEVNULL).decode()
            self.assertNotIn('setup.exe',listing);self.assertNotIn('MUSIC',listing)
            self.assertTrue((base/'prepared/music/02.mp3').is_file());self.assertTrue((pc/'Music/Track02.wav').exists())
            for member, name in [('/PICS/HI-RES/XLLOGO.TGA','logo'),('/SOUND/VOICE.WAV','voice.wav')]:
                subprocess.run(['xorriso','-osirrox','on','-indev',str(base/'prepared/data.bin'),'-extract',member,str(base/name)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
            self.assertEqual((base/'logo').read_bytes(),b'owned logo fixture')
            with wave.open(str(base/'voice.wav'),'rb') as audio:
                self.assertEqual(audio.getframerate(),16000);self.assertEqual(audio.getnframes(),16000)
            with wave.open(str(pc/'SOUND/VOICE.WAV'),'rb') as audio:self.assertEqual(audio.getframerate(),22050)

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
            self.assertIn('widescreen = 1',ini.read_text());self.assertIn('render_scale = 1',ini.read_text());self.assertIn('frame_cap = 30',ini.read_text())
            ini.write_text('render_scale = 3\n')
            subprocess.run([str(game/'game')],cwd=profile,check=True)
            self.assertEqual(ini.read_text(),'render_scale = 3\n')

class AdditiveInstallTests(unittest.TestCase):
    def test_add_and_rollback_preserve_unselected_games_and_helpers(self):
        with tempfile.TemporaryDirectory() as folder:
            base=Path(folder);root=base/'games';root.mkdir();stage=base/'stage';stage.mkdir()
            original=json.dumps({'version':1,'games':[{'id':'deadcells','title':'Existing private game'}]})
            (root/'catalogue.json').write_text(original);(root/'deadcells').mkdir();(root/'deadcells/res.pak').write_bytes(b'owned data')
            (root/'thinksmart-gamepad').write_bytes(b'existing shared helper')
            (stage/'catalogue.json').write_text(json.dumps({'version':1,'games':[{'id':'wipeoutxl','title':'Wipeout'}]}))
            (stage/'wipeoutxl/data').mkdir(parents=True);(stage/'wipeoutxl/data/data.bin').write_bytes(b'new data')
            elf=b'\x7fELF'+b'\0'*14+(183).to_bytes(2,'little')
            for path in [stage/'thinksmart-gamepad',stage/'wipeoutxl/game',stage/'wipeoutxl/engine']:path.write_bytes(elf)
            source=(ROOT/'app/deploy/games/install.py').read_text().replace('/usr/local/share/thinksmart/games',str(root)).replace('/opt/thinksmart/backups',str(base/'backups'))
            installer=base/'install.py';installer.write_text(source)
            class Socket:
                def __enter__(self):return self
                def __exit__(self,*args):pass
                def settimeout(self,*args):pass
                def connect(self,*args):pass
                def sendall(self,*args):pass
                def makefile(self):return io.StringIO('{"games":{"busy":false},"assistant":{"active":false}}\n')
            class Result:
                returncode=0
                stdout='all dependencies found'
            with patch('sys.argv',[str(installer),'--stage',str(stage),'--add']),patch('os.geteuid',return_value=0),patch('subprocess.check_output',return_value='arm64\n'),patch('subprocess.run',return_value=Result()),patch('socket.socket',return_value=Socket()),self.assertRaises(SystemExit) as stopped:
                runpy.run_path(str(installer),run_name='__main__')
            self.assertEqual(stopped.exception.code,0)
            self.assertEqual([g['id'] for g in json.loads((root/'catalogue.json').read_text())['games']],['deadcells','wipeoutxl'])
            self.assertEqual((root/'deadcells/res.pak').read_bytes(),b'owned data')
            self.assertEqual((root/'thinksmart-gamepad').read_bytes(),b'existing shared helper')
            rollback=next((base/'backups').glob('*/rollback.py'))
            subprocess.run(['python3',str(rollback)],check=True,stdout=subprocess.DEVNULL)
            self.assertEqual((root/'catalogue.json').read_text(),original);self.assertFalse((root/'wipeoutxl').exists())
            self.assertEqual((root/'deadcells/res.pak').read_bytes(),b'owned data')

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
