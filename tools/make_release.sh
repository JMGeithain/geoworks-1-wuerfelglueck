#!/bin/sh
# Paket fuer ein GitHub-Release: sh tools/make_release.sh 1.0
# -> out/Wuerfelglueck-GeoWorks1-1.0.zip mit WUERFEL.GEO, LIESMICH.TXT und
#    LICENSE.TXT (DOS-Zeilenenden) und out/SHA256SUMS.txt
# Verpackt wird die WUERFEL.GEO, die im Ordner liegt; vorher also build.sh.
set -eu
cd "$(dirname "$0")/.."; mkdir -p out
python3 - "$1" <<'PY'
import hashlib, sys, zipfile
from pathlib import Path
v = sys.argv[1]; out = Path('out')/('Wuerfelglueck-GeoWorks1-%s.zip' % v)
assert ('Version '+v) in Path('liesmich.txt').read_text(), 'liesmich.txt nennt eine andere Version'
assert ('Version '+v).encode() in Path('WUERFEL.GEO').read_bytes(), 'WUERFEL.GEO ist eine andere Version'
dos = lambda f: Path(f).read_bytes().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for name, data in (('WUERFEL.GEO', Path('WUERFEL.GEO').read_bytes()), ('LIESMICH.TXT', dos('liesmich.txt')), ('LICENSE.TXT', dos('LICENSE'))):
        z.writestr(zipfile.ZipInfo(name, (2026, 12, 24, 12, 0, 0)), data, zipfile.ZIP_DEFLATED)
sums = ''.join('%s  %s\n' % (hashlib.sha256(p.read_bytes()).hexdigest(), p.name) for p in (Path('WUERFEL.GEO'), out))
Path('out/SHA256SUMS.txt').write_text(sums); print(sums, end='')
PY
