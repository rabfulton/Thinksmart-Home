#!/usr/bin/env python3
"""Build the optional classic MAME core and native SDL player; never fetch ROMs."""
import argparse,hashlib,json,os,shutil,subprocess,tarfile,urllib.request
from pathlib import Path
from local_paths import private_dir
ROOT=Path(__file__).resolve().parents[1]
SYSTEMS={'dariusg','rayforce','uopoko','goldnaxe'}
def run(args,**kwargs):subprocess.run(args,cwd=ROOT,check=True,**kwargs)
def docker(arch,source=None):
    args=['docker','run','--rm','--network','none','--user',f'{os.getuid()}:{os.getgid()}','--mount',f'type=bind,src={ROOT},dst=/workspace']
    if source:args+=['-w','/workspace/'+source.relative_to(ROOT).as_posix()]
    return args+['thinksmart-games-builder:debian13']
def build_engine(arch):
    pin=json.loads((ROOT/'app/data/games/mame.json').read_text());archive=ROOT/'upstream/games/mame2003plus'/(pin['revision']+'.tar.gz');archive.parent.mkdir(parents=True,exist_ok=True)
    if not archive.exists():
        with urllib.request.urlopen(pin['archive'],timeout=120) as r:data=r.read(200*1024*1024+1)
        if len(data)>200*1024*1024 or hashlib.sha256(data).hexdigest()!=pin['sha256']:raise ValueError('Core source checksum/size mismatch')
        archive.write_bytes(data)
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=pin['sha256']:raise ValueError('Cached core source checksum mismatch')
    source=ROOT/f'build/mame2003plus-src-{arch}'/('mame2003-plus-libretro-'+pin['revision'])
    patch=ROOT/'app/games/patches/mame2003-world.patch'
    # Restore just the patched source files for a repeatable incremental build.
    with tarfile.open(archive) as tar:
        if not source.exists():source.parent.mkdir(parents=True,exist_ok=True);tar.extractall(source.parent,filter='data')
        for name in ['src/drivers/cave.c','src/driver.c']:
            original=tar.extractfile(source.name+'/'+name).read();p=source/name
            # Compute the patched result separately, preserving build timestamps.
            import tempfile
            with tempfile.NamedTemporaryFile() as temp:
                temp.write(original);temp.flush()
                section=patch.read_text().split('--- a/'+name+'\n',1)[1].split('--- a/',1)[0]
                delta='--- a/'+name+'\n'+section
                changed=subprocess.run(['patch','--silent','--output=-','--batch',temp.name],input=delta.encode(),capture_output=True,check=True).stdout
            if p.read_bytes()!=changed:p.write_bytes(changed)
    cc='aarch64-linux-gnu-gcc' if arch=='arm64' else 'gcc';cxx='aarch64-linux-gnu-g++' if arch=='arm64' else 'g++';ar='aarch64-linux-gnu-ar' if arch=='arm64' else 'ar'
    run(docker(arch,source)+['make','-j12','platform=unix','CC='+cc,'CXX='+cxx,'AR='+ar])
    out=ROOT/f'build/games-dist-{arch}/mame'
    if out.exists():shutil.rmtree(out)
    out.mkdir(parents=True);shutil.copy2(source/'mame2003_plus_libretro.so',out/'core.so')
    run(docker(arch)+[cxx,'-std=c++17','-O2','-I/usr/include/SDL2','/workspace/app/games/arcade-player.cpp','-lSDL2','-ldl','-o','/workspace/'+out.relative_to(ROOT).as_posix()+'/engine'])
    strip='aarch64-linux-gnu-strip' if arch=='arm64' else 'strip'
    run(docker(arch)+[strip,'/workspace/'+out.relative_to(ROOT).as_posix()+'/engine','/workspace/'+out.relative_to(ROOT).as_posix()+'/core.so'])
    shutil.copy2(source/'LICENSE.md',out/'LICENSE.core.md')
    (out/'SOURCE.json').write_text(json.dumps(pin|{'localPatches':[{'path':str(patch.relative_to(ROOT)),'sha256':hashlib.sha256(patch.read_bytes()).hexdigest()}],'playerLicense':'MIT','playerSha256':hashlib.sha256((ROOT/'app/games/arcade-player.cpp').read_bytes()).hexdigest()},indent=2)+'\n')
    return out

def package_game(game,arch,engine):
    system=game['id']
    if system not in SYSTEMS:raise ValueError('Unsupported curated MAME system')
    rom=private_dir(ROOT)/'roms'/(system+'.zip')
    if not rom.is_file():raise ValueError('Supply your '+system+'.zip in private/roms/')
    runtime='uopokow' if system=='uopoko' else system
    out=ROOT/f'build/games-dist-{arch}'/system
    if out.exists():shutil.rmtree(out)
    (out/'roms').mkdir(parents=True);shutil.copy2(rom,out/'roms'/(runtime+'.zip'))
    # Load and run one frame using the actual built core, with no video/audio.
    audit=ROOT/f'build/mame-audit-{arch}'/system;audit.mkdir(parents=True,exist_ok=True)
    command=(['qemu-aarch64','-L','/usr/aarch64-linux-gnu'] if arch=='arm64' else [])+['/workspace/'+engine.relative_to(ROOT).as_posix()+'/engine','/workspace/'+engine.relative_to(ROOT).as_posix()+'/core.so','/workspace/'+out.relative_to(ROOT).as_posix()+'/roms/'+runtime+'.zip','--bench-frames','1']
    run(docker(arch,audit)+command)
    compiler='aarch64-linux-gnu-gcc' if arch=='arm64' else 'gcc'
    run(docker(arch)+[compiler,'-O2','-DTHINKSMART_MAME_SYSTEM="'+runtime+'"','/workspace/app/games/mame-launcher.c','-o','/workspace/'+out.relative_to(ROOT).as_posix()+'/game'])
    (out/'SOURCE.json').write_text(json.dumps(game|{'runtimeSystem':runtime,'romSha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'engine':'../mame/SOURCE.json'},indent=2)+'\n')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--arch',choices=['native','arm64'],default='arm64');args=p.parse_args();print(build_engine(args.arch))
