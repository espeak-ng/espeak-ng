/*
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

// The length of the audio buffer must not change the speech (#752, #1554): with a long
// buffer WavegenFill() reached commands which Generate() had not completed yet.

#include "config.h"
#include "test_assert.h"

#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>

#include "phoneme.h"
#include "voice.h"
#include "synthesize.h"

typedef struct {
	short *wav;
	int n_wav;
	int n_events;
	int event_samples[1000];
} SPEECH;

static SPEECH *speech;

static int collect(short *wav, int numsamples, espeak_EVENT *events)
{
	if (wav == NULL)
		return 0;

	speech->wav = realloc(speech->wav, (speech->n_wav + numsamples + 1) * sizeof(short));
	TEST_ASSERT(speech->wav != NULL);
	memcpy(&speech->wav[speech->n_wav], wav, numsamples * sizeof(short));
	speech->n_wav += numsamples;

	for (; events->type != espeakEVENT_LIST_TERMINATED; events++) {
		if (speech->n_events < 1000)
			speech->event_samples[speech->n_events++] = events->sample;
	}
	return 0;
}

static void speak(SPEECH *result, const char *lang, const char *text, int flags, int rate, int buffer_length)
{
	memset(result, 0, sizeof(*result));
	speech = result;

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, buffer_length, NULL, 0) == 22050);
	espeak_SetSynthCallback(collect);
	espeak_ng_SetRandSeed(1);
	TEST_ASSERT(espeak_SetVoiceByName(lang) == EE_OK);
	TEST_ASSERT(espeak_SetParameter(espeakRATE, rate, 0) == EE_OK);

	// these depend on counters which run on from one text to the next
	voice->flutter = 0;
	voice->roughness = 0;
	TEST_ASSERT(DoVoiceChange(voice) == ENS_OK);

	TEST_ASSERT(espeak_Synth(text, strlen(text) + 1, 0, POS_CHARACTER, 0, espeakCHARS_UTF8 | flags, NULL, NULL) == EE_OK);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(result->n_wav > 0);
}

static void test_buffer_lengths(const char *lang, const char *text, int flags, int rate)
{
	static const int buffer_lengths[] = { 300, 1000, 3000, 10000 };
	SPEECH expected, actual;

	speak(&expected, lang, text, flags, rate, 60);
	for (int i = 0; i < 4; i++) {
		speak(&actual, lang, text, flags, rate, buffer_lengths[i]);
		TEST_ASSERT(actual.n_wav == expected.n_wav);
		TEST_ASSERT(memcmp(actual.wav, expected.wav, expected.n_wav * sizeof(short)) == 0);
		TEST_ASSERT(actual.n_events == expected.n_events);
		TEST_ASSERT(memcmp(actual.event_samples, expected.event_samples, expected.n_events * sizeof(int)) == 0);
		free(actual.wav);
	}
	free(expected.wav);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	// a pop at the "b" of "backup" with 3000 ms (#752)
	test_buffer_lengths("en", "/tank/home/tyler/misc/homes-backup", 0, 390);

	// one mark for each word, as speech-dispatcher sends it (#1554)
	test_buffer_lengths("en", "<speak><mark name=\"0:4\"/>read <mark name=\"5:10\"/>bytes <mark name=\"11:15\"/>from "
	                    "<mark name=\"16:21\"/>their <mark name=\"22:27\"/>input <mark name=\"28:31\"/>and "
	                    "<mark name=\"32:37\"/>write <mark name=\"38:41\"/>the <mark name=\"42:47\"/>bytes</speak>",
	                    espeakSSML, 449);

	// voiced without a break and without a vowel: the open commands fill the whole queue
	char text[30*6+1] = "";
	for (int i = 0; i < 30; i++)
		strcat(text, "звж");
	test_buffer_lengths("be", text, 0, 175);

	return 0;
}
