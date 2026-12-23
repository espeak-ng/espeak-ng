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

// The close vowels of the mn voice, measured on the samples it produces:
// how open they are, read from where the sound under 700 Hz has its weight.
// Nothing here reads the phonemes the translator chose.

#include "config.h"
#include "test_assert.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <espeak-ng/espeak_ng.h>

#include "synth_capture.h"

enum {
	SAMPLE_RATE = 22050,
	// the vowel is read over 40 ms, four periods of the voice's pitch or more
	WINDOW = SAMPLE_RATE / 25,
	STEP = SAMPLE_RATE / 200
};

static const double PI = 3.14159265358979323846;

static struct synth_capture capture;

// The level of the samples at one frequency in the window that starts at `start`, by a Hann-windowed Fourier sum.
static double level_at(size_t start, double hz)
{
	double real = 0;
	double imaginary = 0;
	for (int i = 0; i < WINDOW; i++) {
		double sample = capture.samples[start + i] * (0.5 - 0.5 * cos(2 * PI * i / (WINDOW - 1)));
		real += sample * cos(2 * PI * hz * i / SAMPLE_RATE);
		imaginary += sample * sin(2 * PI * hz * i / SAMPLE_RATE);
	}
	return real * real + imaginary * imaginary;
}

// Where the sound between 200 and 700 Hz has its weight in the loudest 40 ms of a word, in Hz: the first formant
// of the word's vowel pulls it up or down.
static double weight_under_700_hz(const char *word)
{
	TEST_ASSERT(synth_capture_speak(&capture, word, espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
	TEST_ASSERT(capture.count > (size_t)WINDOW);

	size_t loudest = 0;
	double loudest_energy = 0;
	for (size_t start = 0; start + WINDOW <= capture.count; start += STEP) {
		double energy = 0;
		for (int i = 0; i < WINDOW; i++)
			energy += (double)capture.samples[start + i] * capture.samples[start + i];
		if (energy > loudest_energy) {
			loudest_energy = energy;
			loudest = start;
		}
	}
	double weighted = 0;
	double total = 0;
	for (double hz = 200; hz <= 700; hz += 12.5) {
		double level = level_at(loudest, hz);
		weighted += hz * level;
		total += level;
	}
	TEST_ASSERT(total > 0);
	return weighted / total;
}

static void test_close_vowels_reach_the_edge_of_speakers_range(void)
{
	// The middle half of 85 speakers' first formants starts at 350 to 400 Hz for у, at about 290 for ү and үү and
	// at 280 for ий. The voice's were at 344, 277, 264 and 270 Hz, as its narrator's are: under that edge. At the
	// speakers' medians (440, 335, 350, 325 Hz) a recognizer took ү for ө and у for о, so they go to the edge only.
	double u = weight_under_700_hz("ус");
	double y = weight_under_700_hz("үс");
	double y_long = weight_under_700_hz("үүл");
	double i_long = weight_under_700_hz("ийм");
	double a = weight_under_700_hz("ас");
	printf("weight under 700 Hz: ус %.0f, үс %.0f, үүл %.0f, ийм %.0f, ас %.0f Hz\n", u, y, y_long, i_long, a);
	TEST_ASSERT(u > 325 && u < 340);
	TEST_ASSERT(y > 275 && y < 287);
	TEST_ASSERT(y_long > 270 && y_long < 292);
	TEST_ASSERT(i_long > 265 && i_long < 281);
	// and still close vowels: an open one has its weight 100 Hz higher
	TEST_ASSERT(u < a - 100);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	TEST_ASSERT(synth_capture_initialize() == SAMPLE_RATE);
	TEST_ASSERT(espeak_SetVoiceByName("mn") == EE_OK);

	test_close_vowels_reach_the_edge_of_speakers_range();

	synth_capture_free(&capture);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
	return EXIT_SUCCESS;
}
