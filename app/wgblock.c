/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.0 fuer GeoWorks 1.*
 *  DATEI:     wgblock.c  -  Leiste, Knopf, Spielblock und Tafel
 *
 *  Alles mit Schrift zeichnet GEOS direkt. Die Leiste oben sagt, wer dran
 *  ist, unten sitzt der Knopf zum Wuerfeln, rechts der Spielblock. Die
 *  Tafel liegt ueber dem Tisch: Titel, Spielende, Bestenliste.
 *
 ***********************************************************************/

/***********************************************************************
 *              Farben
 ***********************************************************************/

/* Farbnamen: Index in colTab */
#define CL_BLACK    0
#define CL_WHITE    1
#define CL_BAR      2           /* GEOS-Grau */
#define CL_BARD     3           /* Schattenkante */
#define CL_TITLE    4           /* Kopfzeilen */
#define CL_ACCENT   5           /* hervorgehobener Text */
#define CL_HINT     6           /* moegliche Punkte */
#define CL_HOVER    7           /* Zeile unter dem Zeiger */
#define CL_MINE     8           /* Spalte des Spielers, der dran ist */
#define CL_SUM      9           /* Bonus und Summe */
#define CL_LINE     10          /* Linien im Block */
#define NUM_CL      11

static const byte colTab[NUM_CL] = {
    C_BLACK, C_WHITE, C_LIGHT_GRAY, C_DARK_GRAY, C_BLUE, C_RED, C_LIGHT_BLUE,
    C_YELLOW, C_WHITE, C_LIGHT_GRAY, C_LIGHT_GRAY
};

static void
Area(word c)
{
    KAreaColor(colTab[c]);
}
static void
TextColor(word c)
{
    KTextColor(colTab[c]);
}
static void
Fill(word c, sword l, sword t, sword r, sword b)
{
    if (l >= r || t >= b) return;
    Area(c);
    KFillRect(l, t, r - 1, b - 1);      /* GeoWorks 1 zaehlt den Rand mit */
}

/***********************************************************************
 *              Text
 ***********************************************************************/

static char  tBuf[80];                  /* hier werden Texte zusammengesetzt */
static word  tLen;

static void
TNew(void)
{
    tLen = 0;
    tBuf[0] = 0;
}

/* Text anhaengen */
static void
TStr(const char *s)
{
    while (*s && tLen < sizeof(tBuf) - 1) tBuf[tLen++] = *s++;
    tBuf[tLen] = 0;
}

/* Zahl anhaengen */
static void
TNum(word v)
{
    static char d[6];
    word n = 5;

    d[5] = 0;
    do {
        d[--n] = (char) ('0' + v % 10);
        v /= 10;
    } while (v);
    TStr(d + n);
}

/***********************************************************************
 *              Font
 ***********************************************************************
 * ZWECK:       Schrift Berkeley einstellen; sie waechst mit dem Fenster.
 * PARAMETER:   size    10, 12, 14 oder 26, 1fach
 * HINWEIS:     Berkeley gibt es nur fertig gezeichnet, hoechstens mit 18
 *              Punkt (groessere Angaben zeigt GEOS auch mit 18). Die
 *              Breiten der Zeichen stehen in berkwidth.inc. Fehlt es an
 *              Hoehe, rueckt fontDY den Text in die Mitte seiner Zeile.
 ***********************************************************************/
static const byte *fontW;               /* Breiten der Zeichen ab ' ' */
static sword       fontDY;

static void
Font(word size)
{
    static const byte *const widths[4] = { bw10, bw12, bw14, bw18 };
    static const byte points[4] = { 10, 12, 14, 18 };
    word n, want = Z(size);

    for (n = 3; n && points[n] > want; n--) ;   /* groesste, die passt */
    fontW = widths[n];
    fontDY = ((sword) want - points[n]) / 2;
    KSetFont(points[n]);
}

/* Breite von tBuf */
static sword
TWidth(void)
{
    word i, w = 0;
    for (i = 0; i < tLen; i++) w += fontW[(byte) tBuf[i] - ' '];
    return (sword) w;
}

/* tBuf zeichnen: ab x, um x zentriert oder bis x */
#define AT_LEFT     0
#define AT_MID      1
#define AT_RIGHT    2
static void
TDraw(word how, sword x, sword y)
{
    sword w = TWidth();

    if (how == AT_MID) x -= w / 2;
    if (how == AT_RIGHT) x -= w;
    if (tLen) KDrawText(x, y + fontDY, tBuf, tLen);
}

/* tBuf kuerzen, bis er in die Breite passt */
static void
TFit(sword width)
{
    while (tLen > 1 && TWidth() > width) {
        tBuf[--tLen] = 0;
    }
}

/* Einen Text aus StringsUI zeichnen */
static void
TLine(word how, sword x, sword y, word col, const char *text)
{
    TextColor(col);
    TNew();
    TStr(text);
    TDraw(how, x, y);
}

/***********************************************************************
 *              Leiste oben und Knopf unten
 ***********************************************************************/

/* Kasten mit Kante wie die GEOS-Bedienelemente: raised = erhaben,
 * sonst eingelassen; fill = Farbe innen */
static void
Bevel(sword l, sword t, sword r, sword b, Boolean raised, word fill)
{
    Fill(raised ? CL_WHITE : CL_BARD, l, t, r, b);
    Fill(raised ? CL_BARD : CL_WHITE, l + 1, t + 1, r, b);
    Fill(fill, l + 1, t + 1, r - 1, b - 1);
}

/* Teile von HUD_... neu zeichnen */
static void
PaintHud(word parts)
{
    word    i;
    sword   x, y;
    Boolean can = CanRoll();

    if (parts & HUD_MSG) {
        Fill(CL_BAR, 0, 0, tW, hudH - 1);
        Fill(CL_WHITE, 0, 0, tW, 1);
        Fill(CL_BLACK, 0, hudH - 1, tW, hudH);
        Font(12);
        x = tW - Z(10);
        if (sMode != M_TITLE && tW >= Z(390)) {     /* rechts die Runde */
            TNew();
            TStr(StrRunde);
            TNum(RoundNow());
            TStr("/");
            TNum(NumFields(sGame.rules));
            TextColor(CL_TITLE);
            TDraw(AT_RIGHT, x, Z(5));
            x -= Z(80);
        }
        TNew();
        if (sNoteT) {                               /* kurzer Hinweis */
            TextColor(CL_TITLE);
            TStr(sNote);
        } else {
            if (sMsgName) {
                TStr(sMsgName);
                TStr(": ");
            }
            if (sMsg) TStr(sMsg);
            if (sMsgPts != NO_POINTS) {
                TStr(" - ");
                TNum(sMsgPts);
                TStr(StrPunkte);
            }
            TextColor(sMsgLoud ? CL_ACCENT : CL_BLACK);
        }
        TFit(x - Z(10));
        TDraw(AT_LEFT, Z(10), Z(5));
    }
    if (parts & HUD_BUTTON) {
        Fill(CL_BAR, 0, barT, tW, H);
        Fill(CL_BLACK, 0, barT, tW, barT + 1);
        Fill(CL_BLACK, btnL - 1, btnT - 1, btnR + 1, btnB + 1);
        Bevel(btnL, btnT, btnR, btnB, !sBtnDown, CL_BAR);
        if (can) Bevel(btnL + 1, btnT + 1, btnR - 1, btnB - 1, !sBtnDown, CL_BAR);
        Font(14);
        i = sBtnDown ? 1 : 0;
        y = (btnT + btnB) / 2 - Z(8);
        if (!can) {                                 /* nicht waehlbar: grau */
            TLine(AT_MID, (btnL + btnR) / 2 + 1, y + 1, CL_WHITE, StrWuerfeln);
        }
        TLine(AT_MID, (btnL + btnR) / 2 + i, y + i, can ? CL_BLACK : CL_BARD, StrWuerfeln);

        /* drei Lampen: so viele Wuerfe sind noch frei */
        if (sMode == M_GAME) {
            y = (btnT + btnB) / 2;
            for (i = 0; i < MAX_ROLLS; i++) {
                x = btnR + Z(16 + 17 * i);
                Bevel(x, y - Z(6), x + Z(12), y + Z(6), FALSE,
                      i < (word) (MAX_ROLLS - sGame.rolls) ? CL_ACCENT : CL_BAR);
            }
            Font(12);
            x = btnR + Z(16 + 17 * MAX_ROLLS);
            TNew();
            if (sGame.rolls == MAX_ROLLS) TStr(StrKeiner);
            else {
                TNum(MAX_ROLLS - sGame.rolls);
                TStr(sGame.rolls == MAX_ROLLS - 1 ? StrWurf : StrWuerfe);
            }
            TextColor(CL_BLACK);
            if (x + TWidth() < tW - Z(4)) {
                TDraw(AT_LEFT, x + Z(4), y - Z(7));
            }
        }
    }
}

/***********************************************************************
 *              Spielblock
 ***********************************************************************/

/* Welches Feld steht in welcher Zeile? Zeile 0 ist der Kopf. */
static const byte rowTab[2][MAX_ROWS] = {
    { R_HEAD, F_ONES, F_TWOS, F_THREES, F_FOURS, F_FIVES, F_SIXES, R_BONUS, F_THREE, F_FOUR,
      F_FULL, F_SMALL, F_LARGE, F_FIVE, F_CHANCE, R_TOTAL, R_NONE, R_NONE },
    { R_HEAD, F_ONES, F_TWOS, F_THREES, F_FOURS, F_FIVES, F_SIXES, R_BONUS, F_PAIR, F_TWOPAIR,
      F_THREE, F_FOUR, F_SMALL, F_LARGE, F_FULL, F_CHANCE, F_FIVE, R_TOTAL }
};

/* Namen der Felder, Reihenfolge F_... */
static const char *const catName[NUM_CATS] = {
    StrF0, StrF1, StrF2, StrF3, StrF4, StrF5, StrPaar, StrZweiPaare,
    StrDreier, StrVierer, StrFull, StrKlein, StrGross, StrFuenfer, StrChance
};

/* Zeile an der Stelle y, 0xffff = keine */
static word
RowAt(sword y)
{
    word r;

    if (y < shT) return 0xffff;
    r = (word) (y - shT) / rowH;
    return (r < NumRows(sRules)) ? r : 0xffff;
}

/* Zeile, in der ein Feld steht */
static word
RowOf(word cat)
{
    word r;
    for (r = 0; rowTab[sRules][r] != cat; r++) ;
    return r;
}

/* Kleiner flacher Wuerfel vor "Einser" ... "Sechser" */
static void
MiniDie(sword x, sword y, word v)
{
    sword s = Z(11), k, px, py, e = Z(2);

    Fill(CL_BARD, x, y, x + s, y + s);
    Fill(CL_WHITE, x + 1, y + 1, x + s - 1, y + s - 1);
    Area(CL_BLACK);
    for (k = 0; k < 9; k++) {
        if (!(pipMask[v] & (1 << k))) continue;
        px = x + (s - e) / 2 + (k % 3 - 1) * Z(3);
        py = y + (s - e) / 2 + (k / 3 - 1) * Z(3);
        KFillRect(px, py, px + e - 1, py + e - 1);
    }
}

/* Was in jedem Kaestchen gerade zu sehen ist; nur bei einer Aenderung wird
 * neu gezeichnet, sonst wuerde der Block bei jedem Wurf flackern */
static word sCell[MAX_PLAYERS][MAX_ROWS];

/* Kurzfassung davon: oben das Aussehen, unten die Zahl */
static word
CellLook(word p, word what)
{
    const Player *pl = &sGame.pl[p];
    Boolean mine = (sMode == M_GAME && p == sGame.cur);

    if (what == R_HEAD) return mine;
    if (what == R_BONUS) return Upper(pl);
    if (what == R_TOTAL) return Total(pl);
    if (sFlash && p == sGame.cur && what == sFlashCat) return 0x100 + ((sFlash / 4) & 1);
    if (pl->score[what] == SC_OPEN && mine && sPoss[what] != NO_POINTS && (sOpts & OPT_HINTS)) {
        return (RowOf(what) == sHover ? 0x300 : 0x200) + sPoss[what];
    }
    return (mine && RowOf(what) == sHover ? 0x500 : 0x400) + pl->score[what];
}

/* Ein Kaestchen: Spalte p in der Zeile mit der Oberkante t */
static void
PaintCell(word p, word what, sword t, sword ty)
{
    const Player *pl = &sGame.pl[p];
    sword l = colL + p * colW, r = l + colW, x = (l + r) / 2;
    Boolean mine = (sMode == M_GAME && p == sGame.cur);

    TNew();
    TextColor(CL_BLACK);
    if (what == R_HEAD) {
        Fill(mine ? CL_ACCENT : CL_TITLE, l, t, r - 1, t + rowH - 1);
        TextColor(CL_WHITE);
        Font(10);
        TStr(pl->name);
        TFit(colW - Z(4));
        TDraw(AT_MID, x, ty + Z(1));
        Font(12);
        return;
    }
    if (what == R_BONUS || what == R_TOTAL) {
        Fill(CL_SUM, l, t, r - 1, t + rowH - 1);
        if (what == R_TOTAL) {
            Font(12);
            TNum(Total(pl));
        } else if (Upper(pl) >= BONUS_AT) {
            TextColor(CL_ACCENT);
            TNum(BonusOf(sGame.rules));
        } else {                        /* so weit ist es bis zum Bonus */
            Font(10);
            TextColor(CL_BARD);
            TNum(Upper(pl));
            TStr("/");
            TNum(BONUS_AT);
            ty += Z(1);
        }
        TDraw(AT_MID, x, ty);
        Font(12);
        return;
    }
    if (sFlash && p == sGame.cur && what == sFlashCat) {    /* eben eingetragen */
        Fill((sFlash / 4) & 1 ? CL_ACCENT : CL_TITLE, l, t, r - 1, t + rowH - 1);
        TextColor(CL_WHITE);
        Font(12);
        TNum(pl->score[what]);
        TDraw(AT_MID, x, ty);
        Font(12);
        return;
    }
    Fill(mine && RowOf(what) == sHover ? CL_HOVER : mine ? CL_MINE : CL_WHITE,
         l, t, r - 1, t + rowH - 1);
    if (pl->score[what] != SC_OPEN) {
        if (pl->score[what]) TNum(pl->score[what]);
        else TStr("-");                         /* gestrichen */
        TDraw(AT_MID, x, ty);
    } else if (mine && sPoss[what] != NO_POINTS && (sOpts & OPT_HINTS)) {
        TNum(sPoss[what]);                      /* das gaebe es dafuer */
        TextColor(sPoss[what] ? CL_HINT : CL_LINE);
        TDraw(AT_MID, x, ty);
    }
}

/* Links in Zeile r den Namen des Feldes */
static void
PaintName(word r, word what, sword t, sword ty)
{
    Fill(what == R_HEAD ? CL_TITLE :
         what == R_BONUS || what == R_TOTAL ? CL_SUM :
         r == sHover ? CL_HOVER : CL_WHITE, shL, t, colL - 1, t + rowH - 1);
    Fill(CL_LINE, colL - 1, t, colL, t + rowH);
    if (what == R_HEAD) {
        TLine(AT_LEFT, shL + Z(6), ty, CL_WHITE,
              sRules == RULES_KLASS ? StrKlassisch : StrNordisch);
    } else if (what == R_BONUS) {
        TLine(AT_LEFT, shL + Z(6), ty, CL_BLACK, StrBonus);
    } else if (what == R_TOTAL) {
        TLine(AT_LEFT, shL + Z(6), ty, CL_BLACK, StrSumme);
    } else if (what <= F_SIXES) {
        MiniDie(shL + Z(6), t + (rowH - Z(11)) / 2, what + 1);
        TLine(AT_LEFT, shL + Z(22), ty, CL_BLACK, catName[what]);
    } else {
        TLine(AT_LEFT, shL + Z(6), ty, CL_BLACK, catName[what]);
    }
}

/***********************************************************************
 *              PaintSheet
 ***********************************************************************
 * ZWECK:       Den Spielblock zeichnen.
 * PARAMETER:   rows    ein Bit je Zeile, in der sich etwas geaendert hat
 *              all     TRUE = alles neu, auch Rand, Linien und Namen
 ***********************************************************************/
static void
PaintSheet(dword rows, Boolean all)
{
    word  r, p, what, look, num = NumRows(sRules);
    sword t, ty;

    if (all) {                                  /* Rand rundherum */
        Fill(CL_BAR, tW, 0, W, H);
        Fill(CL_BLACK, tW, 0, tW + 1, H);
        Fill(CL_BLACK, shL - 1, shT - 1, shR + 1, shT);
        Fill(CL_BLACK, shL - 1, shT, shL, shT + (sword) num * rowH);
        Fill(CL_BLACK, shR, shT, shR + 1, shT + (sword) num * rowH);
    }
    Font(12);
    for (r = 0; r < num; r++) {
        if (!(rows & (1L << r))) continue;
        what = rowTab[sRules][r];
        t = shT + (sword) r * rowH;
        ty = t + (rowH - Z(15)) / 2;
        if (all || (sNameDirty & (1L << r))) PaintName(r, what, t, ty);
        if (all) {
            Fill(what == R_BONUS || what == R_TOTAL ? CL_BARD : CL_LINE,
                 shL, t + rowH - 1, shR, t + rowH);
        }
        for (p = 0; p < sGame.num; p++) {
            look = CellLook(p, what);
            if (all || look != sCell[p][r]) PaintCell(p, what, t, ty);
            sCell[p][r] = look;
            if (all) Fill(CL_LINE, colL + (p + 1) * colW - 1, t, colL + (p + 1) * colW, t + rowH);
        }
    }
    sNameDirty = 0;
}

/***********************************************************************
 *              Tafel: Titel, Spielende, Bestenliste
 ***********************************************************************/

/* Grundplatte wie ein GEOS-Dialog: erhabene graue Flaeche mit Kopfzeile */
static void
PanelFrame(const char *head)
{
    Fill(CL_BLACK, pnl, pnt, pnr, pnb);
    Bevel(pnl + 1, pnt + 1, pnr - 1, pnb - 1, TRUE, CL_BAR);
    Bevel(pnl + 5, pnt + 5, pnr - 5, pnb - 5, FALSE, CL_BAR);
    Fill(CL_TITLE, pnl + 6, pnt + 6, pnr - 6, pnt + Z(25));
    Font(12);
    TLine(AT_MID, (pnl + pnr) / 2, pnt + Z(9), CL_WHITE, head);
}

/* Eine Zeile einer Rangliste: Platz, Name, Punkte */
static void
RankLine(word n, sword y, const char *name, word points)
{
    TextColor(n ? CL_BLACK : CL_ACCENT);
    Font(12);
    TNew();
    TNum(n + 1);
    TStr(".");
    TDraw(AT_RIGHT, pnl + Z(64), y);
    TNew();
    TStr(name);
    TDraw(AT_LEFT, pnl + Z(74), y);
    TNew();
    TNum(points);
    TDraw(AT_RIGHT, pnr - Z(40), y);
}

static void
PaintPanel(void)
{
    sword mid = (pnl + pnr) / 2, y = pnt + Z(32);
    word  i, k, n, best;
    word  done = 0;

    if (sPanel == PN_SETUP) {
        PaintSetup();
        return;
    }
    if (sPanel == PN_TITLE) {
        PanelFrame(StrWillkommen);
        Font(26);
        TLine(AT_MID, mid + Z(1), y + Z(2), CL_WHITE, StrName);
        TLine(AT_MID, mid, y + Z(1), CL_TITLE, StrName);
        Font(12);
        TLine(AT_MID, mid, y + Z(38), CL_BLACK, StrTitel1);
        TLine(AT_MID, mid, y + Z(54), CL_BLACK, StrTitel2);
        Font(12);
        TLine(AT_MID, mid, y + Z(78), CL_ACCENT, StrTitel3);
        return;
    }
    if (sPanel == PN_BEST) {
        PanelFrame(sRules == RULES_KLASS ? StrBestK : StrBestN);
        for (i = 0; i < NUM_BEST; i++) {
            if (!sBest[sRules][i].points) break;
            RankLine(i, y + Z(15) * (sword) i, sBest[sRules][i].name, sBest[sRules][i].points);
        }
        if (!i) {
            Font(12);
            TLine(AT_MID, mid, y + Z(24), CL_BLACK, StrLeer);
        }
        Font(12);
        TLine(AT_MID, mid, y + Z(80), CL_ACCENT, StrZu);
        return;
    }
    /* Spielende: Spieler nach Punkten, der erste mit Krone */
    PanelFrame(sNewBest ? StrNeuBest : StrEnde);
    DrawIcon(SP_CROWN, pnl + Z(16), y - Z(4), colTab[CL_BAR]);
    for (n = 0; n < sGame.num; n++) {
        best = 0xffff;
        for (i = 0; i < sGame.num; i++) {
            if (done & (1 << i)) continue;
            k = Total(&sGame.pl[i]);
            if (best == 0xffff || k > Total(&sGame.pl[best])) best = i;
        }
        done |= 1 << best;
        RankLine(n, y + Z(17) * (sword) n, sGame.pl[best].name, Total(&sGame.pl[best]));
    }
    Font(12);
    TLine(AT_MID, mid, y + Z(80), CL_ACCENT, StrNochmal);
}

