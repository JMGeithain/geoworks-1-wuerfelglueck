/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.1 fuer GeoWorks 1.*
 *  DATEI:     wgton.c  -  Klaenge ueber den Lautsprecher
 *
 *  Snd(SND_...) beginnt eine Tonfolge, SndStep() spielt sie weiter. Es
 *  gibt nur eine Stimme: Ein neuer Klang bricht den vorigen ab.
 *
 ***********************************************************************/

/* Ein Ton: Hoehe in Hertz, Dauer in Schritten zu 1/30 s. PAUSE = Stille */
#define NOTE(hz, n)     (word) (1193182L / (hz)), (n)
#define PAUSE(n)        1, (n)
#define SONG_END        0

static const word sndRattle0[] = { NOTE(196, 1), SONG_END };    /* im Becher */
static const word sndRattle1[] = { NOTE(277, 1), SONG_END };
static const word sndClack0[]  = { NOTE(740, 1), SONG_END };    /* Aufschlag */
static const word sndClack1[]  = { NOTE(988, 1), SONG_END };
static const word sndHold[]    = { NOTE(784, 1), NOTE(1047, 2), SONG_END };
static const word sndRelease[] = { NOTE(784, 1), NOTE(587, 2), SONG_END };
static const word sndScore[]   = { NOTE(659, 2), NOTE(1047, 4), SONG_END };
static const word sndZero[]    = { NOTE(262, 3), NOTE(196, 5), SONG_END };
static const word sndNice[]    = {              /* Strasse, Full House ... */
    NOTE(659, 3), NOTE(784, 3), NOTE(1047, 6), SONG_END
};
static const word sndFive[]    = {              /* fuenf Gleiche! */
    NOTE(523, 3), NOTE(659, 3), NOTE(784, 3), NOTE(1047, 3), NOTE(1319, 3),
    NOTE(1568, 5), NOTE(1319, 3), NOTE(1568, 9), SONG_END
};
static const word sndWin[]     = {              /* Spielende */
    NOTE(523, 4), PAUSE(1), NOTE(523, 2), NOTE(659, 4), NOTE(784, 4),
    NOTE(1047, 7), NOTE(784, 4), NOTE(1047, 4), NOTE(1319, 14), SONG_END
};

/* Reihenfolge wie SND_... */
static const word *const sndTab[NUM_SND] = {
    sndRattle0, sndRattle1, sndClack0, sndClack1, sndHold, sndRelease,
    sndScore, sndZero, sndNice, sndFive, sndWin
};
static const word *sSong;               /* naechster Ton, NULL = Ruhe */
static word        sSongT;              /* so lange klingt der jetzige noch */

static void
SndOff(void)
{
    sSong = NULL;
    KSpeaker(0);
}

/* Einen Schritt weiter; ruft GameStep auf */
static void
SndStep(void)
{
    if (!sSong) return;
    if (sSongT && --sSongT) return;
    if (*sSong == SONG_END) {
        SndOff();
        return;
    }
    KSpeaker(*sSong == 1 ? 0 : *sSong);
    sSongT = sSong[1];
    sSong += 2;
}

/* sQuiet haelt leise Klaenge (SndSoft) zurueck, solange ein wichtigerer
 * klingt */
static void
Snd(word snd)
{
    if (sOpts & OPT_SOUND) {
        sSong = sndTab[snd];
        sSongT = 0;
    }
    sQuiet = 3;
}
static void
SndSoft(word snd)
{
    if (!sQuiet) Snd(snd);
}
