#!/usr/bin/env python3
"""Convert scanned DODEVZIP1 text to a ZIP file without extracting it."""
import argparse, base64, io, pathlib, zipfile
p=argparse.ArgumentParser(); p.add_argument('text_file',type=pathlib.Path); p.add_argument('output',type=pathlib.Path); a=p.parse_args()
s=a.text_file.read_text(encoding='utf-8').strip()
if not s.startswith('DODEVZIP1:'): p.error('Not a Packager QR payload')
b=base64.b64decode(s[len('DODEVZIP1:'):],validate=True)
with zipfile.ZipFile(io.BytesIO(b)) as z:
    if z.testzip() is not None: p.error('ZIP checksum failed')
with a.output.open('xb') as f: f.write(b)
