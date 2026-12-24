#!/usr/bin/env python3
"""Zeichnet die Bilder von Wuerfelglueck (Wuerfelbecher, Krone) in 1facher,
1,5facher und 2facher Groesse und schreibt app/sprites.inc.
Die Wuerfel selbst sind keine Bilder, siehe app/wgwuerf.c.

Format je Bild: Breite, Hoehe, dann je Zeile: Zahl der Laeufe, Laeufe (oberes
Nibble Farbe, unteres Laenge - 1). Farbe 13 = durchsichtig.

Aufruf: python3 tools/make_sprites.py      (braucht numpy und pillow)
Copyright 2026 Johannes Möller, Syhra - Apache License 2.0"""
from pathlib import Path
import math
import numpy as np
from PIL import Image, ImageDraw

EGA = [(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
       (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
# Zeichenfarben: Name, Farbe im 16er-Satz (GEOS-Index), Farbe im RGB-Satz
COLORS = [('T',None,None), ('BLACK',0,(30,16,10)), ('WHITE',15,(255,255,255)), ('YELLOW',14,(255,214,70)),
    ('AMBER',6,(214,140,30)), ('RED',12,(230,50,50)), ('DRED',4,(160,20,30)), ('GREEN',2,(40,146,62)),
    ('BLUE',9,(60,100,230)), ('LGREY',7,(200,200,200)), ('DGREY',8,(110,110,110)), ('INNER',0,(62,26,10)), ('INNER2',4,(110,50,22)),
    ('SEAM',14,(240,190,110))]
NL = 24                                   # Brauntoene des Leders
for k in range(NL): t = k/(NL-1); COLORS.append(('L%d'%k, 0 if t < .1 else 6, (74+150*t, 30+82*t, 10+42*t)))
for k in range(NL): t = k/(NL-1); COLORS.append(('G%d'%k, 6 if t < .45 else 14, (150+105*t, 90+130*t, 10+90*t)))
for i, (n, _, _) in enumerate(COLORS): globals()[n] = i
IDX = np.array([0 if c[1] is None else c[1] for c in COLORS])
OS = 8                                    # so viele Teilpunkte je Bildpunkt
Z = 1.0                                   # Groesse, setzt main()

class C:
    """Zeichenflaeche; alle Masse in Bildpunkten der 1fachen Groesse"""
    def __init__(s, w, h):
        s.w, s.h = math.ceil(w*Z), math.ceil(h*Z); s.F = OS*Z
        s.im = Image.new('L', (s.w*OS, s.h*OS), T); s.d = ImageDraw.Draw(s.im)
    def b(s, b): x0,y0,x1,y1 = [v*s.F for v in b]; return [x0,y0,max(x0,x1-1),max(y0,y1-1)]
    def rect(s, x0,y0,x1,y1,c): s.d.rectangle(s.b((x0,y0,x1,y1)), fill=c)
    def ell(s, x,y,rx,ry,c,o=None,w=1.1):
        if o is not None: s.d.ellipse(s.b((x-rx-w,y-ry-w,x+rx+w,y+ry+w)), fill=o)
        s.d.ellipse(s.b((x-rx,y-ry,x+rx,y+ry)), fill=c)
    def rnd(s, x0,y0,x1,y1,r,c,o=None,w=1.1):
        if o is not None: s.d.rounded_rectangle(s.b((x0-w,y0-w,x1+w,y1+w)), (r+w)*s.F, fill=o)
        s.d.rounded_rectangle(s.b((x0,y0,x1,y1)), r*s.F, fill=c)
    def poly(s, pts, c, o=None, w=1.1):
        if o is not None:
            q = pts + pts[:2]
            for i in range(0, len(pts), 2): s.line(q[i:i+4], 2*w, o)
        s.d.polygon([v*s.F for v in pts], fill=c)
    def line(s, pts, w, c):
        s.d.line([v*s.F for v in pts], fill=c, width=max(1, round(w*s.F)))
        for i in range(0, len(pts), 2): s.ell(pts[i], pts[i+1], w/2, w/2, c)
    def arc(s, x,y,rx,ry,a0,a1,w,c):
        p = []
        for i in range(17):
            a = math.radians(a0+(a1-a0)*i/16); p += [x+rx*math.cos(a), y+ry*math.sin(a)]
        s.line(p, w, c)

    def small16(s, bias=1.3):
        """16 Farben: je Punkt gewinnt die haeufigste Farbe. -1 = durchsichtig"""
        a = np.asarray(s.im); k = np.where(a == T, 16, IDX[a]).reshape(s.h,OS,s.w,OS).transpose(0,2,1,3).reshape(s.h,s.w,OS*OS)
        n = np.stack([(k==c).sum(2) for c in range(17)],2).astype(float); n[:,:,0] *= bias
        k = n.argmax(2); return np.where(k == 16, -1, k)

# ------------------------------------------------------------------ Bilder
def cup(deg):
    """Lederbecher, um deg Grad nach rechts gekippt, Mitte bei 46, 48"""
    c = C(92,96); a = math.radians(deg); ca, sa = math.cos(a), math.sin(a)
    def r(p): return [v for x,y in p for v in (46+x*ca-y*sa, 48+x*sa+y*ca)]
    def oval(y, rx, ry, a0=0, a1=360, n=40): return [(rx*math.cos(math.radians(a0+(a1-a0)*i/n)), y+ry*math.sin(math.radians(a0+(a1-a0)*i/n))) for i in range(n+1)]
    top, bot, w0, w1 = -27, 27, 27, 21
    def wid(y): return w0+(w1-w0)*(y-top)/(bot-top)
    def band(y0, y1, extra, ramp):
        """Ring um den Becher in schmalen Streifen, vom Licht links nach rechts dunkler"""
        n = 44
        for i in range(n):
            u0, u1 = -math.pi/2+math.pi*i/n, -math.pi/2+math.pi*(i+1.3)/n; u = math.sin((u0+u1)/2)
            lum = max(0, min(1, .92-abs(u+.38)**1.5*.72)); p = []
            for y,u_ in ((y0,u0),(y0,u1),(y1,u1),(y1,u0)):
                w = wid(y)+extra; u2 = min(u_, math.pi/2); p.append((w*math.sin(u2), y+w*.3*math.cos(u2)))
            c.d.polygon([v*c.F for v in r(p)], fill=ramp+int(lum*(NL-1)))
    rim = oval(top,w0+1.6,(w0+1.6)*.3)
    # Umriss
    out = oval(top-1,w0+3,(w0+3)*.3+.6,180,360)+oval(bot,w1+2.4,(w1+2.4)*.3+.8,0,180)
    c.poly(r(out),BLACK)
    band(top,bot,0,L0); band(top+7,top+11,.5,G0); band(bot-7,bot-3,.5,G0)
    for i in range(1,15):                   # Naht
        u = -math.pi/2+math.pi*i/15; w = wid(top+15)+.2; q = lambda d: (w*math.sin(u+d), top+15+w*.3*math.cos(u+d))
        c.line(r([q(-.05),q(.05)]),1,SEAM)
    # fuenf Augen als Zierde
    for x,y in ((-7,-2),(7,-2),(0,4),(-7,10),(7,10)):
        yy = y+3; w = wid(yy); u = math.asin(x/w); px, py = r([(x, yy+w*.3*math.cos(u)-1)]); c.ell(px,py,2.2,2.2,YELLOW,G0,.6)
    # Rand und Oeffnung
    c.poly(r(rim),G0+NL-3); c.poly(r(oval(top,w0-1.6,(w0-1.6)*.3)),BLACK); c.poly(r(oval(top+1,w0-2.6,(w0-2.6)*.3-.4)),INNER)
    c.poly(r(oval(top+1,w0-2.6,(w0-2.6)*.3-.4,20,160)),INNER2)
    return c

def crown():
    c = C(30,22)
    c.poly([3,18,1.6,6,8.6,11,15,2,21.4,11,28.4,6,27,18],G0+17,BLACK,1); c.rnd(3,16,27,20,1.2,G0+21,BLACK,1)
    for x,y in ((2.4,5),(15,2.4),(27.6,5)): c.ell(x,y,1.7,1.7,YELLOW,BLACK,.7)
    for x,k in ((8,RED),(15,BLUE),(22,RED)): c.ell(x,18,1.4,1.4,k)
    return c

def sprites():
    S = {}
    # 0 steht, 1 und 2 beim Schuetteln, 3 und 4 beim Ausschuetten
    for i,d in enumerate((0,-15,15,55,98)): S['CUP%d'%i] = cup(d)
    S['CROWN'] = crown(); return S

CLEAR = 13
def packed(pix):
    out = [pix.shape[1], pix.shape[0]]
    for r in np.where(pix < 0, CLEAR, pix):
        runs, x, w = [], 0, len(r)
        while x < w:
            n = 1
            while x+n < w and r[x+n] == r[x] and n < 16: n += 1
            runs.append(int(r[x])<<4 | n-1); x += n
        while runs and runs[-1]>>4 == CLEAR: runs.pop()
        out += [len(runs)]+runs
    return out

def main():
    global Z
    root = Path(__file__).resolve().parent.parent; out = ['; erzeugt von tools/make_sprites.py\n']; tab = []; n = 0; prev = []
    for z in (2,3,4):
        Z = z/2; S = sprites(); tab.append(' dw '+','.join('s%d_%s'%(z,k) for k in S)+'\n')
        for k,c in S.items():
            p = c.small16(); prev.append(p); d = packed(p); n += len(d)
            out.append('s%d_%s:\n'%(z,k)+''.join(' db '+','.join(map(str,d[i:i+24]))+'\n' for i in range(0,len(d),24)))
    out += [' align 2\nglobal _sprTab\n_sprTab:                            ; [Groesse][Bild]\n']+tab
    (root/'app/sprites.inc').write_text(''.join(out)); print('Bilder: %d Bytes'%n)
if __name__ == '__main__': main()
