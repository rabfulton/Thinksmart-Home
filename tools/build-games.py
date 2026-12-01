#!/usr/bin/env python3
"""Build selected optional games in Docker. Downloads stay outside public exports."""
import argparse
import hashlib
import io
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import urllib.request
import zipfile
from local_paths import private_dir

ROOT = Path(__file__).resolve().parents[1]


def selection(path):
    cfg = json.loads(path.read_text())
    if not {'version', 'games'} <= set(cfg) or set(cfg) - {'version', 'games', 'neverball'} or cfg['version'] != 1 or not isinstance(cfg['games'], list):
        raise ValueError('Expected version: 1 and a games array')
    ids = cfg['games']
    known = {g['id']: g for g in json.loads((ROOT/'app/data/games/build-catalogue.json').read_text())['games']}
    if any(not isinstance(g, str) or g not in known for g in ids) or len(set(ids)) != len(ids):
        raise ValueError('Unknown or repeated game ID')
    if 'neverball' in cfg and 'neverball' not in ids:
        raise ValueError('Neverball options require neverball in games')
    result = [known[g].copy() for g in ids]
    for game in result:
        if game['id'] == 'neverball':
            spec = importlib.util.spec_from_file_location('thinksmart_neverball', ROOT/'tools/build-neverball.py')
            module = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(module)
            game['options'] = module.options(cfg.get('neverball', {}))
    return result


def run(args):
    subprocess.run(args, cwd=ROOT, check=True)


def build_ascent(game, arch, out):
    # This proprietary user-supplied package is never downloaded or exported.
    package = private_dir(ROOT)/'portmaster-games'/game['package']
    if not package.is_file() or hashlib.sha256(package.read_bytes()).hexdigest() != game['sha256']:
        raise ValueError('Supply the documented Ascent DX package in private/portmaster-games/')
    if out.exists():
        shutil.rmtree(out)
    out.mkdir()
    with zipfile.ZipFile(package) as port:
        with zipfile.ZipFile(io.BytesIO(port.read('ascentdx/ascent_dx.exe'))) as source:
            with zipfile.ZipFile(out/'ascent.love', 'w', zipfile.ZIP_DEFLATED) as target:
                for entry in source.infolist():
                    if entry.is_dir() or '.DS_Store' in entry.filename or entry.filename.startswith('__MACOSX/'):
                        continue
                    if entry.file_size > 20*1024*1024 or '..' in Path(entry.filename).parts or entry.filename.startswith('/'):
                        raise ValueError('Unexpected Ascent package member')
                    target.writestr('game_main.lua' if entry.filename == 'main.lua' else entry.filename, source.read(entry))
                target.writestr('main.lua', (ROOT/'app/games/ascent-main.lua').read_bytes())
        for entry in port.infolist():
            if entry.filename.startswith('ascentdx/licenses/') and not entry.is_dir():
                (out/Path(entry.filename).name).write_bytes(port.read(entry))
    compiler = 'aarch64-linux-gnu-gcc' if arch == 'arm64' else 'gcc'
    run(['docker', 'run', '--rm', '--network', 'none', '--user', f'{os.getuid()}:{os.getgid()}',
         '--mount', f'type=bind,src={ROOT},dst=/workspace', 'thinksmart-games-builder:debian13',
         compiler, '-O2', '/workspace/app/games/love-launcher.c', '-o', '/workspace/'+out.relative_to(ROOT).as_posix()+'/game'])
    (out/'SOURCE.json').write_text(json.dumps(game | {'adapterSha256': hashlib.sha256((ROOT/'app/games/ascent-main.lua').read_bytes()).hexdigest()}, indent=2)+'\n')


def catalogue_row(game):
    return {k: game[k] for k in ['id', 'title', 'license', 'requiresData']} | {
        'arguments': ['-d'] if game['id'] == 'hcl' else [],
        'controls': game.get('controls') or ('D-pad / left stick: move · A: jump · B: dash · Start: menu' if game['id'] == 'ccleste'
          else 'Left stick: move · Right stick: aim/fire · A: select · LB/RB: bomb · Start: pause' if game['id'] == 'opengw'
          else 'D-pad / left stick: move · A: jump · X: attack / select · Start: select / pause')}


def package_pinball_data(out):
    """Copy only user-supplied Space Cadet data; never fetch or export it."""
    base=private_dir(ROOT)/'pinball'
    candidates=[p for p in base.rglob('*') if p.is_file() and p.name.upper() in {'CADET.DAT','PINBALL.DAT'}] if base.exists() else []
    if not candidates:return {'available':False}
    candidates.sort(key=lambda p:(p.name.upper()!='CADET.DAT',len(p.parts)))
    folder=candidates[0].parent;files={};total=0
    for p in folder.rglob('*'):
        if not p.is_file():continue
        rel=p.relative_to(folder)
        if len(rel.parts)>2 or (len(rel.parts)==2 and rel.parts[0].lower()!='sound'):continue
        if p.suffix.lower() not in {'.dat','.wav','.mid','.mds'}:continue
        if p.is_symlink() or not p.resolve().is_relative_to(base.resolve()):raise ValueError('Symlink in private pinball data')
        total+=p.stat().st_size
        if p.stat().st_size>30*1024*1024 or total>100*1024*1024:raise ValueError('Pinball data too large')
        target=out/Path(*(part.upper() for part in rel.parts));target.parent.mkdir(parents=True,exist_ok=True)
        if target.exists():raise ValueError('Duplicate case-insensitive pinball data file')
        shutil.copy2(p,target);files[target.relative_to(out).as_posix()]=hashlib.sha256(p.read_bytes()).hexdigest()
    return {'available':True,'userSupplied':True,'sha256':files}


def build(config, arch):
    games = selection(config)
    dest = ROOT/f'build/games-dist-{arch}'
    dest.mkdir(parents=True, exist_ok=True)
    toolchain = ['-DCMAKE_TOOLCHAIN_FILE=/workspace/app/cmake/arm64.cmake'] if arch == 'arm64' else []
    rows = []
    mame = None
    mame_engine = None
    if any(g.get('backend') == 'mame' for g in games):
        spec = importlib.util.spec_from_file_location('thinksmart_mame', ROOT/'tools/build-mame.py')
        mame = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mame)
        mame_engine = mame.build_engine(arch)
    for game in games:
        gid = game['id']
        if gid == 'neverball':
            spec = importlib.util.spec_from_file_location('thinksmart_neverball', ROOT/'tools/build-neverball.py')
            neverball = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(neverball)
            neverball.build_engine(game, arch, dest/gid)
            rows.append(catalogue_row(game))
            continue
        if gid == 'wipeoutxl':
            spec = importlib.util.spec_from_file_location('thinksmart_wipeout', ROOT/'tools/build-wipeout.py')
            wipeout = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(wipeout)
            wipeout.build_engine(game, arch, dest/gid)
            rows.append(catalogue_row(game))
            continue
        if game.get('backend') == 'mame':
            mame.package_game(game, arch, mame_engine)
            rows.append(catalogue_row(game))
            continue
        if gid == 'ascentdx':
            build_ascent(game, arch, dest/gid)
            rows.append(catalogue_row(game))
            continue
        cache = ROOT/'upstream/games'/gid
        cache.mkdir(parents=True, exist_ok=True)
        archive = cache/(game['revision']+'.tar.gz')
        if not archive.exists():
            with urllib.request.urlopen(game['archive'], timeout=90) as response:
                data = response.read(100*1024*1024+1)
            if len(data) > 100*1024*1024:
                raise ValueError('Source archive too large')
            if hashlib.sha256(data).hexdigest() != game['sha256']:
                raise ValueError('Source checksum mismatch: '+gid)
            archive.write_bytes(data)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != game['sha256']:
            raise ValueError('Cached source checksum mismatch: '+gid)
        source = ROOT/f'build/games-src-{arch}'/gid
        if source.exists():
            shutil.rmtree(source)
        source.mkdir(parents=True)
        with tarfile.open(archive) as tar:
            tar.extractall(source, filter='data')
        source = next(p for p in source.iterdir() if p.is_dir())
        patches = []
        if gid == 'pinball':
            patch = ROOT/'app/games/patches/pinball-portrait.patch'
            run(['patch','--batch','--forward','-d',str(source),'-p1','-i',str(patch)])
            patches.append({'path':'app/games/patches/pinball-portrait.patch','sha256':hashlib.sha256(patch.read_bytes()).hexdigest()})
            shutil.copy2(ROOT/'app/games/pinball-layout.h',source/'SpaceCadetPinball/thinksmart-layout.h')
            shutil.copy2(ROOT/'app/games/pinball-flippers.h',source/'SpaceCadetPinball/thinksmart-flippers.h')
            run(['docker','run','--rm','--network','none','--user',f'{os.getuid()}:{os.getgid()}',
                 '--mount',f'type=bind,src={ROOT},dst=/workspace','-w','/workspace','thinksmart-games-builder:debian13',
                 'sh','-ec','g++ -std=c++11 -O2 app/games/tests/pinball-layout-test.cpp -o build/pinball-layout-tests && build/pinball-layout-tests && g++ -std=c++11 -O2 -I/usr/include/SDL2 app/games/tests/pinball-flippers-test.cpp -o build/pinball-flippers-tests && build/pinball-flippers-tests'])
        if gid == 'gunroar':
            patch = ROOT/'app/games/patches/gunroar-input.patch'
            run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)])
            patches.append({'path': 'app/games/patches/gunroar-input.patch', 'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()})
        if gid == 'hcl':
            patch = ROOT/'app/games/patches/hcl-input.patch'
            run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)])
            patches.append({'path': 'app/games/patches/hcl-input.patch', 'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()})
        if gid == 'opengw':
            patch = ROOT/'app/games/patches/opengw-numeric.patch'
            run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)])
            patches.append({'path': 'app/games/patches/opengw-numeric.patch', 'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()})
            patch = ROOT/'app/games/patches/opengw-controller.patch'
            run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)])
            patches.append({'path': 'app/games/patches/opengw-controller.patch', 'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()})
            patch = ROOT/'app/games/patches/opengw-camera.patch'
            run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)])
            patches.append({'path': 'app/games/patches/opengw-camera.patch', 'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()})
            patch = ROOT/'app/games/patches/opengw-bombs.patch'
            run(['patch', '--batch', '--forward', '-d', str(source), '-p1', '-i', str(patch)])
            patches.append({'path': 'app/games/patches/opengw-bombs.patch', 'sha256': hashlib.sha256(patch.read_bytes()).hexdigest()})
        work = '/workspace/'+source.relative_to(ROOT).as_posix()
        command = ['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}',
                   '--mount', f'type=bind,src={ROOT},dst=/workspace', '-w', work,
                   'thinksmart-games-builder:debian13']
        if gid == 'hcl':
            run(command+['gcc', '-std=c99', '-O2', '-D_SDL', '-D_SDL2', '-Isrc/sdl2',
                         '/workspace/app/games/tests/hcl-input-test.c', 'src/sdl2/input.c',
                         'src/sdl2/system.c', '-lSDL2', '-o', '/workspace/build/hcl-input-tests'])
            run(command+['/workspace/build/hcl-input-tests'])
        if gid == 'opengw':
            run(command+['g++', '-std=c++11', '-O2', '-I.', '-I/usr/include/SDL2',
                         '/workspace/app/games/tests/opengw-numeric-test.cpp', 'sincos.cpp',
                         'mathutils.cpp', '-lSDL2', '-lGL', '-o', '/workspace/build/opengw-numeric-tests'])
            run(command+['/workspace/build/opengw-numeric-tests'])
        if gid == 'gunroar':
            run(command+['gcc', '-O2', '-I/usr/include/SDL2', '/workspace/app/games/gunroar-pad.c',
                         '/workspace/app/games/tests/gunroar-pad-test.c', '-lSDL2', '-o', '/workspace/build/gunroar-pad-tests'])
            run(command+['/workspace/build/gunroar-pad-tests'])
            compiler = 'aarch64-linux-gnu-gcc' if arch == 'arm64' else 'gcc'
            dcompiler = 'aarch64-linux-gnu-gdc' if arch == 'arm64' else 'gdc'
            objectfile = f'/workspace/build/gunroar-pad-{arch}.o'
            run(command+[compiler, '-O2', '-I/usr/include/SDL2', '-c', '/workspace/app/games/gunroar-pad.c', '-o', objectfile])
            files = [p for pattern in ['import/*.d', 'import/sdl/*.d', 'import/bindbc/sdl/*.d', 'src/abagames/util/*.d', 'src/abagames/util/sdl/*.d', 'src/abagames/gr/*.d'] for p in sorted((source/'sources').glob(pattern))]
            run(command+[dcompiler, '-O2', '-frelease', '-fversion=BindSDL_Static', '-fversion=SDL_201', '-fversion=SDL_Mixer_202',
                         '-I'+work+'/sources/import', '-I'+work+'/sources/src', '-static-libphobos', '-o', work+'/Gunroar',
                         objectfile]+[work+'/'+p.relative_to(source).as_posix() for p in files]+['-lGLU', '-lGL', '-lSDL2_mixer', '-lSDL2'])
            executable = source/'Gunroar'
        elif gid == 'ccleste':
            args = ['make', '-j4']
            if arch == 'arm64':
                args += ['CC=aarch64-linux-gnu-gcc', 'CXX=aarch64-linux-gnu-g++',
                         'CFLAGS=-Wall -O2 -I/usr/include/SDL2 -I/usr/include/aarch64-linux-gnu']
            run(command+args)
            executable = source/'ccleste'
        else:
            builddir = f'/workspace/build/games-build-{arch}/{gid}'
            run(command+['cmake', '-S', '.', '-B', builddir, '-G', 'Ninja',
                         '-DCMAKE_BUILD_TYPE=Release']+(['-DFT_OUTPUT_DIR='+builddir,'-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=TRUE'] if gid=='pinball' else [] )+([] if gid == 'opengw' else ['-DUSE_SDL2=ON'])+toolchain)
            run(command+['cmake', '--build', builddir, '--parallel', '4'])
            executable = ROOT/f'build/games-build-{arch}'/gid/{'hcl': 'hcl', 'pinball': 'SpaceCadetPinball', 'opengw': 'opengw'}[gid]
        out = dest/gid
        if out.exists():
            shutil.rmtree(out)
        out.mkdir()
        shutil.copy2(executable, out/('engine' if gid=='pinball' else 'game'))
        private_data=None
        if gid=='pinball':
            private_data=package_pinball_data(out)
            compiler='aarch64-linux-gnu-gcc' if arch=='arm64' else 'gcc'
            run(command+[compiler,'-O2','/workspace/app/games/pinball-launcher.c','-o','/workspace/'+out.relative_to(ROOT).as_posix()+'/game'])
            shutil.copy2(ROOT/'app/games/patches/pinball/imgui/LICENSE',out/'LICENSE.imgui')
        if (source/'data').is_dir():
            shutil.copytree(source/'data', out/'data')
        if gid in ['opengw', 'gunroar']:
            for name in ['images', 'sounds']:
                shutil.copytree(source/name, out/name)
            if gid == 'opengw':
                (out/'NOTICE.LodePNG').write_text((source/'lodepng.cpp').read_text().split('#include',1)[0])
            else:
                shutil.copy2(source/'readme_e.txt', out/'LICENSE.game.txt')
                shutil.copy2(source/'sources/import/bindbc/LICENSE_1_0.txt', out/'LICENSE.bindbc.txt')
        for p in source.iterdir():
            if p.is_file() and (p.name.lower().startswith(('license', 'copying')) or p.name == 'gamecontrollerdb.txt'):
                shutil.copy2(p, out/p.name)
        if gid == 'hcl':
            shutil.copy2(source/'src/xBRZ/License.txt', out/'LICENSE.xBRZ')
            notice = (source/'src/xBRZ/xbrz.cpp').read_text().split('#pragma GCC', 1)[0]
            (out/'NOTICE.xBRZ').write_text(notice)
        provenance=game | {'localPatches':patches}
        if gid=='pinball':provenance.update({'userData':private_data,'layoutSha256':hashlib.sha256((ROOT/'app/games/pinball-layout.h').read_bytes()).hexdigest(),'flippersSha256':hashlib.sha256((ROOT/'app/games/pinball-flippers.h').read_bytes()).hexdigest()})
        (out/'SOURCE.json').write_text(json.dumps(provenance, indent=2)+'\n')
        rows.append(catalogue_row(game))
    compiler = 'aarch64-linux-gnu-g++' if arch == 'arm64' else 'g++'
    includes = '/usr/include/aarch64-linux-gnu' if arch == 'arm64' else '/usr/include/x86_64-linux-gnu'
    run(['docker', 'run', '--rm', '--user', f'{os.getuid()}:{os.getgid()}',
         '--mount', f'type=bind,src={ROOT},dst=/workspace', 'thinksmart-games-builder:debian13',
         compiler, '-std=c++17', '-O2', '-I/usr/include/SDL2', '-I'+includes,
         '/workspace/app/games/gamepad.cpp', '-lSDL2', '-o',
         '/workspace/'+(dest/'thinksmart-gamepad').relative_to(ROOT).as_posix()])
    database = json.loads((ROOT/'app/data/games/build-catalogue.json').read_text())['controllerDatabase']
    cache = ROOT/'upstream/games/controller-db'
    cache.mkdir(parents=True, exist_ok=True)
    for name, digest in database['files'].items():
        source = cache/name
        if not source.exists():
            url = 'https://raw.githubusercontent.com/mdqinc/SDL_GameControllerDB/'+database['revision']+'/'+name
            source.write_bytes(urllib.request.urlopen(url, timeout=45).read(4*1024*1024))
        if hashlib.sha256(source.read_bytes()).hexdigest() != digest:
            raise ValueError('Controller database checksum mismatch')
        shutil.copy2(source, dest/('LICENSE.controller-db' if name == 'LICENSE' else name))
    (dest/'catalogue.json').write_text(json.dumps({'version': 1, 'games': rows}, indent=2)+'\n')
    print('Built '+', '.join(g['id'] for g in games)+' → '+str(dest))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config', type=Path, default=private_dir(ROOT)/'games.json')
    parser.add_argument('--arch', choices=['arm64', 'native'], default='arm64')
    parser.add_argument('--list', action='store_true')
    args = parser.parse_args()
    if args.list:
        for game in selection(args.config):
            print(game['id']+': '+game['title']+' — '+game['license'])
    else:
        build(args.config, args.arch)
