#!/usr/bin/env python3
"""Generate a core manifest from the *packaged* Enhanced SD tree.

Not a compatibility certificate. The launcher source establishes its exact
folder defaults, while actual copied .so files establish binary presence.
The produced JSON has no ROM, BIOS, credentials or user settings.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path

OUTPUT = Path('cubegm/enhanced/core-manifest/v1.json')
CORES = Path('cubegm/cores')
SHA = re.compile(r'^[0-9a-f]{40}$')
TOKEN = re.compile(r'^[A-Za-z0-9][A-Za-z0-9._-]{0,79}$')
ROW = re.compile(r'\{\s*"([^"]+)"\s*,\s*(CORES_PATH\s*"/[^"]+"|[A-Za-z0-9_]+)\s*\}')
MACRO = re.compile(r'^#define\s+([A-Za-z0-9_]+)\s+(CORES_PATH|SDCARD_BASE)\s+"(/[^"]+)"',re.M)


def digest(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as source:
        for chunk in iter(lambda:source.read(1024*1024),b''):
            h.update(chunk)
    return h.hexdigest()


def mappings(source):
    code=Path(source).read_text(encoding='utf-8')
    marker='static const ConsoleMapping console_mappings[] = {'
    if code.count(marker)!=1:
        raise ValueError('Cannot identify one launcher folder mapping table')
    body=code.split(marker,1)[1].split('{NULL, NULL}',1)[0]
    macros={name:(base,relative) for name,base,relative in MACRO.findall(code)}
    out={}
    seen=set()
    for folder,token in ROW.findall(body):
        key=folder.casefold()
        if key in seen:
            continue # C launches first case-insensitive mapping
        seen.add(key)
        core=re.fullmatch(r'CORES_PATH\s*"(/[^"]+)"',token)
        if core:
            root,relative='CORES_PATH',core.group(1)
        else:
            known=macros.get(token)
            if not known:
                out[folder]={'kind':'unresolved','token':token}
                continue
            root,relative=known
        path=Path('cubegm/cores'+relative if root=='CORES_PATH'
                  else relative.lstrip('/'))
        if path.is_absolute() or '..' in path.parts:
            raise ValueError('Unsafe launcher core mapping')
        kind=('libretro' if root=='CORES_PATH' and
              path.name.endswith('_libretro.so') else 'standalone')
        out[folder]={'kind':kind,'path':path.as_posix()}
    if 'FC' not in out or out['FC']['path']!='cubegm/cores/fceumm_libretro.so':
        raise ValueError('Accepted FCEUmm folder mapping changed')
    if 'nes' not in out or out['nes']['path']!='cubegm/cores/quicknes_libretro.so':
        raise ValueError('NES default changed; verify per-ROM RA routing')
    return out


def create(staging, launcher_source, source_revision, firmware_id):
    root=Path(staging).resolve(strict=True)
    if not root.is_dir() or root.is_symlink():
        raise ValueError('Expected a regular release payload directory')
    if not SHA.fullmatch(source_revision) or not TOKEN.fullmatch(firmware_id):
        raise ValueError('Firmware ID or git commit is invalid')
    try:
        src=Path(launcher_source).resolve(strict=True)
    except (OSError,ValueError) as exc:
        raise ValueError('Launcher source unavailable') from exc
    records=mappings(src)
    directory=root/CORES
    if not directory.is_dir() or directory.is_symlink():
        raise ValueError('No packaged Enhanced core directory')
    cores=[]
    seen_fat=set()
    for file in sorted(directory.glob('*_libretro.so')):
        if file.is_symlink() or not file.is_file():
            raise ValueError('Unsafe packaged core path')
        relative=file.relative_to(root).as_posix()
        if file.name=='frogui_libretro.so':
            continue # launcher frontend, not a game-selectable core
        folded=file.name.casefold()
        if folded in seen_fat:
            raise ValueError('Case-insensitive FAT core name collision')
        seen_fat.add(folded)
        cores.append({'basename':file.name,'path':relative,
                      'sha256':digest(file),'selectable':True})
    installed={entry['path'] for entry in cores}
    folders=[]
    unresolved=[]
    for folder,entry in records.items():
        if entry['kind']=='unresolved':
            unresolved.append({'folder':folder,'symbol':entry['token']})
            continue
        path=entry['path']
        if entry['kind']=='libretro':
            folders.append({'physical_folder':folder,'default_core':path,
                            'available':path in installed,
                            'priority':[path], 'selection':'first launcher mapping'})
        else:
            # A standalone mapping may be intentionally absent from the
            # package; presence never grants RA memory access.
            target=root/path
            folders.append({'physical_folder':folder,'standalone':path,
                            'available':target.is_file() and not target.is_symlink(),
                            'priority':[path], 'selection':'first launcher mapping'})
    # Launch by path checks these executables *before* default libretro
    # mapping. Both are conditional on actual binary presence.
    standalone=[]
    for folder_names,relative in (
        (['ps1','psx','PS'],'cubegm/pcsx4all'),
        (['psp','PSP'],'cubegm/ppsspp')):
        path=root/relative
        standalone.append({'physical_folders':folder_names,'path':relative,
                           'available':path.is_file() and not path.is_symlink(),
                           'priority':'standalone when installed, otherwise folder mapping'})
    manifest={
        'schema_version':1,'launcher':'treefrogui-enhanced','firmware_id':firmware_id,
        'source_revision':source_revision,'launcher_source_sha256':digest(src),
        'core_directory':CORES.as_posix(),'cores':cores,
        'folder_defaults':folders,'conditional_standalones':standalone,
        'unresolved_launcher_symbols':unresolved,
        'ra_capabilities':[],
        'capability_policy':'Not certified. Runtime must verify exact core digest, RAM provider and ROM content.',
    }
    target=root/OUTPUT
    if target.is_symlink() or target.parent.is_symlink():
        raise ValueError('Unsafe manifest output')
    target.parent.mkdir(parents=True,exist_ok=True)
    text=json.dumps(manifest,ensure_ascii=False,sort_keys=True,
                    separators=(',',':'),allow_nan=False)+'\n'
    target.write_text(text,encoding='utf-8')
    return manifest


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--staging',type=Path,required=True)
    parser.add_argument('--launcher-source',type=Path,required=True)
    parser.add_argument('--revision',required=True)
    parser.add_argument('--firmware-id',required=True)
    args=parser.parse_args()
    manifest=create(args.staging,args.launcher_source,
                    args.revision,args.firmware_id)
    print('Enhanced core manifest:',len(manifest['cores']),'installed cores,',
          len(manifest['folder_defaults']),'folder mappings')


if __name__=='__main__':
    main()
