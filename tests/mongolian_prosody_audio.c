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
// it is silent inside an utterance, how far its pitch moves, whether its last
// syllable ends high or low, and how long a short word sounds. Nothing here
// reads the phonemes the translator chose.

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
	PITCH_WINDOW = 3 * SAMPLE_RATE / LOWEST_PITCH_HZ,
	// the pitch contour is read every 10 ms
	PITCH_STEP = SAMPLE_RATE / 100
};

// A stretch is voiced when it is this much like itself one period later.
static const double VOICED_LIKENESS = 0.9;

// A voiced consonant whose pitch moves a semitone in a period is this much like itself, noise less.
static const double MOVING_PITCH_LIKENESS = 0.6;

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

// Where the captured utterance sounds: from its first sample that is not silent to the one after its last.
static void sounding_span(size_t *first, size_t *last)
{
	*first = 0;
	*last = capture.count;
	while (*first < *last && is_silent(capture.samples[*first]))
		(*first)++;
	while (*last > *first && is_silent(capture.samples[*last - 1]))
		(*last)--;
}

// From the first sound of the utterance to its last, in seconds.
static double sounding_seconds(const char *text)
{
	speak(text);

	size_t first;
	size_t last;
	sounding_span(&first, &last);
	return (double)(last - first) / SAMPLE_RATE;
}

// The longest silence that has sound before and after it, in seconds.
static double longest_inner_silence(const char *text)
{
	speak(text);

	size_t first;
	size_t last;
	sounding_span(&first, &last);

	size_t longest = 0;
	size_t run = 0;
	for (size_t i = first; i < last; i++) {
		run = is_silent(capture.samples[i]) ? run + 1 : 0;
		if (run > longest)
			longest = run;
	}
	return (double)longest / SAMPLE_RATE;
}

static int peak_level(void)
{
	int peak = 0;
	for (size_t i = 0; i < capture.count; i++) {
		if (abs(capture.samples[i]) > peak)
			peak = abs(capture.samples[i]);
	}
	return peak;
}

// Whether PITCH_WINDOW samples reach a tenth of the utterance's peak: a quieter stretch has no pitch to read.
static bool sounds(const short *window, int peak)
{
	for (int i = 0; i < PITCH_WINDOW; i++) {
		if (abs(window[i]) >= peak / 10)
			return true;
	}
	return false;
}

// The pitch of PITCH_WINDOW samples in Hz: the lag at which the stretch is most like itself.
// `likeness` is 1 for a stretch that repeats exactly.
static double pitch_of(const short *window, double *likeness)
{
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
		double this_likeness = product / sqrt(energy_a * energy_b + 1);
		if (this_likeness > best_likeness) {
			best_likeness = this_likeness;
			best_lag = lag;
		}
	}
	TEST_ASSERT(best_lag > 0);
	*likeness = best_likeness;
	return (double)SAMPLE_RATE / best_lag;
}

// The pitch of the last PITCH_WINDOW samples before the final silence, in Hz.
static double final_pitch(const char *text)
{
	speak(text);

	// the last 10 ms that reach a tenth of the utterance's peak: the end of the last vowel
	int peak = peak_level();
	size_t end = capture.count;
	while (end > (size_t)PITCH_WINDOW && abs(capture.samples[end - 1]) < peak / 10)
		end--;
	TEST_ASSERT(end > (size_t)PITCH_WINDOW);

	double likeness;
	return pitch_of(&capture.samples[end - PITCH_WINDOW], &likeness);
}

static int compare_doubles(const void *a, const void *b)
{
	double difference = *(const double *)a - *(const double *)b;
	return (difference > 0) - (difference < 0);
}

// How far the pitch moves in an utterance: from the 5th to the 95th percentile of
// its voiced stretches, in semitones.
static double pitch_range_semitones(const char *text)
{
	speak(text);

	int peak = peak_level();
	size_t capacity = capture.count / PITCH_STEP + 1;
	double *pitches = malloc(capacity * sizeof(double));
	TEST_ASSERT(pitches != NULL);

	size_t voiced = 0;
	for (size_t start = 0; start + PITCH_WINDOW <= capture.count; start += PITCH_STEP) {
		const short *window = &capture.samples[start];
		if (!sounds(window, peak))
			continue;

		double likeness;
		double pitch = pitch_of(window, &likeness);
		if (likeness >= VOICED_LIKENESS)
			pitches[voiced++] = pitch;
	}
	TEST_ASSERT(voiced >= 20);

	qsort(pitches, voiced, sizeof(double), compare_doubles);
	double low = pitches[voiced / 20];
	double high = pitches[voiced - 1 - voiced / 20];
	free(pitches);
	return 12 * log2(high / low);
}

// The deepest fall of the pitch from one voiced stretch to the next one that follows within 80 ms, in semitones:
// a tune falls a few semitones in a syllable, only a break in the pitch falls further in so short a time.
// For utterances of vowels and voiced consonants: a consonant whose pitch moves is less like itself than a vowel.
static double steepest_pitch_fall(const char *text)
{
	speak(text);

	const size_t reach = 8 * PITCH_STEP;
	int peak = peak_level();
	double steepest = 0;
	double previous_pitch = 0;
	size_t previous_start = 0;
	for (size_t start = 0; start + PITCH_WINDOW <= capture.count; start += PITCH_STEP) {
		const short *window = &capture.samples[start];
		if (!sounds(window, peak))
			continue;
		double likeness;
		double pitch = pitch_of(window, &likeness);
		if (likeness < MOVING_PITCH_LIKENESS)
			continue;
		if (previous_pitch > 0 && start - previous_start <= reach) {
			double fall = 12 * log2(previous_pitch / pitch);
			if (fall > steepest)
				steepest = fall;
		}
		previous_pitch = pitch;
		previous_start = start;
	}
	return steepest;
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

static void test_pitch_of_a_statement_moves_as_far_as_a_speakers(void)
{
	// 85 speakers reading 1219 sentences move 8.0 semitones in a sentence (quartiles 6.3 and 10.0);
	// with a rise of 6 semitones into every word's second syllable the voice moved 13.4, which a listener
	// heard as waving
	double range = pitch_range_semitones("Өнөөдөр цаг агаар сайхан байна.");
	printf("pitch range of a statement %.1f semitones\n", range);

	TEST_ASSERT(range < 10.0);
}

static void test_front_word_is_a_little_higher_than_a_back_word(void)
{
	// Speakers say a word with э ө ү 0.5 to 0.7 semitones higher than one with а о у (the first and the second
	// vowel of 7700 words of 85 speakers); the voice said it 2 to 2.5 higher
	double front = final_pitch("дээ.");
	double back = final_pitch("даа.");
	double raise = 12 * log2(front / back);
	printf("final pitch: front word %.0f Hz, back word %.0f Hz, %.1f semitones higher\n", front, back, raise);

	TEST_ASSERT(raise > 0.2);
	TEST_ASSERT(raise < 1.0);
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

static void test_short_final_vowel_is_shorter_than_the_long_one(void)
{
	// би чи end in the short и, the same syllables with ий in the long one.
	// Speakers hold the и of би 100 ms (98 tokens of 43 speakers) and that of чи 80 ms (24 of 19).
	double bi = sounding_seconds("би");
	double bii = sounding_seconds("бий");
	double chi = sounding_seconds("чи");
	double chii = sounding_seconds("чий");
	printf("би %.3f s, бий %.3f s, чи %.3f s, чий %.3f s\n", bi, bii, chi, chii);

	TEST_ASSERT(bi < bii);
	TEST_ASSERT(chi < chii);
}

static void test_final_e_of_a_one_syllable_word_is_held(void)
{
	// Speakers hold the э of вэ бэ as long as the а of та ба: 110 and 170 ms (23 tokens of 18 speakers, 8 of 7)
	// against 110 and 140 ms. The same syllables with а measure it here.
	double be = sounding_seconds("бэ");
	double ba = sounding_seconds("ба");
	double we = sounding_seconds("вэ");
	double wa = sounding_seconds("ва");
	printf("бэ %.3f s, ба %.3f s, вэ %.3f s, ва %.3f s\n", be, ba, we, wa);

	TEST_ASSERT(be > 0.97 * ba);
	TEST_ASSERT(we > 0.97 * wa);
}

static void test_final_long_vowel_is_held_only_before_a_pause(void)
{
	// Inside a phrase speakers' word-final аа өө last 70 to 90 ms, no longer than before a consonant inside a word;
	// only before a pause are they held (140 ms and more). The same two words in both orders measure it: with the
	// long vowel last the utterance is longer by that hold.
	double aa_inside = sounding_seconds("ахаа мал");
	double aa_last = sounding_seconds("мал ахаа");
	double oe_inside = sounding_seconds("өөрөө ир");
	double oe_last = sounding_seconds("ир өөрөө");
	printf("ахаа мал %.3f s, мал ахаа %.3f s, өөрөө ир %.3f s, ир өөрөө %.3f s\n", aa_inside, aa_last, oe_inside, oe_last);

	TEST_ASSERT(aa_last - aa_inside > 0.15);
	TEST_ASSERT(oe_last - oe_inside > 0.15);
}

static void test_long_e_and_initial_s_are_no_longer_than_speakers(void)
{
	// Before a consonant 85 speakers' ээ lasts up to 115-120 ms and э 50-60: ээ adds 50 to 70 ms to the word.
	// Their word-initial с lasts up to 145-155 ms; the з of the same word, a short affricate, measures it here.
	double teer = sounding_seconds("тээр");
	double ter = sounding_seconds("тэр");
	double sar = sounding_seconds("сар");
	double zar = sounding_seconds("зар");
	printf("тээр %.3f s, тэр %.3f s, сар %.3f s, зар %.3f s\n", teer, ter, sar, zar);

	TEST_ASSERT(teer - ter > 0.05);
	TEST_ASSERT(teer - ter < 0.08);
	TEST_ASSERT(sar - zar < 0.04);
}

static void test_pitch_runs_on_from_word_to_word(void)
{
	// Speakers' м н л в р й that starts a word after a vowel is as high as the vowel it leads into (0.0 semitones,
	// quartiles -1.2 and +0.8; 2505 tokens of 85 speakers). The voice's fell 4 to 10 semitones under the previous
	// word's end and rose again, in every word, because the 1 ms word boundary counted as a pause
	double before_j = steepest_pitch_fall("Энэ юу вэ?");
	double before_n = steepest_pitch_fall("Манай найз ирнэ.");
	printf("steepest fall of the pitch within 80 ms: Энэ юу вэ %.1f semitones, Манай найз ирнэ %.1f\n", before_j, before_n);

	TEST_ASSERT(before_j < 4);
	TEST_ASSERT(before_n < 4);
}

static void test_pitch_does_not_dip_between_a_sonorant_and_its_glide(void)
{
	// Speakers' pitch from м н л р through й into the vowel has no dip (0.1 semitones over the lower end; 112
	// tokens of 85 speakers). The voice's sonorant fell to 4 semitones under the vowel, 7 under the word before.
	double in_lj = steepest_pitch_fall("Манай лянхуа.");
	double in_nj = steepest_pitch_fall("Манай няалдав.");
	printf("steepest fall of the pitch within 80 ms: Манай лянхуа %.1f semitones, Манай няалдав %.1f\n", in_lj, in_nj);

	TEST_ASSERT(in_lj < 4);
	TEST_ASSERT(in_nj < 4);
}

static void test_pause_after_a_topic_particle_in_a_long_stretch(void)
{
	// readers stop 0.2 s or more after the topic particles нь and бол 4 times in 10 when the particle is the fourth
	// word or later since the last mark and three words or more follow before the next (743 cases), seldom otherwise
	double after_n = longest_inner_silence("Манай сургуулийн шинэ багш нь өнөөдөр хичээлээ эрт эхэлсэн.");
	double after_bol = longest_inner_silence("Монгол улсын нийслэл хот бол хамгийн хүйтэн нийслэл юм.");
	double early = longest_inner_silence("Шинэ багш нь өнөөдөр хичээлээ эрт эхэлсэн.");
	double late = longest_inner_silence("Манай сургуулийн шинэ багш нь эрт ирсэн.");
	printf("silence after нь in a long stretch %.3f s, after бол %.3f s, after нь as third word %.3f s, two words before the end %.3f s\n",
	       after_n, after_bol, early, late);

	TEST_ASSERT(after_n >= PHRASE_PAUSE_SECONDS);
	TEST_ASSERT(after_bol >= PHRASE_PAUSE_SECONDS);
	TEST_ASSERT(early < PHRASE_PAUSE_SECONDS);
	TEST_ASSERT(late < PHRASE_PAUSE_SECONDS);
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
	test_pause_after_a_topic_particle_in_a_long_stretch();
	test_front_word_is_a_little_higher_than_a_back_word();
	test_pitch_of_a_statement_moves_as_far_as_a_speakers();
	test_question_particle_ends_high();
	test_content_question_ends_low();
	test_short_final_vowel_is_shorter_than_the_long_one();
	test_final_e_of_a_one_syllable_word_is_held();
	test_final_long_vowel_is_held_only_before_a_pause();
	test_long_e_and_initial_s_are_no_longer_than_speakers();
	test_pitch_runs_on_from_word_to_word();
	test_pitch_does_not_dip_between_a_sonorant_and_its_glide();

	synth_capture_free(&capture);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
	return EXIT_SUCCESS;
}
