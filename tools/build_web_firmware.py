#!/usr/bin/env python3
"""Build complete project releases. Stage only after all variants validate.

Default: private/offline preview; --webflash: update selected working-tree
paths; --webflash --publish: additionally commit and push those paths.
Never opens a serial port. No force-push, implicit pull or partial publishing.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from datetime import datetime
sys.dont_write_bytecode = True
from ipmi_single_layout import (
    FLASH, APP, APP_SIZE as MINI_SIZE, TABLE, SINGLE, SUPPORTED_BOARD,
    LAYOUT, table_bytes, load_build, verify_table,
)

STATS = {
    'stats-n': 'pcstats', 'stats-r': 'pcstats_r', 'stats-c': 'pcstats_c',
    'stats-n-flipped': 'pcstats_flipped', 'stats-r-flipped': 'pcstats_r_flipped',
    'stats-c-flipped': 'pcstats_c_flipped',
}
EMOJI = {'emoji-c': 'jc4827w543c', 'emoji-r': 'jc4827w543r'}
MINI = 'ipmi-' + SUPPORTED_BOARD
KEYS = {'stats': tuple(STATS), 'emoji': tuple(EMOJI), 'mini': (MINI,)}
CAT = {'stats': 'stats', 'emoji': 'emoji', 'mini': 'ipmi'}
RETIRED = ('ipmi-s3-4m', 'ipmi-s3-zero')  # known old published targets only
MINI_FQBN = ('esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,'
             'FlashSize=4M,FlashMode=dio,PartitionScheme=huge_app,PSRAM=enabled')
DISPLAY_LAYOUT = [
    ('nvs', 1, 2, 0x9000, 0x5000, 0),
    ('otadata', 1, 0, 0xe000, 0x2000, 0),
    ('app0', 0, 0x10, APP, 0x300000, 0),
    ('pcstats', 1, 0x40, 0x310000, 0xf0000, 0),
]
DEFAULT_SITE = Path(__file__).resolve().parent.parent
DEFAULT_BASE = DEFAULT_SITE.parent


def run(*cmd, cwd=None):
    cmd = [str(x) for x in cmd]
    print('>', subprocess.list2cmdline(cmd), flush=True)
    subprocess.run(cmd, cwd=cwd, check=True)


def git(site, *args):
    return subprocess.check_output(['git', '-C', str(site), *args],
                                   stderr=subprocess.STDOUT).decode('utf-8', 'replace').strip()


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path, max_bytes=FLASH):
    with Path(path).open('rb') as f:
        b = f.read(max_bytes + 1)
    if not b or len(b) > max_bytes:
        raise ValueError(f'Missing, empty or oversized input: {path}')
    return b


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def version(pattern, path):
    matches = re.findall(pattern, path.read_text(encoding='utf-8-sig'), re.M)
    if len(matches) != 1 or not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?', matches[0]):
        raise ValueError(f'Expected one supported source release version in {path}')
    return matches[0]


def stats_version(root):
    # The display source carries a numeric base in main.cpp; the explicit
    # release file retains the published preview suffix instead of guessing.
    ver = version(r'^\s*([^\s]+)\s*$', root/'web-release.version')
    base = version(r'^// PC Stats Display ([0-9]+\.[0-9]+\.[0-9]+)\s', root/'src/main.cpp')
    if ver.split('-')[0] != base:
        raise ValueError('Update Stats web-release.version to match the source version')
    return ver


def pio_command(override=None):
    if override:
        return [override]
    for name in ('pio', 'platformio'):
        if exe := shutil.which(name):
            return [exe]
    core = Path(os.environ.get('PLATFORMIO_CORE_DIR', Path.home()/'.platformio'))
    for exe in (core/'penv/Scripts/platformio.exe', core/'penv/bin/platformio'):
        if exe.is_file():
            return [str(exe)]
    return [sys.executable, '-m', 'platformio']


def image_length(data, application=True, maximum=FLASH, exact=True):
    """Validate full ESP32-S3 image segments, XOR, appended SHA and bounds."""
    if not (4096 if application else 256) <= len(data) <= maximum or data[0] != 0xe9 or data[12:14] != b'\x09\0':
        raise ValueError('Expected ESP32-S3 image within flash bounds')
    if application and data[32:36] != b'\x32\x54\xcd\xab':
        raise ValueError('Expected ESP-IDF application descriptor')
    if not 1 <= data[1] <= 16 or data[23] not in (0, 1):
        raise ValueError('Invalid ESP image header')
    offset, checksum = 24, 0xef
    for _ in range(data[1]):
        if offset + 8 > len(data):
            raise ValueError('Truncated ESP segment header')
        _, length = struct.unpack_from('<II', data, offset)
        offset += 8
        if length % 4 or offset + length > len(data):
            raise ValueError('Truncated or unaligned ESP segment')
        for byte in data[offset:offset+length]:
            checksum ^= byte
        offset += length
    end = (offset+16)//16*16
    if end > len(data) or data[end-1] != checksum:
        raise ValueError('Invalid ESP image checksum')
    if data[23]:
        if data[end:end+32] != hashlib.sha256(data[:end]).digest():
            raise ValueError('Invalid ESP image SHA256')
        end += 32
    if exact and end != len(data):
        raise ValueError('Unexpected ESP image trailing bytes')
    return end


def partition_entries(data):
    if not 32 <= len(data) <= 0x1000 or len(data) % 32:
        raise ValueError('Invalid partition table length')
    entries = []
    for i in range(0, len(data), 32):
        e = data[i:i+32]
        if e[:2] == b'\xeb\xeb':
            if e[2:16] != b'\xff'*14 or e[16:] != hashlib.md5(data[:i]).digest() or any(x != 255 for x in data[i+32:]):
                raise ValueError('Bad partition-table MD5 or padding')
            return entries
        if e[:2] != b'\xaa\x50':
            raise ValueError('Invalid partition record')
        typ, sub, off, size, label, flags = struct.unpack_from('<BBII16sI', e, 2)
        if off < 0x9000 or not size or off+size > FLASH or off%0x1000 or size%0x1000:
            raise ValueError('Partition outside supported flash geometry')
        if any(off < o+s and o < off+size for _,_,_,o,s,_ in entries):
            raise ValueError('Overlapping partitions')
        entries.append((label.rstrip(b'\0').decode('ascii'),typ,sub,off,size,flags))
    raise ValueError('Missing partition table MD5')


def validate_display_table(table, project):
    if project == 'stats':
        verify_table(table, DISPLAY_LAYOUT)
    else:
        entries = partition_entries(table)
        # Arduino huge_app layout: one 3 MiB app, NVS/OTA data, SPIFFS
        # and optional coredump. No second app or incompatible stats log.
        if [e[1:] for e in entries if e[1] == 0] not in (
                [(0, 0, APP, 0x300000, 0)], [(0, 0x10, APP, 0x300000, 0)]):
            raise ValueError('EmojiPad requires a single 3 MiB application')
        for expected in (('nvs',1,2,0x9000,0x5000,0), ('otadata',1,0,0xe000,0x2000,0)):
            if expected not in entries:
                raise ValueError('Missing expected EmojiPad NVS/OTA data')
        rest = [e for e in entries if e[1] != 0 and e[0] not in ('nvs','otadata')]
        if rest not in (
            [('spiffs',1,0x82,0x310000,0xf0000,0)],
            [('spiffs',1,0x82,0x310000,0xe0000,0),('coredump',1,3,0x3f0000,0x10000,0)],
        ):
            raise ValueError('Unexpected EmojiPad data partition layout')


def verify_merge(full, app, table, initial=None):
    if len(full) > FLASH or len(full) < APP+len(app):
        raise ValueError('Incorrect merged flash size')
    image_length(app, maximum=MINI_SIZE if initial is None else 0x300000)
    full = full.ljust(FLASH, b'\xff')
    end = image_length(full[:TABLE], application=False, maximum=TABLE, exact=False)
    if full[end:TABLE] != b'\xff'*(TABLE-end):
        raise ValueError('Unexpected bootloader padding')
    if full[TABLE:TABLE+len(table)] != table or full[APP:APP+len(app)] != app:
        raise ValueError('Merged application or partition table mismatch')
    if full[TABLE+len(table):0x9000] != b'\xff'*(0x9000-TABLE-len(table)):
        raise ValueError('Unexpected partition padding')
    if initial is None:
        if full[0x9000:APP] != b'\xff'*(APP-0x9000):
            raise ValueError('Unexpected IPMI data before app')
    elif (full[0x9000:0xe000] != b'\xff'*0x5000 or full[0xe000:APP] != initial):
        raise ValueError('Unexpected NVS/OTA data in merged display image')
    if full[APP+len(app):] != b'\xff'*(FLASH-APP-len(app)):
        raise ValueError('Non-erased data outside the app; possible private settings/logs')
    return full


def capture(args, root, env):
    built = root/'.pio/build'/env/'factory-inputs'
    if not args.package_only:
        # Clean before capture so even a stale build cannot satisfy validation.
        run(*pio_command(args.pio), 'run', '-d', root, '-e', env, '-t', 'clean')
        if built.exists():
            shutil.rmtree(built)
        run(*pio_command(args.pio), 'run', '-d', root, '-e', env, '-t', 'factory_inputs')
    return built


def merge_display(args, root, env, key, project, ver, scratch):
    built = capture(args, root, env)
    boot = read(built/'bootloader.bin', TABLE)
    app = read(built/'firmware.bin', 0x300000)
    table = read(built/'partitions.bin', 0x1000)
    initial = read(built/'boot_app0.bin', 0x2000)
    image_length(boot, application=False, maximum=TABLE)
    image_length(app, maximum=0x300000)
    validate_display_table(table, project)
    if len(initial) != 0x2000:
        raise ValueError('Unexpected OTA initial-data size')
    if project == 'emoji':
        board = 'JC4827W543' + key[-1].upper()
        other = 'JC4827W543' + ('R' if key[-1]=='c' else 'C')
        if (f'EMOJIPAD_BOARD:{board}\0'.encode() not in app or
            f'EMOJIPAD_BOARD:{other}\0'.encode() in app or
            not any((ver+x).encode() in app for x in ('\0','@'))):
            raise ValueError('Incorrect EmojiPad firmware version or physical board')
    output = scratch/(key+'-merged.bin')
    run(sys.executable, '-m', 'esptool', '--chip', 'esp32s3', 'merge-bin',
        '-o', output, '--flash-mode', 'dio', '--flash-size', '4MB',
        '0x0', built/'bootloader.bin', '0x8000', built/'partitions.bin',
        '0xe000', built/'boot_app0.bin', '0x10000', built/'firmware.bin')
    full = verify_merge(read(output), app, table, initial)
    return app, full, built


def mini_version_and_credentials(source):
    config = source/'Config.h'
    ver = version(r'^constexpr char FIRMWARE_VERSION\[\]\s*=\s*"([^"]+)";', config)
    contents = config.read_text(encoding='utf-8-sig')
    for name, default in [('WIFI_SSID','CHANGE_ME'),('WIFI_PASSWORD','CHANGE_ME'),
                          ('WEB_USERNAME','admin'),('WEB_PASSWORD','CHANGE_ME')]:
        values = re.findall(r'^constexpr char '+name+r'\[\]\s*=\s*"([^"]*)";', contents, re.M)
        if values != [default]:
            raise ValueError('Mini IPMI release must use public credential defaults: '+name)
    for name in ('ENABLE_POWER_CONTROL','ENABLE_MATTER_POWER_CONTROL'):
        if not re.search(r'^constexpr bool '+name+r'\s*=\s*false;', contents,re.M):
            raise ValueError('Mini IPMI public release must default to disabled output control')
    return ver


def build_mini(args, source, scratch):
    ver = mini_version_and_credentials(source)
    if args.package_only:
        if not args.mini_build_dir:
            raise ValueError('Offline package-only Mini IPMI requires --mini-build-dir')
        built = args.mini_build_dir.resolve()
    else:
        built = scratch/'mini-build'
        built.mkdir()
        run(args.arduino_cli, 'compile', '--fqbn', MINI_FQBN, '--build-property',
            'upload.maximum_size=4063232', '--build-path', built, source)
    options = json.loads((built/'build.options.json').read_text(encoding='utf-8-sig'))
    fqbn = options.get('fqbn','')
    if not isinstance(fqbn,str) or fqbn.split(':')[:3] != ['esp32','esp32','esp32s3']:
        raise ValueError('Wrong Arduino target')
    required = set(MINI_FQBN.split(':')[-1].split(','))
    if not required.issubset(set(fqbn.split(':')[-1].split(','))):
        raise ValueError('Arduino build must use the exact published 4 MB QSPI PSRAM target')
    app, table, full = load_build(built, ver)
    full = verify_merge(full,app,table)
    return ver, app, full


def stage_pair(firmware, key, ver, app, full):
    dest = firmware/key
    dest.mkdir(parents=True)
    ipmi = key == MINI
    project = key.split('-')[0]
    name = {'stats':'PC Stats Display','emoji':'EmojiPad','ipmi':'PC Mini IPMI'}[project]
    for mode,filename,data,offset in (
        ('full','full.bin',full,0), ('update','app.bin' if ipmi else 'update.bin',app,APP)):
        (dest/filename).write_bytes(data)
        part = dict(path=filename, offset=offset, byteLength=len(data), sha256=sha(data))
        if ipmi:
            part['md5'] = hashlib.md5(data+b'\xff'*((-len(data))%4)).hexdigest()
        manifest = dict(name=name,version=ver,project=project,
                        board=SUPPORTED_BOARD if ipmi else key.split('-',1)[1],
                        mode=mode,new_install_prompt_erase=(mode=='full'),
                        new_install_improv_wait_time=0,
                        builds=[dict(chipFamily='ESP32-S3',parts=[part])])
        if ipmi:
            manifest['layout'] = LAYOUT
        write_json(dest/(mode+'.json'),manifest)
    validate_pair(dest,ver,key)
    print(f'{key}: {ver} app={len(app):,} bytes, full={len(full):,} bytes')


def validate_pair(dest, ver, key):
    expected = {'full.bin','full.json','update.json','app.bin' if key==MINI else 'update.bin'}
    if set(p.name for p in dest.iterdir()) != expected:
        raise ValueError(f'Incomplete or unexpected release files: {key}')
    for mode in ('full','update'):
        m = json.loads((dest/(mode+'.json')).read_text(encoding='utf-8'))
        p = m['builds'][0]['parts'][0]
        expected_file = 'full.bin' if mode=='full' else ('app.bin' if key==MINI else 'update.bin')
        if (m['version']!=ver or m['mode']!=mode or m['builds'][0]['chipFamily']!='ESP32-S3'
            or p['path']!=expected_file or p['offset']!=(0 if mode=='full' else APP)):
            raise ValueError('Manifest mismatch')
        data = read(dest/expected_file)
        if p['byteLength']!=len(data) or p['sha256']!=sha(data):
            raise ValueError('Manifest SHA256/length mismatch')
        if key==MINI and (m.get('layout')!=LAYOUT or m.get('board')!=SUPPORTED_BOARD or
                          p.get('md5')!=hashlib.md5(data+b'\xff'*((-len(data))%4)).hexdigest()):
            raise ValueError('IPMI manifest metadata mismatch')
    full = read(dest/'full.bin')
    app = read(dest/('app.bin' if key==MINI else 'update.bin'))
    if len(full)!=FLASH or full[APP:APP+len(app)]!=app:
        raise ValueError('Full and update images disagree')


def expected_keys(projects):
    return [key for proj in projects for key in KEYS[proj]]


def validate_catalog(catalog, projects):
    boards = {'stats':['n','r','c'], 'emoji':['c','r'], 'mini':[SUPPORTED_BOARD]}
    for proj in projects:
        entry = catalog[CAT[proj]]
        if sorted(b['id'] for b in entry['boards']) != sorted(boards[proj]) or bool(entry['flipped'])!=(proj=='stats'):
            raise ValueError('Unsupported catalog board set: '+proj+'; install current flasher overlay first')


def build_release(args, stage, scratch, catalog):
    versions = {}
    for project in args.projects:
        if project == 'mini':
            ver,app,full = build_mini(args,args.mini/'firmware/MiniIPMIMatter',scratch)
            stage_pair(stage/'firmware',MINI,ver,app,full)
        else:
            root = args.stats/'firmware' if project=='stats' else args.emoji/'firmware-source/firmware'
            ver = stats_version(root) if project=='stats' else version(
                r'^#define\s+EMOJIPAD_BASE_VERSION\s+"([^"]+)"\s*$',root/'include/firmware_build.h')
            for key,env in (STATS if project=='stats' else EMOJI).items():
                app,full,built = merge_display(args,root,env,key,project,ver,scratch)
                stage_pair(stage/'firmware',key,ver,app,full)
            # Keep conventional .epfw outputs for the EmojiPad build caller,
            # deriving them from the same successful builds (no second compile).
            if project=='emoji' and args.emoji_packages:
                run(sys.executable,'-B',root.parent/'Build-FirmwarePackage.py','--board','Both','--package-only')
            if project=='emoji' and args.emoji_factory_output:
                run(sys.executable,'-B',root.parent/'Build-FactoryImages.py','--captured','--output',args.emoji_factory_output)
        versions[project] = ver
        catalog[CAT[project]]['version'] = ver
    write_json(stage/'catalog.json',catalog)
    if set(p.name for p in (stage/'firmware').iterdir()) != set(expected_keys(args.projects)):
        raise ValueError('Incomplete project variant set')
    for proj,ver in versions.items():
        for key in KEYS[proj]:
            validate_pair(stage/'firmware'/key,ver,key)
    checks = []
    for path in sorted(stage.rglob('*')):
        if path.is_file():
            checks.append(f'{sha(read(path))}  {path.relative_to(stage).as_posix()}')
    return versions, '\n'.join(checks)+'\n'

def ordinary(p):
    """Refuse link/reparse destinations, including existing ancestors."""
    p = Path(p)
    for part in (p,*p.parents):
        if part.is_symlink() or (part.exists() and
           getattr(part.lstat(),'st_file_attributes',0)&0x400):
            raise ValueError(f'Unsafe symlink/reparse path: {part}')


def target_paths(projects):
    paths = ['catalog.json'] + ['firmware/'+k for k in expected_keys(projects)]
    if 'mini' in projects:
        paths += ['firmware/'+k for k in RETIRED]
    return paths


def repo_state(site, projects, publish=False):
    ordinary(site)
    if Path(git(site,'rev-parse','--show-toplevel')).resolve()!=site:
        raise ValueError('WebRepo must be the root of the ESP32-Web-Flasher Git checkout')
    if git(site,'status','--porcelain','--untracked-files=all'):
        raise ValueError('Web flasher checkout must be clean. Review/commit previous changes first.')
    for rel in target_paths(projects):
        path=site/rel
        ordinary(path)
        # git status normally hides ignored files. Do not overwrite any
        # untracked private backup/other ignored files in an affected path.
        tracked=set(git(site,'ls-files','-z','--',rel).split('\0'))
        if path.is_dir():
            for f in path.rglob('*'):
                ordinary(f)
                if f.is_file() and f.relative_to(site).as_posix() not in tracked:
                    raise ValueError(f'Untracked/ignored file in release target: {f}')
        elif path.exists() and (not path.is_file() or rel not in tracked):
            raise ValueError(f'Unexpected untracked release target: {path}')
    head=git(site,'rev-parse','HEAD')
    if publish:
        if git(site,'symbolic-ref','--short','HEAD')!='main':
            raise ValueError('Automatic publishing requires the main branch')
        allowed=('https://github.com/eddwatts/ESP32-Web-Flasher.git',
                 'https://github.com/eddwatts/ESP32-Web-Flasher',
                 'git@github.com:eddwatts/ESP32-Web-Flasher.git',
                 'ssh://git@github.com/eddwatts/ESP32-Web-Flasher.git')
        fetch_urls=git(site,'remote','get-url','--all','origin').splitlines()
        push_urls=git(site,'remote','get-url','--all','--push','origin').splitlines()
        if (len(fetch_urls)!=1 or len(push_urls)!=1
            or any(x.lower() not in [v.lower() for v in allowed] for x in fetch_urls+push_urls)):
            raise ValueError('Refusing automatic push to an unexpected origin')
        if git(site,'rev-parse','--abbrev-ref','@{u}')!='origin/main':
            raise ValueError('main must track origin/main')
        run('git','-C',site,'fetch','origin','main')
        if git(site,'rev-parse','origin/main')!=head:
            raise ValueError('Web flasher main differs from origin/main. Synchronise it yourself before publishing.')
    return head


def copy_file(source,destination):
    # Recreate bytes inside the actual checkout rather than carrying the
    # temporary directory's Windows ACL into the public repo.
    destination.parent.mkdir(parents=True,exist_ok=True)
    with destination.open('xb') as f:
        f.write(read(source))
    if sha(read(source))!=sha(read(destination)):
        raise ValueError('Release copy verification failed: '+str(destination))


def copy_release(source, dest):
    if source.is_dir():
        dest.mkdir(parents=True)
        for child in source.iterdir():
            if not child.is_file():
                raise ValueError('Unexpected staged nested content')
            copy_file(child,dest/child.name)
    else:
        copy_file(source,dest)


def remove_path(path):
    if path.is_dir():
        shutil.rmtree(path)
    elif path.exists():
        path.unlink()


def install_stage(site, stage, projects, versions):
    """Rollback ordinary filesystem failures; leave backup on rollback failure."""
    backup=Path(tempfile.mkdtemp(prefix='webflash-rollback-',dir=site.parent))
    old=[]; new=[]
    try:
        # Move all old paths out before replacing; catalog must be written last.
        paths=target_paths(projects)
        for rel in paths:
            path=site/rel
            if path.exists():
                saved=backup/rel
                saved.parent.mkdir(parents=True,exist_ok=True)
                os.replace(path,saved)
                old.append(rel)
        for rel in [p for p in paths if p!='catalog.json']+['catalog.json']:
            source=stage/rel
            if not source.exists():  # retired folders intentionally removed
                continue
            new.append(rel)
            copy_release(source,site/rel)
        catalog=json.loads((site/'catalog.json').read_text(encoding='utf-8'))
        for proj,ver in versions.items():
            if catalog[CAT[proj]]['version']!=ver:
                raise ValueError('Copied catalog version mismatch')
            for key in KEYS[proj]:
                validate_pair(site/'firmware'/key,ver,key)
    except BaseException:
        try:
            for rel in reversed(new):
                remove_path(site/rel)
            for rel in reversed(old):
                dest=site/rel
                dest.parent.mkdir(parents=True,exist_ok=True)
                os.replace(backup/rel,dest)
        except BaseException as rollback:
            print(f'ROLLBACK FAILED: {rollback}. Restore originals from {backup}. DO NOT COMMIT/PUSH.',file=sys.stderr)
            raise
        else:
            shutil.rmtree(backup)
        raise
    else:
        shutil.rmtree(backup)


def allowed_changes(site, projects, staged=False):
    allowed=target_paths(projects)
    if staged:
        changed=git(site,'diff','--cached','--name-only','-z').split('\0')
    else:
        changed=(git(site,'diff','--name-only','-z').split('\0')+
                 git(site,'ls-files','--others','--exclude-standard','-z').split('\0'))
    for path in filter(None,changed):
        if not any(path==p or path.startswith(p+'/') for p in allowed):
            raise ValueError('Unrelated web checkout change; no automatic publish: '+path)


def verify_git_release(site, projects, committed=False):
    # Reject Git LFS pointers, clean-filter transformations and truncated blobs.
    # Allow normal CRLF conversion of JSON, but insist on exact binary bytes.
    ref='HEAD:' if committed else ':'
    paths=['catalog.json']
    for key in expected_keys(projects):
        paths.extend(f'firmware/{key}/{f}' for f in ('full.bin','full.json','update.json','app.bin' if key==MINI else 'update.bin'))
    for rel in paths:
        blob=subprocess.check_output(['git','-C',str(site),'show',ref+rel])
        local=read(site/rel)
        if rel.endswith('.json'):
            if json.loads(blob)!=json.loads(local):
                raise ValueError('Git manifest/catalog differs from validated file: '+rel)
        elif blob!=local:
            raise ValueError('Git binary differs from validated file (LFS/filter?): '+rel)
    if 'mini' in projects:
        tracked=git(site,'ls-tree','-r','--name-only','HEAD','--',*[f'firmware/{k}' for k in RETIRED]) if committed else git(site,'ls-files','--',*[f'firmware/{k}' for k in RETIRED])
        if tracked:
            raise ValueError('Retired IPMI board still tracked')


def commit_push(site, projects, versions, initial_head):
    if git(site,'rev-parse','HEAD')!=initial_head:
        raise ValueError('Web checkout HEAD changed; no automatic publish')
    if git(site,'diff','--cached','--name-only'):
        raise ValueError('Unexpected staged changes; no automatic publish')
    allowed_changes(site,projects)
    # Only include exact catalog and verified firmware dirs; .bin may be
    # ignored in existing repos. Never add all changes or source folders.
    paths=[rel for rel in target_paths(projects) if (site/rel).exists() or git(site,'ls-files','--',rel)]
    run('git','-C',site,'add','-A','-f','--',*paths)
    allowed_changes(site,projects,staged=True)
    verify_git_release(site,projects)
    if not git(site,'diff','--cached','--name-only'):
        print('No changes to publish.')
        return
    run('git','-C',site,'diff','--cached','--stat')
    run('git','-C',site,'commit','-m','Web firmware: '+', '.join(f'{CAT[p]} {v}' for p,v in versions.items()))
    if git(site,'status','--porcelain','--untracked-files=all'):
        raise ValueError('Unexpected changes after commit; no push')
    if git(site,'rev-parse','HEAD^')!=initial_head:
        raise ValueError('Unexpected commit history; no push')
    for p in git(site,'diff-tree','--no-commit-id','--name-only','-r','HEAD').splitlines():
        if not any(p==rel or p.startswith(rel+'/') for rel in target_paths(projects)):
            raise ValueError('Commit contains unrelated changes; no push')
    verify_git_release(site,projects,committed=True)
    run('git','-C',site,'push','origin','HEAD:refs/heads/main')
    print('Published source commit to origin/main. Check GitHub Pages deployment status separately.')


def offline_preview(site, stage, output, checks):
    # Preserve old build-all behaviour, but only include freshly validated
    # selected binaries; don't copy backups, an existing Git repo or secrets.
    output.mkdir(parents=True,exist_ok=False)
    preview=output/'site-preview'
    preview.mkdir()
    for file in ('index.html','main.js','styles.css','ipmi-usb.mjs','.nojekyll'):
        if (site/file).is_file():
            shutil.copyfile(site/file,preview/file)
    if (site/'vendor').is_dir():
        shutil.copytree(site/'vendor',preview/'vendor')
    shutil.copyfile(stage/'catalog.json',preview/'catalog.json')
    shutil.copytree(stage/'firmware',preview/'firmware')
    (output/'SHA256SUMS.txt').write_text(checks,encoding='ascii')
    print('OFFLINE PREVIEW ONLY:',preview)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--projects',nargs='+',choices=KEYS,default=list(KEYS))
    for arg,folder in [('stats','PC-Stats-Display'),('emoji','EmojiPad'),('mini','PC-Mini-IPMI')]:
        p.add_argument('--'+arg,type=Path,default=DEFAULT_BASE/folder)
    p.add_argument('--flasher',type=Path,default=DEFAULT_SITE)
    p.add_argument('--output',type=Path)
    p.add_argument('--pio')
    p.add_argument('--arduino-cli',default='arduino-cli')
    p.add_argument('--package-only',action='store_true',help='Offline only: use existing factory-inputs and explicit Mini Arduino build')
    p.add_argument('--mini-build-dir',type=Path)
    p.add_argument('--emoji-packages',action='store_true',help='Also emit both normal EmojiPad application packages')
    p.add_argument('--emoji-factory-output',type=Path,help='Also produce normal factory and app-only packages from fresh captured EmojiPad inputs')
    p.add_argument('--webflash',action='store_true',help='Stage selected projects into actual clean Git checkout')
    p.add_argument('--publish',action='store_true',help='With --webflash, commit only selected release files and push origin/main')
    args=p.parse_args()
    args.projects=list(dict.fromkeys(args.projects))
    if args.publish and not args.webflash:
        p.error('--publish requires --webflash')
    if args.emoji_factory_output and ('emoji' not in args.projects or args.package_only):
        p.error('--emoji-factory-output requires a fresh EmojiPad build')
    if args.package_only and args.webflash:
        p.error('Package-only is offline only. Build fresh before staging/publishing.')
    if args.mini_build_dir and not args.package_only:
        p.error('--mini-build-dir is only for offline package-only.')
    if args.webflash and args.output:
        p.error('--output is for offline preview only.')
    args.stats=args.stats.resolve();args.emoji=args.emoji.resolve();args.mini=args.mini.resolve()
    site=args.flasher.resolve()
    # Refuse staging at a symlink even if resolve() returns another checkout.
    ordinary(args.flasher.absolute())
    output=(args.output or site.parent/('WebFlasher-Build-Preview-'+datetime.now().strftime('%Y%m%d-%H%M%S'))).resolve()
    if not args.webflash and (output.exists() or output==site or site in output.parents):
        raise ValueError('Offline preview output must be a new directory outside the flasher repo')
    lock=None
    try:
        if args.webflash:
            candidate=site.parent/('.'+site.name+'-webflash.lock')
            fd=os.open(candidate,os.O_CREAT|os.O_EXCL|os.O_WRONLY)
            lock=candidate
            os.close(fd)
        # No checkout mutation during compilation or validation.
        head=repo_state(site,args.projects,args.publish) if args.webflash else None
        # Snapshot after obtaining the lock/initial Git state. Don't carry an
        # older catalog into the new commit if another checkout changed it.
        original_catalog=read(site/'catalog.json')
        catalog=json.loads(original_catalog)
        validate_catalog(catalog,args.projects)
        with tempfile.TemporaryDirectory(prefix='webflash-build-') as tmp:
            scratch=Path(tmp)
            stage=scratch/'stage'
            (stage/'firmware').mkdir(parents=True)
            versions,checks=build_release(args,stage,scratch,catalog)
            if args.webflash:
                if (repo_state(site,args.projects,args.publish)!=head or
                    read(site/'catalog.json')!=original_catalog):
                    raise ValueError('Web flasher checkout changed during build. Discarding staged output.')
                install_stage(site,stage,args.projects,versions)
                if args.publish:
                    commit_push(site,args.projects,versions,head)
                else:
                    print('STAGED LOCALLY ONLY. Nothing committed/pushed. Review git status, test on hardware, then commit/push explicitly.')
            else:
                offline_preview(site,stage,output,checks)
    finally:
        if lock is not None:
            lock.unlink(missing_ok=True)


if __name__=='__main__':
    try:
        main()
    except (ValueError,RuntimeError,OSError,KeyError,subprocess.CalledProcessError) as exc:
        sys.exit('BUILD/STAGE/PUBLISH STOPPED; check local state and do not publish incomplete binaries: '+str(exc))
