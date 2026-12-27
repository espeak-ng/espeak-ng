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

// The consonants of the mn voice, measured on the samples it produces: how
// much noise a release carries above 2.5 kHz, whether the voice goes
// silent before it and what vowel a palatalised nasal releases into.
// Nothing here reads the phonemes the translator chose.

#include "config.h"
#include "test_assert.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include <espeak-ng/espeak_ng.h>

#include "synth_capture.h"

enum {
	SAMPLE_RATE = 22050,
	// levels are read over 20 ms, every 5 ms
	LEVEL_WINDOW = SAMPLE_RATE / 50,
	LEVEL_STEP = SAMPLE_RATE / 200
};

static const double PI = 3.14159265358979323846;

// Above this the release of a stop is noise; a vowel has its three lowest formants under it.
static const double NOISE_FROM_HZ = 2500;

// A stretch this far under the word's loudest one is inside a consonant, one within 6 dB of it inside a vowel.
static const double CONSONANT_LEVEL = 0.1;
static const double VOWEL_LEVEL = 0.25;

// A stretch whose noise is this far under the word's loudest stretch is a fricative; a vowel's is 20 dB under.
static const double FRICATION_LEVEL = 0.05;

static struct synth_capture capture;

// The level of every stretch of a word, of the whole sound and of what lies above NOISE_FROM_HZ.
struct word_levels {
	double *all;
	double *noise;
	size_t count;
	double loudest;
	size_t first_vowel; // the first and the last stretch at VOWEL_LEVEL
	size_t last_vowel;
};

// One second-order section of a Butterworth high-pass filter, in place.
static void high_pass_section(double *samples, size_t count, double quality)
{
	double w = 2 * PI * NOISE_FROM_HZ / SAMPLE_RATE;
	double alpha = sin(w) / (2 * quality);
	double a0 = 1 + alpha;
	double b0 = (1 + cos(w)) / 2 / a0;
	double b1 = -(1 + cos(w)) / a0;
	double a1 = -2 * cos(w) / a0;
	double a2 = (1 - alpha) / a0;

	double x1 = 0;
	double x2 = 0;
	double y1 = 0;
	double y2 = 0;
	for (size_t i = 0; i < count; i++) {
		double x = samples[i];
		double y = b0 * x + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2;
		x2 = x1;
		x1 = x;
		y2 = y1;
		y1 = y;
		samples[i] = y;
	}
}

static double *stretch_levels(const double *samples, size_t count, size_t stretches)
{
	double *levels = malloc(stretches * sizeof(double));
	TEST_ASSERT(levels != NULL);
	for (size_t k = 0; k < stretches; k++) {
		double energy = 0;
		for (size_t i = k * LEVEL_STEP; i < k * LEVEL_STEP + LEVEL_WINDOW && i < count; i++)
			energy += samples[i] * samples[i];
		levels[k] = energy / LEVEL_WINDOW;
	}
	return levels;
}

static struct word_levels speak_word(const char *text)
{
	// The noise is seeded, so that every run measures the same audio.
	TEST_ASSERT(espeak_ng_SetRandSeed(1) == ENS_OK);
	TEST_ASSERT(synth_capture_speak(&capture, text, espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
	TEST_ASSERT(capture.count > (size_t)LEVEL_WINDOW);

	double *samples = malloc(capture.count * sizeof(double));
	TEST_ASSERT(samples != NULL);
	for (size_t i = 0; i < capture.count; i++)
		samples[i] = capture.samples[i];

	struct word_levels levels = { .count = (capture.count - LEVEL_WINDOW) / LEVEL_STEP + 1 };
	levels.all = stretch_levels(samples, capture.count, levels.count);
	// fourth order: the two sections of a Butterworth filter
	high_pass_section(samples, capture.count, 0.54119610);
	high_pass_section(samples, capture.count, 1.30656296);
	levels.noise = stretch_levels(samples, capture.count, levels.count);
	free(samples);

	for (size_t k = 0; k < levels.count; k++) {
		if (levels.all[k] > levels.loudest)
			levels.loudest = levels.all[k];
	}
	TEST_ASSERT(levels.loudest > 0);
	levels.first_vowel = levels.count;
	for (size_t k = 0; k < levels.count; k++) {
		if (levels.all[k] >= VOWEL_LEVEL * levels.loudest) {
			if (levels.first_vowel == levels.count)
				levels.first_vowel = k;
			levels.last_vowel = k;
		}
	}
	return levels;
}

static void free_levels(struct word_levels *levels)
{
	free(levels->all);
	free(levels->noise);
}

static size_t stretches_in(int milliseconds)
{
	return (size_t)milliseconds * SAMPLE_RATE / 1000 / LEVEL_STEP;
}

static double decibels(double level, double reference)
{
	return 10 * log10((level + 1e-9) / reference);
}

// The strongest noise in the consonants before the word's last vowel, in dB under the word's loudest stretch.
static double release_noise(const char *word)
{
	struct word_levels levels = speak_word(word);

	double strongest = 0;
	for (size_t k = 0; k < levels.last_vowel; k++) {
		if (levels.all[k] < CONSONANT_LEVEL * levels.loudest && levels.noise[k] > strongest)
			strongest = levels.noise[k];
	}
	double noise = decibels(strongest, levels.loudest);
	free_levels(&levels);
	return noise;
}

// The strongest noise in the consonants after the word's last vowel, in dB under the word's loudest stretch.
static double final_release_noise(const char *word)
{
	struct word_levels levels = speak_word(word);

	double strongest = 0;
	for (size_t k = levels.last_vowel + 1; k < levels.count; k++) {
		if (levels.all[k] < CONSONANT_LEVEL * levels.loudest && levels.noise[k] > strongest)
			strongest = levels.noise[k];
	}
	double noise = decibels(strongest, levels.loudest);
	free_levels(&levels);
	return noise;
}

// The quietest stretch between the word's first vowel and its last, in dB under the loudest.
static double quietest_inside(const char *word)
{
	struct word_levels levels = speak_word(word);

	double quietest = levels.loudest;
	for (size_t k = levels.first_vowel; k < levels.last_vowel; k++) {
		if (levels.all[k] < quietest)
			quietest = levels.all[k];
	}
	double level = decibels(quietest, levels.loudest);
	free_levels(&levels);
	return level;
}

// How far the noise falls between two stronger stretches of it, inside one consonant between the word's first
// vowel and its last, in dB.
static double noise_gap_inside(const char *word)
{
	struct word_levels levels = speak_word(word);

	double deepest = 0;
	size_t start = levels.first_vowel;
	while (start < levels.last_vowel) {
		size_t end = start;
		while (end < levels.last_vowel && levels.all[end] < VOWEL_LEVEL * levels.loudest)
			end++;
		for (size_t k = start; k < end; k++) {
			double before = 0;
			double after = 0;
			for (size_t i = start; i <= k; i++)
				before = fmax(before, levels.noise[i]);
			for (size_t i = k; i < end; i++)
				after = fmax(after, levels.noise[i]);
			deepest = fmax(deepest, -decibels(levels.noise[k], fmin(before, after)));
		}
		start = end + 1;
	}
	free_levels(&levels);
	return deepest;
}

// How long the friction between the word's first vowel and its last is, in ms.
static double friction_inside(const char *word)
{
	struct word_levels levels = speak_word(word);

	size_t stretches = 0;
	for (size_t k = levels.first_vowel; k < levels.last_vowel; k++) {
		if (levels.noise[k] >= FRICATION_LEVEL * levels.loudest)
			stretches++;
	}
	free_levels(&levels);
	return stretches * 1000.0 * LEVEL_STEP / SAMPLE_RATE;
}

// The level of the samples between two frequencies in one stretch, by a Hann-windowed Fourier sum every 25 Hz.
static double band_level(size_t stretch, double from_hz, double to_hz)
{
	const short *window = capture.samples + stretch * LEVEL_STEP;
	double level = 0;
	for (double hz = from_hz; hz < to_hz; hz += 25) {
		double real = 0;
		double imaginary = 0;
		for (int i = 0; i < LEVEL_WINDOW; i++) {
			double sample = window[i] * (0.5 - 0.5 * cos(2 * PI * i / (LEVEL_WINDOW - 1)));
			real += sample * cos(2 * PI * hz * i / SAMPLE_RATE);
			imaginary += sample * sin(2 * PI * hz * i / SAMPLE_RATE);
		}
		level += real * real + imaginary * imaginary;
	}
	return level;
}

// How far the second formant of a word's first vowel stays in front (1550 to 2100 Hz, against 1000 to 1550 Hz)
// in the 60 ms after the vowel's loudest stretch, in dB: the lowest of its stretches at vowel level.
static double frontness_after_the_peak(const char *word)
{
	struct word_levels levels = speak_word(word);

	size_t peak = levels.first_vowel;
	for (size_t k = levels.first_vowel; k < levels.first_vowel + stretches_in(200) && k < levels.count; k++) {
		if (levels.all[k] > levels.all[peak])
			peak = k;
	}
	double lowest = INFINITY;
	for (size_t k = peak; k <= peak + stretches_in(60) && k < levels.count; k++) {
		if (levels.all[k] >= VOWEL_LEVEL * levels.loudest)
			lowest = fmin(lowest, decibels(band_level(k, 1550, 2100), band_level(k, 1000, 1550)));
	}
	free_levels(&levels);
	return lowest;
}

// How long a word's first sound holds before it opens into the vowel, in ms: from the first stretch that sounds
// to the first whose level above 2.5 kHz is a quarter of the strongest in the 250 ms after it. A nasal's murmur
// has next to nothing up there, a vowel its third formant.
static double murmur_before_the_vowel(const char *word)
{
	struct word_levels levels = speak_word(word);

	size_t first = 0;
	while (first < levels.count && levels.all[first] < levels.loudest / 1000)
		first++;
	double strongest = 0;
	for (size_t k = first; k < first + stretches_in(250) && k < levels.count; k++)
		strongest = fmax(strongest, levels.noise[k]);
	size_t opening = first;
	while (opening < levels.count && levels.noise[opening] < strongest / 4)
		opening++;
	free_levels(&levels);
	return (opening - first) * 1000.0 * LEVEL_STEP / SAMPLE_RATE;
}

// How long a word-initial stop's noise lasts before the vowel: from the first stretch whose level above 2.5 kHz
// is a quarter of the strongest before the vowel to the vowel's first stretch, in ms.
static double release_before_the_vowel(const char *word)
{
	struct word_levels levels = speak_word(word);

	double strongest = 0;
	for (size_t k = 0; k < levels.first_vowel; k++)
		strongest = fmax(strongest, levels.noise[k]);
	size_t onset = 0;
	while (onset < levels.first_vowel && levels.noise[onset] < strongest / 4)
		onset++;
	double length = (levels.first_vowel - onset) * 1000.0 * LEVEL_STEP / SAMPLE_RATE;
	free_levels(&levels);
	return length;
}

// The strongest noise in the 40 ms after a word's first vowel, in dB under the word's loudest stretch.
static double noise_after_the_first_vowel(const char *word)
{
	struct word_levels levels = speak_word(word);

	size_t end = levels.first_vowel;
	while (end < levels.count && levels.all[end] >= VOWEL_LEVEL * levels.loudest)
		end++;
	double strongest = 0;
	for (size_t k = end; k < end + stretches_in(40) && k < levels.count; k++)
		strongest = fmax(strongest, levels.noise[k]);
	double noise = decibels(strongest, levels.loudest);
	free_levels(&levels);
	return noise;
}

static void test_release_of_g_carries_no_more_noise_than_a_speakers(void)
{
	// The strongest 20 ms of speakers' г above 2.5 kHz lies 26 dB under their vowels between vowels of a back
	// word, 23 dB at the start of one and 25 dB at the start of a front word (85 speakers, 3200 tokens); the
	// voice's releases were 7 to 9 dB over that, which a listener heard as a noise behind the voice.
	double between_vowels = release_noise("агаар");
	double back_start = release_noise("гар");
	double front_start = release_noise("гэр");
	printf("noise of г above 2.5 kHz: агаар %.1f dB, гар %.1f dB, гэр %.1f dB\n", between_vowels, back_start, front_start);

	TEST_ASSERT(between_vowels < -24);
	TEST_ASSERT(back_start < -21);
	TEST_ASSERT(front_start < -23);
}

static void test_release_at_a_word_end_carries_no_more_noise_than_a_speakers(void)
{
	// The strongest 20 ms of speakers' word-final г above 2.5 kHz lies 29 dB under their vowels and that of
	// their word-final т 20 dB (85 speakers, 770 and 150 tokens); the voice's were 6 and 9 dB over that.
	double final_g = final_release_noise("нэг");
	double final_t = final_release_noise("ут");
	printf("noise above 2.5 kHz at a word end: нэг %.1f dB, ут %.1f dB\n", final_g, final_t);

	TEST_ASSERT(final_g < -27);
	TEST_ASSERT(final_t < -18);
}

static void test_release_of_d_after_a_pause_carries_no_more_noise_than_a_speakers(void)
{
	// The strongest 20 ms of speakers' word-initial д above 2.5 kHz lies 20 dB under their vowels (360
	// tokens); after a pause the voice's was 15 dB over that, a click.
	double after_pause = release_noise("дараа");
	printf("noise of д above 2.5 kHz: дараа %.1f dB\n", after_pause);

	TEST_ASSERT(after_pause < -18);
}

static void test_g_after_r_is_voiced_through(void)
{
	// Speakers do not go silent between р л and г: the lowest level there is 17 dB under the vowel (300 tokens).
	double level = quietest_inside("маргааш");
	printf("quietest stretch inside маргааш %.1f dB\n", level);

	TEST_ASSERT(level > -30);
}

static void test_double_l_is_one_stretch_of_friction(void)
{
	// Speakers' лл between vowels is one friction: inside it the noise above 2.5 kHz falls 4 dB between two
	// stronger stretches (85 speakers, 203 tokens). The voice's fell 14 dB after 40 ms and came back, two
	// sounds: a recognizer wrote ажилладаг as ажигладаг.
	double back = noise_gap_inside("боллоо");
	double front = noise_gap_inside("хэллээ");
	printf("fall of the noise inside лл: боллоо %.1f dB, хэллээ %.1f dB\n", back, front);

	TEST_ASSERT(back < 8);
	TEST_ASSERT(front < 8);
}

static void test_double_s_is_a_third_longer_than_one(void)
{
	// Speakers' сс between vowels is 1.3 times their с (123 ms against 92; 34 and 250 tokens of 85
	// speakers), one narrator's 1.5 times; the voice's was twice as long.
	double doubled = friction_inside("өссөн");
	double single = friction_inside("өсөх");
	printf("friction of сс %.0f ms, of с %.0f ms\n", doubled, single);

	TEST_ASSERT(doubled > 1.2 * single);
	TEST_ASSERT(doubled < 1.6 * single);
}

static void test_a_nasal_before_ja_releases_into_a_front_vowel(void)
{
	// Speakers release the н of ня straight into a front vowel that opens: its second formant is at 2000 Hz
	// at the release and still at 1700 Hz 80 ms later, where that of their на is at 1300 Hz (85 speakers, 112
	// tokens). The voice said the nasal, a й of 60 ms and a back а: a recognizer wrote 44 of its 56 мя ня words
	// without the nasal (мянга as янга) and 1 right, of the speakers' own 43.
	double after_m = frontness_after_the_peak("мянга");
	double after_n = frontness_after_the_peak("нягт");
	double plain = frontness_after_the_peak("нар");
	printf("second formant in front after the vowel's peak: мянга %.1f dB, нягт %.1f dB, нар %.1f dB\n", after_m, after_n, plain);

	TEST_ASSERT(after_m > 6);
	TEST_ASSERT(after_n > 6);
	TEST_ASSERT(plain < 0);
}

static void test_a_nasal_at_a_word_start_is_as_short_as_a_speakers(void)
{
	// Speakers hold н before a vowel 60 ms and м 80 ms, whatever stands before it (quartiles 40 to 80 and 50
	// to 100; 2100 and 840 tokens of 85 speakers). At a word start the voice held them 125 and 110 ms.
	double n = murmur_before_the_vowel("нэг");
	double m = murmur_before_the_vowel("мэт");
	printf("murmur before the vowel: нэг %.0f ms, мэт %.0f ms\n", n, m);

	TEST_ASSERT(n < 90);
	TEST_ASSERT(m < 90);
}

static void test_t_at_a_word_start_releases_longer_than_d(void)
{
	// After a pause speakers' т breathes 17 to 39 ms before the voice starts and their д 6 to 10 ms (medians
	// of five groups, 1400 and 430 tokens). The voice's two releases were equally long, 21 and 24 ms: the
	// engine plays any sample for 20 ms at least, so the 14 ms burst of д was looped; т was heard as д.
	double t_back = release_before_the_vowel("таг");
	double d_back = release_before_the_vowel("даг");
	double t_front = release_before_the_vowel("түүх");
	double d_front = release_before_the_vowel("дүү");
	printf("release before the vowel: таг %.0f ms, даг %.0f ms, түүх %.0f ms, дүү %.0f ms\n", t_back, d_back, t_front, d_front);

	TEST_ASSERT(t_back >= d_back + 15);
	// a front word's т keeps its shorter release: longer, a recognizer wrote з г к for it
	TEST_ASSERT(t_front >= d_front + 10);
}

static void test_front_g_between_vowels_has_no_closure(void)
{
	// Speakers' г between the vowels of a front word is a continuant: it lies 5 dB under the utterance's level
	// and is voiced through (300 tokens of 85 speakers). The voice closed it for 25 ms, 19 dB down, and a
	// recognizer wrote д; without the closure its murmur lies 14 dB down.
	double level = quietest_inside("үгүй");
	printf("quietest stretch inside үгүй %.1f dB\n", level);

	TEST_ASSERT(level > -16);
}

static void test_v_before_a_voiceless_consonant_is_breathed(void)
{
	// Speakers' в before т ч с ш х is half voiceless, with breath above 2.5 kHz 17 dB under its own level (331
	// tokens of 85 speakers). As a voiced murmur with next to nothing up there (36 to 38 dB under the vowel) a
	// recognizer wrote м or р for it (гэвч as гэрч).
	double back = noise_after_the_first_vowel("давтах");
	double front = noise_after_the_first_vowel("хэвтэх");
	printf("noise after the vowel: давтах %.1f dB, хэвтэх %.1f dB\n", back, front);

	TEST_ASSERT(back > -34);
	TEST_ASSERT(front > -34);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	TEST_ASSERT(synth_capture_initialize() == SAMPLE_RATE);
	TEST_ASSERT(espeak_SetVoiceByName("mn") == EE_OK);

	test_release_of_g_carries_no_more_noise_than_a_speakers();
	test_release_at_a_word_end_carries_no_more_noise_than_a_speakers();
	test_release_of_d_after_a_pause_carries_no_more_noise_than_a_speakers();
	test_g_after_r_is_voiced_through();
	test_double_l_is_one_stretch_of_friction();
	test_double_s_is_a_third_longer_than_one();
	test_a_nasal_before_ja_releases_into_a_front_vowel();
	test_a_nasal_at_a_word_start_is_as_short_as_a_speakers();
	test_front_g_between_vowels_has_no_closure();
	test_v_before_a_voiceless_consonant_is_breathed();
	test_t_at_a_word_start_releases_longer_than_d();

	synth_capture_free(&capture);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
	return EXIT_SUCCESS;
}
