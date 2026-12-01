#!/usr/bin/env python3
"""Optional compact Neverball recipe, invoked by build-games.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def options(value):
    if not isinstance(value, dict) or set(value) - {'textureScale', 'previewScale', 'music'}:
        raise ValueError('Unknown Neverball options')
    result = {'textureScale': 0.5, 'previewScale': 0.5, 'music': []} | value
    for key in ('textureScale', 'previewScale'):
        if type(result[key]) not in (int, float) or result[key] not in (0.5, 1):
            raise ValueError(key+' must be 0.5 or 1')
    music = result['music']
    if (not isinstance(music, list) or
            any(not isinstance(name, str) or not re.fullmatch(r'[A-Za-z0-9_-]+\.ogg', name) for name in music) or
            len(set(music)) != len(music)):
        raise ValueError('Neverball music must be unique soundtrack filenames, or []')
    return result


def package_data(source, destination, settings):
    """Package runtime data only; originals remain untouched. No image tool on device."""
    from PIL import Image
    settings = options(settings)
    data = source/'data'
    available = {p.name for p in (data/'bgm').glob('*.ogg')}
    if set(settings['music']) - available:
        raise ValueError('Unknown Neverball music; available: '+', '.join(sorted(available)))
    def level_dirs(pattern):
        return {name for path in data.glob(pattern)
                for name in re.findall(r'((?:map|shot)-[A-Za-z0-9_-]+)/', path.read_text())}
    putt_dirs = level_dirs('holes-*.txt') - level_dirs('set-*.txt')
    before = after = resized = 0
    for asset in sorted(data.rglob('*')):
        if not asset.is_file():
            continue
        relative = asset.relative_to(data)
        # Neverputt courses and map/model authoring inputs are not needed at runtime.
        if (relative.parts[0] in putt_dirs or
                relative.name.startswith(('holes-', 'course-')) or relative.name == 'courses.txt' or
                asset.suffix.lower() in {'.map', '.obj', '.mtl', '.xcf', '.blend', '.psd'}):
            continue
        if relative.parts[0] == 'bgm' and relative.name not in settings['music']:
            continue
        if asset.is_symlink():
            raise ValueError('Unexpected Neverball asset symlink')
        target = destination/relative
        target.parent.mkdir(parents=True, exist_ok=True)
        scale = (settings['previewScale'] if relative.parts[0].startswith('shot-') else
                 settings['textureScale'] if relative.parts[0] in {'textures', 'back', 'ball', 'geom'} else 1)
        before += asset.stat().st_size
        if scale != 1 and asset.suffix.lower() in {'.png', '.jpg', '.jpeg'}:
            with Image.open(asset) as original:
                image = original.convert('RGBA' if 'A' in original.getbands() or 'transparency' in original.info else 'RGB')
                image = image.resize((max(1, original.width//2), max(1, original.height//2)), Image.Resampling.LANCZOS)
                if asset.suffix.lower() == '.png':
                    image.save(target, optimize=True)
                else:
                    image.convert('RGB').save(target, quality=85, optimize=True)
            resized += 1
        else:
            shutil.copy2(asset, target)
        after += target.stat().st_size
    return {'options': settings, 'originalIncludedBytes': before, 'packagedDataBytes': after,
            'resizedImages': resized, 'availableMusic': sorted(available)}


def archive_data(data):
    """Use upstream's ZIP mounting support; retain a tiny launcher availability marker."""
    paths = sorted(p for p in data.rglob('*') if p.is_file())
    archive = data/'neverball.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as target:
        for path in paths:
            target.write(path, path.relative_to(data))
    with zipfile.ZipFile(archive) as check:
        if check.testzip() is not None or 'sets.txt' not in check.namelist():
            raise ValueError('Neverball asset archive validation failed')
    for path in paths:
        if path != data/'sets.txt':
            path.unlink()
    for path in sorted(data.rglob('*'), reverse=True):
        if path.is_dir():
            path.rmdir()
    return archive.stat().st_size


def build_engine(game, arch, out):
    cache = ROOT/'upstream/games/neverball'
    cache.mkdir(parents=True, exist_ok=True)
    archive = cache/(game['revision']+'.tar.gz')
    if not archive.exists():
        with urllib.request.urlopen(game['archive'], timeout=90) as response:
            data = response.read(150*1024*1024+1)
        if len(data) > 150*1024*1024 or hashlib.sha256(data).hexdigest() != game['sha256']:
            raise ValueError('Neverball source checksum mismatch or archive too large')
        archive.write_bytes(data)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != game['sha256']:
        raise ValueError('Cached Neverball source checksum mismatch')
    parent = ROOT/f'build/games-src-{arch}/neverball'
    if parent.exists():
        shutil.rmtree(parent)
    parent.mkdir(parents=True)
    with tarfile.open(archive) as tar:
        tar.extractall(parent, filter='data')
    source = next(p for p in parent.iterdir() if p.is_dir())
    patch = ROOT/'app/games/patches/neverball-build.patch'
    subprocess.run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)], check=True)
    work = '/workspace/'+source.relative_to(ROOT).as_posix()
    command = ['docker', 'run', '--rm', '--network', 'none', '--user', f'{os.getuid()}:{os.getgid()}',
               '--mount', f'type=bind,src={ROOT},dst=/workspace', '-w', work,
               'thinksmart-games-builder:debian13']
    # Map compilation must run on the host, even for ARM64 packages.
    flags = ['BUILD=release', 'ENABLE_FS=stdio', 'ENABLE_NLS=0']
    subprocess.run(command+['make', '-j4', 'sols']+flags, check=True)
    subprocess.run(command+['make', 'clean-src']+flags, check=True)
    triple = 'aarch64-linux-gnu' if arch == 'arm64' else 'x86_64-linux-gnu'
    cc = 'aarch64-linux-gnu-gcc' if arch == 'arm64' else 'gcc'
    subprocess.run(command+['make', '-j4', 'neverball']+flags+[
        'CC='+cc, 'CPPFLAGS=-DNDEBUG',
        'SDL_CPPFLAGS=-I/usr/include/SDL2 -I/usr/include/'+triple+' -D_REENTRANT',
        'PNG_CPPFLAGS=-I/usr/include/libpng16', 'SDL_LIBS=-lSDL2', 'PNG_LIBS=-lpng16',
        'ENABLE_FS=physfs', "FS_LIBS=/usr/lib/"+triple+"/libphysfs.so.1 -Wl,-rpath,'$$ORIGIN/lib'",
        'OGL_LIBS=-lGL', 'USERDIR=.', 'DATADIR=./data',
        'CFLAGS=-Os -ffunction-sections -fdata-sections', 'LDFLAGS=-Wl,--gc-sections'], check=True)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    shutil.copy2(source/'neverball', out/'engine')
    target = '/workspace/'+out.relative_to(ROOT).as_posix()
    (out/'lib').mkdir()
    subprocess.run(command+['cp', '-L', '/usr/lib/'+triple+'/libphysfs.so.1', target+'/lib/libphysfs.so.1'], check=True)
    subprocess.run(command+[cc, '-Os', '-Wall', '-Wextra', '-Werror',
        '-I/usr/include/SDL2', '-I/usr/include/'+triple,
        '/workspace/app/games/neverball-launcher.c', '-lSDL2', '-o', target+'/game'], check=True)
    subprocess.run(command+[('aarch64-linux-gnu-strip' if arch == 'arm64' else 'strip'),
                           '--strip-unneeded', target+'/engine', target+'/game'], check=True)
    # Image conversion is host-only and uses the pinned builder's Pillow package.
    subprocess.run(command+['python3', '/workspace/tools/build-neverball.py', '--package-data',
        work, target, '--options', json.dumps(game['options'])], check=True)
    shutil.copytree(source/'doc/legal', out/'licenses')
    subprocess.run(command+['cp', '/usr/share/doc/libphysfs1/copyright', target+'/licenses/PhysicsFS.system'], check=True)
    shutil.copy2(source/'LICENSE.md', out/'LICENSE.md')
    shutil.copy2(source/'doc/authors.txt', out/'AUTHORS.txt')
    assets = json.loads((out/'ASSETS.json').read_text())
    assets['archiveBytes'] = archive_data(out/'data')
    (out/'ASSETS.json').write_text(json.dumps(assets, indent=2)+'\n')
    (out/'SOURCE.json').write_text(json.dumps(game | {
        'launcherSha256': hashlib.sha256((ROOT/'app/games/neverball-launcher.c').read_bytes()).hexdigest(),
        'recipeSha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        'localPatches': [{'path': patch.relative_to(ROOT).as_posix(),
                          'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()}],
        'stripped': True, 'renderer': 'OpenGL 2.1', 'assets': assets}, indent=2)+'\n')
    print('Neverball assets: '+json.dumps(assets))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--package-data', nargs=2, type=Path, required=True, metavar=('SOURCE', 'OUTPUT'))
    parser.add_argument('--options', required=True)
    args = parser.parse_args()
    source, output = args.package_data
    result = package_data(source, output/'data', json.loads(args.options))
    (output/'ASSETS.json').write_text(json.dumps(result, indent=2)+'\n')
