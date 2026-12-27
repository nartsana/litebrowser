#!/usr/bin/env python3
"""Файл обновления: всё, кроме движка. Запуск: make-update.py "Что нового"  (после build.sh)"""
import glob, hashlib, json, os, struct, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
v = json.load(open('app/manifest.json'))['version']
files = [('LiteBrowser.exe', 'LiteBrowser.exe')] + [(p.replace(os.sep, '/'), p) for d in ('app', 'notes') for p in sorted(glob.glob(d + '/*.*'))] \
      + [(os.path.basename(p), p) for p in sorted(glob.glob('docs/*.txt'))]
out = b'LBU1'
for n, p in files:
    d = open(p, 'rb').read(); out += bytes([len(n)]) + n.encode() + struct.pack('<I', len(d)) + d
os.makedirs('update', exist_ok=True)
for p in glob.glob('update/*.bin'): os.remove(p)
open(f'update/{v}.bin', 'wb').write(out)
# engine: если движок сменился, обновиться можно только полным установщиком
json.dump({'version': v, 'file': f'{v}.bin', 'size': len(out), 'sha256': hashlib.sha256(out).hexdigest(), 'engine': '150.0.7871.289', 'news': sys.argv[1]},
          open('update/update.json', 'w'), ensure_ascii=False, indent=1)
print(v, len(out), len(files), 'files')
