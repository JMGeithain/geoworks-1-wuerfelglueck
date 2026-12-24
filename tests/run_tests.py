"""python3 tests/run_tests.py wuerfel.com wuerfel.map ausgabeordner [Spiele]
Spiele: Anzahl (sonst 8) oder von-bis, z. B. 4-7; die dauern am laengsten.
Prueft Wuerfelglueck in einem 8086-Emulator:
 * Punkte fuer jede Augen-Kombination (und jede zehnte Reihenfolge) in beiden
   Regeln gegen eine zweite Rechnung
 * 32-Bit-Hilfsfunktionen
 * ganze Spiele mit Computergegnern in vielen Fenstergroessen; dabei ist das
   schrittweise gezeichnete Bild immer gleich dem ganz neu gezeichneten
 * Maus, Tasten, Tafel "Neues Spiel", Menues, Bestenliste, Spielstand
Nebenbei: kein Schreiben an falsche Stellen, Tiefe des Stapels."""
import itertools, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emu import *
from PIL import ImageChops
C, M, O = sys.argv[1:4]; os.makedirs(O, exist_ok=True)
TITLE, GAME, OVER = range(3); IDLE, GATHER, SHAKE, POUR, SCORED = range(5); NONE, PT, POV, PBEST, PSET = range(5)
UP, DOWN, RIGHT, LEFT, ENTER, ESC, BACK, TAB = 0xff90, 0xff91, 0xff92, 0xff93, 0xff0d, 0xff1b, 0xff08, 0xff09
low = 0xffff
def new(vw=630, vh=440, files=None, watch=True, seed=1):
    e = Emu(C, M, vw, vh, watch); e.files = files if files is not None else {}; e.slept = seed; e.port = seed*7919+1; e.draw(); assert e.posted == 1; return e
def same(e, what):
    a = e.img.copy(); e.newimg(); e.draw(); d = ImageChops.difference(a, e.img).getbbox()
    if d: a.save(O+'/teil.png'); e.img.save(O+'/voll.png'); raise AssertionError((what, d))
def rest(e, n=400):
    """bis nichts mehr rollt"""
    while e.b('phase') != IDLE and e.b('mode') == GAME: e.tick(); n -= 1; assert n
    e.tick(3)
def player(e, i):
    d = e.rd('game', 29, 12+29*i); return d[:13].split(b'\0')[0].decode('mac_roman'), d[13], list(d[14:29])
def held(e): return e.b('game', 6)
def rolls(e): return e.b('game', 5)
def cur(e): return e.b('game', 4)
def vals(e): return list(e.rd('game', 5, 7))
def pts(rules, cat, d):
    n = [d.count(v) for v in range(7)]; s = sum(d); u = sorted(set(d)); c = sorted(n, reverse=True)
    if cat < 6: return (cat+1)*n[cat+1]
    seq = lambda k: any(all(v+i in u for i in range(k)) for v in range(1, 8-k))
    if cat == 6: return max([2*v for v in range(1,7) if n[v] >= 2], default=0)
    if cat == 7: p = [v for v in range(1,7) if n[v] >= 2]; return 2*sum(p) if len(p) == 2 else 0
    if cat in (8, 9): k = cat-5; g = [v for v in range(1,7) if n[v] >= k]; return 0 if not g else k*g[0] if rules else s
    if cat == 10: return 0 if c[:2] != [3,2] else s if rules else 25
    if cat == 11: return (15 if u == [1,2,3,4,5] else 0) if rules else 30 if seq(4) else 0
    if cat == 12: return (20 if u == [2,3,4,5,6] else 0) if rules else 40 if seq(5) else 0
    if cat == 13: return 50 if c[0] == 5 else 0
    return s
FIELDS = [[c for c in range(15) if c not in (6,7)], list(range(15))]
def total(rules, sc):
    up = sum(v for v in sc[:6] if v != 255); return up+(0 if up < 63 else 50 if rules else 35)+sum(v for v in sc[6:] if v != 255)
# ---- 32-Bit-Hilfen
e = new(); r = random.Random(1)
for i in range(4000):
    a = r.getrandbits(r.choice((8,16,31,32))); b = r.getrandbits(r.choice((4,15,16,20,32))) or 1
    for name, sg in (('__U4M',0),('__U4D',0),('__I4D',1)):
        x, y = a, b
        if sg: x, y = r.choice((1,-1))*(a & 0x7fffffff), r.choice((1,-1))*(b & 0x7fffffff or 1)
        e.run(e.sym[name], False, ax=x&0xffff, dx=x>>16&0xffff, bx=y&0xffff, cx=y>>16&0xffff)
        q = e.g('dx')<<16|e.g('ax'); m = e.g('cx')<<16|e.g('bx')
        if name == '__U4M': assert q == x*y & 0xffffffff, (x,y)
        else: z = abs(x)//abs(y)*(1 if x*y >= 0 else -1); assert q == z & 0xffffffff and m == (x-z*y) & 0xffffffff, (name,x,y,q,m)
# ---- Punkte
buf = e.fn('TestDice')
for d in itertools.product(range(1,7), repeat=5):
    if list(d) != sorted(d) and r.random() < .9: continue
    e.mu.mem_write(CS*16+buf, bytes(d))
    for ru in (0,1):
        for cat in FIELDS[ru]: assert e.fn('TestPoints', ru, cat) == pts(ru, cat, d), (ru, cat, d)
for d, used, want in (((5,5,5,5,2),0,15),((6,6,6,6,6),0,31),((1,2,3,4,6),0,None)):
    e.mu.mem_write(CS*16+buf, bytes(d)); k = e.fn('TestKeep', 0, used, 2); assert want is None or k == want, (d,k)
print('Rechnen, Punkte ok')
# ---- Titel, Klick, wuerfeln, festhalten, eintragen
e = new(); assert e.b('mode') == TITLE and e.b('panel') == PT; e.tick(40); assert e.msgs == [(0x41c2,0x24)]; same(e,'Titel'); e.img.save(O+'/titel.png')
e.click(200, 200); assert e.b('mode') == GAME and e.b('panel') == NONE; e.tick(3); same(e,'Anfang')
bx, by = e.w('btnL')+20, e.w('btnT')+8
e.run(e.vis[0xc3],True,cx=bx,dx=by); e.tick(2); assert rolls(e) == 0; same(e,'Knopf unten'); e.mouse(400,300,0); e.tick(); assert rolls(e) == 0
e.click(bx, by); assert rolls(e) == 1; n = 0
while e.b('phase') != IDLE: e.tick(); n += 1; (n%4 or same(e,('rollt',n))); (n == 60 and e.img.save(O+'/rollt.png'))
e.tick(20); same(e,'liegt'); e.img.save(O+'/spiel.png'); print('ein Wurf: %d Bilder, %.1f s' % (n, n/30))
v = vals(e); e.key('2'); e.tick(15); assert held(e) == 2; same(e,'fest')
dx = e.w('slotL')+e.w('slotW')*3//2; e.click(dx, e.w('trayT')+25); e.tick(15); assert held(e) == 0; same(e,'frei')
for i in range(5): e.key(str(i+1))
e.tick(15); assert held(e) == 31; e.key(' '); assert rolls(e) == 1; e.key('5'); e.key('4'); e.tick(15); e.key(' '); rest(e); e.tick(20); assert vals(e)[:3] == v[:3] and rolls(e) == 2
e.key(' '); rest(e); e.tick(20); e.key(' '); assert rolls(e) == 3; e.key('1'); assert held(e) == 7; e.tick(2); same(e,'dritter')
e.mouse(e.w('shL')+5, e.w('shT')+e.w('rowH')*3+4); assert e.w('hover') == 3; e.tick(); same(e,'Zeile'); e.key(DOWN); assert e.w('hover') == 4; e.key(UP); e.key(UP); assert e.w('hover') == 2
want = pts(0,1,vals(e)); e.key(ENTER); assert player(e,0)[2][1] == want; e.tick(5); same(e,'blinkt')
while cur(e) == 0: e.tick()
assert player(e,0)[2].count(255) == 14 and rolls(e) == 0; print('Zug ok')
# ---- mitten im Zug beenden und fortsetzen
while rolls(e) < 1: e.tick()
while cur(e) == 1: e.tick()
rest(e); e.key(' '); rest(e); e.tick(20); e.key('3'); e.tick(15); st = e.rd('game',128); e.detach(); f = new(700,500,e.files); assert f.rd('game',128) == st and f.b('mode') == GAME and f.b('panel') == NONE
f.tick(10); same(f,'fortgesetzt'); f.click(f.w('shL')+9, f.w('shT')+f.w('rowH')*14+3); f.detach(); g = new(630,440,f.files); assert cur(g) == 1 and rolls(g) == 0; print('Fortsetzen ok')
# ---- Tafel Neues Spiel
for size in ((630,440),(1016,700),(1272,960)):
    e = new(*size); e.key('n'); assert e.b('panel') == PSET; e.tick(3); same(e,'Tafel'); e.img.save(O+'/neu%d.png'%size[0]); assert e.key('s',alt=True) != 0x8000
    e.type('Jörg'); e.key(TAB); e.key(LEFT); e.key(DOWN); e.tick(); same(e,'getippt'); assert e.rd('edit',5,1) == 'Jörg\0'.encode('mac_roman'); e.type('Superlangername'); e.key(RIGHT); e.tick(); same(e,'getippt 2'); e.img.save(O+'/neu%db.png'%size[0])
    z = e.w('sz'); e.click(e.w('pnl')+200*z//2, e.w('pnt')+134*z//2); e.tick(); same(e,'Regeln'); assert e.b('edit') == 1; e.key(ESC); assert e.b('panel') == PT; e.tick(3); same(e,'Esc')
    e.key('N'); e.key(BACK); e.type('X'); assert e.b('edit') == 0; e.click(e.w('pnl')+200*z//2, e.w('pnt')+134*z//2); e.key(DOWN); e.key(RIGHT); e.key(DOWN); e.key(RIGHT); e.key(ENTER)
    assert e.b('mode') == GAME and [player(e,i)[:2] for i in range(2)] == [('Spieler X',1),('Spieler 3',1)] and e.w('rules') == 1 and e.b('game',3) == 2; e.tick(3); same(e,'neu')
    e.menu(0xc20); e.click(e.w('pnl')+200*z//2, e.w('pnt')+160*z//2); assert e.b('panel') == NONE and e.b('mode') == GAME; e.tick(3); same(e,'Abbrechen')
print('Neues Spiel ok')
# ---- Menues
e.menu(0xc21); assert rolls(e) == 1; rest(e); e.menu(0xc22); e.tick(3); assert e.b('panel') == PBEST; same(e,'Beste'); e.key(ESC); assert e.b('panel') == NONE; e.tick(3)
for m, bit in ((0xc10,1),(0xc11,2),(0xc12,4)): o = e.b('opts'); e.menu(m); assert e.b('opts') == o^bit; e.tick(5); same(e,'Hinweis'); e.menu(m); e.tick(70); same(e,'Hinweis weg')
for i in range(5): e.menu(0xc13); e.tick(3); same(e,('Farbe',i)); e.img.save(O+'/farbe%d.png'%e.b('look'))
e.menu(0xc23); k = len(e.msgs); e.tick(2); assert len(e.msgs) == k+1
# Fenster zu und wieder auf
import struct as S
e.mu.mem_write(DS*16+0xAE,b'\0\0'); p = e.posted; e.tick(); assert e.posted == p; e.newimg(); e.draw(); assert e.posted == p+1; e.tick(2); same(e,'wieder da'); print('Menues ok')
# ---- ganze Spiele der Computer
sizes = [(630,440),(1016,700),(1272,960),(790,540),(560,330),(1911,1010),(400,300),(901,600)]; allp = [[],[]]
ga = (sys.argv[4] if len(sys.argv) > 4 else '8').split('-'); games = range(int(ga[0]), int(ga[1])+1) if len(ga) > 1 else range(int(ga[0])); rnd = random.Random(5)
for gno in games:
    vw, vh = sizes[gno%len(sizes)]; ru = gno&1; e = new(vw, vh, seed=gno*31+3); e.key('n'); z = e.w('sz')
    e.wb('edit',ru)
    np = 4 if gno&4 else 2
    for i in range(4): e.wb('edit',2 if i < np else 0,1+14*i+13)
    if gno&2: e.wb('opts', e.b('opts')|4)
    e.key(ENTER); n = 0; fv = None; low_n = 0
    while e.b('mode') == GAME:
        e.tick(); n += 1; assert n < 60000
        if n == 250: low = min(low, e.low); e.unwatch()
        if n%211 == 0 or n < 300 and n%23 == 0: same(e,(gno,n))
        if n in (400, 900): e.vw, e.vh = sizes[rnd.randrange(len(sizes))]; e.newimg(); e.draw(); e.tick(2); same(e,'Groesse')
    e.tick(8); same(e,'Ende'); assert e.b('panel') == POV; e.img.save(O+'/ende%d.png'%gno)
    for i in range(np):
        nme, kind, sc = player(e,i); assert all(sc[c] != 255 for c in FIELDS[ru]); allp[ru].append(total(ru,sc))
    e.tick(150); same(e,'Konfetti weg'); e.click(100,100); assert e.b('mode') == GAME
    print('Spiel %d  %4dx%-4d  %6.0f s Spielzeit  %s' % (gno, vw, vh, n/30, allp[ru][-np:]))
# ---- Bestenliste: ein Mensch gewinnt
e = new(); e.key(ENTER); e.tick(100); e.unwatch()
while e.b('mode') == GAME:
    if cur(e) == 0 and e.b('phase') == IDLE:
        if not rolls(e): e.key(' ')
        else:
            sc = player(e,0)[2]; row = [c for c in range(15) if sc[c] == 255 and c not in (6,7)]; e.key(DOWN); e.key(ENTER)
    e.tick()
e.tick(10); same(e,'aus'); assert int.from_bytes(e.rd('best',2,14),'little') == total(0,player(e,0)[2]); e.key('b'); e.tick(3); same(e,'Beste'); e.img.save(O+'/beste.png')
e.menu(0xc14); e.tick(2); assert e.rd('best',2,14) != b'\0\0'; e.menu(0xc14); e.tick(2); same(e,'geloescht'); assert e.rd('best',2,14) == b'\0\0'
e.key(ESC); e.tick(2); assert e.b('panel') == POV; same(e,'zurueck'); low = min(low,e.low)
print('Mittel der Computer: 13 Felder %.0f, 15 Felder %.0f' % tuple(sum(a)/max(1,len(a)) for a in allp)); print('Stapel: hoechstens %d Bytes' % (0xFF00-low)); print('alles ok')
