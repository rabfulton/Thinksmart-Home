#!/usr/bin/env python3
"""Optional Wipeout engine recipe, called by build-games.py. No game data downloads."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import urllib.request

from local_paths import private_dir

ROOT = Path(__file__).resolve().parents[1]


def build_engine(game, arch, out):
    cache = ROOT/'upstream/games/wipeoutxl'
    cache.mkdir(parents=True, exist_ok=True)
    archive = cache/(game['revision']+'.tar.gz')
    if not archive.exists():
        with urllib.request.urlopen(game['archive'], timeout=90) as response:
            data = response.read(100*1024*1024+1)
        if len(data) > 100*1024*1024 or hashlib.sha256(data).hexdigest() != game['sha256']:
            raise ValueError('Wipeout source checksum mismatch or archive too large')
        archive.write_bytes(data)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != game['sha256']:
        raise ValueError('Cached Wipeout source checksum mismatch')
    source_parent = ROOT/f'build/games-src-{arch}/wipeoutxl'
    if source_parent.exists():
        shutil.rmtree(source_parent)
    source_parent.mkdir(parents=True)
    with tarfile.open(archive) as tar:
        tar.extractall(source_parent, filter='data')
    source = next(p for p in source_parent.iterdir() if p.is_dir())
    patches = [ROOT/'app/games/patches'/name for name in
               ('wipeout-gles.patch', 'wipeout-controls-save.patch')]
    for patch in patches:
        subprocess.run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)], check=True)
    work = '/workspace/'+source.relative_to(ROOT).as_posix()
    builddir = f'/workspace/build/games-build-{arch}/wipeoutxl'
    command = ['docker', 'run', '--rm', '--network', 'none', '--user', f'{os.getuid()}:{os.getgid()}',
               '--mount', f'type=bind,src={ROOT},dst=/workspace', '-w', work,
               'thinksmart-wipeout-builder:debian13']
    triple = 'aarch64-linux-gnu' if arch == 'arm64' else 'x86_64-linux-gnu'
    options = ['-DCMAKE_TOOLCHAIN_FILE=/workspace/app/cmake/arm64.cmake'] if arch == 'arm64' else []
    subprocess.run(command+['cmake', '-S', '.', '-B', builddir, '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release', '-DWIPEOUT_GLES=ON', '-DWIPEOUT_FAST_JPEG=OFF',
        '-DWIPEOUT_ARCHIVES=OFF', '-DWIPEOUT_CURL=OFF',
        '-DWIPEOUT_VERSION='+game['revision'][:12],
        '-DSDL3_DIR=/usr/lib/'+triple+'/cmake/SDL3']+options, check=True)
    subprocess.run(command+['cmake', '--build', builddir, '--target', 'wipeoutxl', '--parallel', '4'], check=True)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    shutil.copy2(ROOT/f'build/games-build-{arch}/wipeoutxl/wipeoutxl', out/'engine')
    compiler = 'aarch64-linux-gnu-gcc' if arch == 'arm64' else 'gcc'
    subprocess.run(command+[compiler, '-O2', '-Wall', '-Wextra', '-Werror',
        '/workspace/app/games/wipeout-launcher.c', '-o',
        '/workspace/'+out.relative_to(ROOT).as_posix()+'/game'], check=True)
    subprocess.run(command+[('aarch64-linux-gnu-strip' if arch == 'arm64' else 'strip'),
        '/workspace/'+out.relative_to(ROOT).as_posix()+'/engine'], check=True)
    shutil.copytree(source/'docs/licenses', out/'licenses')
    shutil.copy2(source/'docs/THIRD_PARTY.md', out/'THIRD_PARTY.md')
    for folder in (source/'platform/third_party').iterdir():
        if folder.is_dir():
            for notice in folder.iterdir():
                if notice.is_file() and notice.name.lower().startswith(('license', 'copying')):
                    shutil.copy2(notice, out/'licenses'/(folder.name+'-'+notice.name))
    data = private_dir(ROOT)/'wipeoutxl/prepared'
    provenance = {'available': False}
    if data.exists():
        manifest = json.loads((data/'SOURCE.json').read_text())
        expected = manifest['files']
        if not {'game.cue', 'data.bin'} <= expected.keys() or not all(
                name in {'game.cue', 'data.bin'} or
                (Path(name).parent == Path('music') and Path(name).suffix == '.mp3' and Path(name).stem.isdecimal())
                for name in expected):
            raise ValueError('Unexpected prepared Wipeout file')
        for name, digest in expected.items():
            p = data/name
            if p.is_symlink() or not p.resolve().is_relative_to(data.resolve()):
                raise ValueError('Symlink in prepared Wipeout data')
            with p.open('rb') as asset:
                if hashlib.file_digest(asset, 'sha256').hexdigest() != digest:
                    raise ValueError('Prepared Wipeout data checksum mismatch')
        for name in expected:
            target = out/'data'/name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(data/name, target)
        provenance = {'available': True, 'userSupplied': True, 'preparation': manifest}
    (out/'SOURCE.json').write_text(json.dumps(game | {
        'localPatches': [{'path': patch.relative_to(ROOT).as_posix(),
                          'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()} for patch in patches],
        'launcherSha256': hashlib.sha256((ROOT/'app/games/wipeout-launcher.c').read_bytes()).hexdigest(),
        'userData': provenance}, indent=2)+'\n')
