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

// The phrasing of the mn voice, measured on the samples it produces: where
// it is silent inside an utterance, and whether its last syllable ends high
// or low. Nothing here reads the phonemes the translator chose.

#include "config.h"
#include "test_assert.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>

#include "synth_capture.h"

enum {
	SAMPLE_RATE = 22050,
	FULL_SCALE = 32768,
	// -60 dB: below this the output counts as silence.
	SILENCE_LEVEL = FULL_SCALE / 1000,

	// The voice's pitch stays between these; three of the longest periods fit the window.
	LOWEST_PITCH_HZ = 60,
	HIGHEST_PITCH_HZ = 400,
	PITCH_WINDOW = 3 * SAMPLE_RATE / LOWEST_PITCH_HZ
};

// A stop's closure is silent for up to about 0.15 s; a pause between phrases is longer.
static const double PHRASE_PAUSE_SECONDS = 0.2;

static struct synth_capture capture;

static void speak(const char *text)
{
	// The noise is seeded, so that every run measures the same audio.
	TEST_ASSERT(espeak_ng_SetRandSeed(1) == ENS_OK);
	TEST_ASSERT(synth_capture_speak(&capture, text, espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
	TEST_ASSERT(capture.count > (size_t)PITCH_WINDOW);
}

static bool is_silent(short sample)
{
	return abs(sample) < SILENCE_LEVEL;
}

// The longest silence that has sound before and after it, in seconds.
static double longest_inner_silence(const char *text)
{
	speak(text);

	size_t first = 0;
	size_t last = capture.count;
	while (first < last && is_silent(capture.samples[first]))
		first++;
	while (last > first && is_silent(capture.samples[last - 1]))
		last--;

	size_t longest = 0;
	size_t run = 0;
	for (size_t i = first; i < last; i++) {
		run = is_silent(capture.samples[i]) ? run + 1 : 0;
		if (run > longest)
			longest = run;
	}
	return (double)longest / SAMPLE_RATE;
}

// The pitch of the last PITCH_WINDOW samples before the final silence, in Hz:
// the lag at which that stretch is most like itself.
static double final_pitch(const char *text)
{
	speak(text);

	// the last 10 ms that reach a tenth of the utterance's peak: the end of the last vowel
	int peak = 0;
	for (size_t i = 0; i < capture.count; i++) {
		if (abs(capture.samples[i]) > peak)
			peak = abs(capture.samples[i]);
	}
	size_t end = capture.count;
	while (end > (size_t)PITCH_WINDOW && abs(capture.samples[end - 1]) < peak / 10)
		end--;
	TEST_ASSERT(end > (size_t)PITCH_WINDOW);
	const short *window = &capture.samples[end - PITCH_WINDOW];

	double best_likeness = 0;
	int best_lag = 0;
	for (int lag = SAMPLE_RATE / HIGHEST_PITCH_HZ; lag <= SAMPLE_RATE / LOWEST_PITCH_HZ; lag++) {
		double product = 0;
		double energy_a = 0;
		double energy_b = 0;
		for (int i = 0; i + lag < PITCH_WINDOW; i++) {
			product += (double)window[i] * window[i + lag];
			energy_a += (double)window[i] * window[i];
			energy_b += (double)window[i + lag] * window[i + lag];
		}
		double likeness = product / sqrt(energy_a * energy_b + 1);
		if (likeness > best_likeness) {
			best_likeness = likeness;
			best_lag = lag;
		}
	}
	TEST_ASSERT(best_lag > 0);
	return (double)SAMPLE_RATE / best_lag;
}

static void test_pauses_at_punctuation(void)
{
	double comma = longest_inner_silence("Би ирлээ, чи явлаа.");
	double full_stop = longest_inner_silence("Би ирлээ. Чи явлаа.");
	printf("pause at a comma %.3f s, at a full stop %.3f s\n", comma, full_stop);

	TEST_ASSERT(comma >= PHRASE_PAUSE_SECONDS);
	TEST_ASSERT(full_stop > comma);
}

static void test_no_pause_inside_a_phrase(void)
{
	double silence = longest_inner_silence("Би маргааш өглөө ажилдаа явна.");
	printf("longest silence inside one phrase %.3f s\n", silence);

	TEST_ASSERT(silence < PHRASE_PAUSE_SECONDS);
}

static void test_pause_after_a_conjunction(void)
{
	// readers pause after бөгөөд and ба, not before them
	double after_conjunction = longest_inner_silence("Тэр ирсэн бөгөөд одоо амарч байна.");
	double without = longest_inner_silence("Тэр ирсэн одоо амарч байна.");
	printf("silence with бөгөөд %.3f s, without %.3f s\n", after_conjunction, without);

	TEST_ASSERT(after_conjunction >= PHRASE_PAUSE_SECONDS);
	TEST_ASSERT(without < PHRASE_PAUSE_SECONDS);
}

static void test_question_particle_ends_high(void)
{
	// үү asks yes or no: the voice ends high, with "?" and without punctuation alike;
	// after an explicit full stop the same words end low
	double question = final_pitch("Тэр ирсэн үү?");
	double unmarked = final_pitch("Тэр ирсэн үү");
	double statement = final_pitch("Тэр ирсэн үү.");
	printf("final pitch: question %.0f Hz, unmarked %.0f Hz, statement %.0f Hz\n", question, unmarked, statement);

	// measured: 135 Hz against 112 Hz
	TEST_ASSERT(question > statement * 1.1);
	TEST_ASSERT(fabs(question - unmarked) < 1);
}

static void test_content_question_ends_low(void)
{
	// вэ ends a question that a question word has already marked: it falls as the same words do before a full stop
	double question = final_pitch("Чи хаана явж байна вэ?");
	double statement = final_pitch("Чи хаана явж байна вэ.");
	printf("final pitch: content question %.0f Hz, statement %.0f Hz\n", question, statement);

	TEST_ASSERT(question < statement * 1.05);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	TEST_ASSERT(synth_capture_initialize() == SAMPLE_RATE);
	TEST_ASSERT(espeak_SetVoiceByName("mn") == EE_OK);

	test_pauses_at_punctuation();
	test_no_pause_inside_a_phrase();
	test_pause_after_a_conjunction();
	test_question_particle_ends_high();
	test_content_question_ends_low();

	synth_capture_free(&capture);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
	return EXIT_SUCCESS;
}
