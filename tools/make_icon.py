#!/usr/bin/env python3
"""Programmsymbol von Wuerfelglueck: ein weisser und ein roter Wuerfel.
Zeichnet icon/icon_wuerfel.pcx (64 x 40) und icon_wuerfel48.pcx (48 x 30),
8-Bit-PCX; Index 0 = durchsichtig,
1..16 = GEOS-Farbe + 1. Benutzt die Zeichenfunktionen aus make_sprites.py.
Copyright 2026 Johannes Möller, Syhra - Apache License 2.0"""
from pathlib import Path
import math, struct
import numpy as np
import make_sprites as m

def die(c, x, y, s, deg, top, col, pip):
    """Wuerfel mit Kante s, um deg gedreht: Vorderseite, Oberseite, rechte Seite; x, y = Mitte vorn"""
    a = math.radians(deg); ca, sa = math.cos(a), math.sin(a)
    r = lambda u,v: (x+u*ca-v*sa, y+u*sa+v*ca)
    h = s/2; d = s*.34; f = lambda pts: [w for p in pts for w in r(*p)]
    front = f([(-h,-h),(h,-h),(h,h),(-h,h)]); up = f([(-h,-h),(-h+d,-h-d),(h+d,-h-d),(h,-h)]); side = f([(h,-h),(h+d,-h-d),(h+d,h-d),(h,h)])
    for q in (front,up,side): c.poly(q,col[1],m.BLACK,1 if m.Z == 1 else 1.7)
    c.poly(up,col[0]); c.poly(side,col[2]); c.poly(front,col[1])
    q = h*.52
    for k,(u,v) in enumerate(((-q,-q),(0,-q),(q,-q),(-q,0),(0,0),(q,0),(-q,q),(0,q),(q,q))):
        if {5:0x155,6:0x16d,3:0x111,1:0x10}[top]>>k & 1: c.ell(*r(u,v),*[s*(.105 if m.Z == 1 or s < 20 else .13)]*2,pip)

def rle(row):
    out, i = bytearray(), 0
    while i < len(row):
        n = 1
        while i+n < len(row) and row[i+n] == row[i] and n < 63: n += 1
        out += bytes((0xC0|n, row[i])) if n > 1 or row[i] >= 0xC0 else bytes((row[i],)); i += n
    return out

r = Path(__file__).resolve().parent.parent
pal = bytearray(768)
for i,rgb in enumerate(m.EGA): pal[3*i+3:3*i+6] = bytes(rgb)
for W, H, name in ((64,40,'icon_wuerfel'),(48,30,'icon_wuerfel48')):
    m.Z = H/40; c = m.C(64, 40)
    die(c,45,16,18,14,6,(m.RED,m.RED,m.DRED),m.WHITE); die(c,17,24,21,-12,5,(m.WHITE,m.WHITE,m.LGREY),m.BLACK)
    img = (c.small16(1.1 if m.Z == 1 else 1.5)+1).tolist(); assert (len(img[0]), len(img)) == (W, H)
    hdr = struct.pack('<BBBBHHHHHH',10,5,1,8,0,0,W-1,H-1,72,72)+b'\0'*48+bytes((0,1))+struct.pack('<HH',W,1)+b'\0'*58
    (r/'icon'/(name+'.pcx')).write_bytes(hdr+b''.join(rle(x) for x in img)+b'\x0c'+pal)
