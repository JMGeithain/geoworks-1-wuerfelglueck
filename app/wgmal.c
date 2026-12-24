/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.0 fuer GeoWorks 1.*
 *  DATEI:     wgmal.c  -  Bilder im Speicher zusammensetzen
 *
 *  Ein Stueck Tisch entsteht in einem eigenen Speicherblock, ein Byte
 *  je Punkt, und kommt dann mit einem einzigen GrDrawBitmap auf den
 *  Bildschirm. So flackert nichts, auch wenn fuenf Wuerfel zugleich
 *  rollen.
 *
 *  Ablauf (siehe Compose in wgbild.c):
 *      CanvasOpen(l, t, r, b)      Stueck festlegen
 *      FillBox, DrawSprite ...     hineinmalen, Koordinaten des Fensters
 *      CanvasShow()                auf den Bildschirm
 *
 *  Farben sind die 16 Standardfarben von GEOS. Ein "Paar" enthaelt zwei
 *  Farben, die sich schachbrettartig abwechseln; so entstehen Mischtoene.
 *
 ***********************************************************************/

#define CANVAS_MAX  40000U      /* groesstes Stueck in Bytes: ein Wuerfel samt
                                 * Schatten passt in jeder Groesse hinein */
#define BM_HEAD     6           /* Bitmap-Kopf: Breite, Hoehe, Art */

/* Zwei Farben -> Paar */
#define PAIR(a, b)  ((a) | ((b) << 8))
#define PairOf(c)   PAIR((c)[0], (c)[1])

/* Das Stueck, in das gerade gemalt wird */
static word         cvSeg;              /* Speicherblock, siehe GameInit */
static byte __far  *cvP;                /* erster Punkt */
static sword        cvL, cvT, cvR, cvB; /* Rechteck, r/b ausschliesslich */
static word         cvW;                /* Bytes je Zeile */

/* Rechteck l..b fuellen; was ausserhalb liegt, wird abgeschnitten */
static void
FillBox(sword l, sword t, sword r, sword b, word pair)
{
    byte __far *d;
    word  n;

    if (l < cvL) l = cvL;
    if (t < cvT) t = cvT;
    if (r > cvR) r = cvR;
    if (b > cvB) b = cvB;
    if (l >= r || t >= b) return;
    n = r - l;
    d = cvP + (word) (t - cvT) * cvW + (word) (l - cvL);
    if ((l + t) & 1) pair = (pair >> 8) | (pair << 8);
    for (; t < b; t++) {
        FillPair(d, pair, n);
        d += cvW;
        pair = (pair >> 8) | (pair << 8);
    }
}

/***********************************************************************
 *              DrawSprite
 ***********************************************************************
 * ZWECK:       Bild SP_... in der jetzigen Groesse (sz) malen.
 * AUFBAU:      Breite, Hoehe; dann je Zeile: Zahl der Laeufe und die
 *              Laeufe selbst, oben die Farbe, unten die Laenge - 1.
 *              Farbe 13 ist durchsichtig. Siehe tools/make_sprites.py.
 ***********************************************************************/
#define SPR_CLEAR   13
static void
DrawSprite(word nr, sword x, sword y)
{
    const byte *p = sprTab[sz - 2][nr];
    byte __far *d;
    sword       b = y + p[1], a, e, w = (sword) cvW;
    word        n, c;

    if (y >= cvB || b <= cvT || x >= cvR || x + (sword) p[0] <= cvL) return;
    if (b > cvB) b = cvB;
    p += 2;
    for (; y < b; y++) {
        n = *p++;
        if (y < cvT) {                  /* Zeile liegt ueber dem Stueck */
            p += n;
            continue;
        }
        d = cvP + (word) (y - cvT) * cvW;
        e = x - cvL;
        for (; n; n--) {
            c = *p++;
            a = e;
            e += (c & 15) + 1;
            c >>= 4;
            if (c == SPR_CLEAR || e <= 0 || a >= w) continue;
            if (a < 0) a = 0;
            FillPair(d + a, c * 0x101, (e > w ? w : e) - a);
        }
    }
}

/* Stueck beginnen */
static void
CanvasOpen(sword l, sword t, sword r, sword b)
{
    cvP = MK_FP(cvSeg, BM_HEAD);
    cvL = l;
    cvT = t;
    cvR = r;
    cvB = b;
    cvW = r - l;
}

/* Fertiges Stueck auf den Bildschirm bringen; seine Breite ist gerade */
static void
CanvasShow(void)
{
    word __far *head = MK_FP(cvSeg, 0);

    head[0] = cvW;
    head[1] = cvB - cvT;
    head[2] = 0x0100;                   /* ungepackt, BMF_4BIT */
    PackNibbles(cvP, cvW / 2 * (word) (cvB - cvT));
    KDrawBitmap(cvL, cvT, cvSeg);
}

/* Einzelnes Bild auf einfarbigem Grund, fuer die Tafel */
static void
DrawIcon(word nr, sword x, sword y, word ground)
{
    CanvasOpen(x, y, x + ((SPR_W(nr) + 1) & ~1), y + SPR_H(nr));
    FillBox(cvL, cvT, cvR, cvB, ground * 0x101);
    DrawSprite(nr, x, y);
    CanvasShow();
}
