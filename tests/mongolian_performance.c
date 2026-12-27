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

// The mn voice must stay far faster than real time: the real-time factor is
// the CPU time a sentence takes divided by the duration of its audio, and 95 %
// of the sentences have to be at or below 0.25.

#include "config.h"
#include "test_assert.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <time.h>

#include <espeak-ng/espeak_ng.h>

#include "mongolian_sentences.h"
#include "synth_capture.h"

enum {
	ROUNDS = 20,
	MEASUREMENTS = ROUNDS * MONGOLIAN_SENTENCE_COUNT,
	RAND_SEED = 1
};

static const double MAX_REAL_TIME_FACTOR = 0.25;

// CPU time rather than elapsed time: other work on the machine must not count.
// Synthesis is synchronous, so all of it runs in this process.
static double cpu_seconds(void)
{
	struct timespec now;
	TEST_ASSERT(clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &now) == 0);
	return now.tv_sec + now.tv_nsec / 1e9;
}

static long peak_resident_kilobytes(void)
{
	struct rusage usage;
	TEST_ASSERT(getrusage(RUSAGE_SELF, &usage) == 0);
#ifdef __APPLE__
	return usage.ru_maxrss / 1024; // bytes there, kilobytes elsewhere
#else
	return usage.ru_maxrss;
#endif
}

static int compare_factors(const void *one, const void *other)
{
	double difference = *(const double *)one - *(const double *)other;
	return (difference > 0) - (difference < 0);
}

// Nearest rank: the smallest value with at least `percent` of all values at or below it.
static double percentile(const double *sorted, size_t count, size_t percent)
{
	size_t rank = (count * percent + 99) / 100;
	return sorted[rank > 0 ? rank - 1 : 0];
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	static double factors[MEASUREMENTS];
	struct synth_capture capture = { 0 };
	double total_audio_seconds = 0;
	double total_cpu_seconds = 0;

	TEST_ASSERT(synth_capture_initialize() == 22050);
	TEST_ASSERT(espeak_SetVoiceByName("mn") == EE_OK);

	for (size_t i = 0; i < MEASUREMENTS; i++) {
		const char *text = mongolian_sentences[i % MONGOLIAN_SENTENCE_COUNT];

		TEST_ASSERT(espeak_ng_SetRandSeed(RAND_SEED) == ENS_OK);
		double start = cpu_seconds();
		TEST_ASSERT(synth_capture_speak(&capture, text, espeakCHARS_UTF8) == SYNTH_CAPTURE_COMPLETE);
		double cpu = cpu_seconds() - start;

		TEST_ASSERT(capture.count > 0);
		double audio = (double)capture.count / capture.sample_rate;
		factors[i] = cpu / audio;
		total_audio_seconds += audio;
		total_cpu_seconds += cpu;
	}

	synth_capture_free(&capture);
	TEST_ASSERT(espeak_Terminate() == EE_OK);

	qsort(factors, MEASUREMENTS, sizeof(factors[0]), compare_factors);
	double p95 = percentile(factors, MEASUREMENTS, 95);

	printf("%d sentences, %.1f s of audio in %.3f s of CPU time\n", MEASUREMENTS, total_audio_seconds, total_cpu_seconds);
	printf("real-time factor: min %.5f, median %.5f, p95 %.5f, max %.5f\n",
	       factors[0], percentile(factors, MEASUREMENTS, 50), p95, factors[MEASUREMENTS - 1]);
	printf("peak resident memory: %ld kB\n", peak_resident_kilobytes());

	TEST_ASSERT(p95 <= MAX_REAL_TIME_FACTOR);
	return EXIT_SUCCESS;
}
