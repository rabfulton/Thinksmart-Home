#!/usr/bin/env python3
"""Make a private data-only disc and 128 kbps MP3 soundtrack from an owned BIN/WAV+CUE image."""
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
        files = {p.relative_to(stage).as_posix(): digest(p) for p in sorted(stage.rglob('*')) if p.is_file()}
        sources = {p.name: digest(p) for p in {cue, *(t['path'] for t in layout)}}
        manifest = {'version': 1, 'userSupplied': True, 'codec': 'mp3', 'bitrateKbps': 128,
                    'musicTracks': len(layout)-1, 'sources': sources, 'files': files}
        (stage/'SOURCE.json').write_text(json.dumps(manifest, indent=2)+'\n')
        for p in stage.rglob('*'):
            p.chmod(0o700 if p.is_dir() else 0o600)
        stage.replace(output)
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cue', type=Path, help='Owned .cue; defaults to the sole CUE in private/wipeoutxl/disc/')
    parser.add_argument('--output', type=Path, default=private_dir(ROOT)/'wipeoutxl/prepared')
    args = parser.parse_args()
    try:
        candidates = list((private_dir(ROOT)/'wipeoutxl/disc').glob('*'))
        candidates = [p for p in candidates if p.suffix.lower() == '.cue']
        if args.cue is None:
            if len(candidates) != 1:
                raise ValueError('Put one BIN/WAV+CUE disc in private/wipeoutxl/disc/ or supply --cue')
            args.cue = candidates[0]
        manifest = prepare(args.cue, args.output)
        print(f"Prepared data track and {manifest['musicTracks']} MP3s at 128 kbps in {args.output}")
    except (ValueError, OSError, subprocess.CalledProcessError, wave.Error) as error:
        parser.exit(1, str(error)+'\n')
