/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.0 fuer GeoWorks 1.*
 *  DATEI:     geos.h  -  Typen, Farben und Funktionen aus geruest.nasm
 *
 ***********************************************************************/

typedef unsigned char   byte;
typedef signed char     sbyte;
typedef unsigned int    word;
typedef int             sword;
typedef unsigned long   dword;
typedef long            sdword;
typedef unsigned char   Boolean;
#define TRUE    1
#define FALSE   0
#define NULL    0

#define MK_FP(s, o)     ((s):>((void __based(void) *)(o)))

/* Die 16 Standardfarben von GEOS */
#define C_BLACK         0
#define C_BLUE          1
#define C_GREEN         2
#define C_CYAN          3
#define C_RED           4
#define C_VIOLET        5
#define C_BROWN         6
#define C_LIGHT_GRAY    7
#define C_DARK_GRAY     8
#define C_LIGHT_BLUE    9
#define C_LIGHT_GREEN   10
#define C_LIGHT_CYAN    11
#define C_LIGHT_RED     12
#define C_LIGHT_VIOLET  13
#define C_YELLOW        14
#define C_WHITE         15

/* ---------- GEOS-Aufrufe (geruest.nasm). Gezeichnet wird in das Fenster,
 * das geruest.nasm vor GameDraw und GamePaint geoeffnet hat. ---------- */

void __cdecl KAreaColor(word col);
void __cdecl KTextColor(word col);
/* Rechteck; r und b gehoeren mit dazu */
void __cdecl KFillRect(sword l, sword t, sword r, sword b);
void __cdecl KSetFont(word points);             /* Berkeley */
void __cdecl KDrawText(sword x, sword y, const char *s, word len);
/* Bitmap am Anfang des Segments seg zeichnen */
void __cdecl KDrawBitmap(sword x, sword y, word seg);
/* Datei WUERFEL.SAV in GEOWORKS\STATE. RUECKGABE: gelesene Bytes, 0 = keine */
word __cdecl KLoad(void *buf, word size);
void __cdecl KSave(const void *buf, word size);
void __cdecl KMaximize(void);                   /* Fenster so gross es geht */
word __cdecl KTicks(void);                      /* BIOS-Uhr, 18,2 je Sekunde */
word __cdecl KRandom(void);                     /* schnell laufender Zaehler */
void __cdecl KSpeaker(word divisor);            /* 1193182 / Hz, 0 = aus */
/* n Bytes: aus je zwei Punkten (ein Byte je Punkt) wird ein Byte; das
 * Ergebnis beginnt an derselben Stelle. n = Bytes danach */
void __cdecl PackNibbles(byte __far *p, word n);

/* Breiten der Schrift Berkeley ab ' ' (berkwidth.inc) */
extern const byte bw10[], bw12[], bw14[], bw18[];

/* Bilder (sprites.inc): [Groesse 1fach, 1,5fach, 2fach][Bild] */
#define SP_CUP0     0           /* Becher: steht */
#define SP_CUP1     1           /* 1, 2: beim Schuetteln */
#define SP_CUP2     2
#define SP_CUP3     3           /* 3, 4: beim Ausschuetten */
#define SP_CUP4     4
#define SP_CROWN    5
#define SP_NUM      6
extern const byte *const sprTab[3][SP_NUM];

/* ---------- Kleine Assembler-Stuecke, direkt eingesetzt ---------- */

/* n Bytes ab d fuellen: abwechselnd unteres und oberes Byte von pair */
extern void FillPair(byte __far *d, word pair, word n);
#pragma aux FillPair =          \
    "shr cx,1"                  \
    "rep stosw"                 \
    "adc cx,cx"                 \
    "rep stosb"                 \
    parm [es di] [ax] [cx]      \
    modify exact [cx di];

/* a * b / 16384, also mal einem Sinus aus wgwuerf.c */
extern sword Mul14(sword a, sword b);
#pragma aux Mul14 =             \
    "imul dx"                   \
    "shl ax,1"                  \
    "rcl dx,1"                  \
    "shl ax,1"                  \
    "rcl dx,1"                  \
    parm [ax] [dx]              \
    value [dx]                  \
    modify exact [ax dx];

/* ---------- Ersatz fuer die C-Bibliothek ---------- */

static void
memset(void *d, byte v, word n)
{
    byte *p = d;
    while (n--) *p++ = v;
}

static void
strcpy(char *d, const char *s)
{
    while ((*d++ = *s++) != 0) ;
}
