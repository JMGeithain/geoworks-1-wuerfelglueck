#!/usr/bin/env python3
"""Packt das assemblierte Programm in eine GEO-Datei fuer GeoWorks 1.*.

python3 tools/pack_geo.py programm.com programm.map hilfeordner iconordner ziel.geo

Als Geruest dient tools/geruest.geo: Kopf, Prozessdaten und Oberflaeche von
Kugeldrache 1.0 (mit dem PC/GEOS 1 SDK gebaut), ohne dessen Code und Bilder.
Dieses Skript tauscht Code, Menues, Hilfe, Symbole und Namen aus und schreibt
die Verschiebetabellen neu. Das Programm kommt als COM-Datei vom Linker wlink:
Code und Daten in einem Segment ab Adresse 0. Es braucht nur Python; das SDK ist nicht noetig.

Aufbau einer GEO-Datei (1.x): Kopf mit Namen und Token, Import- und
Exporttabelle, dann je Ressource Groesse (Wort), Lage (Doppelwort), Laenge der
Verschiebetabelle (Wort) und Flags (Wort), danach die Ressourcen selbst,
auf 16 Bytes aufgefuellt und von ihrer Verschiebetabelle gefolgt."""
import re, struct, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
TITLE = 'Würfelglück'
LONG, NAME, TOKEN = TITLE.encode('mac_roman'), b'wuerfel ', b'WUGL'
SAME = 0x4000                                   # Verweis im selben Block

def load(path):
    d = Path(path).read_bytes(); n, imp, exp = struct.unpack_from('<3H', d, 0xd0); p = 0x120+14*imp+4*exp; head = d[:p]
    sz = struct.unpack_from('<%dH'%n, d, p); p += 2*n
    of = struct.unpack_from('<%dI'%n, d, p); p += 4*n
    rl = struct.unpack_from('<%dH'%n, d, p); p += 2*n
    fl = struct.unpack_from('<%dH'%n, d, p)
    return head, [[d[of[i]:of[i]+sz[i]], d[of[i]+(sz[i]+15&~15):of[i]+(sz[i]+15&~15)+rl[i]], fl[i]] for i in range(n)]
def save(path, head, res):
    n = len(res); head = bytearray(head); struct.pack_into('<H', head, 0xd0, n); struct.pack_into('<H', head, 0x118, n)
    pos = len(head)+10*n; body = b''; of = []
    for data, rel, _ in res:
        of.append(pos+len(body)); body += data+b'\0'*(-len(data)%16)+rel
    t = struct.pack('<%dH'%n, *(len(r[0]) for r in res))+struct.pack('<%dI'%n, *of)+struct.pack('<%dH'%n, *(len(r[1]) for r in res))+struct.pack('<%dH'%n, *(r[2] for r in res))
    Path(path).write_bytes(bytes(head)+t+body)

def chunks(b):
    """Objektblock -> (Kopf, {Nummer: [Flags, Daten]}); Chunk 0x20 = Flags"""
    n = struct.unpack_from('<H', b, 10)[0]; c = {}
    for i in range(n):
        p = struct.unpack_from('<H', b, 0x20+2*i)[0]
        c[0x20+2*i] = None if p == 0 else b'' if p == 0xffff else b[p:p+struct.unpack_from('<H', b, p-2)[0]-2]
    fl = c.pop(0x20); return b[:0x20], {k: None if v is None else [fl[(k-0x20)//2], v] for k, v in c.items()}
def block(head, c):
    """Chunktabelle und Chunks neu schreiben (je Chunk Laengenwort, auf 4 Bytes)"""
    n = len(c)+1; fl = bytes([0]+[c[k][0] if c[k] else 0 for k in sorted(c)])
    out = bytearray(head+b'\0'*(2*n)); out += b'\0'*(-len(out)%4 and 4-len(out)%4)
    def put(k, v):
        if v == b'': struct.pack_into('<H', out, k, 0xffff); return
        while len(out)%4: out.append(0)
        struct.pack_into('<H', out, k, len(out)+2); out.extend(struct.pack('<H', len(v)+2)+v)
    put(0x20, fl)
    for k in sorted(c):
        if c[k]: put(k, c[k][1])
    while len(out)%4: out.append(0)
    struct.pack_into('<H', out, 8, len(out)); struct.pack_into('<H', out, 10, n)
    out += b'\0'*(-len(out)%16); struct.pack_into('<H', out, 0x14, len(out)); return bytes(out)
def text(s): return s.encode('mac_roman')
def mon(s, m=0xff): return struct.pack('<HHBB', 1, 0, 0, m)+text(s)+b'\0'

def main(binf, mapf, helpd, icond, out):
    # ---- Programm: COM-Datei, dahinter Nullen fuer die Variablen (_BSS)
    size = int(re.search(r'Memory size:\s+([0-9a-f]+)', Path(mapf).read_text())[1], 16)
    code = Path(binf).read_bytes(); assert len(code) <= size; code = code.ljust(size, b'\0')
    def words(mark, n):                         # Tabelle nach einer Kennung: Anzahl, je n Worte
        assert code.count(mark) == 1, mark; p = code.index(mark)+len(mark); k = struct.unpack_from('<H', code, p)[0]
        return [struct.unpack_from('<%dH'%n, code, p+2+2*n*i) for i in range(k)]
    rels = [r for r, in words(b'GEORELOC', 1)]; mets = words(b'GEOMETHO', 2); nm = len(mets)
    head, res = load(HERE/'geruest.geo')
    # ---- Kopf: Langname, Token, Name
    head = bytearray(head); head[0x20:0x44] = LONG.ljust(0x24, b'\0'); head[0x14:0x18] = head[0x100:0x104] = TOKEN; head[0xf4:0xfc] = NAME
    # ---- Code und seine Kernelaufrufe
    assert len(code) < 0xfff0, 'Programm zu gross: %d'%len(code)
    for r in rels: assert code[r-1] == 0x9a, hex(r)
    res[2][0] = code; res[2][1] = b''.join(struct.pack('<BBH', 0, 0, r) for r in sorted(rels))
    # ---- Methodentabellen des Prozesses (0x46) und des Vis-Objekts (0x100)
    dg = bytearray(res[1][0]); assert dg[0x46] == nm
    assert list(struct.unpack_from('<%dH'%nm, dg, 0x52)) == [m for m, _ in mets], 'Methoden passen nicht zum Geruest'
    for i, (_, h) in enumerate(mets): struct.pack_into('<H', dg, 0x52+2*nm+4*i, h)
    # Vis-Objekt: Anzahl bei 0x106, ab 0x112 die Nachrichten, dann je ein
    # Fernzeiger; seine Segmentworte stehen in der Verschiebetabelle (22h)
    vis = words(b'G1VISCLS', 1); vn = len(vis); p = code.index(b'G1VISCLS')+10
    t = struct.unpack_from('<%dH'%(2*vn), code, p); dg = dg[:0x112]
    struct.pack_into('<H', dg, 0x106, vn); dg += struct.pack('<%dH'%vn, *t[:vn])
    rel = [res[1][1][i:i+4] for i in range(0, len(res[1][1]), 4)]; rel = [r for r in rel if struct.unpack('<H', r[2:])[0] < 0x112]
    for h in t[vn:]: dg += struct.pack('<HH', h, 2); rel.append(struct.pack('<BBH', 0x22, 0, len(dg)-2))
    dg += b'\0'*(-len(dg)%16); struct.pack_into('<H', dg, 0x14, len(dg)); res[1][1] = b''.join(rel)
    res[1][0] = bytes(dg)
    # ---- Oberflaeche
    hd, c = chunks(res[3][0])
    assert block(hd, c) == res[3][0], 'Geruest laesst sich nicht unveraendert zurueckschreiben'
    def w(k, off, v): b = bytearray(c[k][1]); struct.pack_into('<H', b, off, v); c[k][1] = bytes(b)
    c[0x26][1] = mon(TITLE)
    # Menues: vorhandene Punkte umbenennen, je einen fuenften bzw. vierten
    # dazu (Kopie seines Vorgaengers). Verweis auf den Nachbarn: +12, Text: +20,
    # Nachricht: +32.
    for k, s in ((0x2c,'Spiel'),(0x32,'Neues Spiel (N)'),(0x36,'Würfeln (Leertaste)'),(0x3a,'Bestenliste (B)'),
                 (0x46,'Optionen'),(0x4c,'Töne ein / aus (T)'),(0x50,'Mögliche Punkte ein / aus'),(0x54,'Kurze Animation ein / aus'),
                 (0x58,'Farbe der Würfel wechseln (F)'),(0x7e,'Hilfe zu Würfelglück'),(0xa2,'Info über Würfelglück')): c[k][1] = mon(s, 0)
    c[0xae][1] = mon('Info über Würfelglück')
    for old, new, s, msg in ((0x38,0x3c,'Volle Fenstergröße (V)',0x0c23),(0x56,0x40,'Bestenliste löschen',0x0c14)):
        c[new] = [c[old][0], c[old][1]]; c[new+2] = [2, mon(s, 0)]
        w(new, 20, new+2); w(new, 32, msg); w(old, 12, new)
    for n, k in dict(txt=0x86, crun=0x88, cel=0x8a, prun=0x8c, pel=0x8e).items(): c[k][1] = (Path(helpd)/('help_%s.bin'%n)).read_bytes()
    # Knopfleiste weglassen (mehr Platz fuers Spiel): das Hilfe-Menue zeigt gleich
    # auf die Gruppe des Info-Dialogs. Verweis auf den Nachbarn: ab +12.
    assert struct.unpack_from('<HH', c[0x76][1], 12) == (0x74, SAME)
    w(0x76, 12, 0xaa)
    for k in list(range(0x5c, 0x6c, 2))+[0x72, 0x74]: c[k] = None
    # Ohne den Groessenhinweis oeffnet GeoWorks das Fenster fast bildschirmgross
    w(0x24, 0x18, 0); c[0xbe] = None
    res[3][0] = block(hd, c)
    hd, c = chunks(res[4][0]); app = bytearray(c[0x24][1]); app[30:34] = TOKEN; c[0x24][1] = bytes(app); c[0x26][1] = mon(TITLE); res[4][0] = block(hd, c)
    for r in range(5, 11):                      # Programmsymbole
        hd, c = chunks(res[r][0]); c[0x22][1] = (Path(icond)/('mon_%d.bin'%r)).read_bytes(); res[r][0] = block(hd, c)
    save(out, head, res[:12]); print('%s: %d Bytes, Code %d'%(out, Path(out).stat().st_size, len(code)))
if __name__ == '__main__': main(*sys.argv[1:])
