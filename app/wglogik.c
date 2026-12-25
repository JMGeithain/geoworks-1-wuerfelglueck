/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.1 fuer GeoWorks 1.*
 *  DATEI:     wglogik.c  -  Spielablauf und Bewegung
 *
 *  Step() rechnet 1/30 Sekunde weiter. Nichts hier zeichnet: Bewegte
 *  Wuerfel bekommen moved, geaenderte Teile der Leiste ein Bit in
 *  sHudDirty, geaenderte Zeilen des Blocks eins in sRowDirty.
 *
 *  Ein Zug laeuft durch diese Abschnitte (sPhase):
 *      PH_IDLE     der Spieler ist am Zug (oder der Computer ueberlegt)
 *      PH_GATHER   die freien Wuerfel huepfen in den Becher
 *      PH_SHAKE    der Becher wird geschuettelt
 *      PH_POUR     die Wuerfel rollen auf den Tisch
 *      PH_SCORED   ein Feld wurde eingetragen; danach PH_GATHER und der
 *                  naechste Spieler
 *
 ***********************************************************************/

/***********************************************************************
 *              Auskuenfte ueber das Spiel
 ***********************************************************************/

static word
NumFields(word rules)
{
    return (rules == RULES_KLASS) ? 13 : 15;
}

/* Zeilen im Block: Kopf, Felder, Bonus, Summe */
static word
NumRows(word rules)
{
    return NumFields(rules) + 3;
}

static word
BonusOf(word rules)
{
    return (rules == RULES_KLASS) ? 35 : 50;
}

/* Punkte im oberen Teil */
static word
Upper(const Player *p)
{
    word i, sum = 0;
    for (i = F_ONES; i <= F_SIXES; i++) if (p->score[i] != SC_OPEN) sum += p->score[i];
    return sum;
}

static word
Total(const Player *p)
{
    word i, sum = Upper(p);

    if (sum >= BONUS_AT) sum += BonusOf(sGame.rules);
    for (i = F_SIXES + 1; i < NUM_CATS; i++) if (p->score[i] != SC_OPEN) sum += p->score[i];
    return sum;
}

/* Belegte Felder als Bits; was es in diesen Regeln nicht gibt, zaehlt mit */
static word
UsedFields(const Player *p)
{
    word i, used = 0;

    for (i = 0; i < NUM_CATS; i++) if (p->score[i] != SC_OPEN) used |= 1 << i;
    if (sGame.rules == RULES_KLASS) used |= (1 << F_PAIR) | (1 << F_TWOPAIR);
    return used;
}
#define ALL_FIELDS  ((1U << NUM_CATS) - 1)

/* Die wievielte Runde laeuft? In PH_SCORED ist das Feld schon belegt, die
 * Runde aber noch nicht vorbei. */
static word
RoundNow(void)
{
    word i, n = (sPhase == PH_SCORED) ? 0 : 1;
    for (i = 0; i < NUM_CATS; i++) if (sGame.pl[sGame.cur].score[i] != SC_OPEN) n++;
    return (n > NumFields(sGame.rules)) ? NumFields(sGame.rules) : n;
}

/* Ist ein Mensch dran und darf etwas tun? */
static Boolean
HumanTurn(void)
{
    return sMode == M_GAME && sPhase == PH_IDLE && !sPanel &&
           sGame.pl[sGame.cur].kind == PL_HUMAN;
}

static Boolean
CanRoll(void)
{
    return HumanTurn() && sGame.rolls < MAX_ROLLS;
}

/* Text fuer die Leiste. name = NULL: ohne Spielernamen */
static void
SetMsg(const char *name, const char * text, word points, Boolean loud)
{
    sMsgName = name;
    sMsg = text;
    sMsgPts = points;
    sMsgLoud = loud;
    sHudDirty |= HUD_MSG;
}

static void PlacePanel(void);

static void
SetPanel(byte kind)
{
    /* Eine Tafel anderer Groesse stand da: den Tisch darunter erneuern */
    if ((kind == PN_SETUP) != (sPanel == PN_SETUP)) sFull = TRUE;
    sPanel = kind;
    if (sLaidW) PlacePanel();
    sPanelNew = TRUE;
    sHudDirty |= HUD_ALL;
}

/***********************************************************************
 *              Aufteilung nach der Fenstergroesse
 ***********************************************************************/

/* Stelle Nummer spot auf dem Filz (3 nebeneinander, 2 hintereinander);
 * jx, jy = -100 .. 100: wie weit der Wuerfel darin verrutscht liegt */
static void
SpotPos(const Die *d, sword *x, sword *y)
{
    sword l = cupBX + SPR_W(SP_CUP0) + Z(4), r = tW - Z(FRAME + 12);
    sword t = hudH + Z(FRAME + 4), b = trayT - Z(4);
    sword w = (r - l) / 3, h = (b - t) / 2, fx, fy;

    fx = (w - Z(50)) / 2;               /* so viel Spiel ist */
    fy = (h - Z(58)) / 2;
    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    if (fx > Z(40)) fx = Z(40);
    if (fy > Z(40)) fy = Z(40);
    *x = FIX(l + w / 2 + (sword) (d->spot % 3) * w) + (sword) ((sdword) fx * 16 * d->jx / 100);
    *y = FIX(t + h / 2 + (sword) (d->spot / 3) * h + Z(8)) +
         (sword) ((sdword) fy * 16 * d->jy / 100);
}

/* Fach Nummer i in der Mulde */
static void
SlotPos(word i, sword *x, sword *y)
{
    *x = FIX(slotL + (sword) i * slotW + slotW / 2);
    *y = FIX((trayT + barT) / 2 + Z(9));
}

/* Wuerfel ruhig hinlegen: im Fach gerade, auf dem Filz verdreht */
static void
PlaceDie(Die *d)
{
    d->vis = (d->place != D_CUP);
    d->moved = TRUE;
    d->anim = A_NONE;
    d->bright = 0;
    d->half = Z(EDGE) * 8;
    if (d->place == D_TRAY) {
        SlotPos(d->nr, &d->cx, &d->cy);
        RestMatrix(&d->m, d->val, 0);
    } else {
        SpotPos(d, &d->cx, &d->cy);
        RestMatrix(&d->m, d->val, d->yaw);
    }
    d->high = d->half;
}

/* Die Tafel sitzt mitten auf dem Tisch. Links und rechts durch 8 teilbar:
 * der Tisch wird in ganzen Bytes des Bildschirms gezeichnet. */
static void
PlacePanel(void)
{
    sword w = Z(PANEL_W), h = Z(sPanel == PN_SETUP ? SETUP_H : PANEL_H);

    pnl = ((tW - w) / 2) & ~7;
    if (pnl < 0) pnl = 0;
    pnr = (pnl + w) & ~7;
    pnt = (hudH + trayT - h) / 2;
    if (pnt < hudH) pnt = hudH;
    pnb = pnt + h;
}

/***********************************************************************
 *              Layout
 ***********************************************************************
 * ZWECK:       Alles nach der Fenstergroesse W x H einteilen: Massstab,
 *              Block, Tisch, Mulde, Becher, Tafel. Laufende Bewegungen
 *              springen dabei an ihr Ziel.
 * AUFGERUFEN:  TakeSize, NewGame, wenn sich Groesse oder Block aendern
 ***********************************************************************/
static void
Layout(void)
{
    word i, num = sGame.num ? sGame.num : 1;
    word rows = NumRows(sRules);
    sword w;

    sLaidW = W;
    sLaidH = H;
    sz = (W >= 1140 && H >= 660) ? 4 : (W >= 840 && H >= 490) ? 3 : 2;
    hudH = Z(24);

    /* Block rechts: Namen der Felder und je Spieler eine Spalte */
    colW = (W - Z(LABEL_W) - Z(300)) / (sword) num;
    if (colW > Z(68)) colW = Z(68);
    if (colW < Z(40)) colW = Z(40);
    w = Z(LABEL_W) + colW * (sword) num + Z(12);
    tW = (W - w) & ~7;
    shL = tW + Z(6);
    shR = shL + Z(LABEL_W) + colW * (sword) num;
    colL = shL + Z(LABEL_W);
    rowH = (H - Z(12)) / (sword) rows;
    if (rowH > Z(24)) rowH = Z(24);
    shT = (H - rowH * (sword) rows) / 2;
    if (shT > Z(24)) shT = Z(24);

    /* Tisch: unten der Knopf, darueber die Mulde mit fuenf Faechern */
    barT = H - Z(38);
    btnL = Z(10);
    btnR = btnL + Z(116);
    btnT = barT + Z(6);
    btnB = H - Z(6);
    trayT = barT - Z(60);
    slotW = (tW - Z(2 * FRAME + 4)) / NUM_DICE;
    if (slotW > Z(64)) slotW = Z(64);
    slotL = (tW - slotW * NUM_DICE) / 2;

    cupBX = Z(FRAME + 2);
    cupBY = (hudH + trayT) / 2 - Z(46);
    cupX = cupBX;
    cupY = cupBY;

    PlacePanel();

    for (i = 0; i < NUM_BITS; i++) bits[i].on = bits[i].shown = FALSE;
    for (i = 0; i < NUM_DICE; i++) if (sMode != M_TITLE) PlaceDie(&die[i]);
    sFull = TRUE;
}

/***********************************************************************
 *              Bestenliste
***********************************************************************/

/* Ergebnis einordnen. RUECKGABE: TRUE = es steht jetzt ganz oben */
static Boolean
EnterBest(const Player *p)
{
    Best *b = sBest[sGame.rules];
    word  pts = Total(p), i, k;

    for (i = 0; i < NUM_BEST && b[i].points >= pts; i++) ;
    if (i == NUM_BEST) return FALSE;
    for (k = NUM_BEST - 1; k > i; k--) b[k] = b[k - 1];
    strcpy(b[i].name, p->name);
    b[i].points = pts;
    return i == 0;
}

/***********************************************************************
 *              Konfetti
 ***********************************************************************/

static void
Confetti(word count)
{
    Bit *c;

    for (c = bits; c < bits + NUM_BITS && count; c++) {
        if (c->on) continue;
        c->on = TRUE;
        c->col = (byte) Rnd(NUM_BITCOL);
        c->x = FIX(Z(20) + (sword) Rnd(tW - Z(40)));
        c->y = FIX(hudH - (sword) Rnd(H / 3));      /* nach und nach */
        c->vx = Z((sword) Rnd(33) - 16);
        c->vy = Z(24 + Rnd(28));
        c->turn = Rnd(32768U) * 2;
        c->spin = 1800 + Rnd(4000);
        count--;
    }
}

static void
StepConfetti(void)
{
    Bit *c;

    for (c = bits; c < bits + NUM_BITS; c++) {
        if (!c->on) continue;
        c->y += c->vy;
        c->x += c->vx + Z(Sin(c->turn / 2) >> 10);  /* schaukelt */
        c->turn += c->spin;
        if (c->y > FIX(barT)) c->on = FALSE;
    }
}

/***********************************************************************
 *              Bewegung der Wuerfel
 ***********************************************************************/

/* Ganzzahlige Wurzel */
static word
Root(dword v)
{
    dword r = 0, bit = 0x40000000L;

    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else r >>= 1;
        bit >>= 2;
    }
    return (word) r;
}

/* Bewegung von hier nach tx, ty beginnen. wait = Schritte Verzoegerung */
static void
StartAnim(Die *d, byte kind, sword tx, sword ty, word steps, word wait)
{
    sdword dx, dy;
    dword  len;

    d->anim = kind;
    d->t = -(sword) wait;
    d->dur = steps;
    d->sx = d->cx;
    d->sy = d->cy;
    d->ex = tx;
    d->ey = ty;
    d->sh = d->high;

    /* Richtung (Laenge EINS) und Weg fuer das Rollen; y ist auf dem Bild
     * gestaucht, auf dem Tisch also etwas laenger */
    dx = (sdword) tx - d->sx;
    dy = ((sdword) ty - d->sy) * 9 / 8;
    len = Root((dword) (dx * dx + dy * dy));
    if (!len) len = 1;
    d->dx = (sword) (dx * EINS / (sdword) len);
    d->dy = (sword) (dy * EINS / (sdword) len);
    /* Drehung beim Rollen: Weg durch halbe Kante ist der Winkel im
     * Bogenmass; 65536 / 2 Pi = 10430, hier durch 64 geteilt */
    d->roll = (word) (len * 163 / (word) d->half);
}

/* Hoehe beim Ausrollen, 1/16 Punkt der 1fachen Groesse; p = 0 .. 256: faellt aus dem Becher
 * und huepft noch dreimal, jedes Mal niedriger */
static sword
Bounce(word p)
{
    static const word from[5] = { 0, 60, 134, 184, 214 };
    static const word top[4]  = { 0, 340, 130, 40 };
    word i, w, q;

    if (p < 60) return 30 * 16 - (sword) ((dword) p * p * (30 * 16) / 3600);
    for (i = 1; i < 4; i++) {
        if (p >= from[i + 1]) continue;
        w = from[i + 1] - from[i];
        q = p - from[i];
        return (sword) ((dword) top[i] * 4 * q * (w - q) / ((dword) w * w));
    }
    return 0;
}

/***********************************************************************
 *              StepDie
 ***********************************************************************
 * ZWECK:       Einen Wuerfel einen Schritt weiter bewegen.
 * HINWEIS:     Beim Rollen steht das Ende fest: Augenzahl, Platz und
 *              Verdrehung. Gerechnet wird rueckwaerts: Der Wuerfel ist um
 *              genau den Winkel zurueckgedreht, den er auf dem restlichen
 *              Weg noch rollt. So bleibt er immer richtig herum liegen.
 ***********************************************************************/
static void
StepDie(Die *d)
{
    word  p, rest;
    sword e, up;

    if (d->anim == A_NONE) return;
    d->t++;
    if (d->t <= 0) return;
    d->moved = TRUE;
    if (d->anim == A_SPIN) {                    /* Titel: dreht sich */
        RestMatrix(&d->m, d->val, d->yaw + (word) d->t * 420);
        RollMatrix(&d->m, d->dx, d->dy, (word) d->t * 640);
        d->high = RestHeight(&d->m, d->half) + Z(2) * 16;
        if (d->t > 30000) d->t = 1;
        return;
    }
    if ((word) d->t >= d->dur) {                /* angekommen */
        if (d->anim == A_TOCUP) {
            d->place = D_CUP;
            SndSoft(SND_RATTLE0 + Rnd(2));
        }
        PlaceDie(d);
        return;
    }

    p = (word) ((dword) (word) d->t * EINS / d->dur);   /* 0 .. EINS */
    rest = EINS - p;
    switch (d->anim) {
    case A_ROLL:
        d->vis = TRUE;
        /* wird gleichmaessig langsamer: restlicher Weg = rest * rest */
        e = Mul14(rest, rest);
        d->cx = d->ex + Mul14(d->sx - d->ex, e);
        d->cy = d->ey + Mul14(d->sy - d->ey, e);
        RestMatrix(&d->m, d->val, d->yaw + (word) Mul14(e, d->whirl));
        RollMatrix(&d->m, d->dx, d->dy, (word) -(sword) (word) (((dword) d->roll * (word) e) >> 8));
        up = Z(Bounce(p >> 6));
        d->high = RestHeight(&d->m, d->half) + up;
        if (p >= 60 * 64 && !d->hit) {          /* erster Aufschlag */
            d->hit = TRUE;
            SndSoft(SND_CLACK0 + Rnd(2));
        }
        break;
    case A_SLIDE:
    case A_TOCUP:
        /* weich anfahren und bremsen: 3p^2 - 2p^3 */
        e = Mul14(p, p);
        e = e + 2 * Mul14(e, rest);
        d->cx = d->sx + Mul14(d->ex - d->sx, e);
        d->cy = d->sy + Mul14(d->ey - d->sy, e);
        up = Mul14(Mul14(p, rest), Z(16) * 64);         /* Bogen */
        if (d->anim == A_TOCUP) {
            up *= 2;
            RestMatrix(&d->m, d->val, d->yaw + p);
            RollMatrix(&d->m, d->dx, d->dy, p);
            /* landet oben in der Oeffnung, nicht auf dem Tisch */
            d->high = d->half + up + Mul14(CUP_HIGH, e);
        } else {
            /* ins Fach hinein dreht er sich gerade, heraus verdreht */
            RestMatrix(&d->m, d->val, Mul14(d->yaw, d->place == D_TRAY ? EINS - e : e));
            d->high = d->half + up;
        }
        break;
    case A_HOP:                                 /* Jubel: Luftsprung */
        up = Mul14(Mul14(p, rest), Z(26) * 64);
        RestMatrix(&d->m, d->val, d->place == D_TRAY ? 0 : d->yaw);
        if (d->whirl) RollMatrix(&d->m, EINS, 0, p * 4);        /* mit Salto */
        d->high = RestHeight(&d->m, d->half) + up;
        d->bright = 1;
        break;
    }
}

static Boolean
DiceMoving(void)
{
    word i;
    for (i = 0; i < NUM_DICE; i++) if (die[i].anim != A_NONE) return TRUE;
    return FALSE;
}

/* Alle Wuerfel springen nacheinander hoch */
static void
HopAll(Boolean salto)
{
    word i;
    for (i = 0; i < NUM_DICE; i++) {
        StartAnim(&die[i], A_HOP, die[i].cx, die[i].cy, 16, i * 3);
        die[i].whirl = salto;
    }
}

/***********************************************************************
 *              Wuerfeln
 ***********************************************************************/

/* Becher an seine Stelle plus dx, dy, in Haltung spr */
static void
PutCup(byte spr, sword dx, sword dy)
{
    sCupSpr = spr;
    cupX = cupBX + dx;
    cupY = cupBY + dy;
    sCupMoved = TRUE;
}

/* Alle Wuerfel, die nicht im Fach liegen (all: auch die), huepfen in den
 * Becher */
static void
Gather(Boolean all)
{
    word i, n = 0;

    for (i = 0; i < NUM_DICE; i++) {
        if (die[i].place == D_CUP || (die[i].place == D_TRAY && !all)) continue;
        if (die[i].place == D_TRAY) die[i].yaw = 0;     /* lag gerade */
        StartAnim(&die[i], A_TOCUP, FIX(cupBX + Z(46)), FIX(cupBY + Z(77)),
                  (sOpts & OPT_QUICK) ? 9 : 13, n * 2);
        n++;
    }
    sPhase = PH_GATHER;
    sPhaseT = 0;
}

/***********************************************************************
 *              RollDice
 ***********************************************************************
 * ZWECK:       Wuerfeln: Die neuen Augen stehen sofort fest (sGame.val),
 *              zu sehen sind sie erst nach dem Schuetteln.
 * AUFGERUFEN:  Knopf, Becher, Leertaste, Computer
 ***********************************************************************/
static void
RollDice(void)
{
    word i;

    if (sGame.held == ALL_DICE) {
        SetMsg(NULL, StrAlleFest, NO_POINTS, TRUE);
        return;
    }
    sSeed ^= KRandom();                /* wann geklickt wird, ist Zufall */
    for (i = 0; i < NUM_DICE; i++) {
        if (!(sGame.held & (1 << i))) sGame.val[i] = (byte) (Rnd(6) + 1);
    }
    sGame.rolls++;
    ClearPoss();
    Gather(FALSE);
    sNext = NEXT_SHAKE;
    SetHover(0xffff);
    SetMsg(sGame.pl[sGame.cur].name, StrRollt, NO_POINTS, FALSE);
    sHudDirty |= HUD_BUTTON;
}

/* Der Becher kippt: jeder freie Wuerfel bekommt Platz und Weg */
static void
Pour(void)
{
    static byte  perm[NUM_SPOTS];
    static sword x, y;
    word  i, k, n = 0, steps;
    byte  v;
    Die  *d;

    for (i = 0; i < NUM_SPOTS; i++) perm[i] = (byte) i;
    for (i = NUM_SPOTS - 1; i; i--) {           /* Plaetze mischen */
        k = Rnd(i + 1);
        v = perm[i];
        perm[i] = perm[k];
        perm[k] = v;
    }
    for (i = 0; i < NUM_DICE; i++) {
        d = &die[i];
        if (d->place != D_CUP) continue;
        d->place = D_TABLE;
        d->val = sGame.val[i];
        d->spot = perm[n];
        d->jx = (sword) Rnd(201) - 100;
        d->jy = (sword) Rnd(201) - 100;
        d->yaw = (word) ((sword) Rnd(10000) - 5000);    /* bis 27 Grad */
        d->whirl = (sword) Rnd(24000) - 12000;
        d->hit = FALSE;
        d->half = Z(EDGE) * 8;
        SpotPos(d, &x, &y);
        d->cx = FIX(cupBX + Z(72));             /* Oeffnung des Bechers */
        d->cy = FIX(cupBY + Z(70)) + ((sword) Rnd(9) - 4) * Z(16);
        d->high = d->half;
        steps = ((sOpts & OPT_QUICK) ? 22 : 34) + Rnd(8);
        StartAnim(d, A_ROLL, x, y, steps, 3 + n * 2);
        d->vis = FALSE;                         /* noch im Becher */
        n++;
    }
    sPhase = PH_POUR;
    sPhaseT = 0;
}

/***********************************************************************
 *              Nach dem Wurf
 ***********************************************************************/

/* Moegliche Punkte im Block vergessen */
static void
ClearPoss(void)
{
    word i;
    for (i = 0; i < NUM_CATS; i++) sPoss[i] = NO_POINTS;
    sRowDirty = ALL_ROWS;
}

/* ... und fuer den jetzigen Wurf ausrechnen */
static void
FindPoss(void)
{
    static byte n[7];
    word i, used = UsedFields(&sGame.pl[sGame.cur]);

    ClearPoss();
    if (!sGame.rolls) return;
    CountDice(sGame.val, n);
    for (i = 0; i < NUM_CATS; i++) {
        if (!(used & (1 << i))) sPoss[i] = PointsFor(sGame.rules, i, n);
    }
}

/* Der Spieler ist (wieder) am Zug: passende Aufforderung */
static void
AskPlayer(void)
{
    const Player *p = &sGame.pl[sGame.cur];

    sPhase = PH_IDLE;
    sPhaseT = 0;
    sPlan = NO_PLAN;
    SetMsg(p->name, p->kind == PL_COMP ? StrDenkt : !sGame.rolls ? StrDran :
           sGame.rolls < MAX_ROLLS ? StrWaehle : StrWaehle3, NO_POINTS, FALSE);
    sHudDirty |= HUD_BUTTON;
}

/* Alle Wuerfel liegen: moegliche Punkte zeigen, Besonderes feiern */
static void
Landed(void)
{
    static byte n[7];
    const char *cheer = NULL;

    FindPoss();
    AskPlayer();
    CountDice(sGame.val, n);
    if (PointsFor(sGame.rules, F_FIVE, n)) {
        cheer = StrFuenfer;
        Confetti(NUM_BITS);
        HopAll(TRUE);
        Snd(SND_FIVE);
    } else {
        if (PointsFor(sGame.rules, F_LARGE, n)) cheer = StrGross;
        else if (PointsFor(sGame.rules, F_FULL, n)) cheer = StrFull;
        if (cheer) {
            HopAll(FALSE);
            Snd(SND_NICE);
        }
    }
    if (cheer) SetMsg(sGame.pl[sGame.cur].name, cheer, NO_POINTS, TRUE);
}

/* Wuerfel festlegen oder wieder auf den Tisch nehmen */
static void
ToggleDie(word i)
{
    Die  *d = &die[i];
    word  k, taken = 0;
    static sword x, y;

    if (d->anim != A_NONE && d->anim != A_HOP) return;
    if (d->anim == A_HOP) PlaceDie(d);
    sGame.held ^= 1 << i;
    if (sGame.held & (1 << i)) {
        d->place = D_TRAY;
        SlotPos(i, &x, &y);
        Snd(SND_HOLD);
    } else {
        /* irgendein freier Platz auf dem Filz */
        for (k = 0; k < NUM_DICE; k++) {
            if (k != i && die[k].place == D_TABLE) taken |= 1 << die[k].spot;
        }
        for (k = d->spot; taken & (1 << k); k = (k + 1) % NUM_SPOTS) ;
        d->spot = (byte) k;
        d->place = D_TABLE;
        SpotPos(d, &x, &y);
        Snd(SND_RELEASE);
    }
    StartAnim(d, A_SLIDE, x, y, 9, 0);
}

/***********************************************************************
 *              Eintragen, naechster Spieler, Spielende
 ***********************************************************************/

/* Punkte in das Feld cat des Spielers schreiben, der dran ist */
static void
EnterField(word cat)
{
    Player *p = &sGame.pl[sGame.cur];
    word    before = Upper(p), pts = sPoss[cat];

    p->score[cat] = (byte) pts;
    ClearPoss();
    SetHover(0xffff);
    sFlash = (sOpts & OPT_QUICK) ? 16 : 28;
    sFlashCat = cat;
    sPhase = PH_SCORED;
    sPhaseT = 0;
    sHudDirty |= HUD_BUTTON;
    if (before < BONUS_AT && Upper(p) >= BONUS_AT) {
        SetMsg(p->name, StrBonusDa, BonusOf(sGame.rules), TRUE);
        Confetti(NUM_BITS / 2);
        Snd(SND_NICE);
    } else {
        SetMsg(p->name, catName[cat], pts, FALSE);
        Snd(pts ? SND_SCORE : SND_ZERO);
    }
}

/* Naechster Spieler im Spielstand. RUECKGABE: FALSE = alle Felder voll */
static Boolean
Advance(void)
{
    sGame.rolls = 0;
    sGame.held = 0;
    sGame.cur = (byte) ((sGame.cur + 1) % sGame.num);
    if (UsedFields(&sGame.pl[sGame.cur]) == ALL_FIELDS) {
        sGame.running = FALSE;
        return FALSE;
    }
    return TRUE;
}

static void
GameOver(void)
{
    word i;

    sMode = M_OVER;
    sPhase = PH_IDLE;
    sNewBest = FALSE;
    for (i = 0; i < sGame.num; i++) {
        if (sGame.pl[i].kind == PL_HUMAN && EnterBest(&sGame.pl[i])) sNewBest = TRUE;
    }
    SaveAll();
    SetMsg(NULL, StrEnde, NO_POINTS, FALSE);
    SetPanel(PN_OVER);
    sRowDirty = ALL_ROWS;
    Confetti(NUM_BITS);
    Snd(SND_WIN);
}

/***********************************************************************
 *              NewGame
 ***********************************************************************
 * ZWECK:       Spielblock nach sSetup anlegen und beginnen.
 * AUFGERUFEN:  Titeltafel, Spielende, Dialog "Neues Spiel"
 ***********************************************************************/
static void
NewGame(void)
{
    word i, k;

    memset(&sGame, 0, sizeof(sGame));
    sGame.version = GAME_VERSION;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (sSetup.seat[i].kind == PL_NONE) continue;
        strcpy(sGame.pl[sGame.num].name, sSetup.seat[i].name);
        sGame.pl[sGame.num].kind = sSetup.seat[i].kind;
        for (k = 0; k < NUM_CATS; k++) sGame.pl[sGame.num].score[k] = SC_OPEN;
        sGame.num++;
    }
    sGame.rules = sRules = sSetup.rules;
    sGame.running = TRUE;
    for (i = 0; i < NUM_DICE; i++) {
        sGame.val[i] = (byte) (i + 1);
        die[i].place = D_CUP;
        die[i].val = (byte) (i + 1);
    }
    sMode = M_GAME;
    sPanel = PN_NONE;
    sFlash = 0;
    SetHover(0xffff);
    sCupSpr = 0;
    ClearPoss();
    if (sLaidW) Layout();
    AskPlayer();
    SaveAll();
}

/* Gespeichertes Spiel (LoadAll) fortsetzen. RUECKGABE: FALSE = es gibt keins */
static Boolean
ResumeGame(void)
{
    word i;

    if (sGame.version != GAME_VERSION ||
        !sGame.running || !sGame.num || sGame.num > MAX_PLAYERS ||
        sGame.cur >= sGame.num || sGame.rules > RULES_NORD || sGame.rolls > MAX_ROLLS) {
        sGame.running = FALSE;
        return FALSE;
    }
    sRules = sGame.rules;
    sMode = M_GAME;
    sPanel = PN_NONE;
    for (i = 0; i < NUM_DICE; i++) {
        if (sGame.val[i] < 1 || sGame.val[i] > 6) sGame.val[i] = 1;
        die[i].val = sGame.val[i];
        die[i].spot = (byte) i;
        die[i].yaw = (word) ((sword) Rnd(8000) - 4000);
        die[i].place = !sGame.rolls ? D_CUP : (sGame.held & (1 << i)) ? D_TRAY : D_TABLE;
    }
    FindPoss();
    AskPlayer();
    return TRUE;
}

/* Hinter der Titeltafel drehen sich fuenf Wuerfel in den Faechern */
static void
TitleDice(void)
{
    Die *d;

    for (d = die; d < die + NUM_DICE; d++) {
        d->place = D_TRAY;
        PlaceDie(d);
        d->anim = A_SPIN;
        d->t = d->nr * 40;
        d->dx = Mul14(Cos(d->nr * 13000), EINS);
        d->dy = Mul14(Sin(d->nr * 13000), EINS);
    }
}

/***********************************************************************
 *              Der Computer spielt
 ***********************************************************************/

/* Ein Schritt, waehrend der Computer dran ist und nichts mehr rollt.
 * sPlan = Wuerfel, die liegen bleiben sollen; alle = Feld aussuchen */
static void
ComputerStep(void)
{
    word  i, wait = (sOpts & OPT_QUICK) ? 6 : 14;
    static sword v;

    if (sPhaseT < wait) return;
    sPhaseT = 0;
    if (!sGame.rolls) {
        RollDice();
        return;
    }
    if (sPlan == NO_PLAN) {
        sPlan = ALL_DICE;
        if (sGame.rolls < MAX_ROLLS) {
            sPlan = ChooseKeep(sGame.rules, sGame.val, UsedFields(&sGame.pl[sGame.cur]),
                               MAX_ROLLS - sGame.rolls);
        }
        if (sPlan == ALL_DICE) {        /* fertig: Feld zeigen ... */
            sField = BestField(sGame.rules, sGame.val, UsedFields(&sGame.pl[sGame.cur]), &v);
            SetHover(RowOf(sField));
        }
        return;
    }
    if (sPlan == ALL_DICE) {            /* ... und eintragen */
        EnterField(sField);
        return;
    }
    for (i = 0; i < NUM_DICE; i++) {    /* Wuerfel einzeln umlegen */
        if ((sGame.held ^ sPlan) & (1 << i)) {
            ToggleDie(i);
            sPhaseT = wait / 2;
            return;
        }
    }
    RollDice();
}

/***********************************************************************
 *              Step
 ***********************************************************************
 * ZWECK:       Alles um einen Schritt (1/30 s) weiterrechnen.
 * AUFGERUFEN:  GameTick
 ***********************************************************************/
static void
Step(void)
{
    word i;
    Boolean moving;

    if (sQuiet) sQuiet--;
    if (sNoteT && !--sNoteT) sHudDirty |= HUD_MSG;
    for (i = 0; i < NUM_DICE; i++) StepDie(&die[i]);
    StepConfetti();
    if (sFlash) {
        /* das eingetragene Feld leuchtet, bis die Zeit um ist */
        if (!--sFlash) sRowDirty |= 1L << RowOf(sFlashCat);
    }
    if (sMode != M_GAME) return;
    moving = DiceMoving();
    sPhaseT++;
    switch (sPhase) {
    case PH_IDLE:
        if (sGame.pl[sGame.cur].kind == PL_COMP && !moving && !sPanel) ComputerStep();
        break;

    case PH_GATHER:
        if (moving) break;
        if (sNext == NEXT_SHAKE) {
            sPhase = PH_SHAKE;
            sPhaseT = 0;
        } else {
            for (i = 0; i < NUM_DICE; i++) die[i].place = D_CUP;
            AskPlayer();
            sRowDirty = ALL_ROWS;
        }
        break;

    case PH_SHAKE:              /* der Becher schwingt hin und her */
        i = (sOpts & OPT_QUICK) ? 12 : 26;
        if (sPhaseT < i) {
            PutCup((byte) ((sPhaseT / 3) & 1 ? 1 : 2),
                   Z(Sin(sPhaseT * 10923) >> 11), -Z(6) + Z(Sin(sPhaseT * 16000) >> 12));
            if (sPhaseT % 3 == 1) Snd(SND_RATTLE0 + Rnd(2));
        } else {
            Pour();
            PutCup(3, 0, -Z(4));
        }
        break;

    case PH_POUR:
        if (sPhaseT == 3) PutCup(4, Z(2), Z(2));
        if (sPhaseT == 24) PutCup(3, 0, 0);
        if (sPhaseT == 27) PutCup(0, 0, 0);
        if (!moving && sPhaseT > 27) Landed();
        break;

    case PH_SCORED:
        if (sFlash) break;
        if (Advance()) {
            SaveAll();
            sHudDirty |= HUD_ALL;       /* neue Wuerfe, neue Runde */
            Gather(TRUE);
            sNext = NEXT_PLAYER;
            sRowDirty = ALL_ROWS;
        } else {
            GameOver();
        }
        break;
    }
}

/* Laeuft gerade etwas, oder kann die Uhr stehen bleiben? */
static Boolean
Busy(void)
{
    word i;

    if (sMode == M_TITLE || sNoteT || sFlash || DiceMoving()) return TRUE;
    for (i = 0; i < NUM_BITS; i++) if (bits[i].on || bits[i].shown) return TRUE;
    if (sMode != M_GAME) return FALSE;
    if (sPhase != PH_IDLE) return TRUE;
    return sGame.pl[sGame.cur].kind == PL_COMP && !sPanel;
}

/***********************************************************************
 *              Eingaben, von Maus und Tastatur
 ***********************************************************************/

/* Zeile r des Blocks hervorheben, 0xffff = keine */
static void
SetHover(word r)
{
    if (r == sHover) return;
    if (sHover != 0xffff) sNameDirty |= 1L << sHover;
    if (r != 0xffff) sNameDirty |= 1L << r;
    sRowDirty |= sNameDirty;
    sHover = r;
}

/* Darf der Mensch in dieser Zeile jetzt etwas eintragen? */
static Boolean
RowOpen(word r)
{
    byte what;

    if (r == 0xffff || !HumanTurn() || !sGame.rolls) return FALSE;
    what = rowTab[sRules][r];
    return what < NUM_CATS && sPoss[what] != NO_POINTS;
}

/* Zeile unter dem Zeiger hervorheben, wenn sie waehlbar ist */
static void
HoverAt(sword x, sword y)
{
    word r = (x >= shL && x < shR) ? RowAt(y) : 0xffff;

    if (!HumanTurn()) return;
    SetHover(RowOpen(r) ? r : 0xffff);
}

/* Mit den Pfeiltasten zur naechsten waehlbaren Zeile, dir = 1 oder -1 */
static void
MoveHover(sword dir)
{
    word r = sHover, n = NumRows(sRules), i;

    if (r == 0xffff) r = (dir > 0) ? 0 : n;
    for (i = 0; i < n; i++) {
        r = (r + n + dir) % n;
        if (RowOpen(r)) {
            SetHover(r);
            return;
        }
    }
}

static void
TryRoll(void)
{
    if (CanRoll()) RollDice();
    else if (HumanTurn()) SetMsg(sGame.pl[sGame.cur].name, StrWaehle3, NO_POINTS, TRUE);
}

static void
TryToggle(word i)
{
    if (!HumanTurn() || !sGame.rolls) return;
    if (sGame.rolls == MAX_ROLLS) {
        SetMsg(sGame.pl[sGame.cur].name, StrWaehle3, NO_POINTS, TRUE);
        return;
    }
    ToggleDie(i);
}

/* Die Tafel wegnehmen; vom Titel oder Spielende geht es ins Spiel */
static void
ClosePanel(void)
{
    if (sPanel != PN_TITLE && sPanel != PN_OVER && sMode == M_GAME) {
        SetPanel(PN_NONE);
    } else if (sPanel == PN_BEST || sPanel == PN_SETUP) {     /* zurueck zur Tafel davor */
        SetPanel(sMode == M_TITLE ? PN_TITLE : PN_OVER);
    } else NewGame();
}

/* Klick auf das Spielfeld */
static void
ClickAt(sword x, sword y)
{
    word  i, r;
    const Die *d;
    sword dx, dy;

    if (sPanel == PN_SETUP) {
        SetupClick(x, y);
        return;
    }
    if (sPanel) {
        ClosePanel();
        return;
    }
    if (x >= tW) {
        r = (x >= shL && x < shR) ? RowAt(y) : 0xffff;
        if (RowOpen(r)) EnterField(rowTab[sRules][r]);
        return;
    }
    if (x >= btnL && x < btnR && y >= btnT && y < btnB) {
        if (CanRoll()) {
            sBtnDown = TRUE;
            sHudDirty |= HUD_BUTTON;
        } else TryRoll();
        return;
    }
    for (i = 0; i < NUM_DICE; i++) {
        d = &die[i];
        if (!d->vis) continue;
        dx = x - PIX(d->cx);
        dy = y - PIX(d->cy - Mul14(d->high, SIN_T));
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx < Z(24) && dy < Z(26)) {
            TryToggle(i);
            return;
        }
    }
    if (x >= cupX && x < cupX + SPR_W(SP_CUP0) && y >= cupY && y < cupY + SPR_H(SP_CUP0)) {
        TryRoll();
    }
}

