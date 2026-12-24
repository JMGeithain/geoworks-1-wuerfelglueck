/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.0 fuer GeoWorks 1.*
 *  DATEI:     wgneu.c  -  die Tafel "Neues Spiel"
 *
 *  Vier Zeilen, je ein Name zum Eintippen und ein Knopf, der zwischen
 *  Mensch, Computer und niemand wechselt; darunter die Regeln und zwei
 *  Knoepfe. Das Programm zeichnet die Tafel selbst und wertet Klicks und
 *  Tasten selbst aus. Geaendert wird sEdit; erst SetupDone uebernimmt es.
 *
 ***********************************************************************/

static Setup   sEdit;
static word    sEditRow;                /* in dieser Zeile wird getippt */
static Boolean sEditNew;                /* noch nichts: das erste Zeichen ersetzt
                                         * den alten Namen */

/* Alles, was sich anklicken laesst */
#define SU_NAME     0                   /* + Zeile: Name */
#define SU_KIND     4                   /* + Zeile: Mensch, Computer ... */
#define SU_RULES    8                   /* + RULES_... */
#define SU_START    10
#define SU_CANCEL   11
#define NUM_SU      12

/* Rechteck von SU_... */
static void
SetupBox(word n, Box *b)
{
    sword row;

    if (n < SU_RULES) {
        row = pnt + Z(30) + (sword) (n & 3) * Z(23);
        b->l = pnl + Z(n < SU_KIND ? 26 : 158);
        b->r = n < SU_KIND ? pnl + Z(150) : pnr - Z(12);
    } else {
        row = pnt + Z(n < SU_START ? 125 : 154);
        b->l = pnl + Z(n == SU_RULES ? 74 : n == SU_RULES + 1 ? 174 : n == SU_START ? 12 : 144);
        b->r = pnl + Z(n == SU_RULES ? 168 : n == SU_START ? 136 : 268);
    }
    b->t = row;
    b->b = row + Z(19);
}

/* Den Teil n der Tafel zeichnen */
static void
PaintSetupPart(word n)
{
    static Box b;
    sword x, y;
    byte  kind;

    SetupBox(n, &b);
    x = (b.l + b.r) / 2;
    y = (b.t + b.b - Z(15)) / 2;
    Font(12);
    TNew();
    TextColor(CL_BLACK);
    if (n < SU_KIND) {                          /* Name, mit Schreibmarke */
        Bevel(b.l, b.t, b.r, b.b, FALSE, n == sEditRow ? CL_HOVER : CL_WHITE);
        if (sEdit.seat[n].kind == PL_NONE) TextColor(CL_BARD);
        TStr(sEdit.seat[n].name);
        TFit(b.r - b.l - Z(16));
        if (n == sEditRow) TStr("_");
        TDraw(AT_LEFT, b.l + Z(5), y);
    } else if (n < SU_RULES) {
        kind = sEdit.seat[n - SU_KIND].kind;
        Bevel(b.l, b.t, b.r, b.b, TRUE, CL_BAR);
        TStr(kind == PL_HUMAN ? StrMensch : kind == PL_COMP ? StrComputer : StrNiemand);
        if (kind == PL_NONE) TextColor(CL_BARD);
        TDraw(AT_MID, x, y);
    } else if (n < SU_START) {                  /* gewaehlte Regeln: blau */
        Bevel(b.l, b.t, b.r, b.b, sEdit.rules != n - SU_RULES,
              sEdit.rules == n - SU_RULES ? CL_TITLE : CL_BAR);
        TLine(AT_MID, x, y, sEdit.rules == n - SU_RULES ? CL_WHITE : CL_BLACK,
              n == SU_RULES ? StrKlassisch : StrNordisch);
    } else {
        Bevel(b.l, b.t, b.r, b.b, TRUE, CL_BAR);
        TLine(AT_MID, x, y, n == SU_START ? CL_ACCENT : CL_BLACK,
              n == SU_START ? StrStart : StrAbbruch);
    }
}

/* Die ganze Tafel; ruft PaintPanel auf */
static void
PaintSetup(void)
{
    static Box b;
    word n;

    PanelFrame(StrNeu);
    for (n = 0; n < MAX_PLAYERS; n++) {
        SetupBox(n, &b);
        Font(12);
        TNew();
        TNum(n + 1);
        TStr(".");
        TextColor(CL_BLACK);
        TDraw(AT_RIGHT, b.l - Z(4), (b.t + b.b - Z(15)) / 2);
    }
    SetupBox(SU_RULES, &b);
    TLine(AT_LEFT, pnl + Z(12), (b.t + b.b - Z(15)) / 2, CL_BLACK, StrRegeln);
    for (n = 0; n < NUM_SU; n++) PaintSetupPart(n);
}

/* Tafel zeigen, mit den letzten Mitspielern */
static void
AskNew(void)
{
    if (sPanel == PN_SETUP) return;
    sEdit = sSetup;
    sEditRow = 0;
    sEditNew = TRUE;
    SetPanel(PN_SETUP);
}

/***********************************************************************
 *              SetupDone
 ***********************************************************************
 * ZWECK:       "Los geht's!": Mitspieler und Regeln uebernehmen und ein
 *              neues Spiel anfangen.
 * HINWEIS:     Steht ueberall "niemand", spielt der erste als Mensch.
 *              Ein leerer Name wird durch "Spieler n" ersetzt.
 ***********************************************************************/
static void
SetupDone(void)
{
    word i, any = 0;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (sEdit.seat[i].kind != PL_NONE) any++;
        if (!sEdit.seat[i].name[0]) {
            strcpy(sEdit.seat[i].name, StrSpieler1);
            sEdit.seat[i].name[sizeof(StrSpieler1) - 2] = (char) ('1' + i);
        }
    }
    if (!any) sEdit.seat[0].kind = PL_HUMAN;
    sSetup = sEdit;
    NewGame();
}

/* Der Knopf der Zeile r wechselt weiter: Mensch, Computer, niemand */
static void
NextKind(word r)
{
    byte *k = &sEdit.seat[r].kind;
    *k = (*k == PL_HUMAN) ? PL_COMP : (*k == PL_COMP) ? PL_NONE : PL_HUMAN;
    sSetupDirty |= (1 << r) | (1 << (SU_KIND + r));
}

static void
SetEditRow(word r)
{
    sSetupDirty |= (1 << sEditRow) | (1 << r);
    sEditRow = r;
    sEditNew = TRUE;
}

static void
SetupClick(sword x, sword y)
{
    static Box b;
    word n;

    for (n = 0; n < NUM_SU; n++) {
        SetupBox(n, &b);
        if (x < b.l || x >= b.r || y < b.t || y >= b.b) continue;
        if (n < SU_KIND) SetEditRow(n);
        else if (n < SU_RULES) {
            SetEditRow(n - SU_KIND);
            NextKind(n - SU_KIND);
        } else if (n < SU_START) {
            sEdit.rules = (byte) (n - SU_RULES);
            sSetupDirty |= 3 << SU_RULES;
        } else if (n == SU_START) SetupDone();
        else ClosePanel();
        return;
    }
}

/* Taste, solange die Tafel steht. RUECKGABE: TRUE = verbraucht */
static Boolean
SetupKey(word key)
{
    char *s = sEdit.seat[sEditRow].name;
    word  n;

    for (n = 0; s[n]; n++) ;
    switch (key) {
    case KEY_ENTER:     SetupDone(); return TRUE;
    case KEY_ESC:       ClosePanel(); return TRUE;
    case KEY_UP:        SetEditRow((sEditRow + MAX_PLAYERS - 1) % MAX_PLAYERS); return TRUE;
    case KEY_TAB:
    case KEY_DOWN:      SetEditRow((sEditRow + 1) % MAX_PLAYERS); return TRUE;
    case KEY_LEFT:
    case KEY_RIGHT:     NextKind(sEditRow); return TRUE;
    case KEY_BACK:
        if (n) s[n - 1] = 0;
        break;
    default:
        if (key < ' ' || key > 0xff || key == 0x7f) return FALSE;
        if (sEditNew) n = 0;
        if (n < NAME_LEN) {
            s[n] = (char) key;
            s[n + 1] = 0;
        }
    }
    sEditNew = FALSE;
    sSetupDirty |= 1 << sEditRow;
    return TRUE;
}
