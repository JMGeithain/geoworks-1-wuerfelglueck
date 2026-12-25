/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.1 fuer GeoWorks 1.*
 *  DATEI:     wuerfel.c  -  Hauptdatei: Zustand, Eingaben, Spielstand
 *
 *  Das klassische Spiel mit fuenf Wuerfeln, drei Wuerfen und einem
 *  Spielblock, fuer einen bis vier Spieler; der Computer spielt auf
 *  Wunsch mit. Die Wuerfel sind raeumlich gerechnet und rollen aus einem
 *  Lederbecher auf den Tisch.
 *
 *  SPDX-License-Identifier: Apache-2.0
 *  2026 (c) Johannes Moeller, Syhra
 *
 ***********************************************************************/

/* So liest sich das Programm:
 *   wuerfel.c     diese Datei: Konstanten, Texte, globaler Zustand, ganz
 *                 unten alles, was geruest.nasm aufruft (Game...)
 *   wglogik.c     der Spielablauf: wuerfeln, festlegen, eintragen,
 *                 naechster Spieler, Bewegung der Wuerfel
 *   wgregel.c     Punkte je Feld, Zufall, Computergegner
 *   wgwuerf.c     die Wuerfel: drehen, beleuchten, zeichnen
 *   wgbild.c      der Tisch und was sich darauf geaendert hat
 *   wgblock.c     Leiste, Knopf, Spielblock und Tafel
 *   wgneu.c       die Tafel "Neues Spiel"
 *   wgmal.c       Bilder im Speicher zusammensetzen
 *   wgton.c       die Klaenge
 *   geruest.nasm  die Verbindung zu GEOS: Nachrichten, Kernelaufrufe,
 *                 Info-Dialog; dazu geos.h
 *   sprites.inc   Becher und Krone (erzeugt, nicht lesen)
 *
 * Ablauf: geruest.nasm schickt sich selbst immer wieder MSG_TICK. Dort
 * rechnet GameStep() weiter (Step in wglogik.c, 30-mal je Sekunde), danach
 * zeichnet GamePaint() nur die Stellen neu, an denen sich etwas geaendert
 * hat. Maus, Tasten und Menues aendern nur den Zustand.
 *
 * Speicher: Code und Daten liegen zusammen in einem Segment (hoechstens
 * 64 KB), der Stapel in einem anderen. Ein Zeiger auf eine lokale Variable
 * wuerde also ins falsche Segment zeigen. Darum ist hier alles "static",
 * wovon eine Adresse gebraucht wird, auch jedes Feld.
 *
 * Groesse: Das Spielfeld W x H ist so gross wie das Fenster. Aendert es
 * sich, teilt Layout() alles neu ein. Bilder, Schrift und Abstaende gibt
 * es 1fach, 1,5fach und 2fach; Z(v) rechnet um.
 */

#include "geos.h"

/***********************************************************************
 *              Konstanten
 ***********************************************************************/

#define MIN_W       560         /* kleinstes Spielfeld */
#define MIN_H       290         /* EGA: 640 x 350 */
#define MAX_W       2000        /* groesstes: 16 * W muss in ein sword passen */
#define MAX_H       1900

/* Abstaende, 1fach */
#define FRAME       8           /* Holzrahmen um den Filz */
#define EDGE        34          /* Kante eines Wuerfels */
#define LABEL_W     118         /* Namen der Felder im Block */
#define PANEL_W     280         /* Tafel */
#define PANEL_H     136
#define SETUP_H     186         /* ... bei "Neues Spiel" */
#define CUP_HIGH    (Z(119) * 16)   /* Hoehe der Becheroeffnung */

/* Spiel */
#define NUM_DICE    5
#define ALL_DICE    31          /* ein Bit je Wuerfel */
#define NUM_SPOTS   6           /* Plaetze auf dem Filz */
#define MAX_ROLLS   3
#define MAX_PLAYERS 4
#define NAME_LEN    12
#define BONUS_AT    63          /* so viele Punkte oben geben den Bonus */
#define NUM_BEST    5           /* Plaetze in der Bestenliste */
#define SC_OPEN     255         /* Player.score: Feld noch frei */
#define NO_POINTS   0xffff
#define GAME_VERSION 1          /* Aufbau von Game */

/* Regeln */
#define RULES_KLASS 0           /* 13 Felder */
#define RULES_NORD  1           /* 15 Felder, mit Paaren */

/* Felder des Spielblocks */
#define F_ONES       0           /* Einser ... */
#define F_TWOS       1
#define F_THREES       2
#define F_FOURS       3
#define F_FIVES       4
#define F_SIXES       5           /* ... Sechser */
#define F_PAIR      6           /* nur RULES_NORD */
#define F_TWOPAIR   7           /* nur RULES_NORD */
#define F_THREE     8           /* Dreierpasch */
#define F_FOUR      9
#define F_FULL      10
#define F_SMALL     11          /* Kleine Strasse */
#define F_LARGE     12
#define F_FIVE      13          /* Fuenferpasch */
#define F_CHANCE    14
#define NUM_CATS    15
/* weitere Zeilen im Block, siehe rowTab */
#define R_HEAD      100
#define R_BONUS     101
#define R_TOTAL     102
#define R_NONE      103
#define MAX_ROWS    18
#define ALL_ROWS    0x3ffffL

/* Mitspieler: Art des Spielers */
#define PL_NONE     0
#define PL_HUMAN    1
#define PL_COMP     2

/* Spielzustand (sMode) */
#define M_TITLE     0
#define M_GAME      1
#define M_OVER      2

/* Abschnitte eines Zuges (sPhase), siehe wglogik.c */
#define PH_IDLE     0
#define PH_GATHER   1
#define PH_SHAKE    2
#define PH_POUR     3
#define PH_SCORED   4
/* was nach PH_GATHER kommt (sNext) */
#define NEXT_SHAKE  0
#define NEXT_PLAYER 1

/* Tafel (sPanel) */
#define PN_NONE     0
#define PN_TITLE    1
#define PN_OVER     2
#define PN_BEST     3
#define PN_SETUP    4           /* Neues Spiel: Mitspieler und Regeln */

/* Optionen: Bits von sOpts */
#define OPT_SOUND   1
#define OPT_HINTS   2           /* moegliche Punkte zeigen */
#define OPT_QUICK   4           /* kurze Animation */

/* Farbe der Wuerfel: Index in diceLook */
#define LOOK_WHITE  0
#define LOOK_RED    1
#define LOOK_BLUE   2
#define LOOK_YELLOW 3
#define LOOK_BLACK  4
#define NUM_LOOKS   5

/* Klaenge, Index in sndTab (wgton.c) */
#define SND_RATTLE0 0
#define SND_RATTLE1 1
#define SND_CLACK0  2
#define SND_CLACK1  3
#define SND_HOLD    4
#define SND_RELEASE 5
#define SND_SCORE   6
#define SND_ZERO    7
#define SND_NICE    8
#define SND_FIVE    9
#define SND_WIN     10
#define NUM_SND     11

/***********************************************************************
 *              Texte
 ***********************************************************************
 * Umlaute im GEOS-Zeichensatz als Oktalzahl: \212 = ae, \232 = oe,
 * \237 = ue, \247 = scharfes s.
 ***********************************************************************/

static const char StrName[]       = "W\237rfelgl\237ck";
/* Spielblock */
static const char StrKlassisch[]  = "13 Felder";
static const char StrNordisch[]   = "15 Felder";
static const char StrF0[]         = "Einser";
static const char StrF1[]         = "Zweier";
static const char StrF2[]         = "Dreier";
static const char StrF3[]         = "Vierer";
static const char StrF4[]         = "F\237nfer";
static const char StrF5[]         = "Sechser";
static const char StrBonus[]      = "Bonus ab 63";
static const char StrPaar[]       = "Ein Paar";
static const char StrZweiPaare[]  = "Zwei Paare";
static const char StrDreier[]     = "Dreierpasch";
static const char StrVierer[]     = "Viererpasch";
static const char StrFull[]       = "Full House";
static const char StrKlein[]      = "Kleine Stra\247e";
static const char StrGross[]      = "Gro\247e Stra\247e";
static const char StrFuenfer[]    = "F\237nferpasch";
static const char StrChance[]     = "Chance";
static const char StrSumme[]      = "Summe";
/* Leiste oben; davor steht meist der Name des Spielers und ein ":" */
static const char StrRunde[]      = "Runde ";
static const char StrDran[]       = "du bist dran!";
static const char StrRollt[]      = "die W\237rfel rollen ...";
static const char StrWaehle[]     = "festhalten oder eintragen?";
static const char StrWaehle3[]    = "w\212hle ein Feld im Block!";
static const char StrDenkt[]      = "\237berlegt ...";
static const char StrAlleFest[]   = "Alle W\237rfel liegen fest.";
static const char StrBonusDa[]    = "Bonus geschafft";
static const char StrPunkte[]     = " Punkte";
/* Knopf unten */
static const char StrWuerfeln[]   = "W\237rfeln";
static const char StrWurf[]       = " Wurf frei";
static const char StrWuerfe[]     = " W\237rfe frei";
static const char StrKeiner[]     = "Kein Wurf mehr";
/* Titeltafel */
static const char StrWillkommen[] = "Willkommen!";
static const char StrTitel1[]     = "F\237nf W\237rfel, drei W\237rfe je Runde.";
static const char StrTitel2[]     = "Mitspieler, Regeln: Men\237 Spiel";
static const char StrTitel3[]     = "Klick oder Leertaste: Los geht's!";
/* Spielende und Bestenliste */
static const char StrEnde[]       = "Das Spiel ist aus";
static const char StrNeuBest[]    = "Neuer Rekord!";
static const char StrNochmal[]    = "Klick: noch einmal spielen";
static const char StrBestK[]      = "Bestenliste mit 13 Feldern";
static const char StrBestN[]      = "Bestenliste mit 15 Feldern";
static const char StrLeer[]       = "Noch steht hier niemand.";
static const char StrZu[]         = "Klick: schlie\247en";
/* Namen beim allerersten Start */
static const char StrSpieler1[]   = "Spieler 1";
static const char StrSpieler2[]   = "Computer";
static const char StrSpieler3[]   = "Spieler 3";
static const char StrSpieler4[]   = "Spieler 4";

/* Tafel "Neues Spiel" */
static const char StrNeu[]         = "Neues Spiel";
static const char StrRegeln[]      = "Regeln:";
static const char StrStart[]       = "Los geht's!";
static const char StrAbbruch[]     = "Abbrechen";
static const char StrMensch[]      = "Mensch";
static const char StrComputer[]    = "Computer";
static const char StrNiemand[]     = "niemand";
/* Hinweise nach einem Menuepunkt */
static const char StrToeneAn[]     = "T\232ne an";
static const char StrToeneAus[]    = "T\232ne aus";
static const char StrHintAn[]      = "M\232gliche Punkte: an";
static const char StrHintAus[]     = "M\232gliche Punkte: aus";
static const char StrKurzAn[]      = "Kurze Animation: an";
static const char StrKurzAus[]     = "Kurze Animation: aus";
static const char StrLoeschen[]    = "Nochmal w\212hlen: Bestenliste l\232schen";
static const char StrGeloescht[]   = "Bestenliste gel\232scht";

/***********************************************************************
 *              Globaler Zustand
 ***********************************************************************/

/* Orte auf dem Bild in 1/16 Bildpunkt, damit alles glatt laeuft */
#define FIX(v)      ((sword) ((v) * 16))    /* Punkte -> 1/16 */
#define PIX(v)      ((sword) ((v) >> 4))    /* 1/16 -> Punkte */

/* Massstab: sz = 2, 3, 4 bedeutet 1fach, 1,5fach, 2fach */
static sword   sz = 2;
#define Z(v)        ((sword) ((sword) (v) * sz / 2))
#define SPR_W(n)    ((sword) sprTab[sz - 2][n][0])
#define SPR_H(n)    ((sword) sprTab[sz - 2][n][1])

/* Groesse des Spielfelds und die Aufteilung daraus, siehe Layout */
static sword   W = MIN_W, H = MIN_H;
static sword   sLaidW, sLaidH;              /* dafuer wurde gerechnet, 0 = nie */
static sword   tW;                          /* Breite des Tisches */
static sword   hudH, barT, trayT;           /* Leiste, Knopf, Mulde: Kanten */
static sword   btnL, btnT, btnR, btnB;      /* Knopf "Wuerfeln" */
static sword   slotL, slotW;                /* die fuenf Faecher der Mulde */
static sword   cupBX, cupBY;                /* Ruheplatz des Bechers */
static sword   shL, shT, shR, rowH;         /* Spielblock */
static sword   colL, colW;                  /* seine Spalten */
static sword   pnl, pnt, pnr, pnb;          /* Rechteck der Tafel */

/* Rechteck; rechts und unten gehoeren nicht mehr dazu */
typedef struct {
    sword l, t, r, b;
} Box;
#define OVERLAP(l1, t1, r1, b1, l2, t2, r2, b2) \
    ((l1) < (r2) && (l2) < (r1) && (t1) < (b2) && (t2) < (b1))

/* ---------- Spielstand; steht so auch in WUERFEL.SAV ---------- */

typedef struct {
    char  name[NAME_LEN + 1];
    byte  kind;                 /* PL_... */
    byte  score[NUM_CATS];      /* Punkte oder SC_OPEN */
} Player;

typedef struct {
    byte    version;            /* GAME_VERSION */
    byte    running;            /* TRUE = noch nicht zu Ende */
    byte    rules;              /* RULES_... */
    byte    num, cur;           /* Spieler; wer dran ist */
    byte    rolls;              /* Wuerfe in diesem Zug, 0 .. 3 */
    byte    held;               /* festgelegte Wuerfel, ein Bit je Wuerfel */
    byte    val[NUM_DICE];      /* Augen */
    Player  pl[MAX_PLAYERS];
} Game;
static Game    sGame;

/* Einstellung fuer das naechste Spiel */
typedef struct {
    byte  rules;
    struct {
        char name[NAME_LEN + 1];
        byte kind;
    } seat[MAX_PLAYERS];
} Setup;
static Setup   sSetup;

/* Bestenliste, je Regeln eine; points = 0: Platz ist frei */
typedef struct {
    char  name[NAME_LEN + 1];
    word  points;
} Best;
static Best    sBest[2][NUM_BEST];

/* ---------- Ablauf ---------- */

static byte    sMode = M_TITLE;
static byte    sPhase = PH_IDLE;
static word    sPhaseT;                     /* Schritte seit Beginn der Phase */
static byte    sNext;                       /* NEXT_... */
static word    sRules;                      /* Regeln des gezeigten Blocks */
static word    sPoss[NUM_CATS];             /* moegliche Punkte, NO_POINTS */
static word    sHover = 0xffff;             /* hervorgehobene Zeile */
static word    sFlash, sFlashCat;           /* eben eingetragenes Feld leuchtet */
static Boolean sNewBest;
static word    sPlan, sField;               /* was der Computer vorhat */
#define NO_PLAN     0xffff

/* ---------- Zeichnen ---------- */

static Boolean sFull;                       /* beim naechsten Tick alles neu */
static byte    sHudDirty;                   /* HUD_... */
static dword   sRowDirty;                   /* Zeilen des Blocks, ein Bit je */
static dword   sNameDirty;                  /* ... auch der Name links */
#define HUD_MSG     1
#define HUD_BUTTON  2
#define HUD_ALL     3

#include "wgmal.c"

/* aus wgbild.c: Schatten auf dem Filz, fuer FillPoly */
static void    ShadowSpan(byte __far *d, sword y, sword l, sword r);

#include "wgwuerf.c"

/* ---------- Bewegliche Dinge ---------- */

/* Ein Wuerfel. Er liegt auf dem Filz, im Fach oder steckt im Becher. */
typedef struct {
    byte    nr;                 /* 0 .. 4, auch sein Fach */
    byte    val;                /* gezeigte Augenzahl */
    byte    place;              /* D_... */
    byte    spot;               /* Platz auf dem Filz, siehe SpotPos */
    sword   jx, jy;             /* wie weit er darin verrutscht liegt */
    word    yaw;                /* wie verdreht er dort liegt */
    /* So sieht er gerade aus: */
    Matrix  m;
    sword   cx, cy;             /* Punkt auf dem Tisch darunter, 1/16 */
    sword   high;               /* Hoehe der Mitte darueber, 1/16 */
    sword   half;               /* halbe Kante, 1/16 */
    word    bright;             /* leuchtet, wenn er springt */
    Boolean vis;
    /* Bewegung, siehe StartAnim und StepDie: */
    byte    anim;               /* A_... */
    sword   t;                  /* Schritt; unter 0 = wartet noch */
    word    dur;                /* so viele Schritte dauert sie */
    sword   sx, sy, sh, ex, ey; /* Anfang und Ende */
    sword   dx, dy;             /* Richtung, Laenge EINS */
    word    roll;               /* Drehung auf dem ganzen Weg, 1/1024 Kreis */
    sword   whirl;              /* dreht sich dabei auch um die Senkrechte */
    Boolean hit;                /* ist schon aufgeschlagen */
    /* Zeichnen: */
    Boolean moved;              /* neu zeichnen */
    Boolean shown;              /* steht in old auf dem Bildschirm */
    Box     old;
} Die;
#define D_TABLE     0
#define D_TRAY      1
#define D_CUP       2
#define A_NONE      0
#define A_ROLL      1           /* rollt aus dem Becher */
#define A_SLIDE     2           /* zwischen Filz und Fach */
#define A_TOCUP     3           /* huepft in den Becher */
#define A_HOP       4           /* Luftsprung */
#define A_SPIN      5           /* dreht sich (Titel) */
static Die     die[NUM_DICE];

/* Der Becher */
static word    sCupSpr;                     /* Haltung: SP_CUP0 + ... */
static sword   cupX, cupY;
static Boolean sCupMoved;
static Box     cupOld;

/* Konfetti */
#define NUM_BITS    30
#define NUM_BITCOL  6
typedef struct {
    Boolean on;
    byte    col;
    sword   x, y, vx, vy;       /* 1/16 Punkt */
    word    turn, spin;         /* Winkel und Drehung je Schritt */
    Boolean shown;
    sword   ox, oy;             /* hier steht es auf dem Bildschirm */
} Bit;
static Bit     bits[NUM_BITS];

/* ---------- Leiste, Tafel, Einstellungen ---------- */

static byte    sPanel = PN_TITLE;
static Boolean sPanelNew;                   /* eben erschienen, verschwunden */
static const char *sMsgName;                /* Mitteilung: Name, Text, Punkte */
static const char *   sMsg;
static word    sMsgPts = NO_POINTS;
static Boolean sMsgLoud;                    /* hervorgehoben */
static Boolean sBtnDown;                    /* Knopf ist gedrueckt */
static const char *sNote;                   /* kurzer Hinweis statt der Mitteilung */
static word    sNoteT;                      /* so viele Schritte noch */
static word    sQuiet;                      /* siehe Snd */

static byte    sOpts = OPT_SOUND | OPT_HINTS;
static byte    sLook = LOOK_WHITE;

static word    sSetupDirty;                 /* Teile der Tafel "Neues Spiel" */
static word    sSureT;                      /* Rueckfrage: Bestenliste loeschen */

/* ---------- Zeit ---------- */

static word    sLastTick;                   /* KTicks beim letzten GameStep */
static sword   sLate;                       /* so weit geht das Spiel nach,
                                             * in 1/100 Schritten */
static word    sSteps;                      /* Schritte im letzten GameStep */
static Boolean sWantMax;                    /* Fenster vergroessern */

/* ---------- Tasten: was kein Zeichen ist, hat oben 0xff ---------- */

#define KEY_BACK    0xff08
#define KEY_TAB     0xff09
#define KEY_ENTER   0xff0d
#define KEY_ESC     0xff1b
#define KEY_UP      0xff90
#define KEY_DOWN    0xff91
#define KEY_RIGHT   0xff92
#define KEY_LEFT    0xff93

/* Funktionen aus wglogik.c, die schon beim Zeichnen gebraucht werden */
static Boolean CanRoll(void);
static word    RoundNow(void);
static word    NumFields(word rules);
static word    NumRows(word rules);
static word    BonusOf(word rules);
static word    Upper(const Player *p);
static word    Total(const Player *p);
static void    PaintPanel(void);
static void    PaintHud(word parts);
static void    PaintSheet(dword rows, Boolean all);
/* ... und welche, die dort weiter unten stehen */
static void    ClearPoss(void);
static void    SetHover(word r);

static void    SetupClick(sword x, sword y);
static void    PaintSetup(void);
static void    SaveAll(void);

#include "wgton.c"
#include "wgregel.c"
#include "wgbild.c"
#include "wgblock.c"
#include "wglogik.c"
#include "wgneu.c"

/***********************************************************************
 *              Spielstand auf der Platte: GEOWORKS\STATE\WUERFEL.SAV
 ***********************************************************************/

#define SAVE_MAGIC  0x4757              /* "WG" */
#define SAVE_VERSION 1

static struct {
    word    magic;
    byte    version;
    byte    opts, look;
    Setup   setup;
    Best    best[2][NUM_BEST];
    Game    game;
} sSave;

static void
SaveAll(void)
{
    word i, k;

    sSave.magic = SAVE_MAGIC;
    sSave.version = SAVE_VERSION;
    sSave.opts = sOpts;
    sSave.look = sLook;
    sSave.setup = sSetup;
    for (i = 0; i < 2; i++) for (k = 0; k < NUM_BEST; k++) sSave.best[i][k] = sBest[i][k];
    sSave.game = sGame;
    KSave(&sSave, sizeof(sSave));
}

/* RUECKGABE: FALSE = es gibt noch keine brauchbare Datei */
static Boolean
LoadAll(void)
{
    word i, k;

    if (KLoad(&sSave, sizeof(sSave)) != sizeof(sSave) || sSave.magic != SAVE_MAGIC ||
        sSave.version != SAVE_VERSION || sSave.look >= NUM_LOOKS ||
        sSave.setup.rules > RULES_NORD) return FALSE;
    sOpts = sSave.opts;
    sLook = sSave.look;
    sSetup = sSave.setup;
    for (i = 0; i < 2; i++) for (k = 0; k < NUM_BEST; k++) sBest[i][k] = sSave.best[i][k];
    sGame = sSave.game;
    return TRUE;
}

/* Mitspieler beim allerersten Start: ein Mensch gegen den Computer */
static void
DefaultSetup(void)
{
    static const char *const names[MAX_PLAYERS] = {
        StrSpieler1, StrSpieler2, StrSpieler3, StrSpieler4
    };
    word i;

    sSetup.rules = RULES_KLASS;
    for (i = 0; i < MAX_PLAYERS; i++) {
        strcpy(sSetup.seat[i].name, names[i]);
        sSetup.seat[i].kind = (i == 0) ? PL_HUMAN : (i == 1) ? PL_COMP : PL_NONE;
    }
}

/***********************************************************************
 *              Von hier an: aufgerufen aus geruest.nasm
 ***********************************************************************/

/***********************************************************************
 *              GameInit
 ***********************************************************************
 * ZWECK:       Programmstart: Einstellungen lesen, ein angefangenes Spiel
 *              fortsetzen oder den Titel zeigen.
 * PARAMETER:   seg     Speicherblock fuer das Zusammensetzen der Bilder,
 *                      CANVAS_MAX + BM_HEAD Bytes
 ***********************************************************************/
void __cdecl
GameInit(word seg)
{
    word i;

    cvSeg = seg;
    sLastTick = KTicks();
    sSeed = (dword) KRandom() * 40503L + sLastTick;
    for (i = 0; i < NUM_DICE; i++) {
        die[i].nr = (byte) i;
        die[i].val = (byte) (i + 1);
        die[i].spot = (byte) i;
        die[i].place = D_TRAY;
    }
    for (i = 0; i < NUM_CATS; i++) sPoss[i] = NO_POINTS;
    if (!LoadAll()) DefaultSetup();
    if (!ResumeGame()) {
        /* Hinter der Titeltafel steht schon der leere Block */
        NewGame();
        sMode = M_TITLE;
        sGame.running = FALSE;
        sPanel = PN_TITLE;
        SetMsg(NULL, StrName, NO_POINTS, FALSE);
    }
    sWantMax = TRUE;
}

/***********************************************************************
 *              GameStep
 ***********************************************************************
 * ZWECK:       Der Herzschlag: das Spiel um die vergangene Zeit
 *              weiterrechnen.
 * AUFGERUFEN:  MSG_TICK, etwa 30-mal je Sekunde
 * RUECKGABE:   0 = es hat sich nichts geaendert, GamePaint ist unnoetig
 * HINWEIS:     Je Aufruf ein Schritt, das laeuft am gleichmaessigsten.
 *              Die grobe BIOS-Uhr (18,2 je Sekunde) sagt nur, ob das Spiel
 *              nachgeht; dann werden Schritte nachgeholt.
 ***********************************************************************/
#define MAX_CATCHUP 5           /* langsamer Rechner: so viele Schritte je
                                 * Bild nachholen, darueber laeuft es langsamer */
word __cdecl
GameStep(void)
{
    word now = KTicks(), d = now - sLastTick, n = 1, i;

    sLastTick = now;
    if (sWantMax) {
        sWantMax = FALSE;
        KMaximize();
    }
    if (d > 10) d = 10;
    sLate += (sword) d * 165;           /* 1,65 Schritte je Zaehlung, mal 100 */
    if (sLate > 250) n = (word) sLate / 100;
    if (sLate < -250) n = 0;
    if (n > MAX_CATCHUP) {
        n = MAX_CATCHUP;
        sLate = MAX_CATCHUP * 100;
    }
    sLate -= (sword) n * 100;
    sSteps = n;
    while (n--) {
        SndStep();
        Step();
    }
    if (sSureT) sSureT--;
    if (sFull || sPanelNew || sHudDirty || sRowDirty || sSetupDirty || sCupMoved) return 1;
    for (i = 0; i < NUM_DICE; i++) if (die[i].moved) return 1;
    for (i = 0; i < NUM_BITS; i++) if (bits[i].on || bits[i].shown) return 1;
    return 0;
}

/* RUECKGABE: so viele 1/60 s darf das Programm jetzt schlafen */
word __cdecl
GameSleep(void)
{
    if (sSteps > 1) return 1;           /* es geht nach: schnell weiter */
    return (Busy() || sSong) ? 2 : 3;
}

/* Groesse des Fensters uebernehmen, in den erlaubten Grenzen */
static void
TakeSize(word w, word h)
{
    W = (w < MIN_W) ? MIN_W : (w > MAX_W) ? MAX_W : (sword) w;
    H = (h < MIN_H) ? MIN_H : (h > MAX_H) ? MAX_H : (sword) h;
    if (W == sLaidW && H == sLaidH) return;
    Layout();
    if (sMode == M_TITLE) TitleDice();
}

/* Nur das Geaenderte zeichnen; w, h = Groesse des Fensters */
void __cdecl
GamePaint(word w, word h)
{
    word n;

    TakeSize(w, h);
    if (sSetupDirty && sPanel == PN_SETUP && !sFull && !sPanelNew) {
        for (n = 0; n < NUM_SU; n++) if (sSetupDirty & (1 << n)) PaintSetupPart(n);
    }
    sSetupDirty = 0;
    DrawChanges();
}

/* GEOS will das Fenster neu gezeichnet haben */
void __cdecl
GameDraw(word w, word h)
{
    sFull = TRUE;
    GamePaint(w, h);
}

/* Fenster zu oder Symbol: Ruhe. Laufende Bewegungen gehen spaeter weiter. */
void __cdecl
GameHide(void)
{
    SndOff();
}

/***********************************************************************
 *              GameExit
 ***********************************************************************
 * ZWECK:       Programmende: Lautsprecher aus, Spielstand sichern.
 ***********************************************************************/
void __cdecl
GameExit(void)
{
    word i;

    SndOff();
    /* Eben eingetragen, aber noch nicht weitergegeben: jetzt nachholen */
    if (sMode == M_GAME && sPhase == PH_SCORED && !Advance()) {
        for (i = 0; i < sGame.num; i++) {
            if (sGame.pl[i].kind == PL_HUMAN) EnterBest(&sGame.pl[i]);
        }
    }
    SaveAll();
}

/***********************************************************************
 *              Maus
 ***********************************************************************/

static Boolean
OnButton(sword x, sword y)
{
    return x >= btnL && x < btnR && y >= btnT && y < btnB;
}

/* Zeiger bewegt; held = eine Maustaste ist gedrueckt */
void __cdecl
GamePtr(sword x, sword y, word held)
{
    if (sBtnDown && !held) {            /* ausserhalb losgelassen */
        sBtnDown = FALSE;
        sHudDirty |= HUD_BUTTON;
    }
    HoverAt(x, y);
}

/* Maustaste gedrueckt */
void __cdecl
GameClick(sword x, sword y)
{
    ClickAt(x, y);
}

/* ... und losgelassen: Der Knopf wirkt erst jetzt, wie bei GEOS ueblich,
 * und nur, wenn der Zeiger noch auf ihm steht */
void __cdecl
GameRelease(sword x, sword y)
{
    if (!sBtnDown) return;
    sBtnDown = FALSE;
    sHudDirty |= HUD_BUTTON;
    if (OnButton(x, y)) TryRoll();
}

/***********************************************************************
 *              Menues
 ***********************************************************************/

/* Hinweis in der Leiste, zwei Sekunden lang */
static void
Note(const char *text)
{
    sNote = text;
    sNoteT = 60;
    sHudDirty |= HUD_MSG;
}

static void
ToggleOpt(byte opt, const char *on, const char *off)
{
    sOpts ^= opt;
    Note((sOpts & opt) ? on : off);
    if (!(sOpts & OPT_SOUND)) SndOff();
    sRowDirty = ALL_ROWS;
    SaveAll();
}

/* cmd = MENU_...; dieselben Nummern stehen in geruest.nasm */
#define MENU_NEW    0
#define MENU_ROLL   1
#define MENU_BEST   2
#define MENU_FULL   3
#define MENU_SOUND  4
#define MENU_HINTS  5
#define MENU_QUICK  6
#define MENU_LOOK   7
#define MENU_CLEAR  8
void __cdecl
GameMenu(word cmd)
{
    word i;

    switch (cmd) {
    case MENU_NEW:
        AskNew();
        break;
    case MENU_ROLL:
        if (sPanel == PN_SETUP) break;
        if (sPanel) ClosePanel();
        else TryRoll();
        break;
    case MENU_BEST:
        if (sPanel == PN_BEST) ClosePanel();
        else SetPanel(PN_BEST);
        break;
    case MENU_FULL:
        sWantMax = TRUE;
        break;
    case MENU_SOUND:
        ToggleOpt(OPT_SOUND, StrToeneAn, StrToeneAus);
        break;
    case MENU_HINTS:
        ToggleOpt(OPT_HINTS, StrHintAn, StrHintAus);
        break;
    case MENU_QUICK:
        ToggleOpt(OPT_QUICK, StrKurzAn, StrKurzAus);
        break;
    case MENU_LOOK:
        sLook = (byte) ((sLook + 1) % NUM_LOOKS);
        for (i = 0; i < NUM_DICE; i++) die[i].moved = TRUE;
        SaveAll();
        break;
    case MENU_CLEAR:                    /* zur Sicherheit zweimal waehlen */
        if (!sSureT) {
            sSureT = 300;
            Note(StrLoeschen);
            sNoteT = 120;
            break;
        }
        sSureT = 0;
        memset(sBest, 0, sizeof(sBest));
        SaveAll();
        Note(StrGeloescht);
        if (sPanel == PN_BEST) sPanelNew = TRUE;
        break;
    }
}

/***********************************************************************
 *              GameKey
 ***********************************************************************
 * ZWECK:       Taste gedrueckt (auch Wiederholung).
 * PARAMETER:   key     Zeichen oder KEY_...
 *              again   0 = erster Druck, sonst Wiederholung
 * RUECKGABE:   1 = verbraucht, 0 = GEOS soll sie auswerten
 ***********************************************************************/
word __cdecl
GameKey(word key, word again)
{
    if (sPanel == PN_SETUP) return SetupKey(key);
    if (key == KEY_UP || key == KEY_DOWN) {
        MoveHover(key == KEY_UP ? -1 : 1);
        return 1;
    }
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    switch (key) {
    case KEY_ENTER:                     /* hervorgehobenes Feld */
        if (again) break;
        if (sPanel) ClosePanel();
        else if (RowOpen(sHover)) EnterField(rowTab[sRules][sHover]);
        else TryRoll();
        break;
    case ' ':
        if (again) break;
        if (sPanel) ClosePanel();
        else TryRoll();
        break;
    case KEY_ESC:
        if (sPanel != PN_BEST) return 0;
        ClosePanel();
        break;
    case '1': case '2': case '3': case '4': case '5':
        if (!again && !sPanel) TryToggle(key - '1');
        break;
    case 'n':
        if (!again) GameMenu(MENU_NEW);
        break;
    case 'b':
        if (!again) GameMenu(MENU_BEST);
        break;
    case 'v':
        if (!again) GameMenu(MENU_FULL);
        break;
    case 't':
        if (!again) GameMenu(MENU_SOUND);
        break;
    case 'f':
        if (!again) GameMenu(MENU_LOOK);
        break;
    default:
        return 0;
    }
    return 1;
}

#ifdef TEST
/***********************************************************************
 *              Nur fuer tests/run_tests.py (Bau mit -dTEST)
 ***********************************************************************/

/* Adressen, damit der Test in die Variablen sehen kann; Reihenfolge wie
 * dort in VARS */
const void *const testTab[] = {
    &sMode, &sPhase, &sPanel, &sGame, &sSetup, &sEdit, sBest, die, &sRules,
    &sHover, sPoss, &sOpts, &sLook, &W, &H, &tW, &shL, &shT, &rowH, &colL,
    &btnL, &btnT, &slotL, &slotW, &trayT, &pnl, &pnt, &sz, &cupX, &cupY,
    &sNoteT, &sWantMax, bits, &sSeed, &sFull
};
static byte tDice[NUM_DICE], tN[7];
byte *__cdecl TestDice(void) { return tDice; }
word __cdecl TestPoints(word rules, word cat)
{
    CountDice(tDice, tN);
    return PointsFor(rules, cat, tN);
}
word __cdecl TestKeep(word rules, word used, word rolls)
{
    return ChooseKeep(rules, tDice, used, rolls);
}
word __cdecl TestBusy(void) { return Busy(); }
#endif
