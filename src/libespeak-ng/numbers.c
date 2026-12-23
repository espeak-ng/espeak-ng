/*
 * Copyright (C) 2005 to 2015 by Jonathan Duddington
 * email: jonsd@users.sourceforge.net
 * Copyright (C) 2015-2016, 2020 Reece H. Dunn
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see: <http://www.gnu.org/licenses/>.
 */

#include "config.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wctype.h>
#include <errno.h>
#include <limits.h>

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>
#include <espeak-ng/encoding.h>

#include "numbers.h"
#include "common.h"
#include "dictionary.h"  // for Lookup, TranslateRules, EncodePhonemes, Look...
#include "phoneme.h"     // for phonSWITCH, PHONEME_TAB, phonEND_WORD, phonP...
#include "readclause.h"  // for WordToString2
#include "synthdata.h"   // for SelectPhonemeTable
#include "synthesize.h"  // for phoneme_tab
#include "translate.h"   // for Translator, LANGUAGE_OPTIONS, WOR...
#include "voice.h"       // for voice, voice_t

#define M_LIGATURE  0x8000
#define M_NAME      0
#define M_SMALLCAP  1
#define M_TURNED    2
#define M_REVERSED  3
#define M_CURL      4

#define M_ACUTE     5
#define M_BREVE     6
#define M_CARON     7
#define M_CEDILLA   8
#define M_CIRCUMFLEX 9
#define M_DIAERESIS 10
#define M_DOUBLE_ACUTE 11
#define M_DOT_ABOVE 12
#define M_GRAVE     13
#define M_MACRON    14
#define M_OGONEK    15
#define M_RING      16
#define M_STROKE    17
#define M_TILDE     18

#define M_BAR       19
#define M_RETROFLEX 20
#define M_HOOK      21

#define M_MIDDLE_DOT  M_DOT_ABOVE // duplicate of M_DOT_ABOVE
#define M_IMPLOSIVE   M_HOOK

static int n_digit_lookup;
static char *digit_lookup;
static int speak_missing_thousands;
static int number_control;

typedef struct {
	const char *name;
	int accent_flags;    // bit 0, say before the letter name
} ACCENTS;

// these are tokens to look up in the *_list file.
static const ACCENTS accents_tab[] = {
	{ "_lig", 1 },
	{ "_smc", 0 },  // smallcap
	{ "_tur", 0 },  // turned
	{ "_rev", 0 },  // reversed
	{ "_crl", 0 },  // curl

	{ "_acu", 0 },  // acute
	{ "_brv", 0 },  // breve
	{ "_hac", 0 },  // caron/hacek
	{ "_ced", 0 },  // cedilla
	{ "_cir", 0 },  // circumflex
	{ "_dia", 0 },  // diaeresis
	{ "_ac2", 0 },  // double acute
	{ "_dot", 0 },  // dot
	{ "_grv", 0 },  // grave
	{ "_mcn", 0 },  // macron
	{ "_ogo", 0 },  // ogonek
	{ "_rng", 0 },  // ring
	{ "_stk", 0 },  // stroke
	{ "_tld", 0 },  // tilde

	{ "_bar", 0 },  // bar
	{ "_rfx", 0 },  // retroflex
	{ "_hok", 0 },  // hook
};

#define CAPITAL  0
#define LETTER(ch, mod1, mod2) (ch-59)+(mod1 << 6)+(mod2 << 11)
#define LIGATURE(ch1, ch2, mod1) (ch1-59)+((ch2-59) << 6)+(mod1 << 12)+M_LIGATURE

#define L_ALPHA   60 // U+3B1
#define L_SCHWA   61 // U+259
#define L_OPEN_E  62 // U+25B
#define L_GAMMA   63 // U+3B3
#define L_IOTA    64 // U+3B9

#define L_PHI     67 // U+3C6
#define L_ESH     68 // U+283
#define L_UPSILON 69 // U+3C5
#define L_EZH     70 // U+292
#define L_GLOTTAL 71 // U+294
#define L_RTAP    72 // U+27E
#define L_RLONG   73 // U+27C

static const short non_ascii_tab[] = {
	0,
	0x3b1, 0x259, 0x25b, 0x3b3, 0x3b9, 0x153, 0x3c9,
	0x3c6, 0x283, 0x3c5, 0x292, 0x294, 0x27e, 0x27c
};

// characters U+00e0 to U+017f
static const unsigned short letter_accents_0e0[] = {
	LETTER('a', M_GRAVE, 0), // U+00e0
	LETTER('a', M_ACUTE, 0),
	LETTER('a', M_CIRCUMFLEX, 0),
	LETTER('a', M_TILDE, 0),
	LETTER('a', M_DIAERESIS, 0),
	LETTER('a', M_RING, 0),
	LIGATURE('a', 'e', 0),
	LETTER('c', M_CEDILLA, 0),
	LETTER('e', M_GRAVE, 0),
	LETTER('e', M_ACUTE, 0),
	LETTER('e', M_CIRCUMFLEX, 0),
	LETTER('e', M_DIAERESIS, 0),
	LETTER('i', M_GRAVE, 0),
	LETTER('i', M_ACUTE, 0),
	LETTER('i', M_CIRCUMFLEX, 0),
	LETTER('i', M_DIAERESIS, 0),
	LETTER('d', M_NAME, 0), // eth U+00f0
	LETTER('n', M_TILDE, 0),
	LETTER('o', M_GRAVE, 0),
	LETTER('o', M_ACUTE, 0),
	LETTER('o', M_CIRCUMFLEX, 0),
	LETTER('o', M_TILDE, 0),
	LETTER('o', M_DIAERESIS, 0),
	0, // division sign
	LETTER('o', M_STROKE, 0),
	LETTER('u', M_GRAVE, 0),
	LETTER('u', M_ACUTE, 0),
	LETTER('u', M_CIRCUMFLEX, 0),
	LETTER('u', M_DIAERESIS, 0),
	LETTER('y', M_ACUTE, 0),
	LETTER('t', M_NAME, 0), // thorn
	LETTER('y', M_DIAERESIS, 0),
	CAPITAL, // U+0100
	LETTER('a', M_MACRON, 0),
	CAPITAL,
	LETTER('a', M_BREVE, 0),
	CAPITAL,
	LETTER('a', M_OGONEK, 0),
	CAPITAL,
	LETTER('c', M_ACUTE, 0),
	CAPITAL,
	LETTER('c', M_CIRCUMFLEX, 0),
	CAPITAL,
	LETTER('c', M_DOT_ABOVE, 0),
	CAPITAL,
	LETTER('c', M_CARON, 0),
	CAPITAL,
	LETTER('d', M_CARON, 0),
	CAPITAL, // U+0110
	LETTER('d', M_STROKE, 0),
	CAPITAL,
	LETTER('e', M_MACRON, 0),
	CAPITAL,
	LETTER('e', M_BREVE, 0),
	CAPITAL,
	LETTER('e', M_DOT_ABOVE, 0),
	CAPITAL,
	LETTER('e', M_OGONEK, 0),
	CAPITAL,
	LETTER('e', M_CARON, 0),
	CAPITAL,
	LETTER('g', M_CIRCUMFLEX, 0),
	CAPITAL,
	LETTER('g', M_BREVE, 0),
	CAPITAL, // U+0120
	LETTER('g', M_DOT_ABOVE, 0),
	CAPITAL,
	LETTER('g', M_CEDILLA, 0),
	CAPITAL,
	LETTER('h', M_CIRCUMFLEX, 0),
	CAPITAL,
	LETTER('h', M_STROKE, 0),
	CAPITAL,
	LETTER('i', M_TILDE, 0),
	CAPITAL,
	LETTER('i', M_MACRON, 0),
	CAPITAL,
	LETTER('i', M_BREVE, 0),
	CAPITAL,
	LETTER('i', M_OGONEK, 0),
	CAPITAL, // U+0130
	LETTER('i', M_NAME, 0), // dotless i
	CAPITAL,
	LIGATURE('i', 'j', 0),
	CAPITAL,
	LETTER('j', M_CIRCUMFLEX, 0),
	CAPITAL,
	LETTER('k', M_CEDILLA, 0),
	LETTER('k', M_NAME, 0), // kra
	CAPITAL,
	LETTER('l', M_ACUTE, 0),
	CAPITAL,
	LETTER('l', M_CEDILLA, 0),
	CAPITAL,
	LETTER('l', M_CARON, 0),
	CAPITAL,
	LETTER('l', M_MIDDLE_DOT, 0), // U+0140
	CAPITAL,
	LETTER('l', M_STROKE, 0),
	CAPITAL,
	LETTER('n', M_ACUTE, 0),
	CAPITAL,
	LETTER('n', M_CEDILLA, 0),
	CAPITAL,
	LETTER('n', M_CARON, 0),
	LETTER('n', M_NAME, 0), // apostrophe n
	CAPITAL,
	LETTER('n', M_NAME, 0), // eng
	CAPITAL,
	LETTER('o', M_MACRON, 0),
	CAPITAL,
	LETTER('o', M_BREVE, 0),
	CAPITAL, // U+0150
	LETTER('o', M_DOUBLE_ACUTE, 0),
	CAPITAL,
	LIGATURE('o', 'e', 0),
	CAPITAL,
	LETTER('r', M_ACUTE, 0),
	CAPITAL,
	LETTER('r', M_CEDILLA, 0),
	CAPITAL,
	LETTER('r', M_CARON, 0),
	CAPITAL,
	LETTER('s', M_ACUTE, 0),
	CAPITAL,
	LETTER('s', M_CIRCUMFLEX, 0),
	CAPITAL,
	LETTER('s', M_CEDILLA, 0),
	CAPITAL, // U+0160
	LETTER('s', M_CARON, 0),
	CAPITAL,
	LETTER('t', M_CEDILLA, 0),
	CAPITAL,
	LETTER('t', M_CARON, 0),
	CAPITAL,
	LETTER('t', M_STROKE, 0),
	CAPITAL,
	LETTER('u', M_TILDE, 0),
	CAPITAL,
	LETTER('u', M_MACRON, 0),
	CAPITAL,
	LETTER('u', M_BREVE, 0),
	CAPITAL,
	LETTER('u', M_RING, 0),
	CAPITAL, // U+0170
	LETTER('u', M_DOUBLE_ACUTE, 0),
	CAPITAL,
	LETTER('u', M_OGONEK, 0),
	CAPITAL,
	LETTER('w', M_CIRCUMFLEX, 0),
	CAPITAL,
	LETTER('y', M_CIRCUMFLEX, 0),
	CAPITAL, // Y-DIAERESIS
	CAPITAL,
	LETTER('z', M_ACUTE, 0),
	CAPITAL,
	LETTER('z', M_DOT_ABOVE, 0),
	CAPITAL,
	LETTER('z', M_CARON, 0),
	LETTER('s', M_NAME, 0), // long-s U+17f
};

// characters U+0250 to U+029F
static const unsigned short letter_accents_250[] = {
	LETTER('a', M_TURNED, 0), // U+250
	LETTER(L_ALPHA, 0, 0),
	LETTER(L_ALPHA, M_TURNED, 0),
	LETTER('b', M_IMPLOSIVE, 0),
	0, // open-o
	LETTER('c', M_CURL, 0),
	LETTER('d', M_RETROFLEX, 0),
	LETTER('d', M_IMPLOSIVE, 0),
	LETTER('e', M_REVERSED, 0), // U+258
	0, // schwa
	LETTER(L_SCHWA, M_HOOK, 0),
	0, // open-e
	LETTER(L_OPEN_E, M_REVERSED, 0),
	LETTER(L_OPEN_E, M_HOOK, M_REVERSED),
	0,
	LETTER('j', M_BAR, 0),
	LETTER('g', M_IMPLOSIVE, 0), // U+260
	LETTER('g', 0, 0),
	LETTER('g', M_SMALLCAP, 0),
	LETTER(L_GAMMA, 0, 0),
	0, // ramshorn
	LETTER('h', M_TURNED, 0),
	LETTER('h', M_HOOK, 0),
	0,
	LETTER('i', M_BAR, 0), // U+268
	LETTER(L_IOTA, 0, 0),
	LETTER('i', M_SMALLCAP, 0),
	LETTER('l', M_TILDE, 0),
	LETTER('l', M_BAR, 0),
	LETTER('l', M_RETROFLEX, 0),
	LIGATURE('l', 'z', 0),
	LETTER('m', M_TURNED, 0),
	0,
	LETTER('m', M_HOOK, 0),
	0,
	LETTER('n', M_RETROFLEX, 0),
	LETTER('n', M_SMALLCAP, 0),
	LETTER('o', M_BAR, 0),
	LIGATURE('o', 'e', M_SMALLCAP),
	0,
	LETTER(L_PHI, 0, 0), // U+278
	LETTER('r', M_TURNED, 0),
	LETTER(L_RLONG, M_TURNED, 0),
	LETTER('r', M_RETROFLEX, M_TURNED),
	0,
	LETTER('r', M_RETROFLEX, 0),
	0, // r-tap
	LETTER(L_RTAP, M_REVERSED, 0),
	LETTER('r', M_SMALLCAP, 0), // U+280
	LETTER('r', M_TURNED, M_SMALLCAP),
	LETTER('s', M_RETROFLEX, 0),
	0, // esh
	LETTER('j', M_HOOK, 0),
	LETTER(L_ESH, M_REVERSED, 0),
	LETTER(L_ESH, M_CURL, 0),
	LETTER('t', M_TURNED, 0),
	LETTER('t', M_RETROFLEX, 0), // U+288
	LETTER('u', M_BAR, 0),
	LETTER(L_UPSILON, 0, 0),
	LETTER('v', M_HOOK, 0),
	LETTER('v', M_TURNED, 0),
	LETTER('w', M_TURNED, 0),
	LETTER('y', M_TURNED, 0),
	LETTER('y', M_SMALLCAP, 0),
	LETTER('z', M_RETROFLEX, 0), // U+290
	LETTER('z', M_CURL, 0),
	0, // ezh
	LETTER(L_EZH, M_CURL, 0),
	0, // glottal stop
	LETTER(L_GLOTTAL, M_REVERSED, 0),
	LETTER(L_GLOTTAL, M_TURNED, 0),
	0,
	0, // bilabial click U+298
	LETTER('b', M_SMALLCAP, 0),
	0,
	LETTER('g', M_IMPLOSIVE, M_SMALLCAP),
	LETTER('h', M_SMALLCAP, 0),
	LETTER('j', M_CURL, 0),
	LETTER('k', M_TURNED, 0),
	LETTER('l', M_SMALLCAP, 0),
	LETTER('q', M_HOOK, 0), // U+2a0
	LETTER(L_GLOTTAL, M_STROKE, 0),
	LETTER(L_GLOTTAL, M_STROKE, M_REVERSED),
	LIGATURE('d', 'z', 0),
	0, // dezh
	LIGATURE('d', 'z', M_CURL),
	LIGATURE('t', 's', 0),
	0, // tesh
	LIGATURE('t', 's', M_CURL),
};

static int LookupLetter2(Translator *tr, unsigned int letter, char *ph_buf, size_t ph_buf_size)
{
	int len;
	char single_letter[10];

	single_letter[0] = 0;
	single_letter[1] = '_';
	len = utf8_out(letter, &single_letter[2]);
	single_letter[len+2] = ' ';
	single_letter[len+3] = 0;

	if (Lookup(tr, &single_letter[1], ph_buf, ph_buf_size) == 0) {
		single_letter[1] = ' ';
		if (Lookup(tr, &single_letter[2], ph_buf, ph_buf_size) == 0)
			TranslateRules(tr, &single_letter[2], ph_buf, 20, NULL, 0, NULL);
	}
	return ph_buf[0];
}

void LookupAccentedLetter(Translator *tr, unsigned int letter, char *ph_buf, size_t ph_buf_size)
{
	// lookup the character in the accents table
	int accent_data = 0;
	int accent1 = 0;
	int accent2 = 0;
	int flags1, flags2;
	int basic_letter;
	int letter2 = 0;
	char ph_letter1[30];
	char ph_letter2[30];
	char ph_accent1[30];
	char ph_accent2[30];

	ph_accent2[0] = 0;

	if ((letter >= 0xe0) && (letter < 0x17f))
		accent_data = letter_accents_0e0[letter - 0xe0];
	else if ((letter >= 0x250) && (letter <= 0x2a8))
		accent_data = letter_accents_250[letter - 0x250];

	if (accent_data != 0) {
		basic_letter = (accent_data & 0x3f) + 59;
		if (basic_letter < 'a')
			basic_letter = non_ascii_tab[basic_letter-59];

		if (accent_data & M_LIGATURE) {
			letter2 = (accent_data >> 6) & 0x3f;
			letter2 += 59;
			accent2 = (accent_data >> 12) & 0x7;
		} else {
			accent1 = (accent_data >> 6) & 0x1f;
			accent2 = (accent_data >> 11) & 0xf;
		}

		if ((accent1 == 0) && !(accent_data & M_LIGATURE)) {
			// just a letter name, not an accented character or ligature
			return;
		}

		if ((flags1 = Lookup(tr, accents_tab[accent1].name, ph_accent1, sizeof(ph_accent1))) != 0) {
			if (LookupLetter2(tr, basic_letter, ph_letter1, sizeof(ph_letter1)) != 0) {
				if (accent2 != 0) {
					flags2 = Lookup(tr, accents_tab[accent2].name, ph_accent2, sizeof(ph_accent2));
					if (flags2 & FLAG_ACCENT_BEFORE) {
						size_t used;
						CopyBoundedPhoneticString(ph_buf, ph_buf_size, ph_accent2);
						used = strlen(ph_buf);
						ph_buf += used;
						ph_buf_size -= used;
						ph_accent2[0] = 0;
					}
				}
				if (letter2 != 0) {
					// ligature
					LookupLetter2(tr, letter2, ph_letter2, sizeof(ph_letter2));
					snprintf(ph_buf, ph_buf_size, "%s%c%s%c%s%s", ph_accent1, phonPAUSE_VSHORT, ph_letter1, phonSTRESS_P, ph_letter2, ph_accent2);
				} else {
					if (accent1 == 0)
						CopyBoundedPhoneticString(ph_buf, ph_buf_size, ph_letter1);
					else if ((tr->langopts.accents & 1) || (flags1 & FLAG_ACCENT_BEFORE) || (accents_tab[accent1].accent_flags & 1))
						snprintf(ph_buf, ph_buf_size, "%s%c%c%s", ph_accent1, phonPAUSE_VSHORT, phonSTRESS_P, ph_letter1);
					else
						snprintf(ph_buf, ph_buf_size, "%c%s%c%s%c", phonSTRESS_2, ph_letter1, phonPAUSE_VSHORT, ph_accent1, phonPAUSE_VSHORT);
				}
			}
		}
	}
}

void LookupLetter(Translator *tr, unsigned int letter, int next_byte, char *ph_buf1, size_t ph_buf1_size, int control)
{
	// control, bit 0:  not the first letter of a word

	int len;
	char single_letter[10] = { 0, 0 };
	unsigned int dict_flags[2];
	char ph_buf3[N_PHONEME_BYTES];

	ph_buf1[0] = 0;
	len = utf8_out(letter, &single_letter[2]);
	single_letter[len+2] = ' ';

	if (next_byte == -1) {
		// speaking normal text, not individual characters
		if (Lookup(tr, &single_letter[2], ph_buf1, ph_buf1_size) != 0)
			return;

		single_letter[1] = '_';
		if (Lookup(tr, &single_letter[1], ph_buf3, sizeof(ph_buf3)) != 0)
			return; // the character is specified as _* so ignore it when speaking normal text

		// check whether this character is specified for English
		if (tr->translator_name == L('e', 'n'))
			return; // we are already using English

		SetTranslator3(ESPEAKNG_DEFAULT_VOICE);
		if (Lookup(translator3, &single_letter[2], ph_buf3, sizeof(ph_buf3)) != 0) {
			// yes, switch to English and re-translate the word
			sprintf(ph_buf1, "%c", phonSWITCH);
		}
		SelectPhonemeTable(voice->phoneme_tab_ix); // revert to original phoneme table
		return;
	}

	if ((letter <= 32) || iswspace(letter)) {
		// lookup space as _&32 etc.
		sprintf(&single_letter[1], "_#%d ", letter);
		Lookup(tr, &single_letter[1], ph_buf1, ph_buf1_size);
		return;
	}

	if (next_byte != ' ')
		next_byte = RULE_SPELLING;
	single_letter[3+len] = next_byte; // follow by space-space if the end of the word, or space-31

	single_letter[1] = '_';

	// if the $accent flag is set for this letter, use the accents table (below)
	dict_flags[1] = 0;

	if (Lookup(tr, &single_letter[1], ph_buf3, sizeof(ph_buf3)) == 0) {
		single_letter[1] = ' ';
		if (Lookup(tr, &single_letter[2], ph_buf3, sizeof(ph_buf3)) == 0)
			TranslateRules(tr, &single_letter[2], ph_buf3, sizeof(ph_buf3), NULL, FLAG_NO_TRACE, NULL);
	}

	if (ph_buf3[0] == 0)
		LookupAccentedLetter(tr, letter, ph_buf3, sizeof(ph_buf3));

	CopyBoundedPhoneticString(ph_buf1, ph_buf1_size, ph_buf3);
	if ((ph_buf1[0] == 0) || (ph_buf1[0] == phonSWITCH))
		return;

	dict_flags[0] = 0;
	dict_flags[1] = 0;
	SetWordStress(tr, ph_buf1, dict_flags, -1, control & 1);
}


#define L_SUB 0x4000 // subscript
#define L_SUP 0x8000 // superscript



// this list must be in ascending order
static const unsigned short derived_letters[] = {
	0x00aa, 'a'+L_SUP,
	0x00b2, '2'+L_SUP,
	0x00b3, '3'+L_SUP,
	0x00b9, '1'+L_SUP,
	0x00ba, 'o'+L_SUP,
	0x02b0, 'h'+L_SUP,
	0x02b1, 0x266+L_SUP,
	0x02b2, 'j'+L_SUP,
	0x02b3, 'r'+L_SUP,
	0x02b4, 0x279+L_SUP,
	0x02b5, 0x27b+L_SUP,
	0x02b6, 0x281+L_SUP,
	0x02b7, 'w'+L_SUP,
	0x02b8, 'y'+L_SUP,
	0x02c0, 0x294+L_SUP,
	0x02c1, 0x295+L_SUP,
	0x02e0, 0x263+L_SUP,
	0x02e1, 'l'+L_SUP,
	0x02e2, 's'+L_SUP,
	0x02e3, 'x'+L_SUP,
	0x2070, '0'+L_SUP,
	0x2071, 'i'+L_SUP,
	0x2074, '4'+L_SUP,
	0x2075, '5'+L_SUP,
	0x2076, '6'+L_SUP,
	0x2077, '7'+L_SUP,
	0x2078, '8'+L_SUP,
	0x2079, '9'+L_SUP,
	0x207a, '+'+L_SUP,
	0x207b, '-'+L_SUP,
	0x207c, '='+L_SUP,
	0x207d, '('+L_SUP,
	0x207e, ')'+L_SUP,
	0x207f, 'n'+L_SUP,
	0x2080, '0'+L_SUB,
	0x2081, '1'+L_SUB,
	0x2082, '2'+L_SUB,
	0x2083, '3'+L_SUB,
	0x2084, '4'+L_SUB,
	0x2085, '5'+L_SUB,
	0x2086, '6'+L_SUB,
	0x2087, '7'+L_SUB,
	0x2088, '8'+L_SUB,
	0x2089, '9'+L_SUB,
	0x208a, '+'+L_SUB,
	0x208b, '-'+L_SUB,
	0x208c, '='+L_SUB,
	0x208d, '('+L_SUB,
	0x208e, ')'+L_SUB,
	0x2090, 'a'+L_SUB,
	0x2091, 'e'+L_SUB,
	0x2092, 'o'+L_SUB,
	0x2093, 'x'+L_SUB,
	0x2094, 0x259+L_SUB,
	0x2095, 'h'+L_SUB,
	0x2096, 'k'+L_SUB,
	0x2097, 'l'+L_SUB,
	0x2098, 'm'+L_SUB,
	0x2099, 'n'+L_SUB,
	0x209a, 'p'+L_SUB,
	0x209b, 's'+L_SUB,
	0x209c, 't'+L_SUB,
	0, 0
};



int IsSuperscript(int letter)
{
	// is this a subscript or superscript letter ?
	int ix;
	int c;

	for (ix = 0; (c = derived_letters[ix]) != 0; ix += 2) {
		if (c > letter)
			break;
		if (c == letter)
			return derived_letters[ix+1];
	}
	return 0;
}

void SetSpellingStress(Translator *tr, char *phonemes, int control, int n_chars)
{
	// Individual letter names, reduce the stress of some.
	int ix;
	unsigned int c;
	int n_stress = 0;
	int prev = 0;
	int count;
	unsigned char buf[N_WORD_PHONEMES];

	for (ix = 0; (c = phonemes[ix]) != 0; ix++) {
		if ((c == phonSTRESS_P) && (prev != phonSWITCH))
			n_stress++;
		buf[ix] = prev = c;
	}
	buf[ix] = 0;

	count = 0;
	prev = 0;
	for (ix = 0; (c = buf[ix]) != 0; ix++) {
		if ((c == phonSTRESS_P) && (n_chars > 1) && (prev != phonSWITCH)) {
			count++;

			if (tr->langopts.spelling_stress) {
				// stress on initial letter when spelling
				if (count > 1)
					c = phonSTRESS_3;
			} else {
				if (count != n_stress) {
					if (((count % 3) != 0) || (count == n_stress-1))
						c = phonSTRESS_3; // reduce to secondary stress
				}
			}
		} else if (c == 0xff) {
			if ((control < 2) || (ix == 0))
				continue; // don't insert pauses

			if (((count % 3) == 0) || (control > 2))
				c = phonPAUSE_NOLINK; // pause following a primary stress
			else
				c = phonPAUSE_VSHORT;
		}
		*phonemes++ = prev = c;
	}
	if (control >= 2)
		*phonemes++ = phonPAUSE_NOLINK;
	*phonemes = 0;
}

// Numbers

static char ph_ordinal2[12];
static char ph_ordinal2x[12];

static int CheckDotOrdinal(Translator *tr, char *word, char *word_end, WORD_TAB *wtab, int wtab_remaining, int roman)
{
	int ordinal = 0;
	int c2;
	int nextflags;
	int next_wtab_flags = 0;

	if (wtab_remaining > 1)
		next_wtab_flags = wtab[1].flags;

	if ((tr->langopts.numbers & NUM_ORDINAL_DOT) && ((word_end[0] == '.') || (wtab[0].flags & FLAG_HAS_DOT)) && !(next_wtab_flags & FLAG_NOSPACE)) {
		if (roman || !(next_wtab_flags & FLAG_FIRST_UPPER)) {
			if (word_end[0] == '.')
				utf8_in(&c2, &word_end[2]);
			else
				utf8_in(&c2, &word_end[0]);

			if ((word_end[0] != 0) && (word_end[1] != 0) && ((c2 == 0) || (wtab[0].flags & FLAG_COMMA_AFTER) || IsAlpha(c2))) {
				// ordinal number is indicated by dot after the number
				// but not if the next word starts with an upper-case letter
				// (c2 == 0) is for cases such as, "2.,"
				ordinal = 2;
				if (word_end[0] == '.')
					word_end[0] = ' ';

				if ((roman == 0) && (tr->translator_name == L('h', 'u'))) {
					// lang=hu don't treat dot as ordinal indicator if the next word is a month name ($alt). It may have a suffix.
					nextflags = 0;
					if (IsAlpha(c2))
						nextflags = TranslateWord(tr, &word_end[2], NULL, NULL);

					if ((tr->prev_dict_flags[0] & FLAG_ALT_TRANS) && ((c2 == 0) || (wtab[0].flags & FLAG_COMMA_AFTER) || iswdigit(c2)))
						ordinal = 0; // TEST  09.02.10

					if (nextflags & FLAG_ALT_TRANS)
						ordinal = 0;

					if (nextflags & FLAG_ALT3_TRANS) {
						if (word[-2] == '-')
							ordinal = 0; // e.g. december 2-5. között

						if (tr->prev_dict_flags[0] & (FLAG_ALT_TRANS | FLAG_ALT3_TRANS))
							ordinal = 0x22;
					}
				}
			}
		}
	}
	return ordinal;
}

static int hu_number_e(const char *word, int thousandplex, int value)
{
	// lang-hu: variant form of numbers when followed by hyphen and a suffix starting with 'a' or 'e' (but not a, e, az, ez, azt, ezt, att. ett

	if ((word[0] == 'a') || (word[0] == 'e')) {
		if ((word[1] == ' ') || (word[1] == 'z') || ((word[1] == 't') && (word[2] == 't')))
			return 0;

		if (((thousandplex == 1) || ((value % 1000) == 0)) && (word[1] == 'l'))
			return 0; // 1000-el

		return 1;
	}
	return 0;
}

static const char *NextWord(const char *p)
{
	// skip spaces and a hyphen ("I-р")
	while ((*p == ' ') || (*p == '-'))
		p++;
	return p;
}

// The next word is the language's ordinal indicator after a hyphen: the р of "XX-р" and "10 000-р".
static bool IsHyphenOrdinalIndicator(const Translator *tr, const char *p)
{
	const char *indicator = tr->langopts.ordinal_indicator;

	if ((indicator == NULL) || (indicator[0] != '-'))
		return false;
	const char *next = NextWord(p);
	const size_t len = strlen(indicator) - 1;
	return (strncmp(next, indicator + 1, len) == 0) && ((next[len] == ' ') || (next[len] == 0));
}

static int NextWordLetter(const char *p)
{
	int c;
	utf8_in(&c, NextWord(p));
	return iswalpha(c) ? c : 0;
}

// The value of the Roman number that the word is (in lower case letters), or 0. *end is set after its last letter.
static int RomanValue(const char *word, const char **end)
{
	int c;
	const char *p2;
	int acc = 0;
	int prev = 0;
	int value;
	int subtract = 0x7fff;
	int repeat = 0;

	static const char roman_numbers[] = "ixcmvld";
	static const int roman_values[] = { 1, 10, 100, 1000, 5, 50, 500 };

	while ((c = (unsigned char)*word) != ' ' && c) {
		word++;
		if ((p2 = strchr(roman_numbers, c)) == NULL)
			return 0;

		value = roman_values[p2 - roman_numbers];
		if (value == prev) {
			repeat++;
			if (repeat >= 3)
				return 0;
		} else
			repeat = 0;

		if ((prev > 1) && (prev != 10) && (prev != 100)) {
			if (value >= prev)
				return 0;
		}
		if ((prev != 0) && (prev < value)) {
			if (((acc % 10) != 0) || ((prev*10) < value))
				return 0;
			subtract = prev;
			value -= subtract;
		} else if (value >= subtract)
			return 0;
		else
			acc += prev;
		prev = value;
	}
	*end = word;
	return acc + prev;
}

// NUM2_RANGE_FROM: the Roman number that ends the range this one starts ("XVI-XIX"), or 0.
static int RomanRangeEnd(Translator *tr, const char *after_word, const WORD_TAB *wtab, int wtab_remaining, int from)
{
	const char *end;
	if (!(tr->langopts.numbers2 & NUM2_RANGE_FROM) || (wtab_remaining < 2) || !(wtab[0].flags & FLAG_HYPHEN_AFTER))
		return 0;
	if ((tr->langopts.numbers & NUM_ROMAN_CAPITALS) && !(wtab[1].flags & FLAG_ALL_UPPER))
		return 0;
	const int to = RomanValue(NextWord(after_word), &end);
	return ((to > from) && (to <= tr->langopts.max_roman)) ? to : 0;
}

// "SARS-CoV-ийн": is the word written onto the letters of the word before it, as the capital that ends a name in
// mixed case is? Not after a hyphen ("VIII-X") or a bracket ("Au(I)").
static bool IsWrittenOntoWordBefore(const WORD_TAB *wtab)
{
	return !(wtab[0].flags & FLAG_FIRST_WORD) && !(wtab[-1].flags & FLAG_HYPHEN_AFTER) && (wtab[-1].length > 0)
	       && (wtab[0].sourceix == wtab[-1].sourceix + wtab[-1].length);
}

int TranslateRoman(Translator *tr, char *word, char *ph_out, char *ph_out_end, WORD_TAB *wtab, int wtab_remaining)
{
	char *p;
	int acc;
	char *word_start;
	int num_control = 0;
	unsigned int flags[2];
	char ph_roman[30];
	char number_chars[N_WORD_BYTES];

	ph_out[0] = 0;
	flags[0] = 0;
	flags[1] = 0;

	if (((tr->langopts.numbers & NUM_ROMAN_CAPITALS) && !(wtab[0].flags & FLAG_ALL_UPPER)) || IsDigit09(word[-2]))
		return 0; // not '2xx'

	word_start = word;
	const char *word_end;
	acc = RomanValue(word, &word_end);
	if (acc == 0)
		return 0;
	word = (char *)word_end;
	if (*word == ' ')
		word++;

	const int range_end = RomanRangeEnd(tr, word, wtab, wtab_remaining, acc);

	if ((word_start[1] == ' ') && (range_end == 0)) {
		// allow a single letter Roman ordinal followed by dot, or a Latin letter before a word
		// in the language's own script (not the capital that ends a name in mixed case, "SARS-CoV-ийн");
		// otherwise only one letter, don't speak as a Roman Number
		if (!(((tr->langopts.numbers & (NUM_ROMAN_CAPITALS | NUM_ROMAN_ORDINAL | NUM_ORDINAL_DOT)) && (wtab[0].flags & FLAG_HAS_DOT))
		      || ((tr->langopts.numbers2 & NUM2_ROMAN_SINGLE_NATIVE) && (NextWordLetter(&word_start[2]) > 0x24f)
		          && !IsWrittenOntoWordBefore(wtab))))
			return 0;
	}

	if (IsDigit09(word[0]))
		return 0; // e.g. 'xx2'

	if (acc < tr->langopts.min_roman)
		return 0;

	if (acc > tr->langopts.max_roman)
		return 0;

	Lookup(tr, "_roman", ph_roman, sizeof(ph_roman)); // precede by "roman" if _rom is defined in *_list
	p = &ph_out[0];

	if ((tr->langopts.numbers & NUM_ROMAN_AFTER) == 0) {
		strcpy(ph_out, ph_roman);
		p = &ph_out[strlen(ph_roman)];
	} else {
		ph_out_end -= strlen(ph_roman);
	}

	if (range_end > 0) {
		sprintf(number_chars, "  %d - %d    ", acc, range_end); // "XVI-XIX зуун": read as the range of numbers 16-19
		wtab[1].flags &= ~FLAG_HYPHEN; // the second number is a word of its own, as in "16-19"
	} else
		sprintf(number_chars, "  %d %s    ", acc, tr->langopts.roman_suffix);

	if (word[0] == '.') {
		// dot has not been removed.  This implies that there was no space after it
		return 0;
	}

	if (CheckDotOrdinal(tr, word_start, word, wtab, wtab_remaining, 1))
		wtab[0].flags |= FLAG_ORDINAL;

	if ((tr->langopts.numbers & NUM_ROMAN_ORDINAL) && (range_end == 0)) {
		if (tr->translator_name == L('h', 'u')) {
			if (!(wtab[0].flags & FLAG_ORDINAL)) {
				if ((wtab[0].flags & FLAG_HYPHEN_AFTER) && hu_number_e(word, 0, acc)) {
					// should use the 'e' form of the number
					num_control |= 1;
				} else
					return 0;
			}
		} else
			wtab[0].flags |= FLAG_ORDINAL;
	}

	tr->prev_dict_flags[0] = 0;
	tr->prev_dict_flags[1] = 0;
	TranslateNumber(tr, &number_chars[2], p, ph_out_end, flags, wtab, wtab_remaining, num_control);

	if (tr->langopts.numbers & NUM_ROMAN_AFTER)
		strcat(ph_out, ph_roman);

	if ((wtab[0].flags & FLAG_HYPHEN_AFTER) && IsHyphenOrdinalIndicator(tr, word)) {
		// "XX-р": the Roman number is already ordinal, don't speak the indicator
		dictionary_skipwords = 1;
		return 2;
	}
	return 1;
}

static const char *M_Variant(int value)
{
	// returns M, or perhaps MA or MB for some cases

	bool teens = false;

	if (((value % 100) > 10) && ((value % 100) < 20))
		teens = true;

	switch (translator->langopts.numbers2 & NUM2_THOUSANDS_VAR_BITS)
	{
	case NUM2_THOUSANDS_VAR1: // lang=ru
		if (teens == false) {
			if ((value % 10) == 1)
				return "1MA";
			if (((value % 10) >= 2) && ((value % 10) <= 4))
				return "0MA";
		}
		break;
	case NUM2_THOUSANDS_VAR2: // lang=cs,sk
		if ((value >= 2) && (value <= 4))
			return "0MA";
		break;
	case NUM2_THOUSANDS_VAR3: // lang=pl
		if ((teens == false) && (((value % 10) >= 2) && ((value % 10) <= 4)))
			return "0MA";
		break;
	case NUM2_THOUSANDS_VAR4: // lang=lt
		if ((teens == true) || ((value % 10) == 0))
			return "0MB";
		if ((value % 10) == 1)
			return "0MA";
		break;
	case NUM2_THOUSANDS_VAR5: // lang=bs,hr,sr
		if (teens == false) {
			if ((value % 10) == 1)
				return "1M";
			if (((value % 10) >= 2) && ((value % 10) <= 4))
				return "0MA";
		}
		break;
	}
	return "0M";
}

static int LookupThousands(Translator *tr, int value, int thousandplex, int thousands_exact, char *ph_out)
{
	// thousands_exact:  bit 0  no hundreds,tens,or units,  bit 1  ordinal numberr
	int found;
	int found_value = 0;
	char string[26];
	char ph_of[12];
	char ph_thousands[N_PHONEME_BYTES];
	char ph_buf[N_PHONEME_BYTES];

	ph_of[0] = 0;

	// first look for a match with the exact value of thousands
	if (value > 0) {
		if (thousands_exact & 1) {
			if (thousands_exact & 2) {
				// ordinal number
				sprintf(string, "_%dM%do", value, thousandplex);
				found_value = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
			if (!found_value && (number_control & 1) && !(number_control & 4)) {
				// look for the 'e' variant, not before an ending with н ("1000-ны" мянганы)
				sprintf(string, "_%dM%de", value, thousandplex);
				found_value = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
			if (!found_value) {
				// is there a different pronunciation if there are no hundreds,tens,or units ? (LANG=ta)
				sprintf(string, "_%dM%dx", value, thousandplex);
				found_value = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
		}
		if (found_value == 0) {
			sprintf(string, "_%dM%d", value, thousandplex);
			found_value = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
		}
	}

	if (found_value == 0) {
		if ((value % 100) >= 20)
			Lookup(tr, "_0of", ph_of, sizeof(ph_of));

		found = 0;
		if (thousands_exact & 1) {
			if (thousands_exact & 2) {
				// ordinal number
				sprintf(string, "_%s%do", M_Variant(value), thousandplex);
				found = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
			if (!found && (number_control & 16)) {
				sprintf(string, "_%s%dv", M_Variant(value), thousandplex); // "1000-аас" мянгаас
				found = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
			if (!found && (number_control & 4)) {
				sprintf(string, "_%s%dd", M_Variant(value), thousandplex); // "1000-нд" мянганд: the linking form
				found = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
			if (!found && (number_control & 1) && !(number_control & 4)) {
				// look for the 'e' variant, not before an ending with н ("1000-ны" мянганы)
				sprintf(string, "_%s%de", M_Variant(value), thousandplex);
				found = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
			if (!found) {
				// is there a different pronunciation if there are no hundreds,tens,or units ?
				sprintf(string, "_%s%dx", M_Variant(value), thousandplex);
				found = Lookup(tr, string, ph_thousands, sizeof(ph_thousands));
			}
		}
		if (found == 0) {
			sprintf(string, "_%s%d", M_Variant(value), thousandplex);

			if (Lookup(tr, string, ph_thousands, sizeof(ph_thousands)) == 0) {
				if (thousandplex > 3) {
					sprintf(string, "_0M%d", thousandplex-1);
					if (Lookup(tr, string, ph_buf, sizeof(ph_buf)) == 0) {
						// say "millions" if this name is not available and neither is the next lower
						Lookup(tr, "_0M2", ph_thousands, sizeof(ph_thousands));
						speak_missing_thousands = 3;
					}
				}
				if (ph_thousands[0] == 0) {
					// repeat "thousand" if higher order names are not available
					sprintf(string, "_%dM1", value);
					if ((found_value = Lookup(tr, string, ph_thousands, sizeof(ph_thousands))) == 0)
						Lookup(tr, "_0M1", ph_thousands, sizeof(ph_thousands));
					speak_missing_thousands = 2;
				}
			}
		}
	}
	sprintf(ph_out, "%s%s", ph_of, ph_thousands);

	if ((value == 1) && (thousandplex == 1) && (tr->langopts.numbers & NUM_OMIT_1_THOUSAND))
		return 1;

	return found_value;
}

static int LookupNum2(Translator *tr, int value, int thousandplex, const int control, char *ph_out)
{
	// Lookup a 2 digit number
	// control bit 0: ordinal number
	// control bit 1: final tens and units (not number of thousands) (use special form of '1', LANG=de "eins")
	// control bit 2: tens and units only, no higher digits
	// control bit 3: use feminine form of '2' (for thousands
	// control bit 4: speak zero tens
	// control bit 5: variant of ordinal number (lang=hu)
	//         bit 8   followed by decimal fraction
	//         bit 9: use #f form for both tens and units (lang=ml)

	int found;
	int ix;
	int units;
	int tens;
	int is_ordinal;
	int used_and = 0;
	int found_ordinal = 0;
	int next_phtype;
	int ord_type = 'o';
	char string[14]; // for looking up entries in *_list
	char ph_ordinal[20];
	char ph_tens[50];
	char ph_digits[50];
	char ph_and[12];

	units = value % 10;
	tens = value / 10;

	found = 0;
	ph_ordinal[0] = 0;
	ph_tens[0] = 0;
	ph_digits[0] = 0;
	ph_and[0] = 0;

	if (control & 0x20)
		ord_type = 'q';

	is_ordinal = control & 1;

	if ((control & 2) && (n_digit_lookup == 2)) {
		// pronunciation of the final 2 digits has already been found
		strcpy(ph_out, digit_lookup);
	} else {
		if (digit_lookup[0] == 0) {
			// is there a special pronunciation for this 2-digit number
			if (control & 8) {
				// is there a feminine or thousands-variant form?
				sprintf(string, "_%dfx", value);
				if ((found = Lookup(tr, string, ph_digits, sizeof(ph_digits))) == 0) {
					sprintf(string, "_%df", value);
					found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
				}
			} else if (is_ordinal) {
				strcpy(ph_ordinal, ph_ordinal2);

				if (control & 4) {
					sprintf(string, "_%d%cx", value, ord_type); // LANG=hu, special word for 1. 2. when there are no higher digits
					if ((found = Lookup(tr, string, ph_digits, sizeof(ph_digits))) != 0) {
						if (ph_ordinal2x[0] != 0)
							strcpy(ph_ordinal, ph_ordinal2x); // alternate pronunciation (lang=an)
					}
				}
				if (found == 0) {
					sprintf(string, "_%d%c", value, ord_type);
					found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
				}
				found_ordinal = found;
			}

			if (found == 0) {
				if (control & 2) {
					// the final tens and units of a number
					if (number_control & 32) {
						sprintf(string, "_%di", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if (number_control & 64) {
						sprintf(string, "_%du", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if ((number_control & 16) && !found) {
						sprintf(string, "_%dv", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if (number_control & 8) {
						sprintf(string, "_%dg", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if ((number_control & 4) && !found) {
						sprintf(string, "_%dd", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if ((number_control & 1) && !found && (control & 4)) {
						// 'ex' variant for a number with no higher digits (Mongolian "1 цаг" нэг, but "21 цаг" хорин нэгэн)
						sprintf(string, "_%dex", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if ((number_control & 1) && !found) {
						// look for 'e' variant
						sprintf(string, "_%de", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
				} else {
					// followed by hundreds or thousands etc
					if ((tr->langopts.numbers2 & NUM2_ORDINAL_AND_THOUSANDS) && (thousandplex <= 1))
						sprintf(string, "_%do", value); // LANG=TA
					else
						sprintf(string, "_%da", value);
					found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
				}

				if (!found) {
					if ((is_ordinal) && (tr->langopts.numbers2 & NUM2_NO_TEEN_ORDINALS)) {
						// don't use numbers 10-99 to make ordinals, always use _1Xo etc (lang=pt)
					} else {
						sprintf(string, "_%d", value);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
				}
			}
		}

		// no, speak as tens+units

		if ((value < 10) && (control & 0x10)) {
			// speak leading zero
			Lookup(tr, "_0", ph_tens, sizeof(ph_tens));
		} else {
			if (found)
				ph_tens[0] = 0;
			else {
				if (is_ordinal) {
					sprintf(string, "_%dX%c", tens, ord_type);
					if (Lookup(tr, string, ph_tens, sizeof(ph_tens)) != 0) {
						found_ordinal = 1;

						if ((units != 0) && (tr->langopts.numbers2 & NUM2_MULTIPLE_ORDINAL)) {
							// Use the ordinal form of tens as well as units. Add the ordinal ending
							strcat(ph_tens, ph_ordinal2);
						}
					}
				}
				if (found_ordinal == 0) {
					if (control & 0x200)
						sprintf(string, "_%dXf", tens);
					else
						sprintf(string, "_%dX", tens);
					Lookup(tr, string, ph_tens, sizeof(ph_tens));
				}

				if ((ph_tens[0] == 0) && (tr->langopts.numbers & NUM_VIGESIMAL)) {
					// tens not found,  (for example) 73 is 60+13
					units = (value % 20);
					sprintf(string, "_%dX", tens & 0xfe);
					Lookup(tr, string, ph_tens, sizeof(ph_tens));
				}

				ph_digits[0] = 0;
				if (units > 0) {
					found = 0;

					if ((control & 2) && (digit_lookup[0] != 0)) {
						// we have an entry for this digit (possibly together with the next word)
						strcpy(ph_digits, digit_lookup);
						found_ordinal = 1;
						ph_ordinal[0] = 0;
					} else {
						if (control & 8) {
							// is there a variant form of this number?
							sprintf(string, "_%df", units);
							found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
						}
						if ((is_ordinal) && ((tr->langopts.numbers & NUM_SWAP_TENS) == 0)) {
							// ordinal
							sprintf(string, "_%d%c", units, ord_type);
							if ((found = Lookup(tr, string, ph_digits, sizeof(ph_digits))) != 0)
								found_ordinal = 1;
						}
						if (found == 0) {
							if ((number_control & (1 | 16)) && (control & 2)) {
								// look for 'e' variant
								if (number_control & 64) {
									sprintf(string, "_%du", units);
									found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
								}
								if ((number_control & 16) && !found) {
									sprintf(string, "_%dv", units);
									found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
								}
								if (number_control & 8) {
									sprintf(string, "_%dg", units);
									found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
								}
								if ((number_control & 4) && !found) {
									sprintf(string, "_%dd", units);
									found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
								}
								if (!found && (number_control & 1)) {
									sprintf(string, "_%de", units);
									found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
								}
							} else if (((control & 2) == 0) || ((tr->langopts.numbers & NUM_SWAP_TENS) != 0)) {
								// followed by hundreds or thousands (or tens)
								if ((tr->langopts.numbers2 & NUM2_ORDINAL_AND_THOUSANDS) && (thousandplex <= 1))
									sprintf(string, "_%do", units);  // LANG=TA,  only for 100s, 1000s
								else
									sprintf(string, "_%da", units);
								found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
							}
						}
						if (found == 0) {
							sprintf(string, "_%d", units);
							Lookup(tr, string, ph_digits, sizeof(ph_digits));
						}
					}
				}
			}
		}

		if ((is_ordinal) && (found_ordinal == 0) && (ph_ordinal[0] == 0)) {
			if ((value >= 20) && (((value % 10) == 0) || (tr->langopts.numbers & NUM_SWAP_TENS)))
				Lookup(tr, "_ord20", ph_ordinal, sizeof(ph_ordinal));
			if (ph_ordinal[0] == 0)
				Lookup(tr, "_ord", ph_ordinal, sizeof(ph_ordinal));
		}

		if ((tr->langopts.numbers & (NUM_SWAP_TENS | NUM_AND_UNITS)) && (ph_tens[0] != 0) && (ph_digits[0] != 0)) {
			Lookup(tr, "_0and", ph_and, sizeof(ph_and));

			if ((is_ordinal) && (tr->langopts.numbers2 & NUM2_ORDINAL_NO_AND))
				ph_and[0] = 0;

			if (tr->langopts.numbers & NUM_SWAP_TENS)
				sprintf(ph_out, "%s%s%s%s", ph_digits, ph_and, ph_tens, ph_ordinal);
			else
				sprintf(ph_out, "%s%s%s%s", ph_tens, ph_and, ph_digits, ph_ordinal);
			used_and = 1;
		} else {
			if (tr->langopts.numbers & NUM_SINGLE_VOWEL) {
				// remove vowel from the end of tens if units starts with a vowel (LANG=Italian)
				if (((ix = strlen(ph_tens)-1) >= 0) && (ph_digits[0] != 0)) {
					if ((next_phtype = phoneme_tab[(unsigned int)(ph_digits[0])]->type) == phSTRESS)
						next_phtype = phoneme_tab[(unsigned int)(ph_digits[1])]->type;

					if ((phoneme_tab[(unsigned int)(ph_tens[ix])]->type == phVOWEL) && (next_phtype == phVOWEL))
						ph_tens[ix] = 0;
				}
			}

			if ((tr->langopts.numbers2 & NUM2_ORDINAL_DROP_VOWEL) && (ph_ordinal[0] != 0)) {
				ix = sprintf(ph_out, "%s%s", ph_tens, ph_digits);
				if ((ix > 0) && (phoneme_tab[(unsigned char)(ph_out[ix-1])]->type == phVOWEL))
					ix--;
				sprintf(&ph_out[ix], "%s", ph_ordinal);
			} else
				sprintf(ph_out, "%s%s%s", ph_tens, ph_digits, ph_ordinal);
		}
	}

	if (tr->langopts.numbers & NUM_SINGLE_STRESS_L) {
		// only one primary stress, on the first part (tens)
		found = 0;
		for (ix = 0; ix < (signed)strlen(ph_out); ix++) {
			if (ph_out[ix] == phonSTRESS_P) {
				if (found)
					ph_out[ix] = phonSTRESS_3;
				else
					found = 1;
			}
		}
	} else if (tr->langopts.numbers & NUM_SINGLE_STRESS) {
		// only one primary stress
		found = 0;
		for (ix = strlen(ph_out)-1; ix >= 0; ix--) {
			if (ph_out[ix] == phonSTRESS_P) {
				if (found)
					ph_out[ix] = phonSTRESS_3;
				else
					found = 1;
			}
		}
	}
	return used_and;
}

static int LookupNum3(Translator *tr, int value, char *ph_out, bool suppress_null, int thousandplex, int control)
{
	// Translate a 3 digit number
	//  control  bit 0,  previous thousands
	//           bit 1,  ordinal number
	//           bit 5   variant form of ordinal number
	//           bit 8   followed by decimal fraction
	//           bit 10  feminine number

	int found;
	int hundreds;
	int tensunits;
	int x;
	int ix;
	int exact;
	int ordinal;
	int tplex;
	bool say_zero_hundred = false;
	bool say_one_hundred;
	char string[14]; // for looking up entries in **_list
	char buf1[100];
	char buf2[100];
	char ph_100[N_PHONEME_BYTES];
	char ph_10T[N_PHONEME_BYTES];
	char ph_digits[50];
	char ph_thousands[211];
	char ph_hundred_and[12];
	char ph_thousand_and[12];

	ordinal = control & 0x22;
	hundreds = value / 100;
	tensunits = value % 100;
	buf1[0] = 0;

	ph_thousands[0] = 0;
	ph_thousand_and[0] = 0;

	if ((tr->langopts.numbers & NUM_ZERO_HUNDRED) && ((control & 1) || (hundreds >= 10)))
		say_zero_hundred = true; // lang=vi

	if ((hundreds > 0) || say_zero_hundred) {
		found = 0;
		if (ordinal && (tensunits == 0)) {
			// ordinal number, with no tens or units
			found = Lookup(tr, "_0Co", ph_100, sizeof(ph_100));
		}
		if (found == 0) {
			if (tensunits == 0) {
				// special form for exact hundreds?
				found = Lookup(tr, "_0C0", ph_100, sizeof(ph_100));
			}
			if (!found)
				Lookup(tr, "_0C", ph_100, sizeof(ph_100));
		}

		if (((tr->langopts.numbers & NUM_1900) != 0) && (hundreds == 19)) {
			// speak numbers such as 1984 as years: nineteen-eighty-four
		} else if (hundreds >= 10) {
			ph_digits[0] = 0;

			exact = 0;
			if ((value % 1000) == 0)
				exact = 1;

			tplex = thousandplex+1;
			if (tr->langopts.numbers2 & NUM2_MYRIADS)
				tplex = 0;

			if (LookupThousands(tr, hundreds / 10, tplex, exact | ordinal, ph_10T) == 0) {
				x = 0;
				if (tr->langopts.numbers2 & (1 << tplex) && tplex <= 3)
					x = 8; // use variant (feminine) for before thousands and millions
				if (tr->translator_name == L('m', 'l'))
					x = 0x208;
				LookupNum2(tr, hundreds/10, thousandplex, x, ph_digits);
			}

			if (tr->langopts.numbers2 & NUM2_SWAP_THOUSANDS)
				sprintf(ph_thousands, "%s%c%s%c", ph_10T, phonEND_WORD, ph_digits, phonEND_WORD);
			else
				sprintf(ph_thousands, "%s%c%s%c", ph_digits, phonEND_WORD, ph_10T, phonEND_WORD);

			hundreds %= 10;
			if ((hundreds == 0) && (say_zero_hundred == false))
				ph_100[0] = 0;
			suppress_null = true;
			control |= 1;
		}

		ph_digits[0] = 0;

		if ((hundreds > 0) || say_zero_hundred) {
			if ((tr->langopts.numbers & NUM_AND_HUNDRED) && ((control & 1) || (ph_thousands[0] != 0)))
				Lookup(tr, "_0and", ph_thousand_and, sizeof(ph_thousand_and));

			suppress_null = true;

			found = 0;
			if ((ordinal)
			    && ((tensunits == 0) || (tr->langopts.numbers2 & NUM2_MULTIPLE_ORDINAL))) {
				// ordinal number
				sprintf(string, "_%dCo", hundreds);
				found = Lookup(tr, string, ph_digits, sizeof(ph_digits));

				if ((tr->langopts.numbers2 & NUM2_MULTIPLE_ORDINAL) && (tensunits > 0)) {
					// Use ordinal form of hundreds, as well as for tens and units
					// Add ordinal suffix to the hundreds
					strcat(ph_digits, ph_ordinal2);
				}
			}

			if ((hundreds == 0) && say_zero_hundred)
				Lookup(tr, "_0", ph_digits, sizeof(ph_digits));
			else {
				if ((hundreds == 1) && (tr->langopts.numbers2 & NUM2_OMIT_1_HUNDRED_ONLY) && ((control & 1) == 0)) {
					// only look for special 100 if there are previous thousands
				} else {
					// NUM2_ATTRIBUTIVE: an exact n00 before a scale word or noun is attributive
					// (Mongolian ends a number with зуу but says таван зуун мянга).
					bool attributive_n00 = (tr->langopts.numbers2 & NUM2_ATTRIBUTIVE)
					    && ((thousandplex > 0) || (number_control & 1)) && !(number_control & 4); // "100-нд" зуунд
					if ((!found) && (tensunits == 0) && (number_control & 16)) {
						sprintf(string, "_%dC0v", hundreds); // "100-аас" зуугаас
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}
					if ((!found) && (tensunits == 0) && !attributive_n00) {
						// is there a special pronunciation for exactly n00 ?
						sprintf(string, "_%dC0", hundreds);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));
					}

					if (!found) {
						sprintf(string, "_%dC", hundreds);
						found = Lookup(tr, string, ph_digits, sizeof(ph_digits));  // is there a specific pronunciation for n-hundred ?
					}
				}

				if (found)
					ph_100[0] = 0;
				else {
					say_one_hundred = true;
					if (hundreds == 1) {
						if ((tr->langopts.numbers & NUM_OMIT_1_HUNDRED) != 0)
							say_one_hundred = false;
					}

					if (say_one_hundred == true)
						LookupNum2(tr, hundreds, thousandplex, 0, ph_digits);
				}
			}
		}

		snprintf(buf1, sizeof(buf1), "%s%s%s%s", ph_thousands, ph_thousand_and, ph_digits, ph_100);
	}

	ph_hundred_and[0] = 0;
	if (tensunits > 0) {
		if ((control & 2) && (tr->langopts.numbers2 & NUM2_MULTIPLE_ORDINAL)) {
			// Don't use "and" if we apply ordinal to both hundreds and units
		} else {
			if ((value > 100) || ((control & 1) && (thousandplex == 0))) {
				if ((tr->langopts.numbers & NUM_HUNDRED_AND) || ((tr->langopts.numbers & NUM_HUNDRED_AND_DIGIT) && (tensunits < 10)))
					Lookup(tr, "_0and", ph_hundred_and, sizeof(ph_hundred_and));
			}
			if ((tr->langopts.numbers & NUM_THOUSAND_AND) && (hundreds == 0) && ((control & 1) || (ph_thousands[0] != 0)))
				Lookup(tr, "_0and", ph_hundred_and, sizeof(ph_hundred_and));
		}
	}

	buf2[0] = 0;

	if ((tensunits != 0) || (suppress_null == false)) {
		x = 0;
		if (thousandplex == 0) {
			x = 2; // allow "eins" for 1 rather than "ein"
			if (control & 0x400)
				x |= 8; // use feminine form
			if (ordinal)
				x = 3; // ordinal number
			if ((value < 100) && !(control & 1))
				x |= 4; // tens and units only, no higher digits
			if (ordinal & 0x20)
				x |= 0x20; // variant form of ordinal number
		} else if (tr->langopts.numbers2 & (1 << thousandplex) && thousandplex <= 3)
			x = 8; // use variant (feminine) for before thousands and millions

		if ((tr->translator_name == L('m', 'l')) && (thousandplex == 1))
			x |= 0x208; // use #f form for both tens and units

		if ((tr->langopts.numbers2 & NUM2_ZERO_TENS) && ((control & 1) || (hundreds > 0))) {
			// LANG=zh,
			x |= 0x10;
		}

		if (LookupNum2(tr, tensunits, thousandplex, x | (control & 0x100), buf2) != 0) {
			if (tr->langopts.numbers & NUM_SINGLE_AND)
				ph_hundred_and[0] = 0; // don't put 'and' after 'hundred' if there's 'and' between tens and units
		}
	} else {
		if (ph_ordinal2[0] != 0) {
			ix = strlen(buf1);
			if ((ix > 0) && (buf1[ix-1] == phonPAUSE_SHORT))
				buf1[ix-1] = 0; // remove pause before adding ordinal suffix
			strcpy(buf2, ph_ordinal2);
		}
	}

	sprintf(ph_out, "%s%s%c%s", buf1, ph_hundred_and, phonEND_WORD, buf2);

	return 0;
}

static bool LookupDecimal(Translator *tr, const char *digits, int count, char *ph_out, size_t size)
{
	// Translate the numerator in groups without overflowing an integer.
	int group_len = (count - 1) % 3 + 1;
	int group = (count - 1) / 3;
	int control = (tr->langopts.numbers2 & NUM2_FRACTION_FEMININE) ? 0x400 : 0;
	size_t used = 0;
	char number[N_WORD_PHONEMES];
	char scale[N_WORD_PHONEMES];

	ph_out[0] = 0;
	if (group > 10)
		return false; // beyond the supported thousandplex names
	while (count > 0) {
		int value = 0;
		for (int ix = 0; ix < group_len; ix++)
			value = value * 10 + *digits++ - '0';
		count -= group_len;
		if ((value != 0) || ((group == 0) && (used == 0))) {
			scale[0] = 0;
			bool exact = group > 0 && LookupThousands(tr, value, group, 0, scale);
			number[0] = 0;
			if (!exact)
				LookupNum3(tr, value, number, false, group, control);
			size_t len = strlen(number) + strlen(scale) + (group > 0 ? (exact ? 1 : 2) : 0);
			if (used + len + 1 > size)
				return false;
			if (group > 0) {
				if (exact)
					sprintf(ph_out + used, "%s%c", scale, phonEND_WORD);
				else if (tr->langopts.numbers2 & NUM2_SWAP_THOUSANDS)
					sprintf(ph_out + used, "%s%c%s%c", scale, phonEND_WORD, number, phonEND_WORD);
				else
					sprintf(ph_out + used, "%s%c%s%c", number, phonEND_WORD, scale, phonEND_WORD);
			} else
				strcpy(ph_out + used, number);
			used += len;
			control |= 1;
		}
		group--;
		group_len = 3;
	}
	return true;
}

static bool CheckThousandsGroup(char *word, int group_len)
{
	// Is this a group of 3 digits which looks like a thousands group?
	int ix;

	for (ix = 0; ix < group_len; ix++) {
		if (!IsDigit09(word[ix]))
			return false;
	}

	if (IsDigit09(word[group_len]) || IsDigit09(word[-1]))
		return false;

	return true;
}

// A sign that is read as a noun, so the number before it is attributive ("5%" таван хувь, "25°C" хорин таван хэм, "500₮").
static bool IsUnitSign(int c)
{
	return (c == '%') || (c == '$') || (c == 0xb0) || (c == 0x2103) || (c == 0x20ac) || (c == 0x20ae) || (c == 0xa3) || (c == 0xa5); // ° ℃ € ₮ £ ¥
}

// Is the word (up to its space) in the NULL-terminated list? A language without the list has no such words.
static bool IsListedWord(const char * const *list, const char *word)
{
	int len = 0;
	if (list == NULL)
		return false;
	while ((word[len] != 0) && (word[len] != ' '))
		len++;
	for (const char * const *w = list; *w != NULL; w++) {
		if (((int)strlen(*w) == len) && (memcmp(word, *w, len) == 0))
			return true;
	}
	return false;
}

// A particle that is not a noun, so a number before it keeps its plain form ("5 юм" тав юм).
static bool IsAttributiveStopWord(Translator *tr, const char *word)
{
	return IsListedWord(tr->langopts.attributive_stop_words, word);
}

// Is the word (up to its space) an ordinal: does it hold one of the language's ordinal_word_parts ("гуравдугаар")?
static bool IsOrdinalWord(Translator *tr, const char *word)
{
	if (tr->langopts.ordinal_word_parts == NULL)
		return false;
	const size_t len = strcspn(word, " ");
	for (const char * const *part = tr->langopts.ordinal_word_parts; *part != NULL; part++) {
		const size_t part_len = strlen(*part);
		for (size_t ix = 0; ix + part_len <= len; ix++) {
			if (memcmp(&word[ix], *part, part_len) == 0)
				return true;
		}
	}
	return false;
}

// A number written onto a letter ("А4 цаас") or hyphenated to a word ("Ми-8 нисдэг тэрэг", "covid-19 халдвар")
// is part of a name and does not count the noun after it.
static bool IsNameNumber(const char *word, const WORD_TAB *wtab)
{
	int c_before;
	const char *before = &word[-1];
	const bool spaced_hyphen = (before[-1] == '-') && (before[-2] == ' '); // "ми - 8"

	if (wtab[0].flags & FLAG_FIRST_WORD)
		return false;
	// "H.265 стандарт": the dot after a Latin letter is a space here, and the number's place in the text is inside the
	// token of the word before. Not after a Cyrillic letter: "байна.5 хүн" is a sentence end typed without a space.
	if ((before[-1] == ' ') && ((before[-2] | 0x20) >= 'a') && ((before[-2] | 0x20) <= 'z')
	    && (wtab[0].sourceix < wtab[-1].sourceix + wtab[-1].length))
		return true;
	if (spaced_hyphen)
		before -= 2;
	utf8_in2(&c_before, before - 1, 1);
	if (!IsAlpha(c_before))
		return false; // also each part of a split long number: its table is a copy with no word before it
	if (c_before == 0x445) { // х
		const char *before_letter = before - 3;
		if (*before_letter == ' ')
			before_letter--;
		if (IsDigit09(*before_letter))
			return false; // "4х100 метр": the letter is a multiplication sign between two numbers
	}
	// "нийт  5 хүн", "нийт /5 хүн": the text had a space or a sign between them
	return spaced_hyphen || (wtab[0].sourceix == wtab[-1].sourceix + wtab[-1].length);
}

// "1934 онд", "2020 оны": is the next word он with or without a case ending? Not "онгоц".
static bool IsYearWord(const char *word)
{
	static const char * const year_words[] = { "он", "онд", "оны", "оноос", "онтой", NULL };
	const size_t len = strcspn(word, " ");

	for (const char * const *year_word = year_words; *year_word != NULL; year_word++) {
		if ((strlen(*year_word) == len) && (memcmp(word, *year_word, len) == 0))
			return true;
	}
	return false;
}

// NUM2_COMMA_DECIMAL: the number of fraction digits when the comma after this number is a decimal comma, else 0.
// "7,4%", "14,3 хувиар", "29,2 сая", "0,5", "0,125", "3,1415" and "4,1-тэй" have one; lists ("1,2,3"), lists of
// dates or ordinals ("17,18-ны", "1,2-р", "1,2 дугаар"), rising round numbers ("60,70 хувь") and thousands groups ("3,141") don't.
// The tokenizer has made "7, 4 %" of "7,4%".
static int CommaDecimalDigits(Translator *tr, const char *word, int n_digits, long value, const WORD_TAB *wtab, int wtab_remaining)
{
	const char *p = &word[n_digits];
	int len_fraction = 0;
	if ((p[0] != ',') || (p[1] != ' '))
		return 0;
	// "25000,5 төгрөг": the last group of a long number, which the caller has split with commas ("25, 000, 5"); it has
	// three digits, and the table entries of the groups are copies of one word
	const bool split_number_group = (n_digits == 3) && (word[-2] == ',') && IsDigit09(word[-3])
	                                && (wtab[-1].sourceix == wtab[0].sourceix);
	if ((word[-2] == ',') && IsDigit09(word[-3]) && !split_number_group)
		return 0; // "1,2,3": the list goes on
	while (IsDigit09(p[2 + len_fraction]))
		len_fraction++;
	const char *next = &p[2 + len_fraction];
	if ((next[0] == ',') && (next[1] == ' ') && IsDigit09(next[2]))
		return 0; // "1,2,3"
	if ((next[0] != ' ') && (next[0] != ',') && (next[0] != 0))
		return 0;
	if (split_number_group && (len_fraction > 2))
		return 0; // "15000,16000 төгрөг": two numbers
	if ((len_fraction == 4) && (n_digits == 4))
		return 0; // "1987,1997": two years
	if (len_fraction > 2) {
		// three digits are a thousands group unless the integer is 0; four or five can't be one
		const bool lone_zero = (value == 0) && (n_digits == 1);
		return ((len_fraction <= 5) && (lone_zero || (len_fraction > 3))) ? len_fraction : 0;
	}
	if (len_fraction < 1)
		return 0;
	const long fraction = atoi(&p[2]);
	if ((len_fraction == 2) && (value >= 10) && (fraction > value) && (value % 10 == 0) && (fraction % 10 == 0))
		return 0; // "60,70 хувь", "20,30 хүн": rising round numbers are a list (a decimal is not written with a final 0); "42,72 %" is a decimal
	while (*next == ' ')
		next++;
	int c;
	int c2 = 0;
	const int c_len = utf8_in(&c, next);
	if (c != 0)
		utf8_in(&c2, next + c_len); // nothing is read after the end of the text
	bool decimal;
	if ((wtab_remaining > 2) && (wtab[2].flags & FLAG_HYPHEN)) {
		// a date or ordinal ending on rising numbers is a list ("17,18-ны", "9,10-нд", "1,2-р"), another ending follows a decimal ("4,1-тэй")
		const bool date_or_ordinal_ending = (c == 0x43d) || ((c == 0x440) && ((c2 == ' ') || (c2 == 0))); // н..., р
		decimal = !(date_or_ordinal_ending && (fraction > value));
	} else if (!iswalpha(c))
		decimal = true; // "0,5", "7,4%", "23,3 °C"
	else
		// "1,2 дугаар", "31,35 дугаар анги": ordinals are a list, unless the second starts with 0 ("114,04 дүгээр өргөрөг")
		decimal = !(IsOrdinalWord(tr, next) && (p[2] != '0'))
		          && !((fraction == value + 1) && IsAttributiveStopWord(tr, next)); // "1,2 гэж": the first and the second
	return decimal ? len_fraction : 0;
}

// Parse a clock time "18 : 27" (the tokenizer spaces a colon) or "18.27" at p.
// Returns the start of the following word, or NULL; *n_words counts the words of the time after the hour.
static const char *ParseClockTime(const char *p, int *hours, int *minutes, int *n_words)
{
	char *end;
	if (!IsDigit09(p[0]))
		return NULL;
	*hours = strtol(p, &end, 10);
	if ((end - p > 2) || (*hours > 24))
		return NULL;
	p = end;
	if ((p[0] == ' ') && (p[1] == ':') && (p[2] == ' ')) {
		p += 3;
		*n_words = 2;
	} else if (p[0] == '.') {
		p++;
		*n_words = 0;
	} else
		return NULL;
	if (!IsDigit09(p[0]) || !IsDigit09(p[1]) || (p[2] != ' '))
		return NULL;
	*minutes = (p[0] - '0') * 10 + (p[1] - '0');
	if (*minutes > 59)
		return NULL;
	p += 2;
	while (*p == ' ')
		p++;
	return p;
}

static void LookupAttributiveWord(Translator *tr, int value, char *ph)
{
	// attributive (арван найман цаг, хорин оны), stressed like a word of its own unless the entry marks it (арван 'тав)
	number_control = 1;
	ph[0] = phonSTRESS_P;
	LookupNum3(tr, value, &ph[1], false, 0, 0);
	if (strchr(&ph[1], phonSTRESS_P) != NULL)
		memmove(ph, &ph[1], strlen(ph));
}

// The word before the one at `word` in the clause text, which ends at a space; NULL at the start of the clause.
// NULL too for the first group of a number split into groups of three: that copy starts with three spaces and the
// clause's words are not before it.
static const char *PreviousWord(const char *word)
{
	const char *start = word - 1; // a space parts the words, two before a number
	if (start[-1] == ' ')
		start--;
	if ((start[-1] == 0) || (start[-1] == ' '))
		return NULL;
	while ((start[-1] != ' ') && (start[-1] != 0))
		start--;
	return start;
}

static bool LookupPrefixedWord(Translator *tr, const char *key_prefix, const char *word, char *ph, int size)
{
	// _min_цагт: the word counts hours, and the minutes take the given word (минутад)
	char key[N_WORD_BYTES];
	int len = 0;
	while ((word[len] != 0) && (word[len] != ' ') && (len < N_WORD_BYTES - 10))
		len++;
	snprintf(key, sizeof(key), "%s%.*s", key_prefix, len, word);
	return Lookup(tr, key, ph, size) != 0;
}

// NUM2_CLOCK: "21:00 цагт" хорин нэгэн цагт, "18:27 цагт" арван найман цаг хорин долоон минутад,
// "10.00-19.00 цагт" арван цагаас арван есөн цагт. Words are clock words if _min_<word> exists.
// Without a clock word it is a time after a word for the time of day or a day of the month, which have a _clock_<word>
// entry: "оройны 16.30 хүртэл" арван зургаан цаг гучин минут, "9-ний 23.00" хорин гурван цаг.
static int TranslateClockTime(Translator *tr, char *word, char *ph_out, char *ph_out_end, unsigned int *flags)
{
	int hours;
	int minutes;
	int n_words;
	int hours2;
	int minutes2;
	int n_words2;
	char ph_min[N_WORD_PHONEMES];
	char ph_hour[N_WORD_PHONEMES];
	char ph_num[N_WORD_PHONEMES];
	const char *next = ParseClockTime(word, &hours, &minutes, &n_words);
	bool range_from = false;
	bool clock_word_follows = true;

	if (next == NULL)
		return 0;
	if ((next[0] == '-') && (next[1] == ' ')) {
		// a range "10.00-19.00 цагт": the second time must be followed by a clock word
		const char *next2 = ParseClockTime(&next[2], &hours2, &minutes2, &n_words2);
		if ((next2 == NULL) || !LookupPrefixedWord(tr, "_min_", next2, ph_min, sizeof(ph_min)))
			return 0;
		range_from = true;
		Lookup(tr, minutes ? "_hour" : "_hour_from", ph_hour, sizeof(ph_hour));
		Lookup(tr, "_min_from", ph_min, sizeof(ph_min));
	} else {
		clock_word_follows = LookupPrefixedWord(tr, "_min_", next, ph_min, sizeof(ph_min));
		if (!clock_word_follows) {
			const char *before = PreviousWord(word);
			if ((before == NULL) || !LookupPrefixedWord(tr, "_clock_", before, ph_num, sizeof(ph_num)) || !Lookup(tr, "_min", ph_min, sizeof(ph_min)))
				return 0;
		}
		Lookup(tr, "_hour", ph_hour, sizeof(ph_hour));
	}

	LookupAttributiveWord(tr, hours, ph_num);
	if (minutes == 0) {
		if (range_from || !clock_word_follows)
			snprintf(ph_out, ph_out_end - ph_out, "%s%c%s%c", ph_num, phonEND_WORD, ph_hour, phonEND_WORD);
		else
			snprintf(ph_out, ph_out_end - ph_out, "%s%c", ph_num, phonEND_WORD); // the clock word follows as it is
	} else {
		char ph_mm[N_WORD_PHONEMES];
		LookupAttributiveWord(tr, minutes, ph_mm);
		snprintf(ph_out, ph_out_end - ph_out, "%s%c%s%c%s%c%s%c", ph_num, phonEND_WORD, ph_hour, phonEND_WORD, ph_mm, phonEND_WORD, ph_min, phonEND_WORD);
		if (!range_from && clock_word_follows)
			n_words++; // the clock word is said as the minute word
	}
	flags[0] |= FLAG_FOUND;
	if (n_words > 0) {
		flags[0] |= FLAG_SKIPWORDS;
		dictionary_skipwords = n_words;
	}
	return 1;
}

static int TranslateNumber_1(Translator *tr, char *word, char *ph_out, char *ph_out_end, unsigned int *flags, WORD_TAB *wtab, int wtab_remaining, int control);

static bool IsDottedSequence(const char *p, char separator)
{
	// two or more numbers of up to three digits follow, each after a separator: the ".1.2" of "3.1.2"
	int n_parts = 0;
	while ((p[0] == separator) && IsDigit09(p[1])) {
		int n_digits = 0;
		for (p++; IsDigit09(*p); p++)
			n_digits++;
		if (n_digits > 3)
			return false;
		n_parts++;
	}
	return n_parts >= 2;
}

// The year of "15.09.2020": after the dot at p come a month, a dot and four digits of a year from 1900 to 2099. Else NULL.
static const char *YearOfDayFirstDate(const char *p)
{
	char *end;

	strtol(&p[1], &end, 10);
	if ((end == &p[1]) || (end - p > 3) || (end[0] != '.'))
		return NULL;
	const char *year = &end[1];
	const long value = strtol(year, &end, 10);
	return ((end - year == 4) && (value >= 1900) && (value < 2100) && (*end != '.')) ? year : NULL;
}

// NUM2_DATE_DOTS: "2020.09.01-ний" is 2020 _date_y (оны), the ordinal month (_9o) _date_m (сарын), then the
// day as a number of its own with its ending; "15.09.2020-нд" is read in that order too; "05.13-ны" (month.day) only
// before a hyphenated ending.
static int TranslateDottedDate(Translator *tr, char *word, int n_digits, long value, char *ph_out, char *ph_out_end, unsigned int *flags, WORD_TAB *wtab, int wtab_remaining)
{
	char *p = &word[n_digits];
	char *end;
	const char *year;
	char day_text[48]; // the day and the text after the date: of "15.09.2020-нд" "15-нд"
	char ph_year[N_WORD_PHONEMES] = "";
	char ph_date_y[20] = "";
	char ph_month[N_WORD_PHONEMES];
	char ph_date_m[20];
	char ph_day[N_WORD_PHONEMES];
	char string[20];
	long month;
	long year_value = 0; // 0: the date has no year

	if ((p[0] != '.') || !IsDigit09(p[1]))
		return 0;
	if ((n_digits == 4) && (value >= 1900) && (value < 2100)) {
		month = strtol(&p[1], &end, 10);
		if ((end - p > 3) || (end[0] != '.') || !IsDigit09(end[1]))
			return 0;
		snprintf(day_text, sizeof(day_text), "   %.30s", end + 1);
		year_value = value;
	} else if ((n_digits <= 2) && ((year = YearOfDayFirstDate(p)) != NULL)) {
		month = strtol(&p[1], NULL, 10);
		year_value = strtol(year, NULL, 10);
		snprintf(day_text, sizeof(day_text), "   %.*s%.30s", n_digits, word, &year[4]);
	} else if ((n_digits == 2) && IsDigit09(p[1]) && IsDigit09(p[2]) && !IsDigit09(p[3])) {
		// "05.13-ны": two-digit fields and an ending with н; "5.13" is a decimal, "3.1-д" an article
		const char *suffix = &p[3];
		while (*suffix == ' ')
			suffix++;
		if ((wtab_remaining < 2) || !(wtab[1].flags & FLAG_HYPHEN) || (memcmp(suffix, "н", 2) != 0))
			return 0;
		month = value;
		snprintf(day_text, sizeof(day_text), "   %.30s", p + 1);
	} else
		return 0;

	p = &day_text[3];
	long day = strtol(p, &end, 10);
	if ((end[0] == ' ') && IsDigit09(end[1]))
		strcpy(end, "    "); // "15.09.2020 100 хүн": the next number is not a thousands group of the day
	if ((month < 1) || (month > 12) || (day < 1) || (day > 31) || (end - p > 2) || IsDigit09(*end) || (*end == '.'))
		return 0;
	sprintf(string, "_%ldo", month);
	if (!Lookup(tr, string, ph_month, sizeof(ph_month)) || !Lookup(tr, "_date_m", ph_date_m, sizeof(ph_date_m)))
		return 0;
	if (year_value != 0) {
		// only now: the lookup changes the form of the next number, which "32.01.2020" is still to be read with
		LookupAttributiveWord(tr, year_value, ph_year);
		Lookup(tr, "_date_y", ph_date_y, sizeof(ph_date_y));
	}
	ph_day[0] = phonSTRESS_P; // a word of its own
	if (!TranslateNumber_1(tr, p, &ph_day[1], ph_day + sizeof(ph_day), flags, wtab, wtab_remaining, 0))
		return 0;
	if (strchr(&ph_day[1], phonSTRESS_P) != NULL)
		memmove(ph_day, &ph_day[1], strlen(ph_day));
	if (ph_year[0] != 0)
		snprintf(ph_out, ph_out_end - ph_out, "%s%c%s%c%c%s%c%s%c%s", ph_year, phonEND_WORD, ph_date_y, phonEND_WORD,
		         phonSTRESS_P, ph_month, phonEND_WORD, ph_date_m, phonEND_WORD, ph_day);
	else
		snprintf(ph_out, ph_out_end - ph_out, "%c%s%c%s%c%s", phonSTRESS_P, ph_month, phonEND_WORD, ph_date_m, phonEND_WORD, ph_day);
	flags[0] |= FLAG_FOUND;
	return 1;
}

static bool PhoneGroup(const char *p)
{
	// four digits and then no more digits
	return IsDigit09(p[0]) && IsDigit09(p[1]) && IsDigit09(p[2]) && IsDigit09(p[3]) && !IsDigit09(p[4]);
}

static int TranslatePhonePairs(Translator *tr, char *word, int n_digits, char *ph_out, char *ph_out_end, unsigned int *flags, int wtab_remaining)
{
	// A phone number (8 digits from 7, 8 or 9: 99112233, 9911-2233, 9911 2233) is read in pairs: ерэн ес, арван нэг ...
	// A second group larger than the first is left to the range reading ("9000-9500").
	char digits[9];
	int skip = 0;

	if ((word[0] < '7') || (word[0] > '9'))
		return 0;
	if (n_digits == 8) {
		if ((word[8] == tr->langopts.decimal_sep) && IsDigit09(word[9]))
			return 0;
		if ((word[5] == '0') && (word[6] == '0') && (word[7] == '0'))
			return 0; // an amount: "75000000 төгрөг"
		memcpy(digits, word, 8);
	} else if (n_digits == 4) {
		// "9911 2233" and "9911-2233" (the hyphen comes as a word of its own: "9911 - 2233")
		const char *p = &word[4];
		bool hyphen = false;
		while (*p == ' ')
			p++;
		if (*p == '-') {
			hyphen = true;
			p++;
			while (*p == ' ')
				p++;
		}
		if ((p == &word[4]) || !PhoneGroup(p) || (wtab_remaining < (hyphen ? 3 : 2)) || (strtol(p, NULL, 10) > strtol(word, NULL, 10)))
			return 0;
		if ((memcmp(&word[2], "00", 2) == 0) && (memcmp(&p[2], "00", 2) == 0))
			return 0; // "7000-5000 жилийн өмнө", "7700-6200 төгрөгөөр": round numbers are years or prices
		memcpy(digits, word, 4);
		memcpy(&digits[4], p, 4);
		skip = hyphen ? 2 : 1;
	} else
		return 0;
	digits[8] = 0;

	char *out = ph_out;
	const int saved_control = number_control;
	number_control = 0; // the plain forms (ес, not the attributive есөн)
	for (int ix = 0; ix < 8; ix += 2) {
		char ph_pair[N_WORD_PHONEMES] = "";
		char ph_zero[20] = "";
		char ph_unit[20] = "";
		char string[8];
		if (digits[ix] == '0') {
			// "05" тэг тав, "00" тэг тэг
			Lookup(tr, "_0", ph_zero, sizeof(ph_zero));
			sprintf(string, "_%c", digits[ix + 1]);
			Lookup(tr, string, ph_unit, sizeof(ph_unit));
			snprintf(ph_pair, sizeof(ph_pair), "%s%c%s", ph_zero, phonEND_WORD, ph_unit);
		} else
			LookupNum2(tr, (digits[ix] - '0') * 10 + digits[ix + 1] - '0', 0, 2, ph_pair); // 2: final tens and units
		static const char pair_pause[2] = { phonPAUSE_SHORT, 0 }; // a short pause between the pairs
		int len = snprintf(out, ph_out_end - out, "%s%s%c", (ix > 0) ? pair_pause : "", ph_pair, phonEND_WORD);
		if ((len < 0) || (len >= ph_out_end - out)) {
			number_control = saved_control;
			return 0;
		}
		out += len;
	}
	number_control = saved_control;
	flags[0] |= FLAG_FOUND;
	if (skip) {
		flags[0] |= FLAG_SKIPWORDS;
		dictionary_skipwords = skip;
	}
	return 1;
}

// The value of the fraction whose digits start at p ("25" is 0.25); *end is set after them.
static double FractionValue(const char *p, const char **end)
{
	double fraction = 0;
	double place = 0.1;
	for (; IsDigit09(*p); p++) {
		fraction += (*p - '0') * place;
		place /= 10;
	}
	*end = p;
	return fraction;
}

// "Зураг 1.5-д", "Хүснэгт 2.3": the number after a word with a _fig_<word> entry is a figure's label. It is read
// with its dot and does not count the noun after it.
static bool IsFigureLabel(Translator *tr, const char *word)
{
	char ph[N_WORD_PHONEMES];
	const char *before = PreviousWord(word);
	return (before != NULL) && LookupPrefixedWord(tr, "_fig_", before, ph, sizeof(ph));
}

// "Windows 10 үйлдлийн систем", "Intel 8086 суурьтай": the number after a Latin-script name of two or more letters is
// part of the name, unless the word after it has a _count_<word> entry ("Radcliffe 23 сая").
static bool IsNumberOfLatinName(Translator *tr, const char *word, const char *next)
{
	char ph[N_WORD_PHONEMES];
	const char *before = PreviousWord(word);
	if ((before == NULL) || !isalpha((unsigned char)before[0]) || !isalpha((unsigned char)before[1])
	    || ((unsigned char)before[0] >= 0x80) || ((unsigned char)before[1] >= 0x80))
		return false;
	return !LookupPrefixedWord(tr, "_count_", next, ph, sizeof(ph));
}

// "3D хэвлэл", "5G сүлжээ", "4K дэлгэц": one capital Latin letter written onto the number makes a label of it
// (123 per 200K sentences). A unit written onto a number has two letters or more ("16GB").
static bool IsLabelWithLetter(const char *next, const WORD_TAB *wtab, int n_digits)
{
	return isalpha((unsigned char)next[0]) && ((unsigned char)next[0] < 0x80) && (next[1] == ' ')
	       && (wtab[1].flags & FLAG_ALL_UPPER) && (wtab[1].sourceix == wtab[0].sourceix + n_digits);
}

// "14.7 дугаар зүйл", "33.1 дэх хэсэг", "хуулийн 3.1-д": the number at `word`, n_digits and a dot and a second number,
// names a law's article and its part when a word with a _sect_<word> entry follows it, or when it follows a word with a
// _law_<word> entry and no word that it could count comes next. Both numbers have up to three digits and no leading zero.
static bool IsSectionNumber(Translator *tr, const char *word, int n_digits, const WORD_TAB *wtab)
{
	char ph[N_WORD_PHONEMES];
	const char *p = &word[n_digits + 1]; // after the dot
	int part_digits = 0;
	if ((n_digits > 3) || (word[0] == '0') || (p[0] == '0'))
		return false;
	for (; IsDigit09(*p); p++)
		part_digits++;
	if ((part_digits > 3) || (p[0] != ' '))
		return false;
	const char *next = p;
	while (*next == ' ')
		next++;
	if (LookupPrefixedWord(tr, "_sect_", next, ph, sizeof(ph)))
		return true;
	int c_next;
	utf8_in(&c_next, next);
	const char *before = PreviousWord(word);
	return (before != NULL) && LookupPrefixedWord(tr, "_law_", before, ph, sizeof(ph))
	       && ((wtab[0].flags & FLAG_HYPHEN_AFTER) || !(IsAlpha(c_next) || IsUnitSign(c_next)));
}

// The dictionary key of an ending whose form follows the number's last spoken part: its unit ("_3fr"), its tens
// ("_20fr"), hundreds ("_0Cfr") or a scale word ("_0Mfr"), with `kind` as the key's last letters.
static void LastSpokenPartKey(char *key, long value, int thousandplex, const char *kind)
{
	if ((thousandplex == 0) && ((value % 10) || (value == 0)))
		sprintf(key, "_%ld%s", value % 10, kind);
	else if ((thousandplex == 0) && (value % 100))
		sprintf(key, "_%ld%s", value % 100, kind);
	else if ((thousandplex == 0) && (value % 1000))
		sprintf(key, "_0C%s", kind);
	else
		sprintf(key, "_0M%s", kind);
}

static int TranslateNumber_1(Translator *tr, char *word, char *ph_out, char *ph_out_end, unsigned int *flags, WORD_TAB *wtab, int wtab_remaining, int control)
{
	//  Number translation with various options
	// the "word" may be up to 4 digits
	// "words" of 3 digits may be preceded by another number "word" for thousands or millions

	int n_digits;
	long value;
	int ix;
	int digix;
	unsigned char c;
	bool suppress_null = false;
	int decimal_point = 0;
	int fraction_control = 0; // number_control bits for a decimal fraction's last unit
	int thousandplex = 0;
	int thousands_exact = 1;
	int thousands_inc = 0;
	int prev_thousands = 0;
	int ordinal = 0;
	long this_value;
	int decimal_count;
	int max_decimal_count;
	int decimal_mode;
	bool fraction_suffix;
	int suffix_ix;
	int skipwords = 0;
	int group_len;
	int len;
	char *p;
	char string[32]; // for looking up entries in **_list
	char buf1[100];
	char ph_append[50];
	char ph_buf[200];
	char ph_buf2[50];
	char ph_zeros[50];
	char ph_range[20] = "";
	char ph_last_ending[20] = ""; // a case ending said at the end of the number: the one a bare "-г" or "-с" stands for, or a decimal's "from" in a range
	bool comma_range_hyphen_blanked = false;
	char suffix[30]; // string[] must be long enough for sizeof(suffix)+2
	char buf_digit_lookup[50];
	char *ph_cur;

	static const char str_pause[2] = { phonPAUSE_NOLINK, 0 };

	char *end;

	*flags = 0;
	n_digit_lookup = 0;
	buf_digit_lookup[0] = 0;
	digit_lookup = buf_digit_lookup;
	number_control = control;

	for (ix = 0; IsDigit09(word[ix]); ix++) ;
	n_digits = ix;
	errno = 0;
	this_value = strtol(word, &end, 10);
	if (errno || end == word || this_value > INT_MAX)
		return 0; // long number, speak as individual digits
	value = this_value;

	if ((tr->langopts.numbers2 & NUM2_DATE_DOTS) && !IsDigit09(word[-2]) && (word[-2] != '.')
	    && TranslateDottedDate(tr, word, n_digits, value, ph_out, ph_out_end, flags, wtab, wtab_remaining))
		return 1;

	if ((tr->langopts.numbers2 & NUM2_PHONE_PAIRS) && !IsDigit09(word[-2]) && (word[-2] != '-')
	    && TranslatePhonePairs(tr, word, n_digits, ph_out, ph_out_end, flags, wtab_remaining))
		return 1;

	const int len_fraction = ((tr->langopts.numbers2 & NUM2_COMMA_DECIMAL) && (wtab_remaining >= 2)) ? CommaDecimalDigits(tr, word, n_digits, value, wtab, wtab_remaining) : 0;
	if (len_fraction > 0) {
		// "7, 4 %" becomes "7.4  %"; the fraction's own word is skipped
		char *after_fraction = &word[n_digits+1+len_fraction];
		word[n_digits] = tr->langopts.decimal_sep;
		memmove(&word[n_digits+1], &word[n_digits+2], len_fraction);
		after_fraction[0] = ' ';
		if ((after_fraction[1] == ' ') && (after_fraction[2] == '-')) {
			after_fraction[2] = ' '; // "1,5-2 дахин": a range's hyphen, which after two spaces would be read as a minus sign
			comma_range_hyphen_blanked = true;
		}
		flags[0] |= FLAG_SKIPWORDS;
		skipwords = 1;
	}

	if ((tr->langopts.numbers2 & NUM2_CLOCK) && !IsDigit09(word[-2]) && (word[-2] != ':') && (word[-2] != '.')
	    && TranslateClockTime(tr, word, ph_out, ph_out_end, flags))
		return 1;

	group_len = 3;
	if (tr->langopts.numbers2 & NUM2_MYRIADS)
		group_len = 4;

	// is there a previous thousands part (as a previous "word") ?
	if ((n_digits == group_len) && (word[-2] == tr->langopts.thousands_sep) && IsDigit09(word[-3]))
		prev_thousands = 1;
	else if ((tr->langopts.thousands_sep == ' ') || (tr->langopts.numbers & NUM_ALLOW_SPACE)) {
		// thousands groups can be separated by spaces
		if ((n_digits == 3) && !(wtab->flags & FLAG_MULTIPLE_SPACES) && IsDigit09(word[-2]))
			prev_thousands = 1;
	}
	if (prev_thousands == 0)
		speak_missing_thousands = 0;

	ph_ordinal2[0] = 0;
	ph_zeros[0] = 0;

	if (prev_thousands || (word[0] != '0')) {
		// don't check for ordinal if the number has a leading zero
		ordinal = CheckDotOrdinal(tr, word, &word[ix], wtab, wtab_remaining, 0);
	}

	if ((word[ix] == '.') && !IsDigit09(word[ix+1]) && !IsDigit09(word[ix+2]) && ((wtab_remaining <= 1) || !(wtab[1].flags & FLAG_NOSPACE))) {
		// remove dot unless followed by another number
		word[ix] = 0;
	}

	if ((ordinal == 0) || (tr->translator_name == L('h', 'u'))) {
		// NOTE lang=hu, allow both dot and ordinal suffix, eg. "december 21.-én"
		// look for an ordinal number suffix after the number
		ix++;
		p = suffix;
		if (wtab[0].flags & FLAG_HYPHEN_AFTER) {
			*p++ = '-';
			ix++;
		}
		while ((word[ix] != 0) && (word[ix] != ' ') && (ix < (int)(sizeof(suffix)-1)))
			*p++ = word[ix++];
		*p = 0;

		if (suffix[0] != 0) {
			if ((tr->langopts.ordinal_indicator != NULL) && (strcmp(suffix, tr->langopts.ordinal_indicator) == 0)) {
				// the indicator is part of the ordinal (Dutch 21e: eenentwintigste), don't speak it as a word
				ordinal = 2;
				flags[0] |= FLAG_SKIPWORDS;
				skipwords = 1;
			} else if (!IsDigit09(suffix[0])) { // not _#9 (tab)
				sprintf(string, "_#%s", suffix);
				if (Lookup(tr, string, ph_ordinal2, sizeof(ph_ordinal2))) {
					// this is an ordinal suffix
					ordinal = 2;
					flags[0] |= FLAG_SKIPWORDS;
					skipwords = 1;
					snprintf(string, sizeof(string), "_x#%s", suffix);
					Lookup(tr, string, ph_ordinal2x, sizeof(ph_ordinal2x)); // is there an alternate pronunciation?
				}
			}
		}
	}

	if (wtab[0].flags & FLAG_ORDINAL)
		ordinal = 2;

	ph_append[0] = 0;
	ph_buf2[0] = 0;

	if ((word[0] == '0') && (prev_thousands == 0) && (word[1] != ' ') && (word[1] != tr->langopts.decimal_sep)) {
		if (((n_digits == 2) && (word[3] == ':') && IsDigit09(word[5]) && isspace(word[7]))
		    || ((tr->langopts.numbers2 & NUM2_NO_LEADING_ZERO) && (n_digits <= 3) && (value > 0) && !IsNameNumber(word, wtab))) {
			// omit the leading zero: it looks like a time 02:30, or "03 дугаар", "08-ны"; a name keeps it ("Шальке-04")
		} else {
			if (n_digits > 3) {
				flags[0] &= ~FLAG_SKIPWORDS;
				return 0; // long number string with leading zero, speak as individual digits
			}

			// speak leading zeros
			for (ix = 0; (word[ix] == '0') && (ix < (n_digits-1)); ix++)
				Lookup(tr, "_0", &ph_zeros[strlen(ph_zeros)], sizeof(ph_zeros) - strlen(ph_zeros));
		}
	}

	if ((tr->langopts.numbers & NUM_ALLOW_SPACE) && (word[n_digits] == ' '))
		thousands_inc = 1;
	else if (word[n_digits] == tr->langopts.thousands_sep)
		thousands_inc = 2;

	suffix_ix = n_digits+2;
	if (thousands_inc > 0) {
		// if the following "words" are three-digit groups, count them and add
		// a "thousand"/"million" suffix to this one
		digix = n_digits + thousands_inc;

		while ((thousandplex + 1 < wtab_remaining) && ((wtab[thousandplex+1].flags & FLAG_MULTIPLE_SPACES) == 0) && CheckThousandsGroup(&word[digix], group_len)) {
			for (ix = 0; ix < group_len; ix++) {
				if (word[digix+ix] != '0') {
					thousands_exact = 0;
					break;
				}
			}

			thousandplex++;
			digix += group_len;
			if ((word[digix] == tr->langopts.thousands_sep) || ((tr->langopts.numbers & NUM_ALLOW_SPACE) && (word[digix] == ' '))) {
				suffix_ix = digix+2;
				digix += thousands_inc;
			} else
				break;
		}
	}

	if ((value == 0) && prev_thousands)
		suppress_null = true;

	if (tr->translator_name == L('h', 'u')) {
		// variant form of numbers when followed by hyphen and a suffix starting with 'a' or 'e' (but not a, e, az, ez, azt, ezt
		if ((thousandplex < wtab_remaining) && (wtab[thousandplex].flags & FLAG_HYPHEN_AFTER) && (thousands_exact == 1) && hu_number_e(&word[suffix_ix], thousandplex, value))
			number_control |= 1; // use _1e variant of number
	}

	if (tr->langopts.numbers2 & NUM2_ATTRIBUTIVE) {
		// A numeral before a noun takes its attributive form: Mongolian counts "тав"
		// but says "таван километр". Only the final unit changes (the `control & 2`
		// test at the _%de lookup); the tens are attributive in the dictionary.
		// The trigger is a following word, so counts ("0 1 2 3") and ranges
		// ("2010-2020") keep the isolated form; attributive_stop_words lists the
		// particles that are not nouns ("5 юм" is тав юм).
		// Before a decimal fraction the integer stays plain and the fraction takes the
		// form instead ("7,4 хувь" долоо аравны дөрвөн хувь, "7,4-өөр" долоо аравны дөрвөөр).
		// after a rewritten "7, 4" the fraction's own word comes first
		const int next_word_ix = thousandplex + 1 + ((len_fraction > 0) ? 1 : 0);
		if (wtab_remaining > next_word_ix) {
			// Look past the thousands groups ("5 000 хүн") and the separator,
			// including the no-break spaces that join a number to its unit.
			const char *p_next = &word[n_digits + thousandplex * (thousands_inc + group_len)];
			const bool before_fraction = (p_next[0] == tr->langopts.decimal_sep) && IsDigit09(p_next[1]);
			const long last_number = before_fraction ? atol(&p_next[1]) : value; // the fraction is read as a number too
			int c_next;
			int n_bytes;
			if (before_fraction) {
				p_next++;
				while (IsDigit09(*p_next))
					p_next++;
			}
			while (n_bytes = utf8_in(&c_next, p_next),
			       (c_next == ' ') || (c_next == '-') || (c_next == 0xa0) || (c_next == 0x202f))
				p_next += n_bytes;
			// A letter, not merely a non-digit: end of text and punctuation must not
			// count ("10000" alone is not мянган). A unit sign is read as a noun ("%" хувь).
			if (IsAlpha(c_next) || IsUnitSign(c_next)) {
				WORD_TAB *next_word = &wtab[next_word_ix];
				int len = 0;
				while ((p_next[len] != 0) && (p_next[len] != ' '))
					len++;

				if (IsListedWord(tr->langopts.number_ending_words, p_next))
					next_word->flags |= FLAG_HYPHEN; // joined to the number like "41-т"
				int form = 0; // the number_control bits of the last spoken unit
				if (next_word->flags & FLAG_HYPHEN) {
					// A case ending after a hyphen follows the plain number ("5-аас" таваас).
					// One starting with н follows the _5d linking form, whose н it carries
					// ("5-нд" таванд, "5-ны" тавны); before н + vowel, _1g _2g keep нэг хоёр ("1-ний" нэгний).
					if (c_next == 0x43d) { // н
						form = 1 | 4;
						if ((len > 2) && !((len == 4) && (memcmp(p_next, "нд", 4) == 0)))
							form |= 8;
					} else if (IsVowel(tr, c_next)) {
						form = 16; // the _10v stem before a vowel: арв-аас, зуу-гаас
						if (c_next == 0x438) // и
							form |= 32; // the и is the ь of хорь, тавь: _20i хор-иод
						else if ((c_next == 0x443) || (c_next == 0x4af)) // у ү
							form |= 64; // collective: _7u дол-уулаа, _2u хоё-улаа
					} else if ((c_next == 0x433) && (len == 2) && ((thousandplex == 0) || (thousands_exact & 1)) && !suppress_null) { // г
						// "5-г", "40-г" are тавыг, дөчийг: after a numeral that ends in a consonant the ending is
						// said in full (_5ac), on the stem that a typed "5-ыг" takes; "6-г", "100-г" have no entry.
						// Not on the silent zero groups of "5 000-г": the scale word has taken it.
						LastSpokenPartKey(string, last_number, before_fraction ? 0 : thousandplex, "ac");
						if (Lookup(tr, string, ph_last_ending, sizeof(ph_last_ending))) {
							form = 16 | 32;
							next_word->flags |= FLAG_DELETE_WORD;
						}
					} else if ((c_next == 0x441) && (len == 2) && ((thousandplex == 0) || (thousands_exact & 1)) && !suppress_null) { // с
						// "1-с дээш", "5-с" are нэгээс, таваас: the "from" case is said in full, as in a range
						LastSpokenPartKey(string, last_number, before_fraction ? 0 : thousandplex, "fr");
						if (Lookup(tr, string, ph_last_ending, sizeof(ph_last_ending))) {
							form = 16;
							next_word->flags |= FLAG_DELETE_WORD;
						}
					}
				} else if (!IsAttributiveStopWord(tr, p_next) && !IsOrdinalWord(tr, p_next)
				           && (!(IsNameNumber(word, wtab) || IsFigureLabel(tr, word) || IsNumberOfLatinName(tr, word, p_next)
				                || IsLabelWithLetter(p_next, wtab, n_digits))
				               || IsYearWord(p_next))) // "Учиртай гурван толгой"-1934 онд: a year
					form = 1;
				if (before_fraction)
					fraction_control = form;
				else
					number_control |= form;
			}
		}
	}

	if ((tr->langopts.numbers2 & NUM2_RANGE_FROM) && (prev_thousands == 0) && (word[-2] != '-') && (word[-2] != ':')
	    && ((thousandplex == 0) || (thousands_exact & 1))) {
		// "3-25" is a range when the second number is larger and no third follows (not 11-333-999,
		// a score 12-3 or a phone 1800-1200): the first takes the "from" case (Mongolian гурваас).
		// With thousands groups ("10 000-11 000") only an exact scale word can take the ending.
		// "2.8-3.5", "1-1.5", "1,5-2": decimals are compared by value, and a first number's fraction takes the ending
		const char *p_range = &word[n_digits + thousandplex * (thousands_inc + group_len)];
		double from = value;
		for (ix = 0; ix < thousandplex; ix++)
			from *= 1000;
		const char *from_fraction = NULL;
		if ((thousandplex == 0) && (p_range[0] == tr->langopts.decimal_sep) && IsDigit09(p_range[1])) {
			from_fraction = &p_range[1];
			from += FractionValue(from_fraction, &p_range);
		}
		const char *p_to = NULL;
		if ((p_range[0] == ' ') && (p_range[1] == '-') && (p_range[2] == ' ') && IsDigit09(p_range[3]))
			p_to = &p_range[3];
		else if (comma_range_hyphen_blanked && (from_fraction != NULL)) {
			while (*p_range == ' ')
				p_range++;
			if (IsDigit09(*p_range))
				p_to = p_range;
		}
		if (p_to != NULL) {
			char *end_range;
			long to = strtol(p_to, &end_range, 10);
			while (((end_range[0] == ' ') || (end_range[0] == tr->langopts.thousands_sep)) && (to < 1000000)) {
				// the second number's thousands groups ("15 000")
				char *group = (end_range[1] == ' ') ? &end_range[2] : &end_range[1];
				if (!CheckThousandsGroup(group, group_len))
					break;
				to = to * 1000 + strtol(group, &end_range, 10);
			}
			double to_value = to;
			if ((end_range[0] == tr->langopts.decimal_sep) && IsDigit09(end_range[1]))
				to_value += FractionValue(&end_range[1], (const char **)&end_range);
			if ((to_value > from) && !((end_range[0] == ' ') && (end_range[1] == '-') && (end_range[2] == ' ') && IsDigit09(end_range[3]))) {
				// the last spoken part decides the vowel harmony
				if (from_fraction != NULL) {
					LastSpokenPartKey(string, atol(from_fraction), 0, "fr");
					if (Lookup(tr, string, ph_last_ending, sizeof(ph_last_ending)))
						fraction_control = 16;
				} else {
					LastSpokenPartKey(string, value, thousandplex, "fr");
					if (Lookup(tr, string, ph_range, sizeof(ph_range)))
						number_control |= 16; // the _10v stem: арв-аас
				}
			}
		}
	}

	if ((word[n_digits] == tr->langopts.decimal_sep) && IsDigit09(word[n_digits+1])) {
		// this "word" ends with a decimal point
		Lookup(tr, "_dpt", ph_append, sizeof(ph_append));
		decimal_point = 0x100;
	} else if (suppress_null == false) {
		if (thousands_inc > 0) {
			if (thousandplex > 0) {
				// "10 000-р": the indicator after the zero groups makes the scale word ordinal (арван мянгадугаар)
				const bool ordinal_scale = (thousands_exact == 1) && (wtab[thousandplex].flags & FLAG_HYPHEN_AFTER)
				                           && IsHyphenOrdinalIndicator(tr, &word[n_digits + thousandplex * (thousands_inc + group_len)]);
				if ((suppress_null == false) && (LookupThousands(tr, value, thousandplex, thousands_exact | (ordinal_scale ? 2 : 0), ph_append))) {
					// found an exact match for N thousand
					value = 0;
					suppress_null = true;
				}
			}
		}
	} else if (speak_missing_thousands == 1) {
		// speak this thousandplex if there was no word for the previous thousandplex
		sprintf(string, "_0M%d", thousandplex+1);
		if (Lookup(tr, string, buf1, sizeof(buf1)) == 0) {
			sprintf(string, "_0M%d", thousandplex);
			Lookup(tr, string, ph_append, sizeof(ph_append));
		}
	}

	if ((ph_append[0] == 0) && (word[n_digits] == '.') && (thousandplex == 0)
	    && !(decimal_point && ((tr->langopts.numbers & NUM_DFRACTION_BITS) == NUM_DFRACTION_6)))
		Lookup(tr, "_.", ph_append, sizeof(ph_append)); // not when the fraction is named instead (Mongolian 7,4 долоо аравны дөрөв)

	if (thousandplex == 0) {
		char *p2;
		// look for combinations of the number with the next word
		p = word;
		while (IsDigit09(p[1])) p++; // just use the last digit
		if (IsDigit09(p[-1])) {
			p2 = p - 1;
			if (LookupDictList(tr, &p2, buf_digit_lookup, flags, FLAG_SUFX, wtab, wtab_remaining)) // lookup 2 digits
				n_digit_lookup = 2;
		}

		if ((buf_digit_lookup[0] == 0) && (*p != '0') && !((tr->langopts.numbers2 & NUM2_DIGIT_ENTRY_WHOLE) && (p != word))) {
			// LANG=hu ?
			// not found, lookup only the last digit (?? but not if dot-ordinal has been found)
			if (LookupDictList(tr, &p, buf_digit_lookup, flags, FLAG_SUFX, wtab, wtab_remaining)) // don't match '0', or entries with $only
				n_digit_lookup = 1;
		}

		if (prev_thousands == 0) {
			if ((decimal_point == 0) && (ordinal == 0)) {
				// Look for special pronunciation for this number in isolation (LANG=kl)
				sprintf(string, "_%ldn", value);
				if (Lookup(tr, string, ph_out, (size_t)(ph_out_end - ph_out)))
					return 1;
			}

			if (tr->langopts.numbers2 & NUM2_PERCENT_BEFORE) {
				// LANG=si, say "percent" before the number
				p2 = word;
				while ((*p2 != ' ') && (*p2 != 0))
					p2++;
				if (p2[1] == '%') {
					Lookup(tr, "%", ph_out, (size_t)(ph_out_end - ph_out));
					ph_out += strlen(ph_out);
					p2[1] = ' ';
				}
			}
		}

	}

	bool section = false;
	if (decimal_point && (thousandplex == 0) && (prev_thousands == 0) && IsSectionNumber(tr, word, n_digits, wtab)) {
		// the article's number is a genitive, on the stem that a typed "14-ийн" takes: арван дөрвийн (долоо)
		LastSpokenPartKey(string, value, 0, "ge");
		section = Lookup(tr, string, ph_range, sizeof(ph_range)) != 0;
	}
	const int control_after_genitive = number_control;
	if (section)
		number_control |= 16 | 32;
	LookupNum3(tr, value, ph_buf, suppress_null, thousandplex, prev_thousands | ordinal | (section ? 0 : decimal_point));
	number_control = control_after_genitive;
	if (ph_range[0] != 0) {
		// join the ending to the last word ("100-150" зуугаас, not зуу + word break + аас);
		// after thousands groups that is the scale word in ph_append
		char *ph_last = (thousandplex > 0) ? ph_append : ph_buf;
		len = strlen(ph_last);
		while ((len > 0) && (ph_last[len-1] == phonEND_WORD))
			ph_last[--len] = 0;
		if (len + strlen(ph_range) < ((thousandplex > 0) ? sizeof(ph_append) : sizeof(ph_buf)))
			strcat(ph_last, ph_range);
	}
	if ((thousandplex > 0) && (tr->langopts.numbers2 & NUM2_SWAP_THOUSANDS))
		len = sprintf(ph_out, "%s%s%c%s%s", ph_zeros, ph_append, phonEND_WORD, ph_buf2, ph_buf);
	else
		len = sprintf(ph_out, "%s%s%s%c%s", ph_zeros, ph_buf2, ph_buf, phonEND_WORD, ph_append);

	ph_cur = ph_out + len;

	number_control |= fraction_control; // the integer part is done: only the fraction's last unit takes the form

	if (section)
		buf1[0] = 0; // no dot is named after an article's number
	if (section || (decimal_point && (IsDottedSequence(&word[n_digits], tr->langopts.decimal_sep) || IsFigureLabel(tr, word))
	                && Lookup(tr, "_dots", buf1, sizeof(buf1)))) {
		// "3.1.2", "192.168.1.1": each number is read after the dot's name; only the last takes the form
		const int last_control = number_control;
		while ((word[n_digits] == tr->langopts.decimal_sep) && IsDigit09(word[n_digits+1])) {
			n_digits++;
			const int part = atoi(&word[n_digits]);
			while (IsDigit09(word[n_digits]))
				n_digits++;
			const bool last_part = !((word[n_digits] == tr->langopts.decimal_sep) && IsDigit09(word[n_digits+1]));
			number_control = last_part ? last_control : (last_control & ~fraction_control);
			LookupNum3(tr, part, ph_buf, false, 0, 0);
			if (ph_cur + strlen(buf1) + strlen(ph_buf) + 2 > ph_out_end)
				goto stop;
			ph_cur += sprintf(ph_cur, "%s%s%c", buf1, ph_buf, phonEND_WORD);
		}
		decimal_point = 0;
	}

	while (decimal_point) {
		n_digits++;
		fraction_suffix = false;

		decimal_count = 0;
		while (IsDigit09(word[n_digits+decimal_count]))
			decimal_count++;

		max_decimal_count = 2;
		switch (decimal_mode = (tr->langopts.numbers & NUM_DFRACTION_BITS))
		{
		case NUM_DFRACTION_4:
			max_decimal_count = 5;
			ESPEAK_FALLTHROUGH;
		case NUM_DFRACTION_2:
			// French/Polish decimal fraction
			while (word[n_digits] == '0') {
				Lookup(tr, "_0", buf1, sizeof(buf1));
				len = strlen(buf1);
				if (ph_cur + len + 1 > ph_out_end)
					goto stop;
				strcpy(ph_cur, buf1);
				ph_cur += len;
				decimal_count--;
				n_digits++;
			}
			if ((decimal_count <= max_decimal_count) && IsDigit09(word[n_digits])) {
				LookupNum3(tr, atoi(&word[n_digits]), buf1, false, 0, 0);
				len = strlen(buf1);
				if (ph_cur + len + 1 > ph_out_end)
					goto stop;
				strcpy(ph_cur, buf1);
				ph_cur += len;
				n_digits += decimal_count;
			}
			break;
		case NUM_DFRACTION_1: // italian, say "hundredths" if leading zero
		case NUM_DFRACTION_5: // hungarian, always say "tenths" etc.
		case NUM_DFRACTION_6: // kazakh, always say "tenths" etc, before the decimal fraction
			// Only the final two digits determine the fraction suffix.
			value = word[n_digits + decimal_count - 1] - '0';
			if (decimal_count > 1)
				value += 10 * (word[n_digits + decimal_count - 2] - '0');
			if (decimal_count <= 5)
				LookupNum3(tr, atoi(&word[n_digits]), ph_buf, false, 0,
				           (tr->langopts.numbers2 & NUM2_FRACTION_FEMININE) ? 0x400 : 0);
			else if (!LookupDecimal(tr, &word[n_digits], decimal_count, ph_buf, sizeof(ph_buf)))
				break; // revert to speaking single digits
			if ((word[n_digits] == '0') || (decimal_mode != NUM_DFRACTION_1)) {
				// decimal part has leading zeros, so add a "hundredths" or "thousandths" suffix
				if ((tr->langopts.numbers2 & NUM2_FRACTION_FEMININE)
				    && ((value % 10) == 1) && ((value % 100) != 11)) {
					sprintf(string, "_0Z%ds", decimal_count);
					Lookup(tr, string, buf1, sizeof(buf1));
				} else
					buf1[0] = 0;

				if (buf1[0] == 0) {
					sprintf(string, "_0Z%d", decimal_count);
					Lookup(tr, string, buf1, sizeof(buf1));
				}
				if (buf1[0] == 0)
					break; // revert to speaking single digits

				if (decimal_mode == NUM_DFRACTION_6) {
					len = strlen(buf1);
					if (ph_cur + len + 1 > ph_out_end)
						goto stop;
					strcpy(ph_cur, buf1);
					ph_cur += len;
				} else {
					if (strlen(ph_buf) + strlen(buf1) + 1 > sizeof(ph_buf))
						break; // revert to speaking single digits
					strcat(ph_buf, buf1);
				}
				fraction_suffix = true;
			}

			len = strlen(ph_buf);
			if (ph_cur + len + 1 > ph_out_end)
				goto stop;
			strcpy(ph_cur, ph_buf);
			ph_cur += len;

			n_digits += decimal_count;
			break;
		case NUM_DFRACTION_3:
			// Romanian decimal fractions
			if ((decimal_count <= 4) && (word[n_digits] != '0')) {
				LookupNum3(tr, atoi(&word[n_digits]), buf1, false, 0, 0);
				len = strlen(buf1);
				if (ph_cur + len + 1 > ph_out_end)
					goto stop;
				strcpy(ph_cur, buf1);
				ph_cur += len;
				n_digits += decimal_count;
			}
			break;
		case NUM_DFRACTION_7:
			// alternative form of decimal fraction digits, except the final digit
			while (decimal_count-- > 1) {
				sprintf(string, "_%cd", word[n_digits]);
				if (Lookup(tr, string, buf1, sizeof(buf1)) == 0)
					break;
				n_digits++;
				len = strlen(buf1);
				if (ph_cur + len + 1 > ph_out_end)
					goto stop;
				strcpy(ph_cur, buf1);
				ph_cur += len;
			}
		}

		while (IsDigit09(c = word[n_digits]) && (strlen(ph_out) < (N_WORD_PHONEMES - 10))) {
			// speak any remaining decimal fraction digits individually
			value = word[n_digits++] - '0';
			LookupNum2(tr, value, 0, 2, buf1);

			len = strlen(buf1);
			if (ph_cur + 1 + len + 1 > ph_out_end)
				goto stop;
			*ph_cur = phonEND_WORD;
			strcpy(ph_cur + 1, buf1);
			ph_cur += 1 + len;
		}

		// something after the decimal part ?
		if (!fraction_suffix && Lookup(tr, "_dpt2", buf1, sizeof(buf1))) {
			len = strlen(buf1);
			if (ph_cur + len + 1 > ph_out_end)
				goto stop;
			strcpy(ph_cur, buf1);
			ph_cur += len;
		}

		if ((c == tr->langopts.decimal_sep) && IsDigit09(word[n_digits+1])) {
			Lookup(tr, "_dpt", buf1, sizeof(buf1));
			len = strlen(buf1);
			if (ph_cur + len + 1 > ph_out_end)
				goto stop;
			strcpy(ph_cur, buf1);
			ph_cur += len;
		} else
			decimal_point = 0;
	}

	if (ph_last_ending[0] != 0) {
		while ((ph_cur > ph_out) && (ph_cur[-1] == phonEND_WORD))
			ph_cur--;
		if (ph_cur + strlen(ph_last_ending) + 1 > ph_out_end)
			goto stop;
		strcpy(ph_cur, ph_last_ending);
		ph_cur += strlen(ph_last_ending);
	}

stop:
	if ((ph_out[0] != 0) && (ph_out[0] != phonSWITCH)) {
		int next_char;
		char *p;
		p = &word[n_digits+1];

		p += utf8_in(&next_char, p);
		if ((tr->langopts.numbers & NUM_NOPAUSE) && (next_char == ' '))
			utf8_in(&next_char, p);

		if (!iswalpha(next_char) && (thousands_exact == 0))
		{
			if (ph_cur + strlen(str_pause) + 1 > ph_out_end)
				ph_cur  = ph_out_end - (strlen(str_pause) + 1);
			strcpy(ph_cur, str_pause); // don't add pause for 100s,  6th, etc.
		}
	}

	*flags |= FLAG_FOUND;
	speak_missing_thousands--;

	if (skipwords)
		dictionary_skipwords = skipwords;
	return 1;
}

int TranslateNumber(Translator *tr, char *word1, char *ph_out, char *ph_out_end, unsigned int *flags, WORD_TAB *wtab, int wtab_remaining, int control)
{
	if ((option_sayas == SAYAS_DIGITS1) || (wtab[0].flags & FLAG_INDIVIDUAL_DIGITS))
		return 0; // speak digits individually

	if (tr->langopts.numbers != 0)
		return TranslateNumber_1(tr, word1, ph_out, ph_out_end, flags, wtab, wtab_remaining, control);
	return 0;
}
