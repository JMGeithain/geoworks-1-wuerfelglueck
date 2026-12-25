/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.1 fuer GeoWorks 1.*
 *  DATEI:     wgwuerf.c  -  die Wuerfel, raeumlich gerechnet
 *
 *  Die Wuerfel sind keine fertigen Bilder. Jeder wird fuer jedes Bild
 *  neu gedreht und gezeichnet; darum rollt er in jede Richtung, in jeder
 *  Groesse und in jeder Farbe gleich sauber.
 *
 *  Raum:    x nach rechts, y auf dem Tisch nach vorn (zum Spieler),
 *           z nach oben. Wir schauen schraeg von vorn auf den Tisch:
 *               Bild-x = x,   Bild-y = y * COS_T - z * SIN_T
 *           (y ist auf dem Tisch schon gestaucht angegeben, nur in den
 *           Drehungen der Wuerfel steckt COS_T)
 *  Drehung: Matrix aus drei Spalten; Spalte k sagt, wohin die Achse k des
 *           Wuerfels zeigt. Werte mal 16384 (EINS).
 *  Augen:   +z = 1, -z = 6, +y = 2, -y = 5, +x = 3, -x = 4
 *
 *  Ein Wuerfel besteht aus Vielecken (FillPoly):
 *  Umriss, runde Kanten, je sichtbare Seite eine Flaeche und die Augen.
 *
 ***********************************************************************/

#define EINS        16384
#define SIN_T       7692        /* Neigung der Kamera: 28 Grad */
#define COS_T       14466

typedef struct {
    sword m[3][3];              /* [Achse des Wuerfels][x, y, z] */
} Matrix;

/***********************************************************************
 *              Winkel und Drehungen
 ***********************************************************************/

/* Viertelkreis in 64 Schritten, mal EINS */
static const sword quarter[65] = {
    0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,4756,5139,5520,
    5897,6270,6639,7005,7366,7723,8076,8423,8765,9102,9434,9760,10080,10394,
    10702,11003,11297,11585,11866,12140,12406,12665,12916,13160,13395,13623,
    13842,14053,14256,14449,14635,14811,14978,15137,15286,15426,15557,15679,
    15791,15893,15986,16069,16143,16207,16261,16305,16340,16364,16379,16384
};

/* Sinus; der volle Kreis hat 65536 Schritte */
static sword
Sin(word a)
{
    word  i;
    sword v;

    i = a & 0x7fff;
    if (i > 0x4000) i = 0x8000 - i;
    v = quarter[i >> 8];
    if (i & 0xff) {             /* zwischen zwei Stuetzstellen */
        v += (sword) (((quarter[(i >> 8) + 1] - v) * (sword) ((i & 0xff) >> 2)) >> 6);
    }
    return (a & 0x8000) ? -v : v;
}
#define Cos(a)      Sin((word) ((a) + 0x4000))

/* Der liegende Wuerfel mit der Augenzahl v oben, um die Senkrechte um yaw
 * gedreht */
static void
RestMatrix(Matrix *r, word v, word yaw)
{
    /* Wohin zeigen die drei Achsen, wenn v oben liegt? */
    static const sbyte up[6][3][3] = {
        { {1,0,0}, {0,1,0}, {0,0,1} },          /* 1 */
        { {1,0,0}, {0,0,1}, {0,-1,0} },         /* 2 */
        { {0,0,1}, {0,1,0}, {-1,0,0} },         /* 3 */
        { {0,0,-1}, {0,1,0}, {1,0,0} },         /* 4 */
        { {1,0,0}, {0,0,-1}, {0,1,0} },         /* 5 */
        { {1,0,0}, {0,-1,0}, {0,0,-1} }         /* 6 */
    };
    sword s = Sin(yaw), c = Cos(yaw), x, y;
    word  k;

    for (k = 0; k < 3; k++) {
        x = up[v - 1][k][0];
        y = up[v - 1][k][1];
        r->m[k][0] = x * c - y * s;
        r->m[k][1] = x * s + y * c;
        r->m[k][2] = up[v - 1][k][2] * EINS;
    }
}

/***********************************************************************
 *              RollMatrix
 ***********************************************************************
 * ZWECK:       Weiterrollen: r um den Winkel angle in die Richtung
 *              (dx, dy) drehen (Laenge EINS). Die Drehachse liegt
 *              waagerecht und quer zur Richtung.
 ***********************************************************************/
static void
RollMatrix(Matrix *r, sword dx, sword dy, word angle)
{
    sword s = Sin(angle), c = Cos(angle), along, across, z, a2;
    word  k;

    for (k = 0; k < 3; k++) {
        /* zerlegen in laengs, quer und senkrecht; quer bleibt */
        along  = Mul14(r->m[k][0], dx) + Mul14(r->m[k][1], dy);
        across = Mul14(r->m[k][1], dx) - Mul14(r->m[k][0], dy);
        z      = r->m[k][2];
        a2     = Mul14(along, c) + Mul14(z, s);
        r->m[k][2] = Mul14(z, c) - Mul14(along, s);
        r->m[k][0] = Mul14(a2, dx) - Mul14(across, dy);
        r->m[k][1] = Mul14(a2, dy) + Mul14(across, dx);
    }
}

/***********************************************************************
 *              Vielecke
 ***********************************************************************/

/* Punkte in 1/16 Bildpunkt, im Uhrzeigersinn (Bild-y nach unten) */
typedef struct {
    sword x, y;
} Pt;

#define MAX_LINES   300
/* Je Bildzeile: wo beginnt und wo endet das Vieleck? */
static sword polL0[MAX_LINES], polR0[MAX_LINES];

/* Womit gefuellt wird */
#define FILL_SHADOW 0xffff      /* statt pair: Schatten auf dem Tisch */

/***********************************************************************
 *              FillPoly
 ***********************************************************************
 * ZWECK:       Konvexes Vieleck in das Stueck malen. Ein Bildpunkt gehoert
 *              dazu, wenn seine Mitte darin liegt.
 * PARAMETER:   p, n    Ecken
 *              pair    Farbpaar (siehe wgmal.c) oder FILL_SHADOW
 ***********************************************************************/
static void
FillPoly(const Pt *p, word n, word pair)
{
    word      i;
    sword     r, r1, l, e, x1, y, first = 32767, last = -1;
    sdword    step, acc;
    sword    *side, top;
    byte __far *d;
    const Pt *a, *b, *h;

    /* oberste und unterste Zeile; ganz ausserhalb: fertig */
    top = 32767;
    r1 = -32767;
    for (i = 0; i < n; i++) {
        if (p[i].y < top) top = p[i].y;
        if (p[i].y > r1) r1 = p[i].y;
    }
    top >>= 4;
    r1 = (r1 >> 4) + 1;
    if (top >= cvB || r1 <= cvT || r1 - top >= MAX_LINES) return;

    /* Zeilen leeren: Bei einem fast von der Kante gesehenen Auge kann durch
     * das Runden in einer Zeile eine Seite fehlen; dann bleibt sie leer. */
    for (i = 0; i <= (word) (r1 - top); i++) {
        polL0[i] = 32767;
        polR0[i] = -32767;
    }

    for (i = 0; i < n; i++) {
        a = &p[i];
        b = &p[i + 1 < n ? i + 1 : 0];
        side = polR0;                           /* abwaerts: rechte Kante */
        if (a->y > b->y) {
            side = polL0;
            h = a;
            a = b;
            b = h;
        }
        /* Zeilen, deren Mitte zwischen a und b liegt */
        r = ((a->y + 7) >> 4) - top;
        r1 = ((b->y + 7) >> 4) - top;
        if (r >= r1) continue;
        if (r < first) first = r;
        if (r1 > last) last = r1;
        step = ((sdword) (b->x - a->x) << 12) / (b->y - a->y);
        acc = ((sdword) (a->x + 8) << 12) + step * (((r + top) << 4) + 8 - a->y);
        step <<= 4;
        for (; r < r1; r++) {
            side[r] = (sword) (acc >> 16);      /* erster Punkt rechts davon */
            acc += step;
        }
    }

    if (first >= last) return;          /* so flach, dass es keine Zeile trifft */
    if (first + top < cvT) first = cvT - top;
    if (last + top > cvB) last = cvB - top;
    if (first >= last) return;
    d = cvP + (word) (first + top - cvT) * cvW;
    for (r = first, y = first + top; r < last; r++, y++, d += cvW) {
        l = polL0[r];
        e = polR0[r];
        if (l < cvL) l = cvL;
        if (e > cvR) e = cvR;
        if (l >= e) continue;
        if (pair == FILL_SHADOW) {
            ShadowSpan(d, y, l, e);
            continue;
        }
        x1 = pair;
        if ((l + y) & 1) x1 = (pair >> 8) | (pair << 8);
        FillPair(d + (l - cvL), x1, e - l);
    }
}

/***********************************************************************
 *              Farben der Wuerfel
 ***********************************************************************/

#define NUM_SHADES  8           /* dunkel .. hell */

typedef struct {
    byte edge[2];               /* Umriss; ein Farbpaar, siehe PairOf */
    byte pip[2];                /* Augen */
    byte shade[NUM_SHADES][2];  /* Seiten, dunkel .. hell */
} DiceLook;

static const DiceLook diceLook[NUM_LOOKS] = {
    /* Weiss */
    { { C_DARK_GRAY, C_DARK_GRAY }, { C_BLACK, C_BLACK },
      { {8,8}, {8,7}, {7,7}, {7,7}, {7,7}, {7,15}, {15,15}, {15,15} } },
    /* Rot */
    { { C_RED, C_BLACK }, { C_WHITE, C_WHITE },
      { {4,0}, {4,4}, {4,4}, {4,4}, {4,12}, {12,4}, {12,12}, {12,12} } },
    /* Blau */
    { { C_BLUE, C_BLACK }, { C_WHITE, C_WHITE },
      { {1,0}, {1,1}, {1,1}, {1,1}, {1,9}, {9,1}, {9,9}, {9,9} } },
    /* Gelb */
    { { C_BROWN, C_BROWN }, { C_BLACK, C_BLACK },
      { {6,6}, {6,6}, {6,14}, {6,14}, {14,6}, {14,14}, {14,14}, {14,14} } },
    /* Schwarz */
    { { C_BLACK, C_BLACK }, { C_WHITE, C_WHITE },
      { {0,0}, {0,0}, {0,8}, {0,8}, {8,0}, {8,0}, {8,8}, {8,8} } }
};

#define DicePair(lk, k)     PairOf((lk)->shade[k])

/***********************************************************************
 *              Wuerfel zeichnen
 ***********************************************************************/

#define NUM_ROUND   16          /* Ecken eines Kreises */

/* Ein Punkt im Raum (Laengen in 1/16 Bildpunkt) -> Lage im Bild */
#define SCR_X(x, y, z)  (x)
#define SCR_Y(x, y, z)  (Mul14(y, COS_T) - Mul14(z, SIN_T))

/* Vieleck p (vier Ecken, im Uhrzeigersinn) um den Rand r verbreitern und
 * die Ecken abrunden; q bekommt bis zu NUM_ROUND + 8 Ecken */
static word
FatQuad(const Pt *p, sword r, Pt *q)
{
    static word last[4];
    word   i, k, n = 0, cnt;
    sword  ex, ey;
    sdword best, v;
    static sword cx[NUM_ROUND], cy[NUM_ROUND];
    static Boolean ready = FALSE;

    if (!ready) {
        for (k = 0; k < NUM_ROUND; k++) {
            cx[k] = Cos(k * (0x10000L / NUM_ROUND)) >> 4;
            cy[k] = Sin(k * (0x10000L / NUM_ROUND)) >> 4;
        }
        ready = TRUE;
    }
    /* Zu jeder Kante die Richtung, in die sie nach aussen zeigt */
    for (i = 0; i < 4; i++) {
        ex = p[(i + 1) & 3].x - p[i].x;
        ey = p[(i + 1) & 3].y - p[i].y;
        best = -0x7fffffffL;
        for (k = 0; k < NUM_ROUND; k++) {
            v = (sdword) ey * cx[k] - (sdword) ex * cy[k];
            if (v > best) {
                best = v;
                last[i] = k;
            }
        }
    }
    /* Jede Ecke wird zu einem Bogen zwischen ihren beiden Kanten */
    for (i = 0; i < 4; i++) {
        k = last[(i + 3) & 3];
        cnt = (last[i] - k) & (NUM_ROUND - 1);
        if (cnt > NUM_ROUND / 2) cnt = 0;       /* rundungsbedingt */
        for (;; k = (k + 1) & (NUM_ROUND - 1)) {
            q[n].x = p[i].x + (sword) (((sdword) cx[k] * r) >> 10);
            q[n].y = p[i].y + (sword) (((sdword) cy[k] * r) >> 10);
            n++;
            if (!cnt--) break;
        }
    }
    return n;
}

/* Vektor mal Laenge */
static void
Scale(sword *v, const sword *a, sword len, Boolean minus)
{
    word k;
    for (k = 0; k < 3; k++) {
        v[k] = Mul14(a[k], len);
        if (minus) v[k] = -v[k];
    }
}

/* Lage der Augen je Seite in Dritteln: Bits einer 3 x 3-Tafel */
static const word pipMask[7] = {
    0, 0x010, 0x101, 0x111, 0x145, 0x155, 0x16d
};

/* Achse und Richtung der sechs Seiten: Augenzahl 1 .. 6 */
static const byte faceAxis[7] = { 0, 2, 1, 0, 0, 1, 2 };
static const byte faceNeg[7]  = { 0, 0, 0, 0, 1, 1, 1 };

/***********************************************************************
 *              DrawDie
 ***********************************************************************
 * ZWECK:       Einen Wuerfel in das Stueck malen.
 * PARAMETER:   m       seine Drehung
 *              cx, cy  Mitte des Wuerfels im Bild, 1/16 Punkt
 *              half    halbe Kantenlaenge, 1/16 Punkt
 *              look    Farbe LOOK_...
 *              bright  0 = normal, sonst heller (ausgewaehlt, Jubel)
 ***********************************************************************/
static void
DrawDie(const Matrix *m, sword cx, sword cy, sword half, word look, word bright)
{
    const DiceLook *lk = &diceLook[look];
    static Pt    quad[3][4], q[NUM_ROUND + 8], ring[NUM_ROUND];
    static word  seen[3], level[3];
    static sword c[3], u[3], v[3];
    word  num = 0, f, i, k, n, pair;
    sword w, rnd = half * 5 / 16, light, sx, sy;
    const sword *ax;
    Boolean neg;

    /* Hoechstens drei Seiten zeigen zu uns; dunkle zuerst */
    for (f = 1; f <= 6; f++) {
        ax = m->m[faceAxis[f]];
        neg = faceNeg[f];
        w = Mul14(ax[1], SIN_T) + Mul14(ax[2], COS_T);
        if (neg) w = -w;
        if (w < 200 || num == 3) continue;
        /* Licht von links oben hinten */
        light = Mul14(ax[2], 11800) - Mul14(ax[0], 6200) - Mul14(ax[1], 3600);
        if (neg) light = -light;
        light = (light + 6000) / 2300;
        if (light < 0) light = 0;
        light += bright;
        if (light > NUM_SHADES - 1) light = NUM_SHADES - 1;
        for (i = num; i && level[i - 1] > (word) light; i--) {
            level[i] = level[i - 1];
            seen[i] = seen[i - 1];
        }
        level[i] = light;
        seen[i] = f;
        num++;
    }

    /* Ecken der Seiten ohne den runden Rand */
    for (i = 0; i < num; i++) {
        f = seen[i];
        w = half - rnd;
        Scale(c, m->m[faceAxis[f]], w, faceNeg[f]);
        Scale(u, m->m[(faceAxis[f] + 1) % 3], w, FALSE);
        Scale(v, m->m[(faceAxis[f] + 2) % 3], w, faceNeg[f]);
        for (k = 0; k < 4; k++) {
            sx = (k == 1 || k == 2) ? 1 : -1;
            sy = (k >= 2) ? 1 : -1;
            quad[i][k].x = cx + c[0] + sx * u[0] + sy * v[0];
            quad[i][k].y = cy + SCR_Y(0, c[1] + sx * u[1] + sy * v[1],
                                      c[2] + sx * u[2] + sy * v[2]);
        }
        /* im Bild soll es im Uhrzeigersinn gehen */
        if ((sdword) (quad[i][1].x - quad[i][0].x) * (quad[i][3].y - quad[i][0].y) -
            (sdword) (quad[i][1].y - quad[i][0].y) * (quad[i][3].x - quad[i][0].x) < 0) {
            q[0] = quad[i][1];
            quad[i][1] = quad[i][3];
            quad[i][3] = q[0];
        }
    }

    /* Umriss, dann die runden Kanten */
    for (i = 0; i < num; i++) {
        n = FatQuad(quad[i], rnd + Z(1) * 12, q);
        FillPoly(q, n, PairOf(lk->edge));
    }
    for (i = 0; i < num; i++) {
        k = level[i];
        k = (i == num - 1) ? (k < NUM_SHADES - 1 ? k + 1 : k) : (k + level[num - 1]) / 2;
        n = FatQuad(quad[i], rnd, q);
        FillPoly(q, n, DicePair(lk, k));
    }

    /* Seiten und Augen */
    for (i = 0; i < num; i++) {
        f = seen[i];
        /* die Flaeche selbst liegt etwas weiter aussen als quad */
        Scale(c, m->m[faceAxis[f]], rnd, faceNeg[f]);
        sx = c[0];
        sy = SCR_Y(0, c[1], c[2]);
        for (k = 0; k < 4; k++) {
            quad[i][k].x += sx;
            quad[i][k].y += sy;
        }
        n = FatQuad(quad[i], rnd / 3, q);
        FillPoly(q, n, DicePair(lk, level[i]));

        /* Augen: ein Kreis auf der Seite, im Bild eine Ellipse */
        Scale(c, m->m[faceAxis[f]], half, faceNeg[f]);
        w = half * 3 / 16;
        if (f == 1) w = half / 4;
        Scale(u, m->m[(faceAxis[f] + 1) % 3], w, FALSE);
        Scale(v, m->m[(faceAxis[f] + 2) % 3], w, faceNeg[f]);
        for (k = 0; k < NUM_ROUND; k++) {
            sx = Cos(k * (0x10000L / NUM_ROUND));
            sy = Sin(k * (0x10000L / NUM_ROUND));
            ring[k].x = Mul14(u[0], sx) + Mul14(v[0], sy);
            ring[k].y = SCR_Y(0, Mul14(u[1], sx) + Mul14(v[1], sy),
                                 Mul14(u[2], sx) + Mul14(v[2], sy));
        }
        /* Umlaufsinn wie oben */
        if ((sdword) ring[0].x * ring[4].y - (sdword) ring[0].y * ring[4].x < 0) {
            for (k = 1; k < NUM_ROUND / 2; k++) {
                q[0] = ring[k];
                ring[k] = ring[NUM_ROUND - k];
                ring[NUM_ROUND - k] = q[0];
            }
        }
        Scale(u, m->m[(faceAxis[f] + 1) % 3], half / 2, FALSE);
        Scale(v, m->m[(faceAxis[f] + 2) % 3], half / 2, faceNeg[f]);
        pair = PairOf(lk->pip);
        for (k = 0; k < 9; k++) {
            if (!(pipMask[f] & (1 << k))) continue;
            sx = (sword) (k % 3) - 1;
            sy = (sword) (k / 3) - 1;
            w = cx + c[0] + sx * u[0] + sy * v[0];
            light = cy + SCR_Y(0, c[1] + sx * u[1] + sy * v[1],
                                  c[2] + sx * u[2] + sy * v[2]);
            for (n = 0; n < NUM_ROUND; n++) {
                q[n].x = w + ring[n].x;
                q[n].y = light + ring[n].y;
            }
            FillPoly(q, NUM_ROUND, pair);
        }
    }
}

/***********************************************************************
 *              DrawShadow
 ***********************************************************************
 * ZWECK:       Schatten eines Wuerfels auf dem Tisch. Das Licht kommt von
 *              links oben: Was z ueber dem Tisch ist, wirft seinen
 *              Schatten z / 2 nach rechts und z / 4 nach vorn.
 * PARAMETER:   cx, gy  Bild-x der Mitte und Bild-y des Tisches darunter
 *              high    Hoehe der Mitte ueber dem Tisch, 1/16 Punkt
 ***********************************************************************/
static void
DrawShadow(const Matrix *m, sword cx, sword gy, sword high, sword half)
{
    static Pt    p[4], q[NUM_ROUND + 8];
    static sword c[3], u[3], v[3];
    word  f, k, n;
    sword sx, sy, rnd = half * 5 / 16, x, y, z;

    for (f = 1; f <= 6; f++) {
        /* nur Seiten, auf die das Licht faellt */
        Scale(c, m->m[faceAxis[f]], EINS, faceNeg[f]);
        if ((sdword) c[2] * 2 < (sdword) c[0] + c[1] / 2) continue;
        Scale(c, m->m[faceAxis[f]], half - rnd, faceNeg[f]);
        Scale(u, m->m[(faceAxis[f] + 1) % 3], half - rnd, FALSE);
        Scale(v, m->m[(faceAxis[f] + 2) % 3], half - rnd, faceNeg[f]);
        for (k = 0; k < 4; k++) {
            sx = (k == 1 || k == 2) ? 1 : -1;
            sy = (k >= 2) ? 1 : -1;
            x = c[0] + sx * u[0] + sy * v[0];
            y = c[1] + sx * u[1] + sy * v[1];
            z = c[2] + sx * u[2] + sy * v[2] + high;
            p[k].x = cx + x + z / 2;
            p[k].y = gy + Mul14(y + z / 4, COS_T);
        }
        if ((sdword) (p[1].x - p[0].x) * (p[3].y - p[0].y) -
            (sdword) (p[1].y - p[0].y) * (p[3].x - p[0].x) < 0) {
            q[0] = p[1];
            p[1] = p[3];
            p[3] = q[0];
        }
        n = FatQuad(p, rnd, q);
        FillPoly(q, n, FILL_SHADOW);
    }
}

/* Hoehe der Mitte, wenn der gedrehte Wuerfel gerade den Tisch beruehrt:
 * seine tiefste Ecke, runde Kanten abgezogen */
static sword
RestHeight(const Matrix *m, sword half)
{
    sword h = 0, rnd = half * 5 / 16;
    word  k;

    for (k = 0; k < 3; k++) {
        h += (m->m[k][2] < 0) ? -Mul14(m->m[k][2], half - rnd)
                              : Mul14(m->m[k][2], half - rnd);
    }
    return h + rnd;
}

