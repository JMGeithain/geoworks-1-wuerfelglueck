/***********************************************************************
 *
 *  PROJEKT:   Wuerfelglueck 1.0 fuer GeoWorks 1.*
 *  DATEI:     wgregel.c  -  Spielregeln, Zufall und Computergegner
 *
 *  Hier steht, was welcher Wurf in welchem Feld zaehlt, und wie der
 *  Computer entscheidet. Nichts in dieser Datei zeichnet oder kennt
 *  Fenster.
 *
 ***********************************************************************/

/***********************************************************************
 *              Zufall
 ***********************************************************************/

static dword sSeed;             /* Zustand; der Start kommt von der Uhr */

/* Zufallszahl 0 .. n-1 (n hoechstens 32768). Von der Kongruenz-Folge
 * werden nur die oberen Bits benutzt, die unteren sind nicht zufaellig
 * genug. */
static word
Rnd(word n)
{
    sSeed = sSeed * 1664525L + 1013904223L;
    return (word) (((sSeed >> 17) * n) >> 15);
}

/***********************************************************************
 *              Punkte
 ***********************************************************************/

/* Wie oft kommt welche Augenzahl vor? n[1] .. n[6]; n[0] = Augensumme */
static void
CountDice(const byte *dice, byte *n)
{
    word i;

    memset(n, 0, 7);
    for (i = 0; i < NUM_DICE; i++) {
        n[dice[i]]++;
        n[0] += dice[i];
    }
}

/***********************************************************************
 *              PointsFor
 ***********************************************************************
 * ZWECK:       Punkte fuer einen Wurf in einem Feld des Spielblocks.
 * PARAMETER:   rules   RULES_KLASS oder RULES_NORD
 *              cat     Feld F_...
 *              n       Zaehlung aus CountDice
 * RUECKGABE:   0 = der Wurf passt nicht (das Feld wird gestrichen)
 ***********************************************************************/
static word
PointsFor(word rules, word cat, const byte *n)
{
    word v, best = 0, pairs = 0, pairSum = 0, run = 0, maxRun = 0, top = 0;

    if (cat <= F_SIXES) return n[cat + 1] * (cat + 1);

    for (v = 1; v <= 6; v++) {
        if (n[v] > best) best = n[v];
        if (n[v] >= 2) {
            pairs++;
            pairSum += 2 * v;
            top = v;                    /* hoechstes Paar */
        }
        run = n[v] ? run + 1 : 0;       /* aufeinander folgende Augen */
        if (run > maxRun) maxRun = run;
    }
    switch (cat) {
    case F_PAIR:    return 2 * top;
    case F_TWOPAIR: return (pairs == 2) ? pairSum : 0;
    case F_THREE:
    case F_FOUR:
        if (best < (word) (cat == F_THREE ? 3 : 4)) return 0;
        if (rules == RULES_KLASS) return n[0];
        for (v = 1; n[v] != best; v++) ;
        return (cat == F_THREE ? 3 : 4) * v;
    case F_FULL:
        if (best != 3 || pairs != 2) return 0;
        return (rules == RULES_KLASS) ? 25 : n[0];
    case F_SMALL:
        if (rules == RULES_KLASS) return (maxRun >= 4) ? 30 : 0;
        return (maxRun == 5 && n[1]) ? 15 : 0;          /* 1 2 3 4 5 */
    case F_LARGE:
        if (rules == RULES_KLASS) return (maxRun == 5) ? 40 : 0;
        return (maxRun == 5 && n[6]) ? 20 : 0;          /* 2 3 4 5 6 */
    case F_FIVE:    return (best == 5) ? 50 : 0;
    }
    return n[0];                        /* Chance */
}

/***********************************************************************
 *              Computergegner
 ***********************************************************************
 *
 *  Der Computer rechnet jeden Zug richtig durch. Es gibt nur 462
 *  verschiedene Moeglichkeiten, null bis fuenf Wuerfel liegen zu lassen
 *  (die Reihenfolge ist ja egal). Fuer jede merkt sich sEv, was sie im
 *  Durchschnitt wert ist, wenn man die uebrigen Wuerfel wirft:
 *
 *      liegen alle fuenf:  Wert des besten freien Feldes
 *      sonst:              Mittel aus "eine 1 dazu" ... "eine 6 dazu"
 *
 *  Das ist nach 462 mal 6 Additionen fertig. Bei zwei Wuerfen Rest
 *  laeuft dasselbe noch einmal; fuenf liegende Wuerfel sind dann so viel
 *  wert wie die beste Auswahl daraus.
 *
 *  Nur der Wert eines Feldes ist geschaetzt: Punkte minus dem, was das
 *  Feld gewoehnlich bringt (parTab). So opfert der Computer lieber die
 *  Einser als die Grosse Strasse.
 *
 ***********************************************************************/

#define NUM_KEEPS   462
static sword sEv[NUM_KEEPS];            /* Werte in 1/16 Punkt */

/* Gewoehnlicher Ertrag je Feld, in 1/16 Punkt; Index [rules][cat]. Die
 * Zahlen wurden in vielen tausend Probespielen gefunden; der Computer
 * kommt damit im Schnitt auf rund 230 Punkte. */
static const sword parTab[2][NUM_CATS] = {
    { 32, 121, 159, 208, 251, 307, 0, 0, 365, 263, 338, 451, 526, 270, 370 },
    { 30, 106, 103, 197, 212, 289, 208, 267, 157, 105, 170, 108, 112, 232, 340 }
};
/* Oben: so viel zaehlt jedes Auge mehr oder weniger als drei Gleiche */
static const sword bonusWeight[2] = { 6, 13 };

/* Nummer einer Auswahl: d = fuenf Ziffern 0 .. 6, absteigend sortiert,
 * 0 = kein Wuerfel. Zaehlt die Auswahlen, die kleiner sind. */
static word
KeepIndex(const byte *d)
{
    static const word c5[7] = { 0, 1, 6, 21, 56, 126, 252 };
    static const byte c4[7] = { 0, 1, 5, 15, 35, 70, 126 };
    static const byte c3[7] = { 0, 1, 4, 10, 20, 35, 56 };
    static const byte c2[7] = { 0, 1, 3, 6, 10, 15, 21 };
    return c5[d[0]] + c4[d[1]] + c3[d[2]] + c2[d[3]] + d[4];
}

/* Fuenf Ziffern absteigend sortieren */
static void
SortDown(byte *d)
{
    word i, j;
    byte v;

    for (i = 1; i < NUM_DICE; i++) {
        v = d[i];
        for (j = i; j && d[j - 1] < v; j--) d[j] = d[j - 1];
        d[j] = v;
    }
}

/***********************************************************************
 *              BestField
 ***********************************************************************
 * ZWECK:       Das Feld suchen, in dem dieser Wurf am meisten bringt.
 * PARAMETER:   rules, dice
 *              used    ein Bit je Feld, das schon belegt ist
 *              upper   bisherige Punkte im oberen Teil (fuer den Bonus)
 *              value   bekommt den geschaetzten Wert in 1/16 Punkt
 * RUECKGABE:   Feld F_...
 ***********************************************************************/
static word
BestField(word rules, const byte *dice, word used, sword *value)
{
    static byte n[7];
    word  cat, p, best = F_CHANCE;
    sword v;

    CountDice(dice, n);
    *value = -32000;
    for (cat = 0; cat < NUM_CATS; cat++) {
        if (used & (1 << cat)) continue;
        if (rules == RULES_KLASS && (cat == F_PAIR || cat == F_TWOPAIR)) continue;
        p = PointsFor(rules, cat, n);
        v = (sword) (p * 16) - parTab[rules][cat];
        /* oben zaehlt jedes Auge mehr, weil es dem Bonus hilft */
        if (cat <= F_SIXES) v += ((sword) p - 3 * (sword) (cat + 1)) *
                                 bonusWeight[rules];
        if (v > *value) {
            *value = v;
            best = cat;
        }
    }
    return best;
}

/* Die beste Auswahl aus einem Wurf nach sEv. keep = Bits der Wuerfel,
 * die liegen bleiben. RUECKGABE: ihr Wert */
static sword
BestKeep(const byte *dice, word *keep)
{
    static byte d[NUM_DICE];
    word  mask, i, k;
    sword v, best = -32767;

    /* bei Gleichstand lieber mehr liegen lassen: von allen abwaerts */
    for (mask = 32; mask-- > 0; ) {
        for (i = 0; i < NUM_DICE; i++) d[i] = (mask & (1 << i)) ? dice[i] : 0;
        SortDown(d);
        k = KeepIndex(d);
        v = sEv[k];
        if (v > best) {
            best = v;
            *keep = mask;
        }
    }
    return best;
}

/* sEv auffuellen, wenn die Werte der vollen Wuerfe (Nummern ab 210, keine
 * Null dabei) schon stehen: vier Wuerfel aus fuenf, drei aus vier ... */
static void
FillKeeps(void)
{
    static byte d[NUM_DICE], e[NUM_DICE];
    word   size, i, v;
    sdword sum;

    for (size = NUM_DICE; size-- > 0; ) {
        /* alle absteigenden Folgen aus size Ziffern 1 .. 6 */
        for (i = 0; i < NUM_DICE; i++) d[i] = (i < size) ? 1 : 0;
        for (;;) {
            sum = 0;
            for (v = 1; v <= 6; v++) {
                for (i = 0; i < NUM_DICE; i++) e[i] = d[i];
                e[size] = (byte) v;
                SortDown(e);
                sum += sEv[KeepIndex(e)];
            }
            sEv[KeepIndex(d)] = (sword) (sum / 6);
            /* naechste Folge: letzte Ziffer erhoehen, die noch darf */
            for (i = size; i-- > 0; ) {
                if (d[i] < (i ? d[i - 1] : 6)) break;
            }
            if (i >= size) break;       /* 0 - 1 = 65535: alle durch */
            d[i]++;
            while (++i < size) d[i] = 1;
        }
    }
}

/* Naechster voller Wurf (absteigend sortiert). FALSE = das war der letzte */
static Boolean
NextThrow(byte *d)
{
    word i;

    for (i = NUM_DICE; i-- > 0; ) {
        if (d[i] < (i ? d[i - 1] : 6)) {
            d[i]++;
            while (++i < NUM_DICE) d[i] = 1;
            return TRUE;
        }
    }
    return FALSE;
}

/***********************************************************************
 *              ChooseKeep
 ***********************************************************************
 * ZWECK:       Der Computer entscheidet, welche Wuerfel liegen bleiben.
 * PARAMETER:   rolls   so viele Wuerfe sind noch uebrig (1 oder 2)
 * RUECKGABE:   Bits der Wuerfel; 31 = alle, also nicht weiter wuerfeln
 ***********************************************************************/
static word
ChooseKeep(word rules, const byte *dice, word used, word rolls)
{
    static sword next[NUM_KEEPS];       /* nur die vollen Wuerfe */
    static byte  d[NUM_DICE];
    static word  keep;
    static sword v;

    keep = 31;
    memset(d, 1, sizeof(d));
    do {
        BestField(rules, d, used, &v);
        sEv[KeepIndex(d)] = v;
    } while (NextThrow(d));
    FillKeeps();
    if (rolls > 1) {
        memset(d, 1, sizeof(d));
        do {
            next[KeepIndex(d)] = BestKeep(d, &keep);
        } while (NextThrow(d));
        memset(d, 1, sizeof(d));
        do {
            sEv[KeepIndex(d)] = next[KeepIndex(d)];
        } while (NextThrow(d));
        FillKeeps();
    }
    BestKeep(dice, &keep);
    return keep;
}

