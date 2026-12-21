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

// The audio of the mn voice must be free of the defects a listener hears
// whatever the words are: clipping, clicks, a DC offset, long silences and
// absurd durations. Every check reads only the samples, so it holds however
// the voice produces them.

#include "config.h"
#include "test_assert.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>

#include "mongolian_sentences.h"
#include "synth_capture.h"

enum {
	SAMPLE_RATE = 22050,
	FULL_SCALE = 32768,

	// -60 dB: below this the output counts as silence.
	SILENCE_LEVEL = FULL_SCALE / 1000,

	// A jump of less than 1 % of full scale is not a click, wherever it is.
	CLICK_FLOOR = FULL_SCALE / 100,
	// 20 ms holds at least one pitch period of any voice above 50 Hz.
	CLICK_CONTEXT = SAMPLE_RATE / 50,
	CLICK_GUARD = 4,
	CLICK_RATIO = 4,

	MAX_EDGE_SILENCE = SAMPLE_RATE / 2,
	MAX_ZERO_RUN = SAMPLE_RATE * 3 / 2,

	// The noise is seeded, so that every run measures the same audio.
	RAND_SEED = 1
};

// Normal speech takes 60 to 100 ms per letter; a number takes more, as each
// digit is spoken as a word. Only results several times outside that are wrong.
static const double MIN_SECONDS_PER_CHARACTER = 0.02;
static const double MAX_SECONDS_PER_CHARACTER = 0.5;

static const double MAX_DC_OFFSET = FULL_SCALE / 100.0;

// The voice's loudest vowels reach three quarters of full scale. A sound that reaches nine tenths is a burst that the
// synthesizer has cut off at full scale (the first frame of ж + и did, at three times the level of the vowels).
static const int MAX_PEAK = FULL_SCALE * 9 / 10;

struct audio_measurement {
	int peak;
	double rms;
	double dc_offset;
	size_t leading_silence;
	size_t trailing_silence;
	size_t longest_zero_run;
	size_t longest_rail_run;
	size_t clicks;
};

static size_t count_characters(const char *utf8)
{
	size_t characters = 0;
	for (; *utf8 != 0; utf8++) {
		if ((*utf8 & 0xc0) != 0x80)
			characters++;
	}
	return characters;
}

static bool is_zero(short sample)
{
	return sample == 0;
}

static bool is_at_rail(short sample)
{
	return sample == 32767 || sample == -32768;
}

static size_t longest_run(const short *samples, size_t count, bool (*matches)(short))
{
	size_t longest = 0;
	size_t run = 0;
	for (size_t i = 0; i < count; i++) {
		run = matches(samples[i]) ? run + 1 : 0;
		if (run > longest)
			longest = run;
	}
	return longest;
}

static size_t leading_silence(const short *samples, size_t count)
{
	size_t length = 0;
	while (length < count && abs(samples[length]) <= SILENCE_LEVEL)
		length++;
	return length;
}

static size_t trailing_silence(const short *samples, size_t count)
{
	size_t length = 0;
	while (length < count && abs(samples[count - 1 - length]) <= SILENCE_LEVEL)
		length++;
	return length;
}

static int jump_to(const short *samples, size_t index)
{
	return abs(samples[index] - samples[index - 1]);
}

// Speech is full of large jumps that are not defects: each glottal pulse has a
// steep edge, and noise changes sign from one sample to the next. Those never
// come alone. A jump is a click when nothing within 20 ms of it reaches a
// quarter of its size. The few samples next to it are left out of that
// comparison, because a spike of one sample is two opposite jumps side by side.
static bool is_click(const short *samples, size_t count, size_t index)
{
	int jump = jump_to(samples, index);
	if (jump < CLICK_FLOOR)
		return false;

	size_t first = index > CLICK_CONTEXT ? index - CLICK_CONTEXT : 1;
	size_t last = index + CLICK_CONTEXT < count ? index + CLICK_CONTEXT : count - 1;
	for (size_t near = first; near <= last; near++) {
		bool is_guarded = near + CLICK_GUARD >= index && near <= index + CLICK_GUARD;
		if (!is_guarded && jump_to(samples, near) * CLICK_RATIO >= jump)
			return false;
	}
	return true;
}

static size_t count_clicks(const short *samples, size_t count)
{
	size_t clicks = 0;
	for (size_t index = 1; index < count; index++) {
		if (is_click(samples, count, index))
			clicks++;
	}
	return clicks;
}

static struct audio_measurement measure_audio(const short *samples, size_t count)
{
	struct audio_measurement audio = { 0 };
	double sum = 0;
	double sum_of_squares = 0;

	for (size_t i = 0; i < count; i++) {
		if (abs(samples[i]) > audio.peak)
			audio.peak = abs(samples[i]);
		sum += samples[i];
		sum_of_squares += (double)samples[i] * samples[i];
	}
	audio.rms = sqrt(sum_of_squares / count);
	audio.dc_offset = sum / count;
	audio.leading_silence = leading_silence(samples, count);
	audio.trailing_silence = trailing_silence(samples, count);
	audio.longest_zero_run = longest_run(samples, count, is_zero);
	audio.longest_rail_run = longest_run(samples, count, is_at_rail);
	audio.clicks = count_clicks(samples, count);
	return audio;
}

static double milliseconds(size_t samples)
{
	return samples * 1000.0 / SAMPLE_RATE;
}

static void check_sentence(const char *voice, size_t number, const char *text, const struct synth_capture *capture)
{
	TEST_ASSERT(capture->sample_rate == SAMPLE_RATE);
	TEST_ASSERT(capture->count > 0);

	const short *samples = capture->samples;
	size_t count = capture->count;
	struct audio_measurement audio = measure_audio(samples, count);
	double seconds = (double)count / SAMPLE_RATE;
	size_t characters = count_characters(text);

	// Printed before the checks, so that a failure shows what was measured.
	printf("%-5s %2zu: %5.2f s for %2zu characters, peak %5d, rms %6.1f, dc %+5.1f, "
	       "silence %3.0f + %3.0f ms, zeros %3.0f ms, rail run %zu, clicks %zu\n",
	       voice, number, seconds, characters, audio.peak, audio.rms, audio.dc_offset,
	       milliseconds(audio.leading_silence), milliseconds(audio.trailing_silence),
	       milliseconds(audio.longest_zero_run), audio.longest_rail_run, audio.clicks);

	TEST_ASSERT(seconds >= characters * MIN_SECONDS_PER_CHARACTER);
	TEST_ASSERT(seconds <= characters * MAX_SECONDS_PER_CHARACTER);
	TEST_ASSERT(audio.longest_rail_run < 2);
	TEST_ASSERT(audio.peak < MAX_PEAK);
	TEST_ASSERT(fabs(audio.dc_offset) < MAX_DC_OFFSET);
	TEST_ASSERT(audio.clicks == 0);
	// Audio that starts or stops away from zero is a click against the
	// silence around it.
	TEST_ASSERT(abs(samples[0]) < CLICK_FLOOR);
	TEST_ASSERT(abs(samples[count - 1]) < CLICK_FLOOR);
	TEST_ASSERT(audio.leading_silence < MAX_EDGE_SILENCE);
	TEST_ASSERT(audio.trailing_silence < MAX_EDGE_SILENCE);
	TEST_ASSERT(audio.longest_zero_run <= MAX_ZERO_RUN);
}

static void test_voice(const char *voice)
{
	struct synth_capture capture = { 0 };

	TEST_ASSERT(espeak_SetVoiceByName(voice) == EE_OK);
	for (size_t i = 0; i < MONGOLIAN_SENTENCE_COUNT; i++) {
		TEST_ASSERT(espeak_ng_SetRandSeed(RAND_SEED) == ENS_OK);
		TEST_ASSERT(synth_capture_speak(&capture, mongolian_sentences[i], espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
		check_sentence(voice, i + 1, mongolian_sentences[i], &capture);
	}
	synth_capture_free(&capture);
}

static short saturate(int value)
{
	if (value > 32767)
		return 32767;
	if (value < -32768)
		return -32768;
	return value;
}

// The middle of the quietest stretch that is as long as the click detector's
// context: a defect put there is judged against that stretch alone.
static size_t quietest_position(const short *samples, size_t count)
{
	size_t length = 2 * CLICK_CONTEXT + 1;
	TEST_ASSERT(count > length);

	long level = 0;
	for (size_t i = 0; i < length; i++)
		level += abs(samples[i]);

	long quietest_level = level;
	size_t quietest_start = 0;
	for (size_t start = 1; start + length <= count; start++) {
		level += abs(samples[start + length - 1]) - abs(samples[start - 1]);
		if (level < quietest_level) {
			quietest_level = level;
			quietest_start = start;
		}
	}
	return quietest_start + CLICK_CONTEXT;
}

// The detector is only worth its verdict of "no clicks" if it reports a click
// that is there. A step and a one-sample spike of 5 % of full scale, put into
// audio it passed, are the two shapes a faulty join or a dropped sample has.
static void test_click_detector_reports_injected_defects(void)
{
	const int defect_size = FULL_SCALE / 20;
	struct synth_capture clean = { 0 };

	TEST_ASSERT(espeak_SetVoiceByName("mn") == EE_OK);
	TEST_ASSERT(espeak_ng_SetRandSeed(RAND_SEED) == ENS_OK);
	TEST_ASSERT(synth_capture_speak(&clean, mongolian_sentences[0], espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
	TEST_ASSERT(count_clicks(clean.samples, clean.count) == 0);

	size_t position = quietest_position(clean.samples, clean.count);
	short *defective = malloc(clean.count * sizeof(short));
	TEST_ASSERT(defective != NULL);

	memcpy(defective, clean.samples, clean.count * sizeof(short));
	for (size_t i = position; i < clean.count; i++)
		defective[i] = saturate(defective[i] + defect_size);
	size_t step_clicks = count_clicks(defective, clean.count);

	memcpy(defective, clean.samples, clean.count * sizeof(short));
	defective[position] = saturate(defective[position] + defect_size);
	size_t spike_clicks = count_clicks(defective, clean.count);

	printf("click detector: a step of %d gives %zu, a spike of %d gives %zu, at %.0f ms\n",
	       defect_size, step_clicks, defect_size, spike_clicks, milliseconds(position));

	TEST_ASSERT(step_clicks == 1);
	// one jump up and one back down
	TEST_ASSERT(spike_clicks == 2);

	free(defective);
	synth_capture_free(&clean);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	TEST_ASSERT(synth_capture_initialize() == SAMPLE_RATE);

	test_voice("mn");
	test_voice("mn+f3");
	test_click_detector_reports_injected_defects();

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	return EXIT_SUCCESS;
}
