/*
 * Copyright (C) 2005 to 2014 by Jonathan Duddington
 * email: jonsd@users.sourceforge.net
 * Copyright (C) 2015-2017 Reece H. Dunn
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
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>
#include <espeak-ng/encoding.h>

#include "translate.h"
#include "common.h"
#include "dictionary.h"           // for TranslateRules, LookupDictList, Cha...
#include "phoneme.h"              // for phonSWITCH, PHONEME_TAB, phonPAUSE_...
#include "phonemelist.h"          // for MakePhonemeList
#include "readclause.h"           // for towlower2, Eof, ReadClause, is_str_...
#include "synthdata.h"            // for SelectPhonemeTable, LookupPhonemeTable
#include "synthesize.h"           // for PHONEME_LIST2, N_PHONEME_LIST, PHON...
#include "ucd/ucd.h"              // for ucd_toupper
#include "voice.h"                // for voice, voice_t
#include "speech.h"               // for MAKE_MEM_UNDEFINED
#include "translateword.h"

static int CalcWordLength(int source_index, int charix_top, short int *charix, WORD_TAB *words, int word_count);
static void CombineFlag(Translator *tr, WORD_TAB *wtab, int wtab_remaining, char *word, int *flags, unsigned char *p, char *word_phonemes);
static void SwitchLanguage(char *word, char *word_phonemes);
static int TranslateWordWithBounds(Translator *tr, char *word_start, WORD_TAB *wtab, int wtab_remaining, char *word_out, int depth);

Translator *translator = NULL; // the main translator
Translator *translator2 = NULL; // secondary translator for certain words
static char translator2_language[20] = { 0 };
Translator *translator3 = NULL; // tertiary translator for certain words
static char translator3_language[20] = { 0 };

FILE *f_trans = NULL; // phoneme output text
int option_tone_flags = 0; // bit 8=emphasize allcaps, bit 9=emphasize penultimate stress
int option_phonemes = 0;
int option_phoneme_events = 0;
int option_endpause = 0; // suppress pause after end of text
int option_capitals = 0;
int option_punctuation = 0;
int option_sayas = 0;
static int option_sayas2 = 0; // used in translate_clause()
static int option_emphasis = 0; // 0=normal, 1=normal, 2=weak, 3=moderate, 4=strong
int option_ssml = 0;
int option_phoneme_input = 0; // allow [[phonemes]] in input
int option_wordgap = 0;

static int count_sayas_digits;
int skip_sentences;
int skip_words;
int skip_characters;
char skip_marker[N_MARKER_LENGTH];
bool skipping_text; // waiting until word count, sentence count, or named marker is reached
int end_character_position;
int count_sentences;
static int count_words;
int clause_start_char;
int clause_start_word;
static bool new_sentence;
static int word_emphasis = 0; // set if emphasis level 3 or 4
static int embedded_flag = 0; // there are embedded commands to be applied to the next phoneme, used in TranslateWord2()

static int max_clause_pause = 0;
static bool any_stressed_words;
int pre_pause;
static ALPHABET *current_alphabet;

char word_phonemes[N_WORD_PHONEMES]; // a word translated into phoneme codes
int n_ph_list2;
PHONEME_LIST2 ph_list2[N_PHONEME_LIST]; // first stage of text->phonemes

wchar_t option_punctlist[N_PUNCTLIST] = { 0 };

// these are overridden by defaults set in the "speak" file
int option_linelength = 0;

#define N_EMBEDDED_LIST  250
static int embedded_ix;
static int embedded_read;
unsigned int embedded_list[N_EMBEDDED_LIST];

// the source text of a single clause (UTF8 bytes)
static char source[N_TR_SOURCE+40]; // extra space for embedded command & voice change info at end

int n_replace_phonemes;
REPLACE_PHONEMES replace_phonemes[N_REPLACE_PHONEMES];

// other characters which break a word, but don't produce a pause
static const unsigned short breaks[] = { '_', 0 };

void DeleteTranslator(Translator *tr)
{
	if (!tr) return;

	if (tr->data_dictlist != NULL)
		free(tr->data_dictlist);
	free(tr);
}

int lookupwchar(const unsigned short *list, int c)
{
	// Is the character c in the list ?
	int ix;

	for (ix = 0; list[ix] != 0; ix++) {
		if (list[ix] == c)
			return ix+1;
	}
	return 0;
}

char *strchr_w(const char *s, int c)
{
	// return NULL for any non-ascii character
	if (c >= 0x80)
		return NULL;
	return strchr((char *)s, c); // (char *) is needed for Borland compiler
}

static bool ShouldSplitIdeographs(Translator *tr, int c, int prev)
{
	if (tr->langopts.ideographs && ((c > 0x3040) || (prev > 0x3040)))
		return true;

	// A non-ideographic base language may nominate an ideographic alternate
	// translator (Arabic uses Mandarin for Han characters). Split that run in
	// the same way as the alternate translator would, so every Han character
	// reaches its dictionary entry instead of one long foreign-script token.
	if (tr->langopts.alt_alphabet != 0) {
		const ALPHABET *alpha_c = AlphabetFromChar(c);
		const ALPHABET *alpha_prev = AlphabetFromChar(prev);
		if (((alpha_c != NULL) && (alpha_c->offset == tr->langopts.alt_alphabet)
				&& (alpha_c->flags & AL_IDEOGRAPHS))
				|| ((alpha_prev != NULL) && (alpha_prev->offset == tr->langopts.alt_alphabet)
				&& (alpha_prev->flags & AL_IDEOGRAPHS)))
			return true;
	}
	return false;
}

static void SegmentReplacement(Translator *tr, const char *text, char *out, int out_size)
{
	// Apply the word-splitting rules of the clause tokenizer (TranslateClause)
	// to dictionary replacement text, so that a $textmode replacement is
	// re-translated in the same word units as if it had been normal input:
	// for languages with langopts.ideographs each CJK character is a separate
	// word (so that hanzi words can match their multi-word *_list entries),
	// and a non-alpha mark such as a Thai tone mark terminates a word instead
	// of derailing the letter-to-phoneme rules mid-word.  A hyphen between two
	// letters also ends a word, as it does in normal input; without this a
	// hyphenated replacement name ("Burkina-Faso", "États-Unis") is handed to
	// the rules as one token, which stops at the hyphen and drops the rest.
	// Other ASCII characters are kept in-word, so that Latin-script
	// replacement text such as "cai3hong2" stays a single word.
	int ix = 0, out_ix = 0;
	int c = 0;

	while (text[ix] != 0) {
		int prev = c;
		int nbytes = utf8_in(&c, &text[ix]);
		bool insert_space = false;

		if (IsAlpha(prev)) {
			if (IsAlpha(c)) {
				if (ShouldSplitIdeographs(tr, c, prev))
					insert_space = true; // each ideograph is a separate word
			} else if (c == '-') {
				int next;

				utf8_in(&next, &text[ix + nbytes]);
				if (IsAlpha(next)) {
					// hyphen between two letters: the clause tokenizer turns it
					// into a word break, so do the same and drop the hyphen
					if (out_ix + 2 > out_size)
						break;
					out[out_ix++] = ' ';
					ix += nbytes;
					c = ' ';
					continue;
				}
			} else if (!IsSpace(c) && (c >= 0x80) && (wcschr(tr->punct_within_word, c) == 0))
				insert_space = true; // eg. a Thai tone mark ends the word, as in the clause tokenizer
		} else if ((prev >= 0x80) && !IsSpace(prev) && IsAlpha(c) && (wcschr(tr->punct_within_word, prev) == 0))
			insert_space = true; // a letter after such a mark starts a new word

		if (out_ix + nbytes + 2 > out_size)
			break;
		if (insert_space)
			out[out_ix++] = ' ';
		memcpy(&out[out_ix], &text[ix], nbytes);
		out_ix += nbytes;
		ix += nbytes;
	}
	out[out_ix] = 0;
}

static int TranslateWordWithBounds(Translator *tr, char *word_start, WORD_TAB *wtab, int wtab_remaining, char *word_out, int depth)
{
	char words_phonemes[N_WORD_PHONEMES]; // a word translated into phoneme codes
	char *phonemes = words_phonemes;


	int flags = TranslateWord3(tr, word_start, wtab, wtab_remaining, word_out, &any_stressed_words, current_alphabet, word_phonemes, sizeof(word_phonemes));
	if (flags & FLAG_TEXTMODE && word_out) {
		// Ensure that start of word rules match with the replaced text,
		// so that emoji and other characters are pronounced correctly.
		// The buffer allows for a space inserted after every character of
		// the replacement by SegmentReplacement().
		char word[2+N_WORD_BYTES*2];
		word[0] = 0;
		word[1] = ' ';
		SegmentReplacement(tr, word_out, word+2, sizeof(word)-2);
		word_out = word+2;

			bool first_word = true;
			int available = N_WORD_PHONEMES;
		while (*word_out && available > 1) {
			int c;
			int nbytes = utf8_in(&c, word_out);
			if (iswupper(c)) {
				char lower_buf[8];
				int n_lower;

				wtab->flags |= FLAG_FIRST_UPPER;
				// towlower2(), not tolower(): the latter only knows ASCII, and
				// on a non-ASCII capital (Казахстан, Καζακστάν) it returned a
				// value whose UTF-8 form is a different length, which corrupted
				// the first letter of the word. Leave the letter alone if its
				// lower case form does not fit the same number of bytes.
				n_lower = utf8_out(towlower2(c, tr), lower_buf);
				if (n_lower == nbytes)
					memcpy(word_out, lower_buf, nbytes);
			} else {
				wtab->flags &= ~FLAG_FIRST_UPPER;
			}

			// dictionary_skipwords is a global variable and TranslateWord3 will reset it to 0 at the beginning.
			// However, dictionary_skipwords value is still needed outside this scope.
			// So we backup and restore it at the end of this scope.
			int skipwords = dictionary_skipwords;
			if (depth < 3) {
				// translate through TranslateWordWithBounds so that a replacement
				// word which itself has a $textmode entry is expanded too: eg. an
				// emoji entry replaces the emoji by hanzi, and the hanzi words map
				// to pinyin through *_list. The depth limit guards against an
				// entry cycle in the dictionary (a $textmode b, b $textmode a).
				char word_replacement2[N_WORD_BYTES+1];
				word_replacement2[0] = 0;
				TranslateWordWithBounds(tr, word_out, wtab, wtab_remaining, word_replacement2, depth+1);
			} else
				TranslateWord3(tr, word_out, wtab, wtab_remaining, NULL, &any_stressed_words, current_alphabet, word_phonemes, sizeof(word_phonemes));

			int n;
			if (first_word) {
				n = snprintf(phonemes, available, "%s", word_phonemes);
				first_word = false;
			} else {
				n = snprintf(phonemes, available, "%c%s", phonEND_WORD, word_phonemes);
			}

			available -= n;
			phonemes += n;

			// skip to the next word in a multi-word replacement. Always skip at least one word.
			for (dictionary_skipwords++; dictionary_skipwords > 0; dictionary_skipwords--) {
				while (*word_out && !isspace2((unsigned char)*word_out)) ++word_out;
				while (isspace2((unsigned char)*word_out))  ++word_out;
			}
			dictionary_skipwords = skipwords;
		}

		// If the list file contains a text replacement to another
		// entry in the list file, e.g.:
		//     ripost     riposte $text
		//     riposte    rI#p0st
		// calling it from a prefix or suffix rule such as 'riposted'
		// causes word_out[0] to be NULL, as TranslateWord3 has the
		// information needed to perform the mapping. In this case,
		// no phonemes have been written in this loop and the phonemes
		// have been calculated, so don't override them.
		if (phonemes != words_phonemes) {
			snprintf(word_phonemes, sizeof(word_phonemes), "%s", words_phonemes);
		}
	}
	return flags;
}

int TranslateWord(Translator *tr, char *word_start, WORD_TAB *wtab, char *word_out)
{
	return TranslateWordWithBounds(tr, word_start, wtab, 0, word_out, 0);
}

static void SetPlist2(PHONEME_LIST2 *p, unsigned char phcode)
{
	p->phcode = phcode;
	p->stresslevel = 0;
	p->tone_ph = 0;
	p->synthflags = embedded_flag;
	p->sourceix = 0;
	embedded_flag = 0;
}

static int CountSyllables(unsigned char *phonemes)
{
	int count = 0;
	int phon;
	while ((phon = *phonemes++) != 0) {
		if (phoneme_tab[phon]->type == phVOWEL)
			count++;
	}
	return count;
}

static void Word_EmbeddedCmd(void)
{
	// Process embedded commands for emphasis, sayas, and break
	int embedded_cmd;
	do {
		embedded_cmd = embedded_list[embedded_read++];
		int value = embedded_cmd >> 8;

		switch (embedded_cmd & 0x1f)
		{
		case EMBED_Y:
			option_sayas = value;
			break;

		case EMBED_F:
			option_emphasis = value;
			break;

		case EMBED_B:
			// break command
			if (value == 0)
				pre_pause = 0; // break=none
			else
				pre_pause += value;
			break;
		}
	} while (((embedded_cmd & 0x80) == 0) && (embedded_read < embedded_ix));
}

static int SetAlternateTranslator(const char *new_language, Translator **translator, char translator_language[20])
{
	// Set alternate translator to a second language
	int new_phoneme_tab;

	if ((new_phoneme_tab = SelectPhonemeTableName(new_language)) >= 0) {
		if ((*translator != NULL) && (strcmp(new_language, translator_language) != 0)) {
			// we already have an alternative translator, but not for the required language, delete it
			DeleteTranslator(*translator);
			*translator = NULL;
		}

		if (*translator == NULL) {
			*translator = SelectTranslator(new_language);
			strcpy(translator_language, new_language);

			if (LoadDictionary(*translator, (*translator)->dictionary_name, 0) != 0) {
				SelectPhonemeTable(voice->phoneme_tab_ix); // revert to original phoneme table
				new_phoneme_tab = -1;
				translator_language[0] = 0;
			}
			(*translator)->phoneme_tab_ix = new_phoneme_tab;
		}
	}
	if (*translator != NULL)
		(*translator)->phonemes_repeat[0] = 0;
	return new_phoneme_tab;
}

int SetTranslator2(const char *new_language)
{
	return SetAlternateTranslator(new_language, &translator2, translator2_language);
}

int SetTranslator3(const char *new_language)
{
	return SetAlternateTranslator(new_language, &translator3, translator3_language);
}

static int TranslateWord2(Translator *tr, char *word, WORD_TAB *wtab, int wtab_remaining, int pre_pause)
{
	int flags = 0;
	int stress;
	int next_stress;
	int next_tone = 0;
	unsigned char *p;
	int srcix;
	int found_dict_flag;
	unsigned char ph_code;
	PHONEME_LIST2 *plist2;
	PHONEME_TAB *ph;
	int max_stress;
	int max_stress_ix = 0;
	int prev_vowel = -1;
	int pitch_raised = 0;
	int switch_phonemes = -1;
	bool first_phoneme = true;
	int source_ix;
	int len;
	int bad_phoneme;
	int word_flags;
	char word_copy[N_WORD_BYTES+1];
	char word_replaced[N_WORD_BYTES+1];
	char old_dictionary_name[40];

	len = wtab->length;
	if (len > 31) len = 31;
	source_ix = (wtab->sourceix & 0x7ff) | (len << 11); // bits 0-10 sourceix, bits 11-15 word length

	word_flags = wtab[0].flags;
	if (word_flags & FLAG_EMBEDDED) {
		wtab[0].flags &= ~FLAG_EMBEDDED; // clear it in case we call TranslateWord2() again for the same word
		embedded_flag = SFLAG_EMBEDDED;

		Word_EmbeddedCmd();
	}

	if (n_ph_list2 >= N_PHONEME_LIST-2) {
		// No room, can't translate anything
		return 0;
	}

	if ((word[0] == 0) || (word_flags & FLAG_DELETE_WORD)) {
		// nothing to translate.  Add a dummy phoneme to carry any embedded commands
		if (embedded_flag) {
			SetPlist2(&ph_list2[n_ph_list2], phonEND_WORD);
			ph_list2[n_ph_list2].wordstress = 0;
			n_ph_list2++;
			embedded_flag = 0;
		}
		word_phonemes[0] = 0;
		return 0;
	}

	if (n_ph_list2 >= N_PHONEME_LIST-7-2) {
		// We may require up to 7 phonemes, plus the 2 phonemes from the caller, can't translate safely
		return 0;
	}

	// after a $pause word attribute, ignore a $pause attribute on the next two words
	if (tr->prepause_timeout > 0)
		tr->prepause_timeout--;

	if ((option_sayas & 0xf0) == 0x10) {
		if (!(word_flags & FLAG_FIRST_WORD)) {
			// SAYAS_CHARS, SAYAS_GLYPHS, or SAYAS_SINGLECHARS.  Pause between each word.
			pre_pause += 4;
		}
	}

	if (word_flags & FLAG_FIRST_UPPER) {
		if ((option_capitals > 2) && (embedded_ix < N_EMBEDDED_LIST-6)) {
			// indicate capital letter by raising pitch
			if (embedded_flag)
				embedded_list[embedded_ix-1] &= ~0x80; // already embedded command before this word, remove terminator
			if ((pitch_raised = option_capitals) == 3)
				pitch_raised = 20; // default pitch raise for capitals
			embedded_list[embedded_ix++] = EMBED_P+0x40+0x80 + (pitch_raised << 8); // raise pitch
			embedded_flag = SFLAG_EMBEDDED;
		}
	}

	p = (unsigned char *)word_phonemes;
	if (word_flags & FLAG_PHONEMES) {
		// The input is in phoneme mnemonics, not language text

		if (memcmp(word, "_^_", 3) == 0) {
			SwitchLanguage(word, word_phonemes);
		} else {
			EncodePhonemes(word, word_phonemes, &bad_phoneme);
		}

		flags = FLAG_FOUND;
	} else {
		int c2;
		int ix = 0;
		int word_copy_len;
		while (((c2 = word_copy[ix] = word[ix]) != ' ') && (c2 != 0) && (ix < N_WORD_BYTES)) ix++;
		word_copy_len = ix;

		word_replaced[2] = 0;
		flags = TranslateWordWithBounds(translator, word, wtab, wtab_remaining, &word_replaced[2], 0);

		if (flags & FLAG_SPELLWORD) {
			// re-translate the word as individual letters, separated by spaces
			memcpy(word, word_copy, word_copy_len);
			return flags;
		}

		if ((flags & FLAG_COMBINE) && (wtab_remaining > 1) && !(wtab[1].flags & FLAG_PHONEMES)) {
			CombineFlag(tr, wtab, wtab_remaining, word, &flags, p, word_phonemes);
		}

		if (p[0] == phonSWITCH) {
			int switch_attempt;
			strcpy(old_dictionary_name, dictionary_name);
			for (switch_attempt = 0; switch_attempt < 2; switch_attempt++) {
				// this word uses a different language
				memcpy(word, word_copy, word_copy_len);

				const char *new_language;
				new_language = (char *)(&p[1]);
				if (new_language[0] == 0)
					new_language = ESPEAKNG_DEFAULT_VOICE;

				switch_phonemes = SetTranslator2(new_language);

				if (switch_phonemes >= 0) {
					// re-translate the word using the new translator
					wtab[0].flags |= FLAG_TRANSLATOR2;
					if (word_replaced[2] != 0) {
						word_replaced[0] = 0; // byte before the start of the word
						word_replaced[1] = ' ';
						flags = TranslateWordWithBounds(translator2, &word_replaced[1], wtab, wtab_remaining, NULL, 0);
					} else
						flags = TranslateWordWithBounds(translator2, word, wtab, wtab_remaining, &word_replaced[2], 0);
				}

				if (p[0] != phonSWITCH)
					break;
			}

			if (p[0] == phonSWITCH)
				return FLAG_SPELLWORD;

			if (switch_phonemes < 0) {
				// language code is not recognised or 2nd translator won't translate it
				p[0] = phonSCHWA; // just say something
				p[1] = phonSCHWA;
				p[2] = 0;
			}

			if (switch_phonemes == -1) {
				strcpy(dictionary_name, old_dictionary_name);
				SelectPhonemeTable(voice->phoneme_tab_ix);

				// leave switch_phonemes set, but use the original phoneme table number.
				// This will suppress LOPT_REGRESSIVE_VOICING
				switch_phonemes = voice->phoneme_tab_ix; // original phoneme table
			}
		}

		if (!(word_flags & FLAG_HYPHEN)) {
			if (flags & FLAG_PAUSE1) {
				if (pre_pause < 1)
					pre_pause = 1;
			}
			if ((flags & FLAG_PREPAUSE) && !(word_flags & (FLAG_LAST_WORD | FLAG_FIRST_WORD)) && !(wtab[-1].flags & FLAG_FIRST_WORD) && (tr->prepause_timeout == 0)) {
				// the word is marked in the dictionary list with $pause
				if (pre_pause < 4) pre_pause = 4;
				tr->prepause_timeout = 3;
			}
		}

		if ((option_emphasis >= 3) && (pre_pause < 1))
			pre_pause = 1;
	}

	stress = 0;
	next_stress = 1;
	srcix = 0;
	max_stress = -1;

	found_dict_flag = 0;
	if ((flags & FLAG_FOUND) && !(flags & FLAG_TEXTMODE))
		found_dict_flag = SFLAG_DICTIONARY;

	// Each iteration may require up to 1 phoneme
	// and after this loop we may require up to 7 phonemes
	// and our caller requires 2 phonemes
	while ((pre_pause > 0) && (n_ph_list2 < N_PHONEME_LIST-7-2)) {
		// add pause phonemes here. Either because of punctuation (brackets or quotes) in the
		// text, or because the word is marked in the dictionary lookup as a conjunction
		if (pre_pause > 1) {
			SetPlist2(&ph_list2[n_ph_list2++], phonPAUSE);
			pre_pause -= 2;
		} else {
			SetPlist2(&ph_list2[n_ph_list2++], phonPAUSE_NOLINK);
			pre_pause--;
		}
		tr->end_stressed_vowel = 0; // forget about the previous word
		tr->prev_dict_flags[0] = 0;
		tr->prev_dict_flags[1] = 0;
	}
	plist2 = &ph_list2[n_ph_list2];
	// From here we may require up to 4+1+3 phonemes

	// This may require up to 4 phonemes
	if ((option_capitals == 1) && (word_flags & FLAG_FIRST_UPPER)) {
		SetPlist2(&ph_list2[n_ph_list2++], phonPAUSE_SHORT);
		SetPlist2(&ph_list2[n_ph_list2++], phonCAPITAL);
		if ((word_flags & FLAG_ALL_UPPER) && IsAlpha(word[1])) {
			// word > 1 letter and all capitals
			SetPlist2(&ph_list2[n_ph_list2++], phonPAUSE_SHORT);
			SetPlist2(&ph_list2[n_ph_list2++], phonCAPITAL);
		}
	}

	// This may require up to 1 phoneme
	if (switch_phonemes >= 0) {
		if ((p[0] == phonPAUSE) && (p[1] == phonSWITCH)) {
			// the new word starts with a phoneme table switch, so there's no need to switch before it.
			if (ph_list2[n_ph_list2-1].phcode == phonSWITCH) {
				// previous phoneme is also a phonSWITCH, delete it
				n_ph_list2--;
			}
		} else {
			// this word uses a different phoneme table
			if (ph_list2[n_ph_list2-1].phcode == phonSWITCH) {
				// previous phoneme is also a phonSWITCH, just change its phoneme table number
				n_ph_list2--;
			} else
				SetPlist2(&ph_list2[n_ph_list2], phonSWITCH);
			ph_list2[n_ph_list2++].tone_ph = switch_phonemes; // temporary phoneme table number
		}
	}

	// remove initial pause from a word if it follows a hyphen
	if ((word_flags & FLAG_HYPHEN) && (phoneme_tab[*p]->type == phPAUSE))
		p++;

	if ((p[0] == 0) && (embedded_flag)) {
		// no phonemes.  Insert a very short pause to carry an embedded command
		p[0] = phonPAUSE_VSHORT;
		p[1] = 0;
	}

	// Each iteration may require up to 1 phoneme
	// and after this loop we may require up to 3 phonemes
	// and our caller requires 2 phonemes
	while (((ph_code = *p++) != 0) && (n_ph_list2 < N_PHONEME_LIST-3-2)) {
		if (ph_code == 255)
			continue; // unknown phoneme

		// Add the phonemes to the first stage phoneme list (ph_list2)
		ph = phoneme_tab[ph_code];
		if (ph == NULL) {
			printf("Invalid phoneme code %d\n", ph_code);
			continue;
		}

		if (ph_code == phonSWITCH) {
			ph_list2[n_ph_list2].phcode = ph_code;
			ph_list2[n_ph_list2].stresslevel = 0;
			ph_list2[n_ph_list2].sourceix = 0;
			ph_list2[n_ph_list2].synthflags = 0;
			ph_list2[n_ph_list2++].tone_ph = *p;
			SelectPhonemeTable(*p);
			p++;
		} else if (ph->type == phSTRESS) {
			// don't add stress phonemes codes to the list, but give their stress
			// value to the next vowel phoneme
			// std_length is used to hold stress number or (if >10) a tone number for a tone language
			if (ph->program == 0)
				next_stress = ph->std_length;
			else {
				// for tone languages, the tone number for a syllable follows the vowel
				if (prev_vowel >= 0)
					ph_list2[prev_vowel].tone_ph = ph_code;
				else
					next_tone = ph_code; // no previous vowel, apply to the next vowel
			}
		} else if (ph_code == phonSYLLABIC) {
			// mark the previous phoneme as a syllabic consonant
			prev_vowel = n_ph_list2-1;
			ph_list2[prev_vowel].synthflags |= SFLAG_SYLLABLE;
			ph_list2[prev_vowel].stresslevel = next_stress;
		} else if (ph_code == phonLENGTHEN)
			ph_list2[n_ph_list2-1].synthflags |= SFLAG_LENGTHEN;
		else if (ph_code == phonEND_WORD) {
			// a || symbol in a phoneme string was used to indicate a word boundary
			// Don't add this phoneme to the list, but make sure the next phoneme has
			// a newword indication
			srcix = source_ix+1;
		} else if (ph_code == phonX1) {
			// a language specific action
				flags |= FLAG_DOUBLING;
		} else {
			ph_list2[n_ph_list2].phcode = ph_code;
			ph_list2[n_ph_list2].tone_ph = 0;
			ph_list2[n_ph_list2].synthflags = embedded_flag | found_dict_flag;
			embedded_flag = 0;
			ph_list2[n_ph_list2].sourceix = srcix;
			srcix = 0;

			if (ph->type == phVOWEL) {
				stress = next_stress;
				next_stress = 1; // default is 'unstressed'

				if (stress >= 4)
					any_stressed_words = true;

				if ((prev_vowel >= 0) && (n_ph_list2-1) != prev_vowel)
					ph_list2[n_ph_list2-1].stresslevel = stress; // set stress for previous consonant

				ph_list2[n_ph_list2].synthflags |= SFLAG_SYLLABLE;
				prev_vowel = n_ph_list2;

				if (stress > max_stress) {
					max_stress = stress;
					max_stress_ix = n_ph_list2;
				}
				if (next_tone != 0) {
					ph_list2[n_ph_list2].tone_ph = next_tone;
					next_tone = 0;
				}
			} else {
				if (first_phoneme && tr->prev_dict_flags[0] & FLAG_DOUBLING) {
						// double the initial consonant if the previous word is marked with a flag
					ph_list2[n_ph_list2].synthflags |= SFLAG_LENGTHEN;
				}
			}

			ph_list2[n_ph_list2].stresslevel = stress;
			n_ph_list2++;
			first_phoneme = false;
		}
	}
	// From here, we may require up to 3 phonemes

	// This may require up to 1 phoneme
	if (word_flags & FLAG_COMMA_AFTER)
		SetPlist2(&ph_list2[n_ph_list2++], phonPAUSE_CLAUSE);

	// don't set new-word if there is a hyphen before it
	if ((word_flags & FLAG_HYPHEN) == 0)
		plist2->sourceix = source_ix;

	tr->end_stressed_vowel = 0;
	if ((stress >= 4) && (phoneme_tab[ph_list2[n_ph_list2-1].phcode]->type == phVOWEL))
		tr->end_stressed_vowel = 1; // word ends with a stressed vowel

	// This may require up to 1 phoneme
	if (switch_phonemes >= 0) {
		// this word uses a different phoneme table, now switch back
		strcpy(dictionary_name, old_dictionary_name);
		SelectPhonemeTable(voice->phoneme_tab_ix);
		SetPlist2(&ph_list2[n_ph_list2], phonSWITCH);
		ph_list2[n_ph_list2++].tone_ph = voice->phoneme_tab_ix; // original phoneme table number
	}


	// This may require up to 1 phoneme
	if (pitch_raised > 0) {
		embedded_list[embedded_ix++] = EMBED_P+0x60+0x80 + (pitch_raised << 8); // lower pitch
		SetPlist2(&ph_list2[n_ph_list2], phonPAUSE_SHORT);
		ph_list2[n_ph_list2++].synthflags = SFLAG_EMBEDDED;
	}

	if (flags & FLAG_STRESS_END2) {
		// this's word's stress could be increased later
		ph_list2[max_stress_ix].synthflags |= SFLAG_PROMOTE_STRESS;
	}

	tr->prev_dict_flags[0] = flags;
	return flags;
}

static int EmbeddedCommand(unsigned int *source_index_out)
{
	// An embedded command to change the pitch, volume, etc.
	// returns number of commands added to embedded_list

	// pitch,speed,amplitude,expression,reverb,tone,voice,sayas
	const char *commands = "PSARHTIVYMUBF";
	int value = -1;
	int sign = 0;
	unsigned char c;
	char *p;
	int cmd;
	int source_index = *source_index_out;

	c = source[source_index];
	if (c == '+') {
		sign = 0x40;
		source_index++;
	} else if (c == '-') {
		sign = 0x60;
		source_index++;
	}

	if (IsDigit09(source[source_index])) {
		value = atoi(&source[source_index]);
		while (IsDigit09(source[source_index]))
			source_index++;
	}

	c = source[source_index++];
	if (embedded_ix >= (N_EMBEDDED_LIST - 2))
		return 0; // list is full

	if ((p = strchr_w(commands, c)) == NULL)
		return 0;
	cmd = (p - commands)+1;
	if (value == -1) {
		value = embedded_default[cmd];
		sign = 0;
	}

	if (cmd == EMBED_Y) {
		option_sayas2 = value;
		count_sayas_digits = 0;
	}
	if (cmd == EMBED_F) {
		if (value >= 3)
			word_emphasis = FLAG_EMPHASIZED;
		else
			word_emphasis = 0;
	}

	embedded_list[embedded_ix++] = cmd + sign + (value << 8);
	*source_index_out = source_index;
	return 1;
}

static const char *FindReplacementChars(Translator *tr, const char **pfrom, unsigned int c, const char *next, int *ignore_next_n)
{
	const char *from = *pfrom;
	while ( !is_str_totally_null(from, 4) ) {
		unsigned int fc = 0; // from character
		unsigned int nc = c; // next character
		const char *match_next = next;

		*pfrom = from;

		from += utf8_in((int *)&fc, from);
		if (nc == fc) {
			if (*from == 0) return from + 1;

			bool matched = true;
			int nmatched = 0;
			while (*from != 0) {
				from += utf8_in((int *)&fc, from);

				match_next += utf8_in((int *)&nc, match_next);
				nc = towlower2(nc, tr);

				if (nc != fc)
					matched = false;
				else
					nmatched++;
			}

			if (matched) {
				*ignore_next_n = nmatched;
				return from + 1;
			}
		}

		// replacement 'from' string (skip the remaining part, if any)
		while (*from != '\0') from++;
		from++;

		// replacement 'to' string
		while (*from != '\0') from++;
		from++;
	}
	return NULL;
}

// SubstituteChar's state between the characters of one .replace match
static int ignore_next_n = 0; // source characters still to skip
// After a replacement of two or more characters by two (for example Arabic
// fatha + shadda > shadda + fatha), the second replacement character is
// inserted and comes through SubstituteChar before the source characters to skip:
// let it pass, then skip the source characters.
static bool pass_inserted = false;

// The clause loop reads the current source character again (after it put a space before it):
// that character must be matched afresh, not skipped as the rest of the match it started ("25°C").
static void RestartSubstituteChar(void)
{
	ignore_next_n = 0;
	pass_inserted = false;
}

// handle .replace rule in xx_rules file
static int SubstituteChar(Translator *tr, unsigned int c, unsigned int next_in, const char *next, int *insert, int *wordflags)
{
	unsigned int new_c, c2 = ' ', c_lower;
	int upper_case = 0;

	if (pass_inserted) {
		pass_inserted = false;
		return c;
	}
	if (ignore_next_n > 0) {
		ignore_next_n--;
		return 8;
	}

	if (c == 0) return 0;

	const char *from = (const char *)tr->langopts.replace_chars;
	if (from == NULL)
		return c;

	// there is a list of character codes to be substituted with alternative codes

	if (iswupper(c_lower = c)) {
		c_lower = towlower2(c, tr);
		upper_case = 1;
	}

	const char *to = FindReplacementChars(tr, &from, c_lower, next, &ignore_next_n);
	if (to == NULL)
		return c; // no substitution

	if (option_phonemes & espeakPHONEMES_TRACE)
		fprintf(f_trans, "Replace: %s > %s\n", from, to);

	to += utf8_in((int *)&new_c, to);
	if (*to != 0) {
		// there is a second character to be inserted
		// don't convert the case of the second character unless the next letter is also upper case
		to += utf8_in((int *)&c2, to);
		if (upper_case && iswupper(next_in))
			c2 = ucd_toupper(c2);
		*insert = c2;
		if (ignore_next_n > 0)
			pass_inserted = true;
	}

	if (upper_case)
		new_c = ucd_toupper(new_c);

	*wordflags |= FLAG_CHAR_REPLACED;
	return new_c;
}

static int NormalizeStyledLatin(unsigned int c)
{
	// Map a stylized Latin letter or digit to plain ASCII so it is read as
	// text instead of spelled out as a Unicode codepoint. Covers the
	// Mathematical Alphanumeric Symbols (bold, italic, script, fraktur,
	// double-struck, sans-serif, monospace), the Letterlike Symbols that fill
	// the holes in that block, and the fullwidth Latin forms. Returns 0 if c
	// is not one of these.

	// Mathematical Alphanumeric Symbols
	if (c >= 0x1d400 && c <= 0x1d7ff) {
		if (c >= 0x1d7ce)
			return '0' + (c - 0x1d7ce) % 10; // five styles of digits 0-9
		if (c <= 0x1d6a3) {
			// 13 styles of 52 letters, each laid out A-Z then a-z
			int o = (c - 0x1d400) % 52;
			return o < 26 ? 'A' + o : 'a' + (o - 26);
		}
		if (c == 0x1d6a4) return 'i'; // italic dotless i
		if (c == 0x1d6a5) return 'j'; // italic dotless j
		return 0; // Greek styles (1d6a8..1d7cd): left unchanged
	}

	// Fullwidth Latin letters and digits
	if (c >= 0xff21 && c <= 0xff3a) return 'A' + (c - 0xff21);
	if (c >= 0xff41 && c <= 0xff5a) return 'a' + (c - 0xff41);
	if (c >= 0xff10 && c <= 0xff19) return '0' + (c - 0xff10);

	// Letters reserved in the math block because they are unified with the
	// Letterlike Symbols block; the Letterlike codepoint is what appears.
	switch (c) {
	case 0x210e: return 'h'; // italic small h (PLANCK CONSTANT)
	case 0x212c: return 'B'; case 0x2130: return 'E'; case 0x2131: return 'F';
	case 0x210b: return 'H'; case 0x2110: return 'I'; case 0x2112: return 'L';
	case 0x2133: return 'M'; case 0x211b: return 'R'; // script capitals
	case 0x212f: return 'e'; case 0x210a: return 'g'; case 0x2134: return 'o'; // script small
	case 0x212d: return 'C'; case 0x210c: return 'H'; case 0x2111: return 'I';
	case 0x211c: return 'R'; case 0x2128: return 'Z'; // fraktur capitals
	case 0x2102: return 'C'; case 0x210d: return 'H'; case 0x2115: return 'N';
	case 0x2119: return 'P'; case 0x211a: return 'Q'; case 0x211d: return 'R';
	case 0x2124: return 'Z'; // double-struck capitals
	}
	return 0;
}

static bool IsCyrillic(unsigned int c)
{
	return (c >= 0x400) && (c <= 0x4ff);
}

static const char lookalike_latin[] = "aceopxyABCEHKMOPTXY";
static const unsigned short lookalike_cyrillic[] = {
	0x430, 0x441, 0x435, 0x43e, 0x440, 0x445, 0x443,
	0x410, 0x412, 0x421, 0x415, 0x41d, 0x41a, 0x41c, 0x41e, 0x420, 0x422, 0x425, 0x4ae
};

// The Cyrillic letter that a Latin letter looks like (a c e o p x y and capitals), or 0. Mongolian has Ү where Y is typed.
static unsigned int CyrillicLookalike(unsigned int c)
{
	const char *found = ((c != 0) && (c < 0x80)) ? strchr(lookalike_latin, (int)c) : NULL;
	return (found != NULL) ? lookalike_cyrillic[found - lookalike_latin] : 0;
}

// The Latin letter that a Cyrillic letter looks like, or 0. Not Ү: a Y is typed for it, it is not typed for a Y.
static unsigned int LatinLookalike(unsigned int c)
{
	if (c == 0x4ae)
		return 0;
	for (int ix = 0; lookalike_latin[ix] != 0; ix++) {
		if (lookalike_cyrillic[ix] == c)
			return lookalike_latin[ix];
	}
	return 0;
}

// "Сovid", "Аpple", "Pаjero", "facebоok": a Latin word in which a Mongolian letter is typed for the Latin letter it
// looks like (165 per 200K sentences). Does the letter that ends at `after` stand in such a word, up to its last Latin
// letter? The word has a Latin letter that no Mongolian letter looks like, other than the v typed for ү ("хvн"), and
// up to its last Latin letter no letter that only Mongolian has ("хvзvv"). Mongolian letters after that are an ending
// ("chatаас").
static bool IsInLatinWordWithLookalikes(const char *after)
{
	const char *start;
	const char *p;
	const char *last_latin = NULL;
	const char *first_mongolian_only = NULL;
	bool latin_only = false;
	int c;
	int len;

	const char *letter = after - utf8_in2(&c, after - 1, 1);
	for (start = letter; (start > source) && (len = utf8_in2(&c, start - 1, 1), iswalpha(c)); start -= len)
		;
	for (p = start; len = utf8_in(&c, p), iswalpha(c); p += len) {
		if (c < 0x80) {
			last_latin = p;
			if ((CyrillicLookalike(c) == 0) && ((c | 0x20) != 'v'))
				latin_only = true;
		} else if ((LatinLookalike(c) == 0) && (first_mongolian_only == NULL))
			first_mongolian_only = p;
	}
	return latin_only && (letter <= last_latin) && ((first_mongolian_only == NULL) || (first_mongolian_only > last_latin));
}

// "баруунaaс", "зуpaг": is the small Latin letter that ends at `after` one of a run typed for the Mongolian letters they
// look like? The run follows a Mongolian letter, and a Mongolian letter or the end of the word follows it.
static bool IsInLookalikeRunAfterMongolian(const char *after)
{
	const char *first = after - 1;
	const char *end = after;
	int before;
	int next;

	while ((first > source) && (first[-1] >= 'a') && (CyrillicLookalike(first[-1]) != 0))
		first--;
	while ((*end >= 'a') && (CyrillicLookalike(*end) != 0))
		end++;
	if (first <= source)
		return false;
	utf8_in2(&before, first - 1, 1);
	utf8_in(&next, end);
	return IsCyrillic(before) && (IsCyrillic(next) || !iswalpha(next));
}

// Older fonts had no ү, and texts typed with them have a Latin v in its place (хvн, vнэ, дvv, "тийм vv"; 1000 per 200K
// sentences of news). Is the v or V that ends at `after` such a letter? It is when it, or the v's it stands among,
// touch a Mongolian letter and no Latin one ("TVийн" and "Kyivт" keep their v), and as the particle "vv" on its own.
// A word may start with V, or with the Y that looks like Ү ("Vvнд", "Yvнийг").
static bool IsVTypedForUe(const char *after)
{
	const char *first = after - 1;
	const char *end = after;
	int before = ' ';
	int next;

	while ((first > source) && ((first[-1] | 0x20) == 'v'))
		first--;
	while (*end == 'v')
		end++;
	if ((first > source) && (first[-1] == 'Y'))
		first--; // "Yvнийг": Y typed for Ү
	if (first > source)
		utf8_in2(&before, first - 1, 1);
	utf8_in(&next, end);
	if ((*first == 'V') || (*first == 'Y'))
		return !iswalpha(before) && IsCyrillic(next) && !iswupper(next); // "ХV зуун", "VЗ": it may be the Roman five
	if (IsCyrillic(before) || IsCyrillic(next))
		return !(iswalpha(before) && !IsCyrillic(before)) && !(iswalpha(next) && !IsCyrillic(next));
	return !iswalpha(before) && !iswalpha(next) && (end - first == 2) && (memcmp(first, "vv", 2) == 0);
}

// The length in bytes of the run of letters that starts here
static int LetterRunLength(const char *text)
{
	int c;
	int len = 0;

	while (utf8_in(&c, &text[len]), iswalpha(c))
		len += utf8_in(&c, &text[len]);
	return len;
}

// The length in bytes of the word that starts here (letters up to the next character that is not one) if it is an ending
// that follows a number or an acronym: one of the language's number_ending_words, or the one-letter ending т, д, н, р,
// г or с. Otherwise 0.
static int EndingLength(const Translator *tr, const char *text)
{
	int c;
	int len = 0;
	int n_letters = 0;
	const int first = (unsigned char)text[0] * 256 + (unsigned char)text[1];

	while (utf8_in(&c, &text[len]), iswalpha(c)) {
		len += utf8_in(&c, &text[len]);
		n_letters++;
	}
	if (n_letters == 1)
		return ((first == 0xd182) || (first == 0xd0b4) || (first == 0xd0bd) || (first == 0xd180) || (first == 0xd0b3) || (first == 0xd181)) ? len : 0; // UTF-8 т д н р г с
	if (tr->langopts.number_ending_words == NULL)
		return 0;
	for (const char * const *ending = tr->langopts.number_ending_words; *ending != NULL; ending++) {
		if (((int)strlen(*ending) == len) && (memcmp(text, *ending, len) == 0))
			return len;
	}
	return 0;
}

// "10 –аас", "1920 -оод", "API –д", "7 -р анги": an ending typed after a space and a dash (57 per 200K sentences),
// or after a hyphen and a space ("17- ны", 25 per 200K; an en dash before a space ends the clause).
// The text after the number, acronym or Latin word is rewritten in place as the ending after a hyphen ("10-аас").
static void JoinSpacedEnding(const Translator *tr, char *after_word)
{
	int dash;
	const bool space_first = (after_word[0] == ' ');
	char *ending = &after_word[space_first ? 1 : 0];

	ending += utf8_in(&dash, ending);
	if ((dash != '-') && (dash != 0x2013))
		return;
	if (!space_first) {
		if (ending[0] != ' ')
			return;
		ending++;
	}
	const int ending_len = EndingLength(tr, ending);
	if (ending_len == 0)
		return;
	const char *text_after = &ending[ending_len];
	after_word[0] = '-';
	memmove(&after_word[1], ending, ending_len);
	memset(&after_word[1 + ending_len], ' ', text_after - &after_word[1 + ending_len]);
}

// "187 (7.9%)-гоор", "5,798 (25.4%)-аар": the ending typed after a share in brackets is written for the number before
// the brackets (10 per 200K sentences). The text after that number is rewritten in place as "187-гоор (7.9%)".
static void MoveEndingBeforeBracketedShare(char *after_number)
{
	char share[24];
	const char *p = &after_number[2];

	while (IsDigit09(*p) || (*p == '.') || (*p == ','))
		p++;
	if ((p == &after_number[2]) || (p[0] != '%') || (p[1] != ')') || (p[2] != '-'))
		return;
	const size_t share_len = &p[2] - after_number; // " (7.9%)"
	const int ending_len = LetterRunLength(&p[3]);
	if ((ending_len == 0) || (share_len > sizeof(share)))
		return;
	memcpy(share, after_number, share_len);
	memmove(after_number, &p[2], 1 + ending_len);
	memcpy(&after_number[1 + ending_len], share, share_len);
}

// "мянга (21.7%)-аар": after a word, the ending typed after a share in brackets is the share's (3 per 200K sentences).
// The text after the percent sign is rewritten in place as "-аар)".
static void MoveEndingIntoBracket(char *after_percent)
{
	const int ending_len = LetterRunLength(&after_percent[2]);
	if (ending_len == 0)
		return;
	memmove(after_percent, &after_percent[1], 1 + ending_len);
	after_percent[1 + ending_len] = ')';
}

// "Эх орон"-36, "Учиртай гурван толгой"-1934: a number after a closing quote or bracket and a hyphen is not a minus
// (5 per 200K sentences). Dropping the mark, as before a case ending, is not enough here: the tokenizer reads it
// again from the clause text and parts the hyphen from the word. The hyphen and number move up to the word in place.
static void JoinNumberOverClosingMark(char *after_word)
{
	static const unsigned short closing_marks[] = { ')', ']', '"', '\'', 0xbb, 0x2019, 0x201d, 0 };
	int mark;
	const int mark_len = utf8_in(&mark, after_word);
	const char *rest = &after_word[mark_len];

	if (!lookupwchar(closing_marks, mark) || (rest[0] != '-') || !IsDigit09(rest[1]))
		return;
	const size_t rest_len = strcspn(rest, " ");
	memmove(after_word, rest, rest_len);
	memset(&after_word[rest_len], ' ', mark_len);
}

// "ОХУд", "ЗХУын", "ДЭМБаас": is this the ending of an acronym it is typed straight onto (29 per 200K sentences)?
// Not the one-letter т, н, р or г: "МВт" is a unit.
static bool IsEndingOnAcronym(const Translator *tr, const char *ending)
{
	const int len = EndingLength(tr, ending);
	return (len > 2) || ((len == 2) && (memcmp(ending, "\xd0\xb4", 2) == 0)); // UTF-8 д
}

// Is the letter that ends at `after` the first of such an ending: do two capitals stand before it?
static bool StartsEndingOnAcronym(const Translator *tr, const char *after)
{
	int letter;
	int capital1;
	int capital2;
	const char *ending = after - utf8_in2(&letter, after - 1, 1);

	if (ending <= source)
		return false;
	const char *capital = ending - utf8_in2(&capital1, ending - 1, 1);
	if (capital <= source)
		return false;
	utf8_in2(&capital2, capital - 1, 1);
	return iswupper(capital1) && iswupper(capital2) && IsEndingOnAcronym(tr, ending);
}

// Is the sign c, which ends at `after`, between two numbers: "1440x720", or with a space on each side "3 x 4"?
static bool IsBetweenNumbers(const char *after, unsigned int c, unsigned int prev_in, unsigned int next_in)
{
	if (iswdigit(prev_in) && iswdigit(next_in))
		return true;
	const ptrdiff_t sign_ix = (after - source) - ((c < 0x80) ? 1 : 2);
	return (prev_in == ' ') && (next_in == ' ') && (sign_ix >= 2)
	       && isdigit((unsigned char)source[sign_ix - 2]) && isdigit((unsigned char)after[1]);
}

// Is the slash that ends at `after` between two Cyrillic words of two letters or more: "эцэг/эх", "хүн/км²"?
static bool IsBetweenCyrillicWords(const char *after, unsigned int prev_in, unsigned int next_in)
{
	const ptrdiff_t slash_ix = (after - source) - 1;
	int before_prev;
	int after_next;
	if (!IsCyrillic(prev_in) || !IsCyrillic(next_in) || (slash_ix < 4))
		return false;
	utf8_in2(&before_prev, &source[slash_ix - 3], 1);
	utf8_in(&after_next, &after[2]);
	return IsCyrillic(before_prev) && IsCyrillic(after_next);
}

// "4.175 хувийн", "3.305 сая": a single group of three digits before a percent or a scale word is a decimal. The word
// may have a case ending (хувиар, саяас); хувьцаа, хувцас and саяхан are other words.
static bool BeforePercentOrScale(const char *p)
{
	static const char * const stems[] = { "хувь", "хув", "сая", "тэрбум", "их наяд", "мянга", NULL };
	static const char * const case_endings[] = {
		"", "д", "н", "ны", "тай", "ын", "ийн", "ыг", "ийг", "аас", "ас", "иас", "аар", "ар", "иар", NULL
	};

	while (*p == ' ')
		p++;
	if (*p == '%')
		return true;
	for (const char * const *stem = stems; *stem != NULL; stem++) {
		if (strncmp(p, *stem, strlen(*stem)) != 0)
			continue;
		const char *ending = &p[strlen(*stem)];
		for (const char * const *listed = case_endings; *listed != NULL; listed++) {
			int after;
			utf8_in(&after, &ending[strlen(*listed)]);
			if ((strncmp(ending, *listed, strlen(*listed)) == 0) && !iswalpha(after))
				return true;
		}
	}
	return false;
}

// Is this full stop of the clause text one between the groups of three digits of a number: "192.000", "1.392.000",
// "78.832 хүн"? "4.175 хувь" is a decimal, "2020.09.01" a date and "192.168.100.200" an address. Without its dots the
// number is read, and takes its endings, ranges and ordinals, as one written without them.
static bool IsThousandsDot(const char *dot)
{
	const char *start = dot;
	for (;;) {
		int n_digits = 0;
		while ((start - n_digits > source) && IsDigit09(start[-n_digits-1]))
			n_digits++;
		if ((n_digits < 1) || (n_digits > 3))
			return false;
		start -= n_digits;
		if ((start - source < 2) || (start[-1] != '.') || !IsDigit09(start[-2]))
			break; // the number starts here
		if (n_digits != 3)
			return false;
		start--; // the dot before this group
	}
	if (start[0] == '0')
		return false;

	int n_groups = 0;
	bool zeros = false;
	bool address_sized = atoi(start) <= 255;
	const char *p = start;
	while (IsDigit09(*p))
		p++;
	for (; (p[0] == '.') && IsDigit09(p[1]) && IsDigit09(p[2]) && IsDigit09(p[3]); p += 4) {
		n_groups++;
		zeros = (memcmp(&p[1], "000", 3) == 0);
		address_sized = address_sized && (atoi(&p[1]) <= 255);
	}
	if ((p <= dot) || IsDigit09(*p) || ((*p == '.') && IsDigit09(p[1])))
		return false;
	if ((n_groups == 3) && address_sized && !zeros)
		return false; // "192.168.100.200": four numbers up to 255 are an address, read with its dots
	return (n_groups > 1) || zeros || !BeforePercentOrScale(p);
}

// Every Mongolian word has a vowel: a lower-case word without a Mongolian vowel letter is an abbreviation, after a
// number a unit ("см", "л", "кг"; not the particle "нь").
static bool IsVowellessWord(Translator *tr, const char *word)
{
	int letter;
	int n_letters = 0;

	for (;; n_letters++) {
		word += utf8_in(&letter, word);
		if (!iswlower(letter))
			return n_letters > 0;
		if (IsVowel(tr, letter) || (letter == 0x44c) || (letter == 0x44a))
			return false;
	}
}

// "100 г давс", "790 г. жинтэй": the г of grams, typed after a number and the spaces at `spaces`, moves up to its number
// in the clause text with its full stop, to be read as "100г давс". "г.м." is гэх мэт. г is the accusative ending after
// a hyphen ("100-г"), and here after a fraction and after a number that is a name ("1/3 г буцааж", "RFC 2385 г тодорхойлж").
// The г that is a sign of its own after the spaces at `spaces` ("г давс", "г. жинтэй", not "г.м." or a word), or NULL.
static const char *LoneGramSign(const char *spaces)
{
	const char *sign = spaces;
	const size_t sign_length = strlen("г");
	int after;
	int after2;

	while (*sign == ' ')
		sign++;
	if (strncmp(sign, "г", sign_length) != 0)
		return NULL;
	utf8_in(&after2, &sign[sign_length + utf8_in(&after, &sign[sign_length])]);
	return (iswalpha(after) || ((after == '.') && iswalpha(after2))) ? NULL : sign;
}

static void JoinSpacedGramSign(char *spaces)
{
	const char *number = spaces;
	const char *sign = LoneGramSign(spaces);
	size_t sign_length = strlen("г");

	if (sign == NULL)
		return;
	while ((number > source) && IsDigit09(number[-1]))
		number--;
	if ((number > source) && (number[-1] == '/'))
		return;
	if ((number - source >= 2) && (number[-1] == ' ') && ((number[-2] & 0x80) == 0) && isalpha(number[-2]))
		return;
	if (sign[sign_length] == '.')
		sign_length++;
	memmove(spaces, sign, sign_length);
	memset(&spaces[sign_length], ' ', sign - spaces);
}

// A currency sign that is typed before its amount, and the word it is read as.
typedef struct {
	const char *sign;
	const char *name;
} CURRENCY_SIGN;

static const CURRENCY_SIGN *CurrencySignAt(const char *text)
{
	static const CURRENCY_SIGN currency_signs[] = {
		{ "$", "доллар" }, { "€", "евро" }, { "£", "паунд" }, { "¥", "иен" }, { "₮", "төгрөг" }, { NULL, NULL }
	};

	for (const CURRENCY_SIGN *currency = currency_signs; currency->sign != NULL; currency++) {
		if (strncmp(text, currency->sign, strlen(currency->sign)) == 0)
			return currency;
	}
	return NULL;
}

// The end of the amount at `number`: a number with гаруй and a scale word ("19.95", "3 тэрбум", "6 гаруй сая").
static char *AmountEnd(char *number)
{
	static const char * const scales[] = { " мянга", " сая", " тэрбум", " их наяд", NULL };
	static const char more_than[] = " гаруй";
	char *end = number;

	while (IsDigit09(*end) || (((*end == '.') || (*end == ',')) && IsDigit09(end[1])))
		end++;
	if (strncmp(end, more_than, strlen(more_than)) == 0)
		end += strlen(more_than);
	for (const char * const *scale = scales; *scale != NULL; scale++) {
		if (strncmp(end, *scale, strlen(*scale)) == 0)
			return end + strlen(*scale);
	}
	return end;
}

// The length of the hyphen or dash that the text starts with, or 0.
static size_t RangeDashLength(const char *text)
{
	int c;
	const int length = utf8_in(&c, text);
	return ((c == '-') || (c == 0x2013) || (c == 0x2014)) ? length : 0;
}

// "$100", "€50", "$ 19.95", "$3 тэрбум орчим", "$6 гаруй сая": a currency sign typed before its amount is read after it,
// as the amount is said (34 per 200K sentences). The sign at `sign` moves behind its amount in the clause text: behind
// both amounts of a range ("$30–35", "$5-$10") and before a case ending, which is then the ending of the currency's
// name ("$200-аас" доллараас). An amount that names its currency ("$600 сая долларын") loses the sign. An ending
// typed onto a scale word ("$233 саяын") is left as typed, and so is a sign after a number (`after_number`): it is
// that number's ("100 ₮ 50 €"), or its amount would be read as that number's last three digits ("2020 $100").
static void MoveCurrencySignAfterAmount(char *sign, bool after_number)
{
	const CURRENCY_SIGN *currency = CurrencySignAt(sign);
	if (currency == NULL)
		return;

	const size_t sign_length = strlen(currency->sign);
	char *number = sign + sign_length;
	while (*number == ' ')
		number++;
	if (!IsDigit09(*number) || after_number)
		return;

	char *end = AmountEnd(number);
	char *const first_end = end;
	char *second = end + RangeDashLength(end);
	const size_t second_sign_length = (strncmp(second, currency->sign, sign_length) == 0) ? sign_length : 0;
	if ((second > end) && IsDigit09(second[second_sign_length]))
		end = AmountEnd(second + second_sign_length);

	int after;
	utf8_in(&after, end);
	if (iswalnum(after) || IsDigit09(end[RangeDashLength(end)]))
		return; // an ending typed onto a scale word, or a third number

	const char *next = end;
	while (*next == ' ')
		next++;
	const bool named = strncmp(next, currency->name, strlen(currency->name)) == 0;

	// the amounts, without the sign of the second one, then the sign, fill the end of the text they had; spaces the start
	char amounts[96];
	const size_t first_length = first_end - number;
	const size_t second_length = (end > first_end) ? (size_t)(end - (second + second_sign_length)) + (second - first_end) : 0;
	const size_t said_length = first_length + second_length + (named ? 0 : sign_length);
	if (first_length + second_length >= sizeof(amounts))
		return;
	memcpy(amounts, number, first_length);
	if (second_length > 0) {
		memcpy(&amounts[first_length], first_end, second - first_end);
		memcpy(&amounts[first_length + (second - first_end)], second + second_sign_length, end - (second + second_sign_length));
	}
	memset(sign, ' ', end - sign);
	memcpy(end - said_length, amounts, first_length + second_length);
	if (!named)
		memcpy(end - sign_length, currency->sign, sign_length);
}

// NUM2_CURRENCY_SIGN_FIRST: every currency sign of the clause that stands before its amount, not after a letter or a
// digit ("US$100"), moves behind it.
static void MoveCurrencySignsAfterAmounts(char *clause)
{
	int prev = ' ';
	int prev_printed = ' ';

	for (char *p = clause; *p != 0; ) {
		if (!iswalnum(prev))
			MoveCurrencySignAfterAmount(p, iswdigit(prev_printed));
		p += utf8_in(&prev, p);
		if (prev != ' ')
			prev_printed = prev;
	}
}

// NUM2_DATE_DOTS: "2010-02-14", "2012/12/09", "2006/9/27": a date typed year first with hyphens or slashes is read as
// one typed with full stops (21 per 200K sentences): the two separators after the year at `year` become full stops in
// the clause text. With hyphens the month and the day have two digits each, which numbers of a range need not have
// ("2010-2-14"); a fourth number makes it no date ("2010-02-14-15").
static void DotYearFirstDate(char *year)
{
	const char separator = year[4];
	const int max_field = 2;
	const int min_field = (separator == '-') ? 2 : 1;
	char *month = &year[5];
	char *month_end;
	char *day_end;

	if (!IsDigit09(year[0]) || !IsDigit09(year[1]) || !IsDigit09(year[2]) || !IsDigit09(year[3]))
		return;
	if (((separator != '-') && (separator != '/')) || !IsDigit09(month[0]))
		return;
	const long year_value = strtol(year, NULL, 10);
	const long month_value = strtol(month, &month_end, 10);
	if ((month_end[0] != separator) || !IsDigit09(month_end[1]))
		return;
	const long day_value = strtol(&month_end[1], &day_end, 10);
	const int month_digits = month_end - month;
	const int day_digits = day_end - &month_end[1];
	if ((month_digits < min_field) || (month_digits > max_field) || (day_digits < min_field) || (day_digits > max_field))
		return;
	if ((year_value < 1900) || (year_value >= 2100) || (month_value < 1) || (month_value > 12) || (day_value < 1) || (day_value > 31))
		return;
	if (((day_end[0] == separator) || (day_end[0] == '.')) && IsDigit09(day_end[1]))
		return;
	year[4] = '.';
	month_end[0] = '.';
}

static void DotYearFirstDates(char *clause)
{
	int prev = ' ';
	int before_prev = ' ';

	for (char *p = clause; *p != 0; ) {
		const bool after_opening_slash = (prev == '/') && !iswalnum(before_prev); // "/2013-11-17/": slashes as brackets
		if (after_opening_slash || (!iswalnum(prev) && (prev != '.') && (prev != '-') && (prev != '/') && (prev != ',')))
			DotYearFirstDate(p);
		before_prev = prev;
		p += utf8_in(&prev, p);
	}
}

// "0,5 г давс", "2,25г": the decimal comma at `comma` becomes a point in the clause text when the gram sign follows
// its one or two digits. With the point the number is one word, which the sign can be typed onto ("0.5г"); the
// fraction after a comma is a word of its own, two spaces before the sign, where "100-г" has its accusative ending.
static void PointDecimalBeforeGramSign(char *comma)
{
	const char *number = comma;
	int n_fraction = 0;

	while ((number > source) && IsDigit09(number[-1]))
		number--;
	if ((number > source) && ((number[-1] == ',') || (number[-1] == '.')))
		return; // "1,2,5 г": a list
	while (IsDigit09(comma[1 + n_fraction]))
		n_fraction++;
	if ((n_fraction >= 1) && (n_fraction <= 2) && (LoneGramSign(&comma[1 + n_fraction]) != NULL))
		comma[0] = '.';
}

// Do the digits at `number` start a range, as in "20-25" and "20–25"?
static bool StartsNumberRange(const char *number)
{
	while (IsDigit09(*number))
		number++;
	return ((number[0] == '-') && IsDigit09(number[1])) || ((strncmp(number, "–", 3) == 0) && IsDigit09(number[3]));
}

// "25°Cийн", "25°Сын": the length in bytes of the Latin or Mongolian C at `letter` when a case ending is typed onto it, or 0.
static int CelsiusLetterBeforeEnding(const Translator *tr, const char *letter)
{
	int c;
	const int len = utf8_in(&c, letter);

	if ((c != 'C') && (c != 'c') && (c != 0x421) && (c != 0x441))
		return 0;
	return (EndingLength(tr, &letter[len]) > 1) ? len : 0;
}

static bool StartsWithListed(const char *text, const char * const *list)
{
	for (; *list != NULL; list++) {
		if (strncmp(text, *list, strlen(*list)) == 0)
			return true;
	}
	return false;
}

// "12 км 2 газар", "5 м 3 ус": is the 2 or 3 at `power`, typed after a space, the power of the length unit before
// that space, as in "12 км2"? Each of the 40 in 200K sentences is an area or a volume; "2 м 3 см" is two measures.
static bool IsSpacedUnitPower(Translator *tr, const char *power)
{
	static const char * const length_units[] = { "км", "см", "дм", "м", NULL };
	static const char * const counted_words[] = { "удаа", "хүн", "дугаар", "дүгээр", "цаг", "минут", "секунд", "өдөр", "хоног", NULL };
	const char *next = &power[1];

	if ((*next != ' ') && (*next != 0) && (*next != ')'))
		return false; // "2-р давхар", "2.5 кг", "25 см"
	while (*next == ' ')
		next++;
	if (IsVowellessWord(tr, next))
		return false; // the number of another measure
	// "100 м 2 удаа", "42 км 3 цаг 20 минут", "400 м 2 дугаар байр": the count of the word after it, or its ordinal.
	// Not before жил, where it is a rate of flow ("33 м 3 жил": cubic metres a year, the one such case in 200K sentences).
	if (StartsWithListed(next, counted_words))
		return false;
	for (const char * const *unit = length_units; *unit != NULL; unit++) {
		const ptrdiff_t unit_ix = (power - source) - 1 - (ptrdiff_t)strlen(*unit);
		if ((unit_ix < 1) || (memcmp(&source[unit_ix], *unit, strlen(*unit)) != 0))
			continue;
		if (IsDigit09(source[unit_ix - 1]) || ((source[unit_ix - 1] == ' ') && (unit_ix >= 2) && IsDigit09(source[unit_ix - 2])))
			return true; // the unit follows a number
	}
	return false;
}

// The length in bytes of the I, V, X or Mongolian Х that starts at p, or 0.
static int RomanLetterLength(const char *p)
{
	if ((p[0] == 'I') || (p[0] == 'V') || (p[0] == 'X'))
		return 1;
	return (strncmp(p, "Х", 2) == 0) ? 2 : 0;
}

// "ХIV зуун", "ХХ зуунд", "Х зууны": is the Х or X that ends at `after` a letter of a Roman number typed with the
// Mongolian letter Х? Its word has only the letters Х, I, V and X, and is mixed with Latin ones, or two or three Х
// (the number in 97 of 97 per 200K sentences), or one Х before зуун, at an end of a range ("VIII-Х сар") or with the
// ordinal ending ("Х-р анги"). Otherwise one Х is the letter ("Х.Бат", "Х нарын").
static bool InRomanNumberWithKha(const char *after, unsigned int c)
{
	const char *start = after - ((c == 'X') ? 1 : 2);
	const char *p;
	int before = ' ';
	int next;
	int len;
	int n_letters = 0;
	int n_kha = 0;

	for (;;) {
		if ((start > source) && (RomanLetterLength(start - 1) == 1))
			start--;
		else if ((start - source >= 2) && (RomanLetterLength(start - 2) == 2))
			start -= 2;
		else
			break;
	}
	if (start > source)
		utf8_in2(&before, start - 1, 1);
	for (p = start; (len = RomanLetterLength(p)) > 0; p += len) {
		n_letters++;
		if (len == 2)
			n_kha++;
	}
	utf8_in(&next, p);
	if (iswalpha(before) || iswalpha(next) || (n_kha == 0))
		return false;
	if (n_kha < n_letters)
		return true;
	if (n_letters > 1)
		return n_letters <= 3;
	if ((p[0] == '-') && (RomanLetterLength(&p[1]) > 0))
		return true;
	if (strncmp(p, "-р", strlen("-р")) == 0) {
		utf8_in(&next, &p[strlen("-р")]);
		if (!iswalpha(next))
			return true;
	}
	if ((before == '-') && (((start - source >= 2) && (RomanLetterLength(start - 2) == 1))
	                        || ((start - source >= 3) && (RomanLetterLength(start - 3) == 2))))
		return true;
	while (*p == ' ')
		p++;
	return strncmp(p, "зуун", strlen("зуун")) == 0;
}

static int TranslateChar(Translator *tr, char *ptr, int prev_in, unsigned int c, unsigned int next_in, int *insert, int *wordflags)
{
	// To allow language specific examination and replacement of characters

	int code;
	int next2;

	int styled = NormalizeStyledLatin(c);
	if (styled != 0)
		return styled;

	static const unsigned char hangul_compatibility[0x34] = {
		0,  0x00, 0x01, 0xaa, 0x02, 0xac, 0xad, 0x03,
		0x04, 0x05, 0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb4,
		0xb6, 0x06, 0x07, 0x08, 0xb9, 0x09, 0x0a, 0xbc,
		0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x61,
		0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
		0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x70, 0x71,
		0x72, 0x73, 0x74, 0x75
	};

	// check for Korean Hangul letters
	if (((code = c - 0xac00) >= 0) && (c <= 0xd7af)) {
		// break a syllable hangul into 2 or 3 individual jamo
		int initial = (code/28)/21;
		int medial = (code/28) % 21;
		int final = code % 28;

		if (initial == 11) {
			// null initial
			c = medial + 0x1161;
			if (final > 0)
				*insert = final + 0x11a7;
		} else {
			// extract the initial and insert the remainder with a null initial
			c = initial + 0x1100;
			*insert = (11*28*21) + (medial*28) + final + 0xac00;
		}
		return c;
	} else if (((code = c - 0x3130) >= 0) && (code < 0x34)) {
		// Hangul compatibility jamo
		return hangul_compatibility[code] + 0x1100;
	}

	switch (tr->translator_name)
	{
	case L('a', 'f'):
	case L('n', 'l'):
		// look for 'n  and replace by a special character (unicode: schwa)

		if ((c == '\'') && !iswalpha(prev_in)) {
			utf8_in(&next2, &ptr[1]);

			if (IsSpace(next2)) {
				if ((next_in == 'n') && (tr->translator_name == L('a', 'f'))) {
					// n preceded by either apostrophe or U2019 "right single quotation mark"
					ptr[0] = ' '; // delete the n
					return 0x0259; // replace  '  by  unicode schwa character
				}
				if ((next_in == 'n') || (next_in == 't')) {
					// Dutch, [@n] and [@t]
					return 0x0259; // replace  '  by  unicode schwa character
				}
			}
		}
		break;
	case L('m', 'n'):
		// not after a Mongolian word: there the ending is one that a text about grammar cites ("нь -ын", 74 per 200K sentences)
		if ((iswalnum(c) || (c == 0x2103)) && ((next_in == ' ') || (next_in == '-')) && !(IsCyrillic(c) && iswlower(c))) // also after ℃ ("5°С -аар")
			JoinSpacedEnding(tr, ptr);
		// "8% -ийн", "“Монгол” -ын": also after the percent sign and after the quote that closes a name (72 per 200K sentences)
		if (((c == '%') || (((c == '"') || (c == 0x201d) || (c == 0xbb)) && iswalnum(prev_in))) && (next_in == ' '))
			JoinSpacedEnding(tr, ptr);
		if (iswdigit(c) && (ptr[0] == ' ') && (ptr[1] == '('))
			MoveEndingBeforeBracketedShare(ptr);
		if ((c == '%') && (ptr[0] == ')') && (ptr[1] == '-'))
			MoveEndingIntoBracket(ptr);
		if (iswalpha(c))
			JoinNumberOverClosingMark(ptr);
		if (iswdigit(c) && (ptr[0] == ' '))
			JoinSpacedGramSign(ptr);
		if (iswdigit(c) && (ptr[0] == ',') && IsDigit09(ptr[1]))
			PointDecimalBeforeGramSign(ptr);
		if (c == 0xb0) {
			const int letter_len = CelsiusLetterBeforeEnding(tr, ptr);
			if (letter_len > 0) {
				// the ending moves up to a hyphen written over the letter, to be read as "25℃-ийн"
				const int ending_len = EndingLength(tr, &ptr[letter_len]);
				ptr[0] = '-';
				memmove(&ptr[1], &ptr[letter_len], ending_len);
				memset(&ptr[1 + ending_len], ' ', letter_len - 1);
				return 0x2103;
			}
		}
		if (iswalpha(c) && (next_in == ' ') && ((ptr[1] == '2') || (ptr[1] == '3')) && IsSpacedUnitPower(tr, &ptr[1])) {
			// "12 км 2 газар": the digit moves up to its unit in the clause text, to be read as "12 км2 газар"
			ptr[0] = ptr[1];
			ptr[1] = ' ';
		}
		// Mongolian news text uses /.../ as brackets, and А/174 (a document number) is read without the slash:
		// a slash is read only between two letters or two digits (м/с, 1/2)
		if ((c == '/') && !((iswalpha(prev_in) && iswalpha(next_in)) || (iswdigit(prev_in) && iswdigit(next_in))))
			return 8; // ignore this character
		// "эцэг/эх", "хүн/км²": between two Mongolian words it parts them and is not read; between two single
		// letters it is said (у/м)
		if ((c == '/') && IsBetweenCyrillicWords(ptr, prev_in, next_in))
			return ' ';
		// "TCP/IP", "SSL/TLS", "I/O": between two Latin words it parts them and is not read (209 per 200K sentences)
		if ((c == '/') && !IsCyrillic(prev_in) && !IsCyrillic(next_in) && iswalpha(prev_in))
			return ' ';
		// "1440x720", "3 x 4", "3×4": a Latin x or a multiplication sign between numbers is the Cyrillic letter,
		// which mn_rules reads as the multiplication sign
		if (((c == 'x') || (c == 'X') || (c == 0xd7)) && IsBetweenNumbers(ptr, c, prev_in, next_in))
			return 0x445;
		// "км²", "м³": a raised 2 or 3 on a unit is its digit, which mn_list reads as квадрат and куб (209 per 200K sentences)
		if (((c == 0xb2) || (c == 0xb3)) && iswalpha(prev_in))
			return (c == 0xb2) ? '2' : '3';
		// a closing quote or bracket before a case ending ("коронавирус"-ийн, (АНУ)-ыг): no pause inside the word
		if ((IsBracket(c) || (c == '"')) && (next_in == '-') && iswalnum(prev_in))
			return 8;
		// "“хар зах”ын": the ending is typed onto the closing quote (16 per 200K sentences)
		if (((c == '"') || (c == 0x201d) || (c == 0xbb)) && IsCyrillic(prev_in) && (EndingLength(tr, ptr) > 0))
			return '-';
		// "10–15 хоног", "5–аас": an en dash typed between two numbers or letters without spaces is a hyphen (191 per
		// 200K sentences)
		if ((c == 0x2013) && iswalpha(prev_in) && iswdigit(next_in) && StartsNumberRange(ptr))
			return ' '; // "La–20-25%": the dash parts a word from a range, it does not make the range a name's number
		if ((c == 0x2013) && iswalnum(prev_in) && iswalnum(next_in))
			return '-';
		// "2—14 см", "1871—1918": a long dash between two digits is a range's hyphen too; between words it parts clauses
		if ((c == 0x2014) && iswdigit(prev_in) && iswdigit(next_in))
			return '-';
		// web pages leave zero width spaces and direction marks inside words (112 per 200K sentences), which would split them
		if ((c == 0x200b) || (c == 0x200e) || (c == 0x200f))
			return 8;
		// "150 т жинтэй", "2.5 т тэжээл": a lone т after a number and a space is the tonne sign, read as its abbreviation
		// тн (13 of 13 per 200K sentences). Typed onto the number or after a hyphen it is the dative ending ("41т", "5-т").
		if ((c == 0x442) && (prev_in == ' ') && !iswalpha(next_in) && (ptr - source >= 4) && IsDigit09(ptr[-4])) {
			*insert = 0x43d;
			return c;
		}
		// "41т", "8д", "5н удаа", "3р анги": a one-letter ending typed onto a number is read as after its hyphen (5-н, 3-р)
		if (iswdigit(prev_in) && !iswalpha(next_in) && ((c == 0x442) || (c == 0x434) || (c == 0x43d) || (c == 0x440))) {
			*insert = c;
			return '-';
		}
		// "ОХУд", "ЗХУын": an ending typed onto an acronym is read as after its hyphen (ОХУ-д). The acronym's word ends
		// after its last capital (the tokenizer would start a word at that capital), and the ending is marked as hyphenated.
		if (iswupper(c) && iswupper(prev_in) && iswlower(next_in) && IsEndingOnAcronym(tr, ptr))
			*insert = ' ';
		if (iswlower(c) && iswupper(prev_in) && StartsEndingOnAcronym(tr, ptr))
			*wordflags |= FLAG_HYPHEN;
		// "хуулиар.2006 оны", "p.169": a full stop between a letter and a number ends a sentence or an abbreviation,
		// it is not a decimal point (66 per 200K sentences)
		if ((c == '.') && iswalpha(prev_in) && iswdigit(next_in))
			return ' ';
		if ((c == '.') && iswdigit(prev_in) && iswdigit(next_in) && IsThousandsDot(&ptr[-1]))
			return 8;
		if (((c == 0x425) || (c == 'X')) && InRomanNumberWithKha(ptr, c))
			return 'X'; // "ХIV зуун": the whole number in Latin letters, for TranslateRoman
		const bool has_lookalike = (CyrillicLookalike(c) != 0) || (LatinLookalike(c) != 0);
		const bool in_latin_word = has_lookalike && IsInLatinWordWithLookalikes(ptr);
		if (in_latin_word && (LatinLookalike(c) != 0))
			return LatinLookalike(c); // "Сovid": the Mongolian letter is typed for the Latin one
		// A Latin letter typed in place of the Mongolian one it looks like (очиx, гoл, Yндэсний; 700 per 200K sentences):
		// it touches a Mongolian letter and no Latin one ("iPhoneийн" keeps its e, "Pаjero" its P)
		if ((CyrillicLookalike(c) != 0) && !in_latin_word && (IsCyrillic(prev_in) || IsCyrillic(next_in))
		    && (IsCyrillic(prev_in) || !iswalpha(prev_in)) && (IsCyrillic(next_in) || !iswalpha(next_in)))
			return CyrillicLookalike(c);
		if ((c >= 'a') && (CyrillicLookalike(c) != 0) && !in_latin_word && IsInLookalikeRunAfterMongolian(ptr))
			return CyrillicLookalike(c);
		if ((c == 'Y') && (next_in == 'v') && IsVTypedForUe(&ptr[1]))
			return 0x4ae; // "Yvнийг": Ү before a v typed for ү
		if (((c == 'v') || (c == 'V')) && IsVTypedForUe(ptr))
			return (c == 'V') ? 0x4ae : 0x4af; // Ү ү
		break;
	}
	// handle .replace rule in xx_rules file
	return SubstituteChar(tr, c, next_in, ptr, insert, wordflags);
}

static const char *const UCase_ga[] = { "bp", "bhf", "dt", "gc", "hA", "mb", "nd", "ng", "ts", "tA", "nA", NULL };

static int UpperCaseInWord(Translator *tr, char *word, int c)
{
	if (tr->translator_name == L('g', 'a')) {
		int ix;
		const char *p;

		for (ix = 0;; ix++) {
			int len;
			if ((p = UCase_ga[ix]) == NULL)
				break;

			len = strlen(p);
			if ((word[-len] == ' ') && (memcmp(&word[-len+1], p, len-1) == 0)) {
				if ((c == p[len-1]) || ((p[len-1] == 'A') && IsVowel(tr, c)))
					return 1;
			}
		}
	}
	return 0;
}

// Same as TranslateClause except we also get the clause terminator used (full stop, comma, etc.).
// Used by espeak_TextToPhonemesWithTerminator.
static bool ClauseEndsWithWordIn(const char *source, const char * const *words);

// Mongolian readers break the phrase after a topic particle (marked $alt in mn_list: нь, бол) when it is the fourth
// word or later of its clause and three words or more follow
static bool FollowsTopicParticleInLongStretch(const Translator *tr, int word_index, int word_count)
{
	return (tr->translator_name == L('m', 'n')) && (tr->prev_dict_flags[0] & FLAG_ALT_TRANS)
	       && (word_index >= 4) && (word_count - word_index >= 3);
}

void TranslateClauseWithTerminator(Translator *tr, int *tone_out, char **voice_change, int *terminator_out)
{
	int ix;
	int c;
	int cc = 0;
	unsigned int source_index = 0;
	int source_index_word = 0;
	int prev_in;
	int prev_out = ' ';
	int prev_in_save = 0;
	int next_in;
	int next_in_nbytes;
	int char_inserted = 0;
	int clause_pause;
	int pre_pause_add = 0;
	int all_upper_case = FLAG_ALL_UPPER;
	int alpha_count = 0;
	bool finished = false;
	bool single_quoted = false;
	bool phoneme_mode = false;
	int dict_flags = 0; // returned from dictionary lookup
	int word_flags; // set here
	int next_word_flags;
	bool new_sentence2;
	int embedded_count = 0;
	int letter_count = 0;
	bool space_inserted = false;
	bool syllable_marked = false;
	bool decimal_sep_count = false;
	char *word;
	char *p;
	int j, k;
	int n_digits;
	int charix_top = 0;

	short charix[N_TR_SOURCE+4];
	WORD_TAB words[N_CLAUSE_WORDS];
	static char voice_change_name[40];
	int word_count = 0; // index into words

	char sbuf[N_TR_SOURCE];

	int terminator;
	int tone;

	if (tr == NULL)
		return;

	MAKE_MEM_UNDEFINED(&voice_change_name, sizeof(voice_change_name));

	embedded_ix = 0;
	embedded_read = 0;
	pre_pause = 0;
	any_stressed_words = false;

	if ((clause_start_char = count_characters) < 0)
		clause_start_char = 0;
	clause_start_word = count_words + 1;

	for (ix = 0; ix < N_TR_SOURCE; ix++)
		charix[ix] = 0;
	MAKE_MEM_UNDEFINED(&source, sizeof(source));
	terminator = ReadClause(tr, source, charix, &charix_top, N_TR_SOURCE, &tone, voice_change_name);
	if (tr->langopts.numbers2 & NUM2_DATE_DOTS)
		DotYearFirstDates(source);
	if (tr->langopts.numbers2 & NUM2_CURRENCY_SIGN_FIRST)
		MoveCurrencySignsAfterAmounts(source);

	if (terminator_out != NULL) {
		*terminator_out = terminator;
	}

	// A final question particle makes a question, but only at the end of the
	// text with no terminal punctuation: an explicit "." (Цай уу. "drink tea")
	// wins. ReadClause gives "уу.\n\n" and "уу\n\n" the same terminator,
	// so a paragraph break cannot prove the full stop was absent.
	// The clause is then a question for its tune and for its last word's loudness alike.
	if ((tone == 0) && (terminator & CLAUSE_TYPE_EOF) &&
	    ClauseEndsWithWordIn((const char *)source, tr->langopts.question_particles))
		terminator = (terminator & ~CLAUSE_INTONATION_TYPE) | CLAUSE_INTONATION_QUESTION;

	if (tone_out != NULL) {
		if (tone == 0) {
			*tone_out = (terminator & CLAUSE_INTONATION_TYPE) >> 12; // tone type not overridden in ReadClause, use default

			// A content question ending in its particle falls like a statement,
			// even with "?" (Mongolian вэ/бэ).
			if (((terminator & CLAUSE_INTONATION_TYPE) == CLAUSE_INTONATION_QUESTION) &&
			    ClauseEndsWithWordIn((const char *)source, tr->langopts.statement_tune_particles))
				*tone_out = CLAUSE_INTONATION_FULL_STOP >> 12;
		} else
			*tone_out = tone; // override tone type
	}

	charix[charix_top+1] = 0;
	charix[charix_top+2] = 0x7fff;
	charix[charix_top+3] = 0;

	clause_pause = (terminator & CLAUSE_PAUSE) * 10; // mS
	if (terminator & CLAUSE_PAUSE_LONG)
		clause_pause = clause_pause * 32; // pause value is *320mS not *10mS
	if (tr->langopts.clause_pause_percent > 0)
		clause_pause = (clause_pause * tr->langopts.clause_pause_percent) / 100;

	for (p = source; *p != 0; p++) {
		if (!isspace2(*p))
			break;
	}
	if (*p == 0) {
		// No characters except spaces. This is not a sentence.
		// Don't add this pause, just make up the previous pause to this value;
		clause_pause -= max_clause_pause;
		if (clause_pause < 0)
			clause_pause = 0;

		if (new_sentence)
			terminator |= CLAUSE_TYPE_SENTENCE; // carry forward an end-of-sentence indicator
		max_clause_pause += clause_pause;
		new_sentence2 = false;
	} else {
		max_clause_pause = clause_pause;
		new_sentence2 = new_sentence;
	}
	tr->clause_terminator = terminator;

	if (new_sentence2) {
		count_sentences++;
		if (skip_sentences > 0) {
			skip_sentences--;
			if (skip_sentences == 0)
				skipping_text = false;
		}
	}

	MAKE_MEM_UNDEFINED(&ph_list2, sizeof(ph_list2));
	memset(&ph_list2[0], 0, sizeof(ph_list2[0]));
	ph_list2[0].phcode = phonPAUSE_SHORT;

	n_ph_list2 = 1;
	tr->prev_last_stress = 0;
	tr->prepause_timeout = 0;
	tr->expect_verb = 0;
	tr->expect_noun = 0;
	tr->expect_past = 0;
	tr->expect_verb_s = 0;
	tr->phonemes_repeat_count = 0;
	tr->end_stressed_vowel = 0;
	tr->prev_dict_flags[0] = 0;
	tr->prev_dict_flags[1] = 0;

	word_count = 0;
	word_flags = 0;
	next_word_flags = 0;

	sbuf[0] = 0;
	sbuf[1] = ' ';
	sbuf[2] = ' ';
	ix = 3;
	prev_in = ' ';

	words[0].start = ix;
	words[0].flags = 0;

	words[0].length = CalcWordLength(source_index, charix_top, charix, words, 0);

	int prev_out2;
	while (!finished && (ix < (int)sizeof(sbuf) - 1)) {
		prev_out2 = prev_out;
		utf8_in2(&prev_out, &sbuf[ix-1], 1);

		if (tr->langopts.tone_numbers && IsDigit09(prev_out) && IsAlpha(prev_out2)) {
			// tone numbers can be part of a word, consider them as alphabetic
			prev_out = 'a';
		}

		if (prev_in_save != 0) {
			prev_in = prev_in_save;
			prev_in_save = 0;
		} else if (source_index > 0)
			utf8_in2(&prev_in, &source[source_index-1], 1);

		unsigned int prev_source_index = source_index;

		if (char_inserted) {
			c = char_inserted;
			char_inserted = 0;
		} else {
			source_index += utf8_in(&cc, &source[source_index]);
			c = cc;
		}

		if (c == 0) {
			finished = true;
			c = ' ';
			next_in = ' ';
			next_in_nbytes = 0;
		}
		else
			next_in_nbytes = utf8_in(&next_in, &source[source_index]);

		if (c == CTRL_EMBEDDED) {
			// start of embedded command in the text
			int srcix = source_index-1;

			if (prev_in != ' ') {
				c = ' ';
				prev_in_save = c;
				source_index--;
			} else {
				embedded_count += EmbeddedCommand(&source_index);
				prev_in_save = prev_in;
				// replace the embedded command by spaces
				memset(&source[srcix], ' ', source_index-srcix);
				source_index = srcix;
				continue;
			}
		}

		if ((option_sayas2 == SAYAS_KEY) && (c != ' ')) {
			if ((prev_in == ' ') && (next_in == ' '))
				option_sayas2 = SAYAS_SINGLE_CHARS; // single character, speak its name
			c = towlower2(c, tr);
		}


		if (phoneme_mode) {
			all_upper_case = FLAG_PHONEMES;

			if ((c == ']') && (next_in == ']')) {
				phoneme_mode = false;
				source_index++;
				c = ' ';
			}
		} else if ((option_sayas2 & 0xf0) == SAYAS_DIGITS) {
			if (iswdigit(c)) {
				count_sayas_digits++;
				if (count_sayas_digits > (option_sayas2 & 0xf)) {
					// break after the specified number of digits
					c = ' ';
					space_inserted = true;
					count_sayas_digits = 0;
				}
			} else {
				count_sayas_digits = 0;
				if (iswdigit(prev_out)) {
					c = ' ';
					space_inserted = true;
				}
			}
		} else if ((option_sayas2 & 0x10) == 0) {
			// speak as words

			if ((c == 0x92) || (c == 0xb4) || (c == 0x2019) || (c == 0x2032))
				c = '\''; // 'microsoft' quote or sexed closing single quote, or prime - possibly used as apostrophe

			if (((c == 0x2018) || (c == '?')) && IsAlpha(prev_out) && IsAlpha(next_in)) {
				// ? between two letters may be a smart-quote replaced by ?
				c = '\'';
			}

			if (c == CHAR_EMPHASIS) {
				// this character is a marker that the previous word is the focus of the clause
				c = ' ';
				word_flags |= FLAG_FOCUS;
			}

			if (c == CHAR_COMMA_BREAK) {
				c = ' ';
				word_flags |= FLAG_COMMA_AFTER;
			}
			// language specific character translations
			c = TranslateChar(tr, &source[source_index], prev_in, c, next_in, &char_inserted, &word_flags);
			if (c == 8)
				continue; // ignore this character

			if ((c == 0xfe0e) || (c == 0xfe0f))
				continue; // variation selector (text/emoji presentation style), not spoken;
				          // emoji dictionary keys are stripped of these at compile time to match

			if (char_inserted)
				next_in = char_inserted;

			// allow certain punctuation within a word (usually only apostrophe)
			if (!IsAlpha(c) && !IsSpace(c) && (wcschr(tr->punct_within_word, c) == 0)) {
				if (IsAlpha(prev_out)) {
					if (tr->langopts.tone_numbers && IsDigit09(c) && !IsDigit09(next_in)) {
						// allow a tone number as part of the word
					} else if ((c == 0x200d) && IsEmoji(prev_out) && IsEmoji(next_in)) {
						// keep U+200D ZERO WIDTH JOINER between two emoji in the word,
						// so the sequence can match a multi-codepoint emoji dictionary
						// entry (e.g. woman + ZWJ + microscope = woman scientist)
					} else if (IsEmojiTag(c) && IsEmoji(prev_out)) {
						// keep the tag characters of an emoji tag sequence in the
						// word, so that it can match its dictionary entry (black
						// flag + the tag letters "gbsct" + cancel tag = flag of
						// Scotland). The following tag characters get here with a
						// tag character as prev_out, which is not IsAlpha, so they
						// are kept without needing a case of their own.
					} else {
						c = ' '; // ensure we have an end-of-word terminator
						space_inserted = true;
					}
				}
			}

			if (iswdigit(prev_out)) {
				if (!iswdigit(c) && (c != '.') && (c != ',') && (c != ' ')) {
					c = ' '; // terminate digit string with a space
					space_inserted = true;
				}
			} else { // Prev output is not digit
				if (prev_in == ',') {
					// Workaround for several consecutive commas —
					// replace current character with space
					if (c == ',')
						c = ' ';
				} else {
					decimal_sep_count = false;
				}
			}

			if (c == '[') {
				if ((next_in == '\002') || ((next_in == '[') && option_phoneme_input)) {
					//  "[\002" is used internally to start phoneme mode
					phoneme_mode = true;
					source_index++;
					continue;
				}
			}

			if (IsAlpha(c)) {
				bool emoji_join = false;
				bool emoji_break = false;

				alpha_count++;
				if ((prev_out == 0x200d) && IsEmoji(c)) {
					// U+200D ZERO WIDTH JOINER: continue the emoji sequence only if
					// the current word began with an emoji; a word-initial ZWJ (stray
					// joiner in the input) must not absorb the following emoji, which
					// would prevent its dictionary lookup
					int wc_first;
					utf8_in(&wc_first, &sbuf[words[word_count].start]);
					emoji_join = IsEmoji(wc_first);
				} else if (IsEmoji(c) && IsEmoji(prev_out)) {
					// Two emoji written next to each other. They only belong to the
					// same token when they form one of the sequences that the emoji
					// dictionary has a key for; otherwise each emoji must become its
					// own word, or the whole run fails its dictionary lookup and is
					// spelled out codepoint by codepoint.
					if (IsEmojiModifier(c)) {
						// skin tone modifier, part of the preceding emoji
					} else if (IsRegionalIndicator(c) && IsRegionalIndicator(prev_out)) {
						// A flag is exactly two regional indicators (e.g. 🇰🇿), so
						// count how many of them the word already holds: an odd
						// count means this one completes a flag, an even count
						// means it starts the next one.
						int n_ri = 0;
						int j = ix;

						while (j > (int)words[word_count].start) {
							int wc_ri;
							utf8_in2(&wc_ri, &sbuf[j-1], 1);
							if (!IsRegionalIndicator(wc_ri))
								break;
							n_ri++;
							j -= 4; // a regional indicator is 4 bytes in UTF-8
						}
						emoji_break = ((n_ri & 1) == 0);
					} else
						emoji_break = true;
				}
				// Start a new word where an adjacent letter belongs to a script
				// that is foreign to the base language (e.g. Latin glued to
				// Malayalam, as in "BJPയുമായുള്ള"), so each run is translated in
				// its own language rather than the whole token being spelled out
				// letter by letter. Comparing foreign-ness to the base language
				// (rather than raw alphabet identity) keeps the language's own
				// script joined, including ranges outside the alphabet table such
				// as Greek Extended.
				const ALPHABET *alpha_c = AlphabetFromChar(c);
				const ALPHABET *alpha_prev = AlphabetFromChar(prev_out);
				bool c_foreign = (alpha_c != NULL) && (alpha_c->offset != tr->letter_bits_offset);
				bool prev_foreign = (alpha_prev != NULL) && (alpha_prev->offset != tr->letter_bits_offset);
				if (emoji_join) {
					// continuation of a ZWJ emoji sequence: not a word boundary
				} else if (emoji_break || !IsAlpha(prev_out) || ShouldSplitIdeographs(tr, c, prev_out) || (IsEmoji(c) != IsEmoji(prev_out)) || (c_foreign != prev_foreign)) {
					if (wcschr(tr->punct_within_word, prev_out) == 0)
						letter_count = 0; // don't reset count for an apostrophy within a word

					if ((prev_out != ' ') && (wcschr(tr->punct_within_word, prev_out) == 0)) {
						// start of word, insert space if not one there already
						c = ' ';
						space_inserted = true;

						if (!IsBracket(prev_out)) // ?? perhaps only set FLAG_NOSPACE for . - /  (hyphenated words, URLs, etc)
							next_word_flags |= FLAG_NOSPACE;
					} else {
						if (iswupper(c))
							word_flags |= FLAG_FIRST_UPPER;

						if ((prev_out == ' ') && iswdigit(sbuf[ix-2]) && !iswdigit(prev_in)) {
							// word, following a number, but with a space between
							// Add an extra space, to distinguish "2 a" from "2a"
							sbuf[ix++] = ' ';
							words[word_count].start++;
						}
					}
				}

				if (c != ' ') {
					letter_count++;

					if (tr->letter_bits_offset > 0) {
						if (((c < 0x250) && (prev_out >= tr->letter_bits_offset)) ||
						    ((c >= tr->letter_bits_offset) && (letter_count > 1) && (prev_out < 0x250))) {
							// Don't mix native and Latin characters in the same word
							// Break into separate words
							if (IsAlpha(prev_out)) {
								c = ' ';
								space_inserted = true;
								word_flags |= FLAG_HYPHEN_AFTER;
								next_word_flags |= FLAG_HYPHEN;
							}
						}
					}
				}

				if (iswupper(c)) {
					c = towlower2(c, tr);

					if (tr->langopts.param[LOPT_CAPS_IN_WORD]) {
						if (syllable_marked == false) {
							char_inserted = c;
							c = 0x2c8; // stress marker
							syllable_marked = true;
						}
					} else {
						if (iswlower(prev_in)) {
							// lower case followed by upper case, possibly CamelCase
							if ((prev_out != ' ') && UpperCaseInWord(tr, &sbuf[ix], c) == 0)
							{ // start a new word
								c = ' ';
								space_inserted = true;
								prev_in_save = c;
							}
						} else if ((c != ' ') && iswupper(prev_in) && iswlower(next_in)) {
							int next2_in;
							utf8_in(&next2_in, &source[source_index + next_in_nbytes]);

							if ((tr->translator_name == L('n', 'l')) && (letter_count == 2) && (c == 'j') && (prev_in == 'I')) {
								// Dutch words may capitalise initial IJ, don't split
							} else if ((prev_out != ' ') && IsAlpha(next2_in)) {
								// changing from upper to lower case, start new word at the last uppercase, if 3 or more letters
								c = ' ';
								space_inserted = true;
								prev_in_save = c;
								next_word_flags |= FLAG_NOSPACE;
							}
						}
					}
				} else {
					if ((all_upper_case) && (letter_count > 2)) {
						// Flag as plural only English
						if (tr->translator_name == L('e', 'n') && (c == 's') && (next_in == ' ')) {
							c = ' ';
							all_upper_case |= FLAG_HAS_PLURAL;

							if (sbuf[ix-1] == '\'')
								sbuf[ix-1] = ' ';
						} else
							all_upper_case = 0; // current word contains lower case letters, not "'s"
					} else
						all_upper_case = 0;
				}
			} else if (c == '-') {
				if (!IsSpace(prev_in) && IsAlpha(next_in)) {
					if (prev_out != ' ') {
						// previous 'word' not yet ended (not alpha or numeric), start new word now.
						c = ' ';
						space_inserted = true;
					} else {
						// '-' between two letters is a hyphen, treat as a space
						word_flags |= FLAG_HYPHEN;
						if (word_count > 0)
							words[word_count-1].flags |= FLAG_HYPHEN_AFTER;
						c = ' ';
					}
				} else if ((prev_in == ' ') && (next_in == ' ')) {
					// ' - ' dash between two spaces, treat as pause
					c = ' ';
					pre_pause_add = 4;
				} else if (next_in == '-') {
					// double hyphen, treat as pause
					source_index++;
					c = ' ';
					pre_pause_add = 4;
				} else if ((prev_out == ' ') && IsAlpha(prev_out2) && !IsAlpha(prev_in)) {
					// insert extra space between a word + space + hyphen, to distinguish 'a -2' from 'a-2'
					sbuf[ix++] = ' ';
					words[word_count].start++;
				}
			} else if (c == '.') {
				if (prev_out == '.') {
					// multiple dots, separate by spaces. Note >3 dots has been replaced by elipsis
					c = ' ';
					space_inserted = true;
				} else if ((word_count > 0) && !(words[word_count-1].flags & FLAG_NOSPACE) && IsAlpha(prev_in)) {
					// dot after a word, with space following, probably an abbreviation
					words[word_count-1].flags |= FLAG_HAS_DOT;

					if (IsSpace(next_in) || (next_in == '-'))
						c = ' '; // remove the dot if it's followed by a space or hyphen, so that it's not pronounced
				}
			} else if (c == '\'') {
				if (((prev_in == '.' && next_in == 's') || iswalnum(prev_in)) && IsAlpha(next_in)) {
					// between two letters, or in an abbreviation (eg. u.s.a.'s). Consider the apostrophe as part of the word
					single_quoted = false;
				} else if ((tr->langopts.param[LOPT_APOSTROPHE] & 1) && IsAlpha(next_in))
					single_quoted = false; // apostrophe at start of word is part of the word
				else if ((tr->langopts.param[LOPT_APOSTROPHE] & 2) && IsAlpha(prev_in))
					single_quoted = false; // apostrophe at end of word is part of the word
				else if ((wcschr(tr->char_plus_apostrophe, prev_in) != 0) && (prev_out2 == ' ')) {
					// consider single character plus apostrophe as a word
					single_quoted = false;
					if (next_in == ' ')
						source_index++; // skip following space
				} else {
					if ((prev_out == 's') && (single_quoted == false)) {
						// looks like apostrophe after an 's'
						c = ' ';
					} else {
						if (IsSpace(prev_out))
							single_quoted = true;
						else
							single_quoted = false;

						pre_pause_add = 4; // single quote
						c = ' ';
					}
				}
			} else if (lookupwchar(breaks, c) != 0)
				c = ' '; // various characters to treat as space
			else if (iswdigit(c)) {
				if (tr->langopts.tone_numbers && IsAlpha(prev_out) && !IsDigit(next_in)) {
				} else if ((prev_out != ' ') && !iswdigit(prev_out)) {
					if ((prev_out != tr->langopts.decimal_sep) || ((decimal_sep_count == true) && (tr->langopts.decimal_sep == ','))) {
						c = ' ';
						space_inserted = true;
					} else
						decimal_sep_count = true;
				} else if ((prev_out == ' ') && IsAlpha(prev_out2) && !IsAlpha(prev_in)) {
					// insert extra space between a word and a number, to distinguish 'a 2' from 'a2'
					sbuf[ix++] = ' ';
					words[word_count].start++;
				}
			}
		}

		if (IsSpace(c)) {
			if (prev_out == ' ') {
				word_flags |= FLAG_MULTIPLE_SPACES;
				continue; // multiple spaces
			}

			if ((cc == 0x09) || (cc == 0x0a))
				next_word_flags |= FLAG_MULTIPLE_SPACES; // tab or newline, not a simple space

			if (space_inserted) {
				// count the number of characters since the start of the word
				j = 0;
				k = source_index - 1;
				while ((k >= source_index_word) && (charix[k] != 0)) {
					if (charix[k] > 0) // don't count initial bytes of multi-byte character
						j++;
					k--;
				}
				words[word_count].length = j;
			}

			source_index_word = source_index;

			// end of 'word'
			sbuf[ix++] = ' ';

			if ((word_count < N_CLAUSE_WORDS-1) && (ix > words[word_count].start)) {
				if (embedded_count > 0) {
					// there are embedded commands before this word
					embedded_list[embedded_ix-1] |= 0x80; // terminate list of commands for this word
					words[word_count].flags |= FLAG_EMBEDDED;
					embedded_count = 0;
				}
				if (alpha_count == 0) {
					all_upper_case &= ~FLAG_ALL_UPPER;
				}
				words[word_count].pre_pause = pre_pause;
				words[word_count].flags |= (all_upper_case | word_flags | word_emphasis);

				if (pre_pause > 0) {
					// insert an extra space before the word, to prevent influence from previous word across the pause
					for (j = ix; j > words[word_count].start; j--)
						sbuf[j] = sbuf[j-1];
					sbuf[j] = ' ';
					words[word_count].start++;
					ix++;
				}

				word_count++;
				words[word_count].start = ix;
				words[word_count].flags = 0;

				words[word_count].length = CalcWordLength(source_index, charix_top, charix, words, word_count);

				word_flags = next_word_flags;
				next_word_flags = 0;
				pre_pause = 0;
				all_upper_case = FLAG_ALL_UPPER;
				alpha_count = 0;
				syllable_marked = false;
			}

			if (space_inserted) {
				if (source_index != prev_source_index)
					RestartSubstituteChar(); // not for an inserted character: the source characters it replaced are still to skip
				source_index = prev_source_index; // rewind to the previous character
				char_inserted = 0;
				space_inserted = false;
			}
		} else {
			if ((ix < (N_TR_SOURCE - 4)))
				ix += utf8_out(c, &sbuf[ix]);
		}
		if (pre_pause_add > pre_pause)
			pre_pause = pre_pause_add;
		pre_pause_add = 0;
	}

	if ((word_count == 0) && (embedded_count > 0)) {
		// add a null 'word' to carry the embedded command flag
		embedded_list[embedded_ix-1] |= 0x80;
		words[word_count].flags |= FLAG_EMBEDDED;
		word_count = 1;
	}

	tr->clause_end = &sbuf[ix-1];
	sbuf[ix] = 0;
	words[0].pre_pause = 0; // don't add extra pause at beginning of clause
	words[word_count].pre_pause = 8;
	if (word_count > 0) {
		ix = word_count-1;
		while ((ix > 0) && (IsBracket(sbuf[words[ix].start])))
			ix--; // the last word is a bracket, mark the previous word as last
		words[ix].flags |= FLAG_LAST_WORD;

		// FLAG_NOSPACE check to avoid recognizing  .mr  -mr
		if ((terminator & CLAUSE_DOT_AFTER_LAST_WORD) && !(words[word_count-1].flags & FLAG_NOSPACE))
			words[word_count-1].flags |= FLAG_HAS_DOT;
	}
	words[0].flags |= FLAG_FIRST_WORD;

	// Each TranslateWord2 may require up to 7 phonemes
	// and after this loop we require 2 phonemes
	for (ix = 0; ix < word_count && (n_ph_list2 < N_PHONEME_LIST-7-2); ix++) {
		int nx;
		int c_temp;
		char *pn;
		char *pw;
		char number_buf[150];
		WORD_TAB num_wtab[N_CLAUSE_WORDS]; // copy of 'words', when splitting numbers into parts

		// start speaking at a specified word position in the text?
		count_words++;
		if (skip_words > 0) {
			skip_words--;
			if (skip_words == 0)
				skipping_text = false;
		}
		if (skipping_text)
			continue;

		current_alphabet = NULL;

		// digits should have been converted to Latin alphabet ('0' to '9')
		word = pw = &sbuf[words[ix].start];

		if (iswdigit(word[0]) && (tr->langopts.break_numbers != BREAK_THOUSANDS)) {
			// Languages with 100000 numbers.  Remove thousands separators so that we can insert them again later
			pn = number_buf;
			while (pn < &number_buf[sizeof(number_buf)-20]) {
				if (iswdigit(*pw))
					*pn++ = *pw++;
				else if ((*pw == tr->langopts.thousands_sep) && (pw[1] == ' ')
				           && iswdigit(pw[2]) && (pw[3] != ' ') && (pw[4] != ' ')) { // don't allow only 1 or 2 digits in the final part
					pw += 2;
					ix++; // skip "word"
				} else {
					nx = pw - word;
					memset(word, ' ', nx);
					nx = pn - number_buf;
					memcpy(word, number_buf, nx);
					break;
				}
			}
			pw = word;
		}

		for (n_digits = 0; iswdigit(word[n_digits]); n_digits++) // count consecutive digits
			;

		// a phone number (8 digits from 7, 8 or 9) stays whole: TranslateNumber reads it in pairs.
		// One that ends in 000 is an amount ("75000000 төгрөг")
		const bool phone_number = (tr->langopts.numbers2 & NUM2_PHONE_PAIRS) && (n_digits == 8) && (word[0] >= '7') && (word[0] <= '9')
		                          && !((word[5] == '0') && (word[6] == '0') && (word[7] == '0'))
		                          && !((word[8] == tr->langopts.decimal_sep) && iswdigit(word[9]));
		if (n_digits > 4 && n_digits <= 32 && !phone_number) {
			// word is entirely digits, insert commas and break into 3 digit "words"
			int nw = 0;
			int num_wtab_count;

			number_buf[0] = ' ';
			number_buf[1] = ' ';
			number_buf[2] = ' ';
			pn = &number_buf[3];
			nx = n_digits;

			if ((n_digits > tr->langopts.max_digits) || (word[0] == '0'))
				words[ix].flags |= FLAG_INDIVIDUAL_DIGITS;

			while (pn < &number_buf[sizeof(number_buf)-20] && nw < N_CLAUSE_WORDS-2) {
				if (!IsDigit09(c = *pw++) && (c != tr->langopts.decimal_sep))
					break;

				*pn++ = c;
				nx--;
				if ((nx > 0) && (tr->langopts.break_numbers & (1U << nx))) {
					memcpy(&num_wtab[nw++], &words[ix], sizeof(WORD_TAB)); // copy the 'words' entry for each word of numbers

					if (tr->langopts.thousands_sep != ' ')
						*pn++ = tr->langopts.thousands_sep;
					*pn++ = ' ';

					if ((words[ix].flags & FLAG_INDIVIDUAL_DIGITS) == 0) {
						if (tr->langopts.break_numbers & (1 << (nx-1))) {
							// the next group only has 1 digits, make it three
							*pn++ = '0';
							*pn++ = '0';
						}
						if (tr->langopts.break_numbers & (1 << (nx-2))) {
							// the next group only has 2 digits (eg. Indian languages), make it three
							*pn++ = '0';
						}
					}
				}
			}
			pw--;
			// the original number word and the word after it; where a decimal comma is read ("25000,5 төгрөг"), the
			// word after the fraction too
			const int n_original_words = ((tr->langopts.numbers2 & NUM2_COMMA_DECIMAL) && (ix + 2 < word_count)) ? 3 : 2;
			memcpy(&num_wtab[nw], &words[ix], sizeof(WORD_TAB) * n_original_words);
			num_wtab_count = nw + n_original_words;

			for (j = 1; j <= nw; j++)
				num_wtab[j].flags &= ~(FLAG_MULTIPLE_SPACES | FLAG_EMBEDDED); // don't use these flags for subsequent parts when splitting a number

			// include the next few characters, in case there are an ordinal indicator or other suffix
			strncpy(pn, pw, 16);
			pn[16] = 0;
			nw = 0;

			for (pw = &number_buf[3]; pw < pn && nw < N_CLAUSE_WORDS;) {
				// keep wflags for each part, for FLAG_HYPHEN_AFTER
				dict_flags = TranslateWord2(tr, pw, &num_wtab[nw], num_wtab_count - nw, words[ix].pre_pause);
				nw++;
				while (pw < pn && *pw++ != ' ')
					;
				words[ix].pre_pause = 0;
			}
			// a number that says its ending itself ("25000-г" мянгыг) deletes the ending's word, here in the copy
			const WORD_TAB *word_after_copy = &num_wtab[num_wtab_count - n_original_words + 1];
			if ((ix + 1 < word_count) && (word_after_copy->flags & FLAG_DELETE_WORD))
				words[ix+1].flags |= FLAG_DELETE_WORD;
		} else {
			pre_pause = 0;

			if (FollowsTopicParticleInLongStretch(tr, ix, word_count) && (words[ix].pre_pause < 4))
				words[ix].pre_pause = 4; // the pause before a $brk word

			dict_flags = TranslateWord2(tr, word, &words[ix], word_count - ix, words[ix].pre_pause);

			if (pre_pause > words[ix+1].pre_pause) {
				words[ix+1].pre_pause = pre_pause;
				pre_pause = 0;
			}

			if (dict_flags & FLAG_SPELLWORD) {
				// redo the word, speaking single letters
				for (pw = word; *pw != ' ';) {
					memset(number_buf, 0, sizeof(number_buf));
					memset(number_buf+1, ' ', 9);
					nx = utf8_in(&c_temp, pw);
					memcpy(&number_buf[3], pw, nx);
					TranslateWord2(tr, &number_buf[3], &words[ix], word_count - ix, 0);
					pw += nx;
				}
			}

			if ((dict_flags & (FLAG_ALLOW_DOT | FLAG_NEEDS_DOT)) && (ix == word_count - 1 - dictionary_skipwords) && (terminator & CLAUSE_DOT_AFTER_LAST_WORD)) {
				// probably an abbreviation such as Mr. or B. rather than end of sentence
				clause_pause = 10;
				if (tone_out != NULL)
					*tone_out = 4;
			}
		}

		if (dict_flags & FLAG_SKIPWORDS) {
			// dictionary indicates skip next word(s)
			while (dictionary_skipwords > 0) {
				// Mark only words that exist in this clause. Cancelling the whole
				// skip when it runs past the end also un-skips the words that do
				// exist, so Arabic "د.ج" was read with an extra "jim".
				if (ix + dictionary_skipwords < word_count)
					words[ix+dictionary_skipwords].flags |= FLAG_DELETE_WORD;
				dictionary_skipwords--;
			}
		}
	}

	if (embedded_read < embedded_ix) {
		// any embedded commands not yet processed?
		Word_EmbeddedCmd();
	}

	for (ix = 0; ix < 2; ix++) {
		// terminate the clause with 2 PAUSE phonemes
		PHONEME_LIST2 *p2;
		p2 = &ph_list2[n_ph_list2 + ix];
		p2->phcode = phonPAUSE;
		p2->stresslevel = 0;
		p2->sourceix = source_index;
		p2->synthflags = 0;
	}
	n_ph_list2 += 2;

	if (Eof() && ((word_count == 0) || (option_endpause == 0)))
		clause_pause = 10;

	MakePhonemeList(tr, clause_pause, new_sentence2);
	phoneme_list[N_PHONEME_LIST].ph = NULL; // recognize end of phoneme_list array, in Generate()
	phoneme_list[N_PHONEME_LIST].sourceix = 1;

	if (embedded_count) { // ???? is this needed
		phoneme_list[n_phoneme_list-2].synthflags = SFLAG_EMBEDDED;
		embedded_list[embedded_ix-1] |= 0x80;
		embedded_list[embedded_ix] = 0x80;
	}

	new_sentence = false;
	if (terminator & CLAUSE_TYPE_SENTENCE)
		new_sentence = true; // next clause is a new sentence

	if (voice_change != NULL) {
		// return new voice name if an embedded voice change command terminated the clause
		if (terminator & CLAUSE_TYPE_VOICE_CHANGE)
			*voice_change = voice_change_name;
		else
			*voice_change = NULL;
	}
}


// Does the clause end in one of the words (a NULL-terminated list, or NULL)?
// Mongolian marks questions with clause-final particles ("Та Монгол хүн үү"),
// while the intonation tune is otherwise chosen from punctuation alone.
static bool ClauseEndsWithWordIn(const char *source, const char * const *words)
{
	if (words == NULL)
		return false;

	int end = strlen(source);

	// step back over trailing whitespace and punctuation
	while (end > 0) {
		unsigned char c = (unsigned char)source[end-1];
		if (c > ' ' && !strchr(".,;:!?()[]{}\"'", c))
			break;
		end--;
	}
	if (end == 0)
		return false;

	// find the start of the final word
	int start = end;
	while (start > 0 && (unsigned char)source[start-1] > ' ')
		start--;

	int len = end - start;
	if (len <= 0)
		return false;

	for (const char * const *p = words; *p != NULL; p++) {
		int plen = strlen(*p);
		if (plen == len && memcmp(source + start, *p, plen) == 0)
			return true;
	}
	return false;
}

void TranslateClause(Translator *tr, int *tone_out, char **voice_change)
{
	TranslateClauseWithTerminator(tr, tone_out, voice_change, NULL);
}

static int CalcWordLength(int source_index, int charix_top, short int *charix, WORD_TAB *words, int word_count) {
	int j;
	int k;

	for (j = source_index; j < charix_top && charix[j] <= 0; j++); // skip blanks
	words[word_count].sourceix = charix[j];
	k = 0;
	while (charix[j] != 0) {
		// count the number of characters (excluding multibyte continuation bytes)
		if (charix[j++] != -1)
			k++;
	}
	return k;
	}

static void CombineFlag(Translator *tr, WORD_TAB *wtab, int wtab_remaining, char *word, int *flags, unsigned char *p, char *word_phonemes) {
	// combine a preposition with the following word


	int sylimit; // max. number of syllables in a word to be combined with a preceding preposition
	sylimit = tr->langopts.param[LOPT_COMBINE_WORDS];


	char *p2;
	p2 = word;
	while (*p2 != ' ') p2++;

	bool ok = true;
	int c_word2;

	if (wtab_remaining <= 1)
		ok = false;

	utf8_in(&c_word2, p2+1); // first character of the next word;

	if (!iswalpha(c_word2))
		ok = false;

	int flags2[2];
    flags2[0] = 0;


	if (ok) {
		char ph_buf[N_WORD_PHONEMES];
		strcpy(ph_buf, word_phonemes);

		flags2[0] = TranslateWordWithBounds(tr, p2+1, wtab+1, wtab_remaining-1, NULL, 0);
		if ((flags2[0] & FLAG_WAS_UNPRONOUNCABLE) || (word_phonemes[0] == phonSWITCH))
			ok = false;

		if ((sylimit & 0x100) && ((flags2[0] & FLAG_ALT_TRANS) == 0)) {
			// only if the second word has $alt attribute
			ok = false;
		}

		if ((sylimit & 0x200) && (wtab_remaining > 1) && ((wtab+1)->flags & FLAG_LAST_WORD)) {
			// not if the next word is end-of-sentence
			ok = false;
		}

		if (ok == false)
			strcpy(word_phonemes, ph_buf);
	}

	if (ok) {
		*p2 = '-'; // replace next space by hyphen
		wtab[0].flags &= ~FLAG_ALL_UPPER; // prevent it being considered an abbreviation
		*flags = TranslateWordWithBounds(translator, word, wtab, wtab_remaining, NULL, 0); // translate the combined word
		if ((sylimit > 0) && (CountSyllables(p) > (sylimit & 0x1f))) {
			// revert to separate words
			*p2 = ' ';
			*flags = TranslateWordWithBounds(translator, word, wtab, wtab_remaining, NULL, 0);
		} else {
			if (*flags == 0)
				*flags = flags2[0]; // no flags for the combined word, so use flags from the second word eg. lang-hu "nem december 7-e"
			*flags |= FLAG_SKIPWORDS;
			dictionary_skipwords = 1;
		}
	}
}

static void SwitchLanguage(char *word, char *word_phonemes) {
	char lang_name[12];
	int ix;

	word += 3;

	for (ix = 0;;) {
		int  c1;
		c1 = *word++;
		if ((c1 == ' ') || (c1 == 0))
			break;
		if (ix < (int)sizeof(lang_name) - 1)
			lang_name[ix++] = tolower((unsigned char)c1);
	}
	lang_name[ix] = 0;

	if ((ix = LookupPhonemeTable(lang_name)) > 0) {
		SelectPhonemeTable(ix);
		word_phonemes[0] = phonSWITCH;
		word_phonemes[1] = ix;
		word_phonemes[2] = 0;
	}
}

void InitText(int control)
{
	count_sentences = 0;
	count_words = 0;
	end_character_position = 0;
	skip_sentences = 0;
	skip_marker[0] = 0;
	skip_words = 0;
	skip_characters = 0;
	skipping_text = false;
	new_sentence = true;

	option_sayas = 0;
	option_sayas2 = 0;
	option_emphasis = 0;
	word_emphasis = 0;
	embedded_flag = 0;

	InitText2();

	if ((control & espeakKEEP_NAMEDATA) == 0)
		InitNamedata();
}
