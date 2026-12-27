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

// The mn voice must give the same samples for the same text every time, once
// the noise generator is seeded: in one session, in a new session, and
// whatever was spoken before.

#include "config.h"
#include "test_assert.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>

#include "mongolian_sentences.h"
#include "synth_capture.h"

enum { RAND_SEED = 1 };

static void start_session(const char *voice)
{
	TEST_ASSERT(synth_capture_initialize() == 22050);
	TEST_ASSERT(espeak_SetVoiceByName(voice) == EE_OK);
}

static void end_session(void)
{
	TEST_ASSERT(espeak_Terminate() == EE_OK);
}

static void speak(struct synth_capture *capture, const char *text)
{
	TEST_ASSERT(synth_capture_speak(capture, text, espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
	TEST_ASSERT(capture->count > 0);
}

static void speak_seeded(struct synth_capture *capture, const char *text)
{
	TEST_ASSERT(espeak_ng_SetRandSeed(RAND_SEED) == ENS_OK);
	speak(capture, text);
}

static void speak_in_new_session(struct synth_capture *capture, const char *voice, const char *text)
{
	start_session(voice);
	speak_seeded(capture, text);
	end_session();
}

static bool is_same_audio(const struct synth_capture *one, const struct synth_capture *other)
{
	return one->sample_rate == other->sample_rate
	    && one->count == other->count
	    && memcmp(one->samples, other->samples, one->count * sizeof(short)) == 0;
}

// Each check returns how many of the sentences gave different audio, so that
// one run shows every kind of repetition that is not exact.

static size_t count_differing_twice_in_one_session(const char *voice, void (*speak_text)(struct synth_capture *, const char *))
{
	struct synth_capture first = { 0 };
	struct synth_capture second = { 0 };
	size_t differing = 0;

	start_session(voice);
	for (size_t i = 0; i < MONGOLIAN_SENTENCE_COUNT; i++) {
		speak_text(&first, mongolian_sentences[i]);
		speak_text(&second, mongolian_sentences[i]);
		if (!is_same_audio(&first, &second))
			differing++;
	}
	end_session();

	synth_capture_free(&first);
	synth_capture_free(&second);
	return differing;
}

static size_t count_differing_in_a_new_session(const char *voice)
{
	struct synth_capture first = { 0 };
	struct synth_capture second = { 0 };
	size_t differing = 0;

	for (size_t i = 0; i < MONGOLIAN_SENTENCE_COUNT; i++) {
		speak_in_new_session(&first, voice, mongolian_sentences[i]);
		speak_in_new_session(&second, voice, mongolian_sentences[i]);
		if (!is_same_audio(&first, &second))
			differing++;
	}

	synth_capture_free(&first);
	synth_capture_free(&second);
	return differing;
}

static size_t count_differing_after_another_text(const char *voice)
{
	struct synth_capture alone = { 0 };
	struct synth_capture previous = { 0 };
	struct synth_capture after_previous = { 0 };
	size_t differing = 0;

	for (size_t i = 0; i < MONGOLIAN_SENTENCE_COUNT; i++) {
		const char *text = mongolian_sentences[i];
		const char *previous_text = mongolian_sentences[(i + MONGOLIAN_SENTENCE_COUNT - 1) % MONGOLIAN_SENTENCE_COUNT];

		speak_in_new_session(&alone, voice, text);

		start_session(voice);
		speak_seeded(&previous, previous_text);
		speak_seeded(&after_previous, text);
		end_session();

		if (!is_same_audio(&alone, &after_previous))
			differing++;
	}

	synth_capture_free(&alone);
	synth_capture_free(&previous);
	synth_capture_free(&after_previous);
	return differing;
}

static size_t report(const char *voice, const char *repetition, size_t differing)
{
	printf("%-5s %-46s %2zu of %d sentences differ\n", voice, repetition, differing, MONGOLIAN_SENTENCE_COUNT);
	return differing;
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	static const char *const voices[] = { "mn", "mn+f3" };
	size_t differing = 0;

	for (size_t i = 0; i < sizeof(voices) / sizeof(voices[0]); i++) {
		const char *voice = voices[i];

		differing += report(voice, "twice in one session:", count_differing_twice_in_one_session(voice, speak_seeded));
		differing += report(voice, "again after espeak_Terminate:", count_differing_in_a_new_session(voice));
		differing += report(voice, "first and after another text:", count_differing_after_another_text(voice));
		// Not required: without a seed the noise continues from wherever the
		// text before left the generator.
		report(voice, "twice in one session, unseeded (not required):", count_differing_twice_in_one_session(voice, speak));
	}

	TEST_ASSERT(differing == 0);
	return EXIT_SUCCESS;
}
