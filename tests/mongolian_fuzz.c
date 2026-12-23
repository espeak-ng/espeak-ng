/*
 * Copyright (C) 2026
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
 * along with this program; if not, write see:
 *             <http://www.gnu.org/licenses/>.
 */

// Whatever text the mn voice is given, espeak_Synth must return, and with an
// amount of audio in proportion to the text. The inputs come from a seeded
// generator, so that an ordinary test run needs no fuzzing engine and a
// failure can be repeated:
//
//   MONGOLIAN_FUZZ_ITERATIONS  how many inputs to run (a soak run sets this)
//   MONGOLIAN_FUZZ_FIRST       the number of the first input
//   MONGOLIAN_FUZZ_SEED        the seed that the inputs derive from
//
// Input number n depends only on the seed and n. The inputs that the library
// once failed on are kept in a list and run first, in every run. All inputs
// of a run are spoken in one session, as an application would, so a failure
// can depend on the inputs before it. They run in a child process: however it
// dies, this process still knows which input was running and prints it with
// the commands that run it again.

#include "config.h"
#include "test_assert.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <espeak-ng/espeak_ng.h>

#include "synth_capture.h"

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

enum {
	// About five seconds in a release build.
	DEFAULT_ITERATIONS = 600,
	DEFAULT_SEED = 1,
	// for the noise of the voice, so that an input sounds the same each time
	RAND_SEED = 1,

	// Five times the clause buffer of the translator (N_TR_SOURCE).
	MAX_INPUT_BYTES = 4096,

	// Far longer than an input takes, also under a sanitizer.
	TIMEOUT_SECONDS = 120,

	SAMPLE_RATE = 22050
};

// The longest sound of one byte is a punctuation mark spoken by name at the
// slowest rate, 1.45 s. A <break> lasts 1.5 times its time at the speed of
// the mn voice.
static const double SECONDS_ALLOWED_PER_INPUT = 10;
static const double SECONDS_ALLOWED_PER_BYTE = 3;
static const double SECONDS_ALLOWED_PER_SECOND_OF_BREAK = 2;

struct fuzz_run {
	uint64_t seed;
	uint64_t first;
	uint64_t iterations;
};

struct fuzz_input {
	char text[MAX_INPUT_BYTES + 1];
	size_t length;
	unsigned int flags;
	double seconds_of_break; // asked for with <break time="...">
};

// Which input the child is running: one of the kept list or a generated one.
struct fuzz_position {
	bool is_kept;
	uint64_t number;
};

struct fuzz_totals {
	uint64_t refused;
	double seconds_of_audio;
	double largest_share_of_allowance;
};

static const struct kept_input {
	unsigned int flags;
	const char *text;
} kept_inputs[] = {
	// Read past the table of harmonics in the wave generator: a wide pitch
	// range puts the pitch at its floor of 25 Hz, where the skirt of a broad
	// formant peak spans more harmonics than the table holds.
	{ espeakCHARS_UTF8 | espeakSSML, "<speak><prosody range=\"x-high\">үкрьрьфүуүи</prosody></speak>" },
	{ espeakCHARS_UTF8 | espeakSSML,
	  "<speak><prosody pitch=\"+20Hz\"><prosody range=\"+5st\">үкрьрьфүуүи</prosody></prosody></speak>" },
	// Read before the words of the clause: a case ending after a hyphen that
	// is the first word, so that no word comes before it.
	{ espeakCHARS_UTF8, "/-р" },
	// A prosody value that no int holds, and the product of two large ones.
	{ espeakCHARS_UTF8 | espeakSSML, "<speak><prosody pitch=\"99999999999%\">үг</prosody></speak>" },
	{ espeakCHARS_UTF8 | espeakSSML,
	  "<speak><prosody rate=\"1e9\"><prosody rate=\"1e9\" volume=\"+1e9Hz\">үг</prosody></prosody></speak>" },
	{ espeakCHARS_UTF8 | espeakSSML, "<speak><prosody range=\"+9999st\" pitch=\"nan\">үг</prosody></speak>" },
};

// splitmix64
struct fuzz_random {
	uint64_t state;
};

static uint64_t random_next(struct fuzz_random *random)
{
	uint64_t z = (random->state += UINT64_C(0x9e3779b97f4a7c15));
	z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
	z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
	return z ^ (z >> 31);
}

static size_t random_below(struct fuzz_random *random, size_t bound)
{
	return random_next(random) % bound;
}

static size_t random_between(struct fuzz_random *random, size_t low, size_t high)
{
	return low + random_below(random, high - low + 1);
}

static bool random_chance(struct fuzz_random *random, size_t percent)
{
	return random_below(random, 100) < percent;
}

static const char *random_choice(struct fuzz_random *random, const char *const *choices, size_t count)
{
	return choices[random_below(random, count)];
}

// Text beyond the largest input is dropped: a text cut off in the middle of a
// character or a tag is one more malformed input.
static void append_bytes(struct fuzz_input *input, const char *bytes, size_t count)
{
	if (count > MAX_INPUT_BYTES - input->length)
		count = MAX_INPUT_BYTES - input->length;
	memcpy(input->text + input->length, bytes, count);
	input->length += count;
	input->text[input->length] = 0;
}

static void append_text(struct fuzz_input *input, const char *text)
{
	append_bytes(input, text, strlen(text));
}

static void append_code_point(struct fuzz_input *input, uint32_t code_point)
{
	unsigned char utf8[4];
	size_t count;

	if (code_point < 0x80) {
		utf8[0] = code_point;
		count = 1;
	} else if (code_point < 0x800) {
		utf8[0] = 0xc0 | (code_point >> 6);
		utf8[1] = 0x80 | (code_point & 0x3f);
		count = 2;
	} else if (code_point < 0x10000) {
		utf8[0] = 0xe0 | (code_point >> 12);
		utf8[1] = 0x80 | ((code_point >> 6) & 0x3f);
		utf8[2] = 0x80 | (code_point & 0x3f);
		count = 3;
	} else {
		utf8[0] = 0xf0 | (code_point >> 18);
		utf8[1] = 0x80 | ((code_point >> 12) & 0x3f);
		utf8[2] = 0x80 | ((code_point >> 6) & 0x3f);
		utf8[3] = 0x80 | (code_point & 0x3f);
		count = 4;
	}
	append_bytes(input, (const char *)utf8, count);
}

static void append_mongolian_letter(struct fuzz_input *input, struct fuzz_random *random, bool is_capital)
{
	// а to я, then ё; ө and ү twice, as they are frequent
	static const uint32_t beyond_ya[] = { 0x451, 0x4e9, 0x4e9, 0x4af, 0x4af };
	static const uint32_t capital_beyond_ya[] = { 0x401, 0x4e8, 0x4e8, 0x4ae, 0x4ae };
	size_t letter = random_below(random, 32 + COUNT_OF(beyond_ya));

	if (letter < 32)
		append_code_point(input, (is_capital ? 0x410 : 0x430) + letter);
	else
		append_code_point(input, is_capital ? capital_beyond_ya[letter - 32] : beyond_ya[letter - 32]);
}

static void append_mongolian_word(struct fuzz_input *input, struct fuzz_random *random, size_t letters)
{
	enum { LOWER, CAPITALISED, UPPER, MIXED } letter_case = random_below(random, 4);

	for (size_t i = 0; i < letters; i++) {
		bool is_capital = letter_case == UPPER
		               || (letter_case == CAPITALISED && i == 0)
		               || (letter_case == MIXED && random_chance(random, 50));
		append_mongolian_letter(input, random, is_capital);
	}
}

// Real words reach the dictionary, the suffix rules and the number rules.
static void append_known_word(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const words[] = {
		"сайн", "байна", "уу", "Монгол", "улсын", "нийслэл", "Улаанбаатар", "өглөө", "цагт",
		"төгрөгийн", "үнэтэй", "хүүхдүүд", "сургуульдаа", "уулзъя", "болгоомжтой", "яваарай",
		"дугаар", "сарын", "оны", "мянга", "сая", "тэрбум", "хувь", "ШУА", "НҮБ", "МУИС",
		"-нд", "-ны", "-р", "-т", "-аас", "-ийн", "км", "кг", "₮", "№",
	};
	append_text(input, random_choice(random, words, COUNT_OF(words)));
}

static void append_digits(struct fuzz_input *input, struct fuzz_random *random, size_t digits)
{
	for (size_t i = 0; i < digits; i++)
		append_code_point(input, '0' + random_below(random, 10));
}

static void append_number(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const separators[] = { ".", ",", " ", ":", "-", "/", "'" };

	if (random_chance(random, 10))
		append_text(input, "-");
	append_digits(input, random, random_between(random, 1, 5));
	while (random_chance(random, 25)) {
		append_text(input, random_choice(random, separators, COUNT_OF(separators)));
		append_digits(input, random, random_between(random, 1, 4));
	}
}

static void append_symbols(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const symbols[] = {
		".", ",", "!", "?", "-", ":", ";", "/", "%", "№", "₮", "$", "°", "+", "=", "(", ")", "\"", "«", "»",
		"…", "–", "—", "'", "*", "#", "@", "&", "<", ">", "[", "]", "{", "}", "\\", "|", "~", "^", "_", "`",
		"€", "§", "×", "÷", "±", "½", "²", "→", "•", "“", "”",
	};
	const char *symbol = random_choice(random, symbols, COUNT_OF(symbols));

	for (size_t repeats = random_chance(random, 20) ? random_between(random, 2, 6) : 1; repeats > 0; repeats--)
		append_text(input, symbol);
}

static void append_whitespace(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const spaces[] = { " ", " ", " ", "\n", "\t", "\r\n", "\n\n", "\xc2\xa0", "\xe2\x80\xa8", "\f", "\v" };

	for (size_t repeats = random_chance(random, 15) ? random_between(random, 2, 8) : 1; repeats > 0; repeats--)
		append_text(input, random_choice(random, spaces, COUNT_OF(spaces)));
}

static void append_latin_word(struct fuzz_input *input, struct fuzz_random *random)
{
	bool is_capital = random_chance(random, 30);

	for (size_t letters = random_between(random, 1, 10); letters > 0; letters--)
		append_code_point(input, (is_capital ? 'A' : 'a') + random_below(random, 26));
}

// Emoji and other characters outside the basic plane, other scripts,
// non-characters and private use: nothing the mn rules know how to read.
static void append_rare_character(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const sequences[] = {
		"😀", "👍🏽", "🇲🇳", "❤️", "👨‍👩‍👧", "🐎", "𐀀", "𝕏", "𠀀", "\xf3\xa0\x80\x81", "\xf3\xb0\x80\x80", "\xf4\x8f\xbf\xbf",
		"\xef\xbf\xbd", "\xef\xbf\xbf", "\xef\xb7\x90", "\xef\xbb\xbf", "ᠮᠣᠩᠭᠣᠯ", "中文", "한", "العربية", "ไทย", "ß", "ı", "İ", "ǅ", "ﬁ",
	};

	if (random_chance(random, 30))
		append_code_point(input, random_between(random, 0x10000, 0x10ffff));
	else if (random_chance(random, 30))
		append_code_point(input, random_between(random, 0x1820, 0x1842)); // the traditional Mongolian script
	else
		append_text(input, random_choice(random, sequences, COUNT_OF(sequences)));
}

static void append_combining_marks(struct fuzz_input *input, struct fuzz_random *random)
{
	static const uint32_t marks[] = {
		0x301, 0x300, 0x308, 0x306, 0x304, 0x323, 0x20dd, 0xfe0f, 0x200d, 0x200c, 0xad, 0x2060, 0x202e,
	};

	append_mongolian_letter(input, random, false);
	for (size_t count = random_chance(random, 10) ? random_between(random, 2, 40) : 1; count > 0; count--)
		append_code_point(input, marks[random_below(random, COUNT_OF(marks))]);
}

// No zero byte: the text is a C string.
static void append_malformed_utf8(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const sequences[] = {
		"\xd0", "\xe2\x82", "\xf0\x9f\x98", "\xf0\x9f",          // cut short
		"\xc0\xaf", "\xc1\x81", "\xe0\x80\xaf", "\xf0\x80\x80\xaf", "\xc0\x80", // overlong
		"\x80", "\xbf", "\x80\x80\x80",                           // continuation bytes alone
		"\xed\xa0\x80", "\xed\xbf\xbf", "\xed\xa0\xbd\xed\xb8\x80", // surrogates
		"\xf4\x90\x80\x80", "\xf8\x88\x80\x80\x80", "\xfc\x84\x80\x80\x80\x80", "\xfe", "\xff", // beyond Unicode
		"\xd0\xd0", "\xd1\x21", "\xe2\x28\xa1",                   // a lead byte, then no continuation
	};

	if (random_chance(random, 25)) {
		for (size_t count = random_between(random, 1, 8); count > 0; count--)
			append_code_point(input, random_between(random, 1, 0x7f));
		for (size_t count = random_between(random, 1, 8); count > 0; count--) {
			unsigned char byte = random_between(random, 0x80, 0xff);
			append_bytes(input, (const char *)&byte, 1);
		}
	} else
		append_text(input, random_choice(random, sequences, COUNT_OF(sequences)));
}

// Times of up to 30 s. The library takes any number and plays up to 41 minutes
// of silence for one tag: audio in proportion to nothing in the text, which
// would take most of a run.
static void append_break(struct fuzz_input *input, struct fuzz_random *random)
{
	static const struct {
		const char *time;
		double seconds;
	} breaks[] = {
		{ "0ms", 0 }, { "1ms", 0.001 }, { "250ms", 0.25 }, { "1500ms", 1.5 }, { "0.5s", 0.5 }, { "1s", 1 },
		{ "2s", 2 }, { "10s", 10 }, { "30s", 30 }, { "+1s", 1 }, { "1 s", 1 }, { "1S", 1 }, { "1e1ms", 0.01 },
		{ "", 0 }, { "s", 0 }, { "ms", 0 }, { "abc", 0 }, { "-1s", 0 }, { "-250ms", 0 }, { "0x10ms", 0 }, { "1.5.2s", 1.5 },
	};
	size_t chosen = random_below(random, COUNT_OF(breaks));

	append_text(input, "<break time=\"");
	append_text(input, breaks[chosen].time);
	append_text(input, random_chance(random, 85) ? "\"/>" : "\"");
	input->seconds_of_break += breaks[chosen].seconds;
}

static void append_prosody(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const attributes[] = { "rate", "pitch", "volume", "range", "contour", "duration" };
	static const char *const values[] = {
		"x-slow", "slow", "medium", "fast", "x-fast", "default", "x-low", "low", "high", "x-high",
		"silent", "x-soft", "soft", "loud", "x-loud", "50%", "200%", "+10%", "-30%", "1%", "0%", "-100%",
		"9999%", "99999999999%", "0.5", "2", "0", "-1", "+5st", "-12st", "100Hz", "+20Hz", "1e9", "", "bogus",
	};

	append_text(input, "<prosody");
	for (size_t count = random_between(random, 0, 3); count > 0; count--) {
		append_text(input, " ");
		append_text(input, random_choice(random, attributes, COUNT_OF(attributes)));
		append_text(input, "=\"");
		append_text(input, random_choice(random, values, COUNT_OF(values)));
		append_text(input, "\"");
	}
	append_text(input, ">");
}

static void append_say_as(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const interpretations[] = {
		"characters", "tts:char", "tts:key", "tts:digits", "telephone", "cardinal", "ordinal", "digits",
		"date", "time", "currency", "spell-out", "", "bogus",
	};
	static const char *const more_attributes[] = {
		"", "", " format=\"glyphs\"", " format=\"dmy\"", " format=\"\"", " detail=\"2\"", " detail=\"99999999999\"",
	};

	append_text(input, "<say-as interpret-as=\"");
	append_text(input, random_choice(random, interpretations, COUNT_OF(interpretations)));
	append_text(input, "\"");
	append_text(input, random_choice(random, more_attributes, COUNT_OF(more_attributes)));
	append_text(input, ">");
}

// <audio> is left out: the library would open the file that the text names.
static void append_ssml(struct fuzz_input *input, struct fuzz_random *random)
{
	static const char *const fragments[] = {
		"<speak>", "</speak>", "<speak version=\"1.0\" xml:lang=\"mn\">", "<?xml version=\"1.0\"?>",
		"<p>", "</p>", "<s>", "</s>", "<emphasis>", "<emphasis level=\"strong\">", "<emphasis level=\"reduced\">", "</emphasis>",
		"</prosody>", "</say-as>", "</voice>", "</sub>", "</phoneme>", "</tts:style>",
		"<voice xml:lang=\"mn\">", "<voice xml:lang=\"en\">", "<voice name=\"mn+f3\">", "<voice gender=\"female\">", "<voice xml:lang=\"zz\">",
		"<sub alias=\"төгрөг\">", "<sub alias=\"\">", "<phoneme alphabet=\"espeak\" ph=\"s'aIm\">", "<phoneme ph=\"\">",
		"<tts:style field=\"punctuation\" mode=\"all\">", "<tts:style field=\"capital_letters\" mode=\"spelling\">",
		"<mark name=\"m1\"/>", "<mark/>", "<break/>", "<break strength=\"x-strong\"/>", "<break strength=\"none\"/>", "<break strength=\"bogus\"/>",
		"<!-- тайлбар -->", "<![CDATA[<break/> & ]]>", "<br>", "<h1>", "<script>", "</script>", "<metadata>", "</metadata>",
		"&amp;", "&lt;", "&gt;", "&quot;", "&apos;", "&#1257;", "&#x4AF;", "&#0;", "&#xD800;", "&#x1F600;", "&#99999999999;", "&bogus;", "&",
		// unclosed and broken
		"<", ">", "</", "<speak", "<prosody rate=\"", "<say-as interpret-as=", "<!--", "<![CDATA[", "&#", "<<>>",
		"<a b=c d='e\">", "</nosuchtag>", "<voice xml:lang=\"",
	};

	switch (random_below(random, 6)) {
	case 0:
		append_break(input, random);
		break;
	case 1:
		append_prosody(input, random);
		break;
	case 2:
		append_say_as(input, random);
		break;
	default:
		append_text(input, random_choice(random, fragments, COUNT_OF(fragments)));
		break;
	}
}

static void append_fragment(struct fuzz_input *input, struct fuzz_random *random)
{
	bool is_ssml = (input->flags & espeakSSML) != 0;
	size_t kind = random_below(random, is_ssml ? 130 : 100);

	if (kind < 22)
		append_mongolian_word(input, random, random_between(random, 1, 12));
	else if (kind < 34)
		append_known_word(input, random);
	else if (kind < 52)
		append_whitespace(input, random);
	else if (kind < 64)
		append_symbols(input, random);
	else if (kind < 74)
		append_number(input, random);
	else if (kind < 80)
		append_latin_word(input, random);
	else if (kind < 86)
		append_rare_character(input, random);
	else if (kind < 91)
		append_combining_marks(input, random);
	else if (kind < 98)
		append_malformed_utf8(input, random);
	else if (kind < 99)
		append_mongolian_word(input, random, random_between(random, 100, 800));
	else if (kind < 100)
		append_digits(input, random, random_between(random, 20, 400));
	else
		append_ssml(input, random);
}

static void generate_input(struct fuzz_input *input, uint64_t seed, uint64_t iteration)
{
	struct fuzz_random random = { seed };
	random.state = random_next(&random) + iteration;

	input->length = 0;
	input->text[0] = 0;
	input->seconds_of_break = 0;
	input->flags = random_chance(&random, 75) ? espeakCHARS_UTF8 : espeakCHARS_AUTO;
	if (random_chance(&random, 35))
		input->flags |= espeakSSML;

	size_t shape = random_below(&random, 100);
	if (shape < 2)
		return; // the empty text
	if (shape < 5) {
		for (size_t count = random_between(&random, 1, 20); count > 0; count--)
			append_whitespace(input, &random);
		return;
	}
	for (size_t fragments = random_between(&random, 1, 6); fragments > 0; fragments--)
		append_fragment(input, &random);
}

static void load_kept_input(struct fuzz_input *input, uint64_t number)
{
	input->length = 0;
	input->text[0] = 0;
	input->seconds_of_break = 0;
	input->flags = kept_inputs[number].flags;
	append_text(input, kept_inputs[number].text);
}

static void load_input(struct fuzz_input *input, const struct fuzz_run *run, struct fuzz_position position)
{
	if (position.is_kept)
		load_kept_input(input, position.number);
	else
		generate_input(input, run->seed, position.number);
}

static size_t samples_allowed(const struct fuzz_input *input)
{
	double seconds = SECONDS_ALLOWED_PER_INPUT
	               + SECONDS_ALLOWED_PER_BYTE * input->length
	               + SECONDS_ALLOWED_PER_SECOND_OF_BREAK * input->seconds_of_break;
	return (size_t)(seconds * SAMPLE_RATE);
}

// An error returned by espeak_Synth is a valid answer to malformed text; more
// audio than the text allows is not.
static void speak_input(const struct fuzz_input *input, struct synth_capture *capture, struct fuzz_totals *totals)
{
	capture->limit = samples_allowed(input);

	alarm(TIMEOUT_SECONDS);
	// The voice is set for each input, as SSML can change it.
	TEST_ASSERT(espeak_SetVoiceByName("mn") == EE_OK);
	TEST_ASSERT(espeak_ng_SetRandSeed(RAND_SEED) == ENS_OK);
	enum synth_capture_result result = synth_capture_speak(capture, input->text, input->flags);
	alarm(0);

	if (result == SYNTH_CAPTURE_LIBRARY_ERROR)
		totals->refused++;
	TEST_ASSERT(result != SYNTH_CAPTURE_OUT_OF_MEMORY);
	TEST_ASSERT(result != SYNTH_CAPTURE_OVER_LIMIT);

	totals->seconds_of_audio += (double)capture->count / SAMPLE_RATE;
	if ((double)capture->count / capture->limit > totals->largest_share_of_allowance)
		totals->largest_share_of_allowance = (double)capture->count / capture->limit;
}

// The kept inputs come first, then the generated ones.
static void set_position_after(struct fuzz_position *position, const struct fuzz_run *run, uint64_t inputs_done)
{
	memset(position, 0, sizeof(*position)); // the whole of it goes through the pipe, the padding too
	position->is_kept = inputs_done < COUNT_OF(kept_inputs);
	position->number = position->is_kept ? inputs_done : run->first + (inputs_done - COUNT_OF(kept_inputs));
}

// Runs in the child, which tells its parent each input before it speaks it.
static int run_inputs(const struct fuzz_run *run, int progress_pipe)
{
	struct fuzz_input input;
	struct synth_capture capture = { 0 };
	struct fuzz_totals totals = { 0 };

	TEST_ASSERT(synth_capture_initialize() == SAMPLE_RATE);

	for (uint64_t done = 0; done < COUNT_OF(kept_inputs) + run->iterations; done++) {
		struct fuzz_position position;

		set_position_after(&position, run, done);
		TEST_ASSERT(write(progress_pipe, &position, sizeof(position)) == (ssize_t)sizeof(position));
		load_input(&input, run, position);
		speak_input(&input, &capture, &totals);
	}

	synth_capture_free(&capture);
	TEST_ASSERT(espeak_Terminate() == EE_OK);

	printf("%zu kept inputs and %llu inputs from number %llu with seed %llu: %.0f s of audio, "
	       "%llu refused with an error, at most %.0f %% of the audio allowed for an input\n",
	       COUNT_OF(kept_inputs), (unsigned long long)run->iterations, (unsigned long long)run->first,
	       (unsigned long long)run->seed, totals.seconds_of_audio, (unsigned long long)totals.refused,
	       totals.largest_share_of_allowance * 100);
	return EXIT_SUCCESS;
}

static void print_failed_input(const struct fuzz_run *run, struct fuzz_position position, const char *program)
{
	struct fuzz_input input;
	load_input(&input, run, position);

	if (position.is_kept)
		printf("last input run: number %llu of the kept inputs", (unsigned long long)position.number);
	else
		printf("last input run: number %llu of seed %llu", (unsigned long long)position.number,
		       (unsigned long long)run->seed);
	printf(", flags 0x%x, %zu bytes:", input.flags, input.length);
	for (size_t i = 0; i < input.length; i++)
		printf("%s%02x", i % 32 == 0 ? "\n  " : " ", (unsigned char)input.text[i]);

	if (position.is_kept) {
		printf("\nrun the kept inputs alone: MONGOLIAN_FUZZ_ITERATIONS=0 %s\n", program);
		return;
	}
	printf("\nrun it alone: MONGOLIAN_FUZZ_SEED=%llu MONGOLIAN_FUZZ_FIRST=%llu MONGOLIAN_FUZZ_ITERATIONS=1 %s\n",
	       (unsigned long long)run->seed, (unsigned long long)position.number, program);
	// An SSML element left open by one input still acts on the next ones.
	printf("if it passes alone, the inputs before it matter; run them all again: "
	       "MONGOLIAN_FUZZ_SEED=%llu MONGOLIAN_FUZZ_FIRST=%llu MONGOLIAN_FUZZ_ITERATIONS=%llu %s\n",
	       (unsigned long long)run->seed, (unsigned long long)run->first,
	       (unsigned long long)(position.number - run->first + 1), program);
}

static void print_how_child_ended(int status)
{
	if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM)
		printf("FAILED: espeak_Synth did not return within %d s\n", TIMEOUT_SECONDS);
	else if (WIFSIGNALED(status))
		printf("FAILED: killed by signal %d (%s)\n", WTERMSIG(status), strsignal(WTERMSIG(status)));
	else
		printf("FAILED: exit status %d\n", WEXITSTATUS(status));
}

static uint64_t number_from_environment(const char *name, uint64_t fallback)
{
	const char *value = getenv(name);
	if (value == NULL || value[0] == 0)
		return fallback;

	char *end;
	errno = 0;
	unsigned long long number = strtoull(value, &end, 10);
	if (value[0] < '0' || value[0] > '9' || *end != 0 || errno != 0) {
		fprintf(stderr, "%s must be a whole number, not '%s'\n", name, value);
		exit(EXIT_FAILURE);
	}
	return number;
}

int main(int argc, char **argv)
{
	(void)argc;

	struct fuzz_run run = {
		.seed = number_from_environment("MONGOLIAN_FUZZ_SEED", DEFAULT_SEED),
		.first = number_from_environment("MONGOLIAN_FUZZ_FIRST", 0),
		.iterations = number_from_environment("MONGOLIAN_FUZZ_ITERATIONS", DEFAULT_ITERATIONS),
	};
	int progress_pipe[2];
	TEST_ASSERT(pipe(progress_pipe) == 0);

	pid_t child = fork();
	TEST_ASSERT(child >= 0);
	if (child == 0) {
		close(progress_pipe[0]);
		exit(run_inputs(&run, progress_pipe[1]));
	}
	close(progress_pipe[1]);

	// The last position read is the input that the child ended in.
	struct fuzz_position position;
	bool has_started = false;
	while (read(progress_pipe[0], &position, sizeof(position)) == (ssize_t)sizeof(position))
		has_started = true;

	int status;
	TEST_ASSERT(waitpid(child, &status, 0) == child);
	if (WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS)
		return EXIT_SUCCESS;

	print_how_child_ended(status);
	if (has_started)
		print_failed_input(&run, position, argv[0]);
	return EXIT_FAILURE;
}
