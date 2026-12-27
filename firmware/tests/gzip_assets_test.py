#!/usr/bin/env python3
"""Check that every generated gzip array decodes byte-for-byte to editable HTML."""
from pathlib import Path
import gzip
import re
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
subprocess.run([sys.executable,str(root/'tools'/'embed_web_gzip.py'),'--check'],check=True)
for name,symbol in [('Dashboard','DASHBOARD_HTML_GZ'),('SettingsPage','SETTINGS_HTML_GZ'),('SetupPage','SETUP_HTML_GZ')]:
    header=(root/'MiniIPMIMatter'/f'{name}.h').read_text()
    match=re.search(rf'\b{symbol}\[\] PROGMEM\s*=\s*\{{(.*?)\}};',header,re.S)
    assert match,(name,'header declaration not found')
    encoded=bytes(int(b,16) for b in re.findall(r'0x([0-9a-fA-F]{2})',match.group(1)))
    assert encoded[:3]==b'\x1f\x8b\x08'
    decoded=gzip.decompress(encoded)
    expected=(root/'web'/f'{name}.html').read_bytes()
    assert decoded==expected,name
    assert b'<script>' in decoded and b'</script>' in decoded
    print(f'PASS {name}: compressed {len(encoded)} bytes, decompressed {len(decoded)} bytes, exact match')
# Keep HTTP handlers using explicit byte lengths and original guard functions.
ino=(root/'MiniIPMIMatter'/'MiniIPMIMatter.ino').read_text()
network=(root/'MiniIPMIMatter'/'NetworkSetup.h').read_text()
assert 'if(authorised())sendGzipHtml(server,DASHBOARD_HTML_GZ,sizeof(DASHBOARD_HTML_GZ))' in ino
assert 'if(authorised())sendGzipHtml(server,SETTINGS_HTML_GZ,sizeof(SETTINGS_HTML_GZ))' in ino
assert 'if(setupAccessAllowed())sendGzipHtml(server,SETUP_HTML_GZ,sizeof(SETUP_HTML_GZ))' in network
assert 'server.send_P(200,"text/html",' not in ino+network
print('PASS: pages use compressed send with length and retain existing access guards')
