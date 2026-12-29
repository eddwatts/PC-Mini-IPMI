"""Portable synthetic-byte / local-Git tests. No ESP32 firmware or network."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import build_web_firmware as b


def image(app=True,tag=b''):
    text=((b'\x32\x54\xcd\xab' if app else b'boot')+tag+b'\0'*4096)[:4096]
    h=bytearray(24)
    h[0]=0xe9;h[1]=1;h[12:14]=b'\x09\0';h[23]=1
    blob=bytes(h)+struct.pack('<II',0x3c000020,len(text))+text
    chk=0xef
    for x in text: chk^=x
    blob=blob.ljust((len(blob)+16)//16*16-1,b'\0')+bytes([chk])
    return blob+hashlib.sha256(blob).digest()


def pair(project,tag=b''):
    app=image(tag=tag)
    boot=image(False)
    layout=b.SINGLE if project=='mini' else b.DISPLAY_LAYOUT
    table=b.table_bytes(layout,0xc00)
    initial=None if project=='mini' else b'\0'*0x2000
    full=bytearray(b'\xff'*b.FLASH)
    full[:len(boot)]=boot
    full[b.TABLE:b.TABLE+len(table)]=table
    full[b.APP:b.APP+len(app)]=app
    if initial: full[0xe000:b.APP]=initial
    return app,bytes(full),table,initial


def catalog():
    return {'stats':dict(version='0.6.3-preview.1',boards=[dict(id=x) for x in 'nrc'],flipped=True),
            'emoji':dict(version='10.17.3',boards=[dict(id=x) for x in 'cr'],flipped=False),
            'ipmi':dict(version='0.4.8-matter-preview.7',boards=[dict(id=b.SUPPORTED_BOARD)],flipped=False)}


def setup_git(site):
    site.mkdir()
    b.git(site,'init','-b','main')
    b.git(site,'config','user.email','test@example.invalid')
    b.git(site,'config','user.name','Local test')
    b.write_json(site/'catalog.json',catalog())
    for project in b.KEYS:
        app,full,*_=pair(project)
        for key in b.KEYS[project]:
            b.stage_pair(site/'firmware',key,catalog()[b.CAT[project]]['version'],app,full)
    # Deliberately include a retired board to test targeted removal.
    old=site/'firmware'/b.RETIRED[0]
    old.mkdir()
    (old/'obsolete.bin').write_bytes(b'old')
    b.git(site,'add','-A')
    b.git(site,'commit','-m','Initial synthetic test fixtures')


def make_stage(site, stage, projects, versions):
    c=json.loads((site/'catalog.json').read_text())
    for project in projects:
        app,full,*_=pair(project,versions[project].encode()+b'\0')
        c[b.CAT[project]]['version']=versions[project]
        for key in b.KEYS[project]:
            b.stage_pair(stage/'firmware',key,versions[project],app,full)
    b.write_json(stage/'catalog.json',c)


class TestRelease(unittest.TestCase):
    def test_image_validation(self):
        app,full,table,initial=pair('stats')
        self.assertEqual(b.verify_merge(full,app,table,initial),full)
        b.validate_display_table(table,'stats')
        with self.assertRaises(ValueError):
            b.validate_display_table(table,'emoji')
        data=bytearray(full);data[0x9000]=0
        with self.assertRaises(ValueError):
            b.verify_merge(bytes(data),app,table,initial)
        with self.assertRaises(ValueError):
            b.image_length(app[:-1])
        with self.assertRaises(ValueError):
            b.image_length(app[:40])
        with self.assertRaises(ValueError):
            b.verify_merge(full,app[:-4],table,initial)
        corrupt=bytearray(table);corrupt[12]^=1
        with self.assertRaises(ValueError):
            b.validate_display_table(bytes(corrupt),'stats')

    def test_variant_counts_catalog_and_full_update(self):
        self.assertEqual(len(b.KEYS['stats']),6)
        self.assertEqual(len(b.KEYS['emoji']),2)
        self.assertEqual(len(b.KEYS['mini']),1)
        b.validate_catalog(catalog(),list(b.KEYS))
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)
            app,full,*_=pair('mini')
            b.stage_pair(p,b.MINI,'0.4.8-matter-preview.8',app,full)
            b.validate_pair(p/b.MINI,'0.4.8-matter-preview.8',b.MINI)
            (p/b.MINI/'app.bin').write_bytes(b'broken')
            with self.assertRaises(ValueError):
                b.validate_pair(p/b.MINI,'0.4.8-matter-preview.8',b.MINI)

    def test_stage_rollback_and_selected_commit(self):
        with tempfile.TemporaryDirectory() as td:
            base=Path(td)
            site=base/'site';stage=base/'stage'
            setup_git(site)
            initial=b.repo_state(site,['mini'])
            old_catalog=(site/'catalog.json').read_bytes()
            stats_hash=b.sha((site/'firmware/stats-n/full.bin').read_bytes())
            emoji_hash=b.sha((site/'firmware/emoji-c/full.bin').read_bytes())
            versions={'mini':'0.4.8-matter-preview.8'}
            make_stage(site,stage,['mini'],versions)
            actual=b.copy_release
            def fail_catalog(source,dest):
                if dest.name=='catalog.json': raise OSError('injected copy failure')
                actual(source,dest)
            with patch.object(b,'copy_release',side_effect=fail_catalog):
                with self.assertRaises(OSError):
                    b.install_stage(site,stage,['mini'],versions)
            self.assertEqual(b.git(site,'status','--porcelain'),'')
            self.assertEqual((site/'catalog.json').read_bytes(),old_catalog)
            self.assertTrue((site/'firmware'/b.RETIRED[0]).exists())
            self.assertEqual(b.repo_state(site,['mini']),initial)
            b.install_stage(site,stage,['mini'],versions)
            self.assertEqual(b.sha((site/'firmware/stats-n/full.bin').read_bytes()),stats_hash)
            self.assertEqual(b.sha((site/'firmware/emoji-c/full.bin').read_bytes()),emoji_hash)
            self.assertFalse((site/'firmware'/b.RETIRED[0]).exists())
            self.assertEqual(b.git(site,'diff','--cached','--name-only'),'')
            self.assertEqual(b.git(site,'rev-parse','HEAD'),initial)
            with self.assertRaises(ValueError): b.repo_state(site,['mini'])
            # Actual push to a LOCAL bare Git repo. The production remote URL
            # guard is deliberately bypassed for this isolated function test.
            remote=base/'local-remote.git'
            subprocess.run(['git','init','--bare',str(remote)],check=True,stdout=subprocess.DEVNULL)
            b.git(site,'remote','add','origin',str(remote))
            b.git(site,'push','-u','origin','main')
            b.commit_push(site,['mini'],versions,initial)
            self.assertEqual(b.git(site,'status','--porcelain'),'')
            self.assertEqual(b.git(site,'rev-parse','HEAD'),b.git(remote,'rev-parse','refs/heads/main'))
            self.assertNotEqual(b.git(site,'rev-parse','HEAD'),initial)
            changed=b.git(site,'diff','--name-only',initial,'HEAD')
            self.assertTrue(all(x=='catalog.json' or x.startswith('firmware/ipmi-') for x in changed.splitlines()))

    def test_dirty_and_ignored_guard(self):
        with tempfile.TemporaryDirectory() as td:
            site=Path(td)/'site'
            setup_git(site)
            (site/'unrelated.txt').write_text('must not publish')
            with self.assertRaises(ValueError): b.repo_state(site,['stats'])
            (site/'unrelated.txt').unlink()
            (site/'.gitignore').write_text('secret.tmp\n')
            b.git(site,'add','.gitignore');b.git(site,'commit','-m','ignore test')
            (site/'firmware/stats-n/secret.tmp').write_text('private')
            with self.assertRaises(ValueError): b.repo_state(site,['stats'])

    def test_failed_build_does_not_touch_web_checkout_or_lock(self):
        with tempfile.TemporaryDirectory() as td:
            site=Path(td)/'site';setup_git(site)
            initial=b.git(site,'rev-parse','HEAD')
            argv=['build_web_firmware.py','--projects','stats','--flasher',str(site),'--webflash']
            lock=site.parent/('.'+site.name+'-webflash.lock')
            lock.write_text('another process owns this')
            with patch.object(sys,'argv',argv):
                with self.assertRaises(FileExistsError): b.main()
            self.assertEqual(lock.read_text(),'another process owns this')
            lock.unlink()
            with patch.object(sys,'argv',argv),patch.object(b,'build_release',side_effect=ValueError('injected build failure')):
                with self.assertRaisesRegex(ValueError,'injected build failure'): b.main()
            self.assertFalse(lock.exists())
            self.assertEqual(b.git(site,'status','--porcelain'),'')
            self.assertEqual(b.git(site,'rev-parse','HEAD'),initial)

    def test_ipmi_build_options_and_private_data(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td);source=root/'src';source.mkdir()
            ver='0.4.8-matter-preview.8'
            (source/'Config.h').write_text(
                'constexpr char FIRMWARE_VERSION[] = "'+ver+'";\n'+
                'constexpr char WIFI_SSID[] = "CHANGE_ME";\n'+
                'constexpr char WIFI_PASSWORD[] = "CHANGE_ME";\n'+
                'constexpr char WEB_USERNAME[] = "admin";\n'+
                'constexpr char WEB_PASSWORD[] = "CHANGE_ME";\n'+
                'constexpr bool ENABLE_POWER_CONTROL = false;\n'+
                'constexpr bool ENABLE_MATTER_POWER_CONTROL = false;\n')
            built=root/'build';built.mkdir()
            app,full,table,_=pair('mini',ver.encode()+b'\0')
            (built/'MiniIPMIMatter.ino.bin').write_bytes(app)
            (built/'MiniIPMIMatter.ino.merged.bin').write_bytes(full)
            (built/'MiniIPMIMatter.ino.partitions.bin').write_bytes(table)
            options=built/'build.options.json'
            b.write_json(options,{'fqbn':b.MINI_FQBN})
            from argparse import Namespace
            args=Namespace(package_only=True,mini_build_dir=built)
            self.assertEqual(b.build_mini(args,source,root),(ver,app,full))
            b.write_json(options,{'fqbn':b.MINI_FQBN.replace('PSRAM=enabled','PSRAM=disabled')})
            with self.assertRaises(ValueError): b.build_mini(args,source,root)
            b.write_json(options,{'fqbn':b.MINI_FQBN})
            private=bytearray(full);private[-1]=0
            (built/'MiniIPMIMatter.ino.merged.bin').write_bytes(private)
            with self.assertRaises(ValueError): b.build_mini(args,source,root)
            cfg=source/'Config.h'
            cfg.write_text(cfg.read_text().replace('WIFI_SSID[] = "CHANGE_ME"','WIFI_SSID[] = "example-private"'))
            with self.assertRaisesRegex(ValueError,'public credential defaults'): b.build_mini(args,source,root)

    def test_production_remote_guard(self):
        with tempfile.TemporaryDirectory() as td:
            site=Path(td)/'site';setup_git(site)
            b.git(site,'remote','add','origin',str(Path(td)/'not-the-public-repo'))
            with self.assertRaisesRegex(ValueError,'unexpected origin'):
                b.repo_state(site,['mini'],publish=True)

if __name__=='__main__': unittest.main()
