#!/usr/bin/env python3
"""Make a private data-only disc and 128 kbps MP3 soundtrack from an owned disc or PC copy."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tempfile
import wave

from local_paths import private_dir

ROOT = Path(__file__).resolve().parents[1]
MODES = {'MODE1/2048': 2048, 'MODE1/2352': 2352, 'MODE2/2352': 2352, 'AUDIO': 2352}


def finish(stage, sources, music_tracks, kind):
    files = {p.relative_to(stage).as_posix(): digest(p) for p in sorted(stage.rglob('*')) if p.is_file()}
    manifest = {'version': 1, 'userSupplied': True, 'format': kind, 'codec': 'mp3', 'bitrateKbps': 128,
                'musicTracks': music_tracks, 'sources': sources, 'files': files}
    (stage/'SOURCE.json').write_text(json.dumps(manifest, indent=2)+'\n')
    for p in stage.rglob('*'):
        p.chmod(0o700 if p.is_dir() else 0o600)
    return manifest


def prepare_pc(folder, output):
    if output.exists():
        raise ValueError('Prepared output already exists; choose a fresh output directory')
    if not shutil.which('ffmpeg') or not shutil.which('xorriso'):
        raise ValueError('FFmpeg and xorriso are required for a PC data folder')
    children = {p.name.upper(): p for p in folder.iterdir()}
    if not all(name in children for name in ['COMMON', 'TRACK01', 'SOUND', 'PICS', 'TEXTURES']):
        raise ValueError('PC folder is missing game data directories')
    roots = [p for name, p in children.items() if name in {'COMMON','SOUND','TEXTURES','PICS','BLITSURF','MPEG'}
             or re.fullmatch(r'TRACK\d+', name)]
    music = children.get('MUSIC')
    songs = sorted((p for p in music.iterdir() if p.suffix.lower() in {'.ogg','.mp3','.wav','.flac'}),
                   key=lambda p: p.name.casefold()) if music else []
    if not songs:
        raise ValueError('PC folder has no soundtrack files in Music/')
    sources = {}
    for root in roots:
        if root.is_symlink() or not root.is_dir():
            raise ValueError('Unexpected PC data directory')
        for p in root.rglob('*'):
            if p.is_symlink() or p.suffix.lower() in {'.exe','.dll'}:
                raise ValueError('Symlink or Windows executable inside PC data')
            if p.is_file():
                sources[p.relative_to(folder).as_posix()] = digest(p)
    for p in songs:
        if p.is_symlink() or not p.resolve().is_relative_to(folder.resolve()):
            raise ValueError('Symlink in PC soundtrack')
        sources[p.relative_to(folder).as_posix()] = digest(p)
    output.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    with tempfile.TemporaryDirectory(prefix='.prepare-wipeout-', dir=output.parent) as temporary:
        stage = Path(temporary)/'prepared'
        (stage/'music').mkdir(parents=True, mode=0o700)
        stage.chmod(0o700)
        # The PC WAV bank otherwise exceeds the engine's 512 KiB sound RAM.
        sound = Path(temporary)/'sound'
        sound.mkdir(mode=0o700)
        for p in children['SOUND'].iterdir():
            if p.suffix.lower() == '.wav':
                with wave.open(str(p), 'rb') as audio:
                    rate = min(audio.getframerate(), 16000)
                subprocess.run(['ffmpeg','-nostdin','-v','error','-i',str(p),'-map_metadata','-1',
                                '-ar',str(rate),'-ac','1','-c:a','pcm_s16le',str(sound/p.name)],check=True)
            elif p.is_file():
                shutil.copy2(p, sound/p.name)
        grafts = [p.name.upper()+'='+str((sound if p.name.upper()=='SOUND' else p).resolve()) for p in sorted(roots)]
        # European PC releases use 2097 names; the common frontend asks for XL names.
        aliases = [('PICS/HI-RES/XLLOGO.TGA','PICS/HI-RES/2097LOGO.TGA'),
                   ('BLITSURF/HI-RES/RSTARTXL.PPM','BLITSURF/HI-RES/RSTART97.PPM'),
                   ('BLITSURF/HI-RES/WOXLCOPY.PPM','BLITSURF/HI-RES/2097COPY.PPM')]
        paths = {p.relative_to(folder).as_posix().upper(): p for root in roots for p in root.rglob('*') if p.is_file()}
        for target, original in aliases:
            if target not in paths and original in paths:
                grafts.append(target+'='+str(paths[original].resolve()))
        # The existing engine reads the PC CD's files directly from an ISO.
        subprocess.run(['xorriso', '-as', 'mkisofs', '-quiet', '-iso-level', '2', '-relaxed-filenames',
                        '-V', 'WIPEOUT2097', '-graft-points', '-o', str(stage/'data.bin')]+grafts, check=True)
        (stage/'game.cue').write_text('FILE "data.bin" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n')
        for number, song in enumerate(songs, 2):
            subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-i', str(song), '-map_metadata', '-1',
                            '-vn', '-c:a', 'libmp3lame', '-b:a', '128k', str(stage/'music'/f'{number:02d}.mp3')], check=True)
        manifest = finish(stage, sources, len(songs), 'pc')
        stage.replace(output)
    return manifest


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def sectors(value):
    if not re.fullmatch(r'\d{1,3}:\d{2}:\d{2}', value):
        raise ValueError('Invalid CUE time')
    minutes, seconds, frames = map(int, value.split(':'))
    if seconds >= 60 or frames >= 75:
        raise ValueError('Invalid CUE time')
    return (minutes*60+seconds)*75+frames


def tracks(cue):
    base = cue.parent.resolve()
    result = []
    current_file = None
    for line in cue.read_text(encoding='utf-8-sig').splitlines():
        words = shlex.split(line)
        if not words:
            continue
        command = words[0].upper()
        if command == 'FILE':
            if len(words) != 3 or words[2].upper() not in {'BINARY', 'WAVE'}:
                raise ValueError('CUE must use BINARY or WAVE files')
            name = Path(words[1])
            path = base/name
            if name.is_absolute() or '..' in name.parts or path.is_symlink() or not path.resolve().is_relative_to(base):
                raise ValueError('CUE file must stay inside its private disc directory')
            if not path.is_file():
                raise ValueError('A file named by the CUE is missing')
            current_file = (path, words[2].upper())
        elif command == 'TRACK':
            if (len(words) != 3 or not current_file or words[2].upper() not in MODES or
                    not words[1].isdigit() or int(words[1]) != len(result)+1 or len(result) >= 99):
                raise ValueError('Unsupported CUE track layout')
            result.append({'number': int(words[1]), 'mode': words[2].upper(),
                           'path': current_file[0], 'format': current_file[1], 'indexes': {}})
        elif command == 'INDEX':
            if len(words) != 3 or not result or words[1] not in {'00', '01'} or words[1] in result[-1]['indexes']:
                raise ValueError('Unsupported CUE index')
            result[-1]['indexes'][words[1]] = sectors(words[2])
        elif command not in {'REM', 'TITLE', 'PERFORMER', 'SONGWRITER', 'CATALOG', 'ISRC', 'FLAGS', 'PREGAP', 'POSTGAP', 'CDTEXTFILE'}:
            raise ValueError('Unsupported CUE directive: '+command)
    if not result or result[0]['mode'] == 'AUDIO' or any(t['mode'] != 'AUDIO' for t in result[1:]):
        raise ValueError('Expected one data track followed by audio tracks')
    for i, track in enumerate(result):
        path = track['path']
        if '01' not in track['indexes'] or track['indexes'].get('00', 0) > track['indexes']['01']:
            raise ValueError('Missing or reversed CUE indexes')
        if track['format'] == 'WAVE':
            if track['mode'] != 'AUDIO':
                raise ValueError('Data track cannot be a WAV')
            with wave.open(str(path), 'rb') as audio:
                if (audio.getnchannels(), audio.getsampwidth(), audio.getframerate(), audio.getcomptype()) != (2, 2, 44100, 'NONE'):
                    raise ValueError('WAV must contain 44.1 kHz 16-bit stereo PCM')
                length = audio.getnframes()//588
        else:
            stride = MODES[track['mode']]
            if path.stat().st_size % stride:
                raise ValueError('Truncated raw disc sectors')
            length = path.stat().st_size//stride
        file_length = length
        following = result[i+1] if i+1 < len(result) else None
        if following and following['path'] == path:
            if MODES[following['mode']] != MODES[track['mode']]:
                raise ValueError('Mixed raw sector sizes in one file')
            length = following['indexes'].get('00', following['indexes'].get('01', -1))
        track['start'] = track['indexes']['01']
        track['end'] = length
        if not 0 <= track['start'] < length <= file_length:
            raise ValueError('CUE track indexes exceed its file')
    return result


def prepare(cue, output):
    if output.exists():
        raise ValueError('Prepared output already exists; choose a fresh output directory')
    if not shutil.which('ffmpeg'):
        raise ValueError('FFmpeg is required on the host')
    layout = tracks(cue)
    output.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    with tempfile.TemporaryDirectory(prefix='.prepare-wipeout-', dir=output.parent) as temporary:
        stage = Path(temporary)/'prepared'
        (stage/'music').mkdir(parents=True, mode=0o700)
        stage.chmod(0o700)
        data = layout[0]
        stride = MODES[data['mode']]
        remaining = (data['end']-data['start'])*stride
        with data['path'].open('rb') as source, (stage/'data.bin').open('wb') as target:
            source.seek(data['start']*stride)
            while remaining:
                chunk = source.read(min(remaining, 1024*1024))
                if not chunk:
                    raise ValueError('Truncated data track')
                target.write(chunk)
                remaining -= len(chunk)
        (stage/'game.cue').write_text('FILE "data.bin" BINARY\n  TRACK 01 '+data['mode']+'\n    INDEX 01 00:00:00\n')
        for track in layout[1:]:
            if track['format'] == 'BINARY':
                inputs = ['-f', 's16le', '-ar', '44100', '-ac', '2',
                          '-skip_initial_bytes', str(track['start']*2352)]
            else:
                inputs = ['-ss', f"{track['start']/75:.9f}"]
            subprocess.run(['ffmpeg', '-nostdin', '-v', 'error']+inputs+[
                '-i', str(track['path']), '-t', f"{(track['end']-track['start'])/75:.9f}",
                '-map_metadata', '-1', '-vn', '-c:a', 'libmp3lame', '-b:a', '128k',
                str(stage/'music'/f"{track['number']:02d}.mp3")], check=True)
        sources = {p.name: digest(p) for p in {cue, *(t['path'] for t in layout)}}
        manifest = finish(stage, sources, len(layout)-1, 'psx')
        stage.replace(output)
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    inputs = parser.add_mutually_exclusive_group()
    inputs.add_argument('--cue', type=Path, help='Owned .cue; defaults to the sole CUE in private/wipeoutxl/disc/')
    inputs.add_argument('--pc-folder', type=Path, help='Owned PC data folder with COMMON/, TRACK01/ and Music/')
    parser.add_argument('--output', type=Path, default=private_dir(ROOT)/'wipeoutxl/prepared')
    args = parser.parse_args()
    try:
        candidates = list((private_dir(ROOT)/'wipeoutxl/disc').glob('*'))
        candidates = [p for p in candidates if p.suffix.lower() == '.cue']
        if args.cue is None and args.pc_folder is None:
            if len(candidates) != 1:
                raise ValueError('Put one BIN/WAV+CUE disc in private/wipeoutxl/disc/ or supply --cue')
            args.cue = candidates[0]
        manifest = prepare_pc(args.pc_folder, args.output) if args.pc_folder else prepare(args.cue, args.output)
        print(f"Prepared data track and {manifest['musicTracks']} MP3s at 128 kbps in {args.output}")
    except (ValueError, OSError, subprocess.CalledProcessError, wave.Error) as error:
        parser.exit(1, str(error)+'\n')
