/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.0 fuer GeoWorks 1.*
 *  DATEI:     wgbild.c  -  der Tisch und was darauf liegt
 *
 *  Je Bild werden zuerst alle geaenderten Rechtecke gesammelt (Dirty);
 *  sich ueberschneidende werden dabei zusammengefasst. Danach wird jedes
 *  einmal im Speicher zusammengesetzt (Compose, wgmal.c): Filz, Holz,
 *  Schatten, Wuerfel, Becher und Konfetti, und dann gezeigt.
 *
 *  Leiste, Knopf, Spielblock und Tafel zeichnet GEOS direkt (wgblock.c),
 *  vor allem wegen der Schrift.
 *
 ***********************************************************************/

/***********************************************************************
 *              Filz und Holz
 ***********************************************************************/

/* Je ein Farbpaar: Filz und Boden der Mulde, hell und im Schatten */
#define FELT_PAIR       PAIR(C_GREEN, C_GREEN)
#define FELT_SHADOW     PAIR(C_GREEN, C_BLACK)
#define TRAY_PAIR       PAIR(C_BROWN, C_BLACK)
#define TRAY_SHADOW     PAIR(C_BLACK, C_BLACK)

/* Schatten in Zeile y von l bis r; ruft FillPoly auf. d = Anfang der
 * Zeile im Stueck */
static void
ShadowSpan(byte __far *d, sword y, sword l, sword r)
{
    word pair = (y < trayT) ? FELT_SHADOW : TRAY_SHADOW;

    if ((l + y) & 1) pair = (pair >> 8) | (pair << 8);
    FillPair(d + (l - cvL), pair, r - l);
}

/* Holz des Rahmens: Licht, Mitte, Schatten, dunkle Fuge */
#define WD_LIGHT    0
#define WD_MID      1
#define WD_DARK     2
#define WD_GAP      3
static const byte woodCol[4][2] = {
    { C_YELLOW, C_BROWN }, { C_BROWN, C_BROWN },
    { C_BROWN, C_BLACK },  { C_BLACK, C_BLACK }
};

/* Leiste aus Holz mit Licht- und Schattenkante */
static void
Wood(sword l, sword t, sword r, sword b)
{
    sword e = Z(1);

    FillBox(l, t, r, b, PairOf(woodCol[WD_DARK]));
    FillBox(l, t, r - e, b - e, PairOf(woodCol[WD_LIGHT]));
    FillBox(l + e, t + e, r - e, b - e, PairOf(woodCol[WD_MID]));
}

/* Der leere Tisch im Stueck */
static void
PaintTable(void)
{
    sword i, x, w = Z(FRAME);

    FillBox(cvL, cvT, cvR, trayT, FELT_PAIR);
    FillBox(cvL, trayT, cvR, cvB, TRAY_PAIR);
    /* Schattenkante des Rahmens auf dem Filz: Licht von links oben */
    FillBox(w, hudH + w, tW - w, hudH + w + Z(4), FELT_SHADOW);
    FillBox(w, hudH + w, w + Z(4), trayT, FELT_SHADOW);
    /* Rahmen: oben, links, rechts, dann die Mulde unten */
    Wood(0, hudH, tW, hudH + w);
    Wood(0, hudH + w, w, barT);
    Wood(tW - w, hudH + w, tW, barT);
    Wood(w, trayT, tW - w, trayT + Z(5));
    Wood(w, barT - Z(4), tW - w, barT);
    for (i = 0; i <= NUM_DICE; i++) {       /* Stege zwischen den Faechern */
        x = slotL + i * slotW;
        FillBox(x - Z(1), trayT + Z(5), x, barT - Z(4), PairOf(woodCol[WD_LIGHT]));
        FillBox(x, trayT + Z(5), x + Z(1), barT - Z(4), PairOf(woodCol[WD_GAP]));
    }
    FillBox(w, trayT + Z(5), tW - w, trayT + Z(7), PairOf(woodCol[WD_GAP]));
}

/***********************************************************************
 *              Rechtecke der beweglichen Dinge
 ***********************************************************************/

/* Hoch in der Luft wirft ein Wuerfel keinen Schatten mehr */
#define HAS_SHADOW(d)   ((d)->high < FIX(Z(70)))

/* Rechteck, das der Wuerfel samt Schatten hoechstens bedeckt */
static void
DieRect(const Die *d, Box *b)
{
    sword r = d->half / 16 * 7 / 4 + Z(2);
    sword x = PIX(d->cx), y = PIX(d->cy), z = PIX(d->high);

    b->l = x - r;
    b->t = y - Mul14(z, SIN_T) - r;
    if (HAS_SHADOW(d)) {
        b->r = x + r + (z + r) / 2;
        b->b = y + r + z / 4;
    } else {
        b->r = x + r;
        b->b = b->t + 2 * r;
    }
}

static void
CupRect(Box *b)
{
    b->l = cupX;
    b->t = cupY;
    b->r = cupX + SPR_W(SP_CUP0) + Z(14);   /* rechts der Schatten */
    b->b = cupY + SPR_H(SP_CUP0) + Z(4);
}

static void
BitRect(const Bit *c, Box *b)
{
    b->l = PIX(c->x);
    b->t = PIX(c->y);
    b->r = b->l + Z(6);
    b->b = b->t + Z(6);
}

/***********************************************************************
 *              Alles, was sich bewegt, in das Stueck malen
 ***********************************************************************/

static const byte bitCol[NUM_BITCOL] = {
    C_LIGHT_RED, C_YELLOW, C_LIGHT_CYAN, C_LIGHT_VIOLET, C_WHITE, C_LIGHT_BLUE
};

static Boolean
InCanvas(const Box *b)
{
    return OVERLAP(b->l, b->t, b->r, b->b, cvL, cvT, cvR, cvB);
}

/* Der Schatten unter dem Becher: eine breite Ellipse */
static void
PaintCupShadow(void)
{
    static Pt q[NUM_ROUND];
    word k;

    for (k = 0; k < NUM_ROUND; k++) {
        q[k].x = FIX(cupBX + Z(54)) + Mul14(Cos(k * (0x10000L / NUM_ROUND)), Z(35) * 16);
        q[k].y = FIX(cupBY + Z(80)) + Mul14(Sin(k * (0x10000L / NUM_ROUND)), Z(12) * 16);
    }
    FillPoly(q, NUM_ROUND, FILL_SHADOW);
}

static void
PaintDie(const Die *d)
{
    DrawDie(&d->m, d->cx, d->cy - Mul14(d->high, SIN_T), d->half, sLook, d->bright);
}

static void
PaintThings(void)
{
    static const Die *order[NUM_DICE];
    static Box b;
    const Die *d;
    const Bit *c;
    word       i, k, n = 0;
    sword      h;

    PaintCupShadow();
    for (i = 0; i < NUM_DICE; i++) {
        d = &die[i];
        if (!d->vis) continue;
        DieRect(d, &b);
        if (!InCanvas(&b)) continue;
        if (HAS_SHADOW(d)) DrawShadow(&d->m, d->cx, d->cy, d->high, d->half);
        for (k = n++; k && order[k - 1]->cy > d->cy; k--) order[k] = order[k - 1];
        order[k] = d;                       /* hintere zuerst */
    }
    for (i = 0; i < n; i++) {
        if (order[i]->anim != A_TOCUP) PaintDie(order[i]);
    }
    DrawSprite(SP_CUP0 + sCupSpr, cupX, cupY);
    for (i = 0; i < n; i++) {               /* fallen von oben hinein */
        if (order[i]->anim == A_TOCUP) PaintDie(order[i]);
    }
    for (c = bits; c < bits + NUM_BITS; c++) {
        if (!c->on) continue;
        BitRect(c, &b);
        if (!InCanvas(&b)) continue;
        h = Z(3) + (Z(3) * (Sin(c->turn) >> 7)) / 128;  /* dreht sich */
        if (h < 1) h = 1;
        FillBox(b.l, b.t + (Z(6) - h) / 2, b.l + Z(5), b.t + (Z(6) + h) / 2,
                bitCol[c->col] * 0x101);
    }
}

/***********************************************************************
 *              Rechtecke zusammensetzen und zeigen
 ***********************************************************************/

/* Teil des Tisches neu zeichnen, in Stuecken von hoechstens CANVAS_MAX
 * Punkten */
static void
Compose(sword l, sword t, sword r, sword b)
{
    sword y, h;

    l &= ~7;                    /* nur ganze Bytes des Bildschirms: das geht */
    r = (r + 7) & ~7;           /* schneller, und am Rand bleibt nichts stehen */
    if (l < 0) l = 0;
    if (t < hudH) t = hudH;
    if (r > tW) r = tW;         /* tW ist durch 8 teilbar */
    if (b > barT) b = barT;
    if (l >= r || t >= b) return;
    h = CANVAS_MAX / (word) (r - l);
    for (; t < b; t = y) {
        y = (t + h < b) ? t + h : b;
        CanvasOpen(l, t, r, y);
        PaintTable();
        PaintThings();
        CanvasShow();
    }
}

/* Dasselbe, aber die Tafel aussparen: was darueber, darunter, links und
 * rechts von ihr liegt */
static void
ComposeAround(sword l, sword t, sword r, sword b)
{
    if (!sPanel || !OVERLAP(l, t, r, b, pnl, pnt, pnr, pnb)) {
        Compose(l, t, r, b);
        return;
    }
    if (t < pnt) {
        Compose(l, t, r, pnt);
        t = pnt;
    }
    if (b > pnb) {
        Compose(l, pnb, r, b);
        b = pnb;
    }
    if (l < pnl) Compose(l, t, pnl, b);
    if (r > pnr) Compose(pnr, t, r, b);
}

/* Die geaenderten Rechtecke dieses Bildes */
#define MAX_DIRTY   48
static Box  dirty[MAX_DIRTY];
static word sDirtyN;

#define AREA(l, t, r, b)    ((dword) (word) ((r) - (l)) * (word) ((b) - (t)))

/***********************************************************************
 *              Dirty
 ***********************************************************************
 * ZWECK:       Ein Rechteck zum Neuzeichnen vormerken. Es wird mit einem
 *              schon vorgemerkten vereinigt, wenn beide zusammen kaum mehr
 *              Punkte haben als einzeln und noch in ein Stueck passen. So
 *              erscheint ein Wuerfel immer auf einmal und nicht in Teilen.
 ***********************************************************************/
static void
Dirty(const Box *n)
{
    static Box a, u;
    Box  *d;
    word  i;
    dword size;

    a = *n;
    if (a.l < 0) a.l = 0;
    if (a.t < hudH) a.t = hudH;
    if (a.r > tW) a.r = tW;
    if (a.b > barT) a.b = barT;
    if (a.l >= a.r || a.t >= a.b) return;
    for (i = 0; i < sDirtyN; ) {
        d = &dirty[i];
        u.l = (a.l < d->l) ? a.l : d->l;
        u.t = (a.t < d->t) ? a.t : d->t;
        u.r = (a.r > d->r) ? a.r : d->r;
        u.b = (a.b > d->b) ? a.b : d->b;
        size = AREA(u.l, u.t, u.r, u.b);
        if (sDirtyN < MAX_DIRTY && (size > CANVAS_MAX || size >
            AREA(a.l, a.t, a.r, a.b) + AREA(d->l, d->t, d->r, d->b) + 500)) {
            i++;
            continue;
        }
        a = u;
        *d = dirty[--sDirtyN];          /* herausnehmen und von vorn */
        i = 0;                          /* mit dem groesseren suchen */
    }
    dirty[sDirtyN++] = a;
}

/* Bewegte Wuerfel, Becher und Konfetti: alte und neue Stelle melden.
 * report = FALSE: nur merken, wo jetzt alles steht (alles wird neu) */
static void
CheckThings(Boolean report)
{
    Die *d;
    Bit *c;
    static Box b;

    for (d = die; d < die + NUM_DICE; d++) {
        if (!d->moved && report) continue;
        d->moved = FALSE;
        if (d->shown && report) Dirty(&d->old);
        d->shown = d->vis;
        if (!d->vis) continue;
        DieRect(d, &d->old);
        if (report) Dirty(&d->old);
    }
    if (sCupMoved || !report) {
        if (report) Dirty(&cupOld);
        CupRect(&cupOld);
        if (report) Dirty(&cupOld);
        sCupMoved = FALSE;
    }
    for (c = bits; c < bits + NUM_BITS; c++) {
        if (!report) continue;
        if (c->shown) {
            b.l = c->ox;
            b.t = c->oy;
            b.r = b.l + Z(6);
            b.b = b.t + Z(6);
            Dirty(&b);
        }
        c->shown = c->on;
        if (!c->on) continue;
        BitRect(c, &b);
        Dirty(&b);
        c->ox = b.l;
        c->oy = b.t;
    }
}

/***********************************************************************
 *              DrawChanges
 ***********************************************************************
 * ZWECK:       Alles, was sich seit dem letzten Aufruf geaendert hat, auf
 *              den Bildschirm bringen.
 * AUFGERUFEN:  GameTick und GameDraw, wenn das Fenster zum Zeichnen bereit ist
 * VERAENDERT:  sFull, sPanelNew, sHudDirty, sRowDirty (danach 0)
 ***********************************************************************/
static void
DrawChanges(void)
{
    word i;
    static Box b;

    if (sFull) {
        CheckThings(FALSE);
        sHudDirty = HUD_ALL;
        sRowDirty = ALL_ROWS;
        if (sPanel) PaintPanel();
        ComposeAround(0, hudH, tW, barT);
    } else {
        if (sPanelNew) {
            if (sPanel) PaintPanel();
            else {
                b.l = pnl;
                b.t = pnt;
                b.r = pnr;
                b.b = pnb;
                Dirty(&b);
            }
        }
        CheckThings(TRUE);
        for (i = 0; i < sDirtyN; i++) {
            ComposeAround(dirty[i].l, dirty[i].t, dirty[i].r, dirty[i].b);
        }
    }
    sDirtyN = 0;
    if (sHudDirty) PaintHud(sHudDirty);
    if (sRowDirty) PaintSheet(sRowDirty, sFull);
    sFull = FALSE;
    sHudDirty = 0;
    sRowDirty = 0;
    sPanelNew = FALSE;
}

