/*
 * Copyright (C) 2017 Reece H. Dunn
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

#include "config.h"
#include "test_assert.h"

#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>
#include <espeak-ng/encoding.h>

#include "speech.h"
#include "phoneme.h"
#include "voice.h"
#include "synthesize.h"
#include "translate.h"
#include "wavegen.h"

// region espeak_Initialize

static void
test_espeak_terminate_without_initialize()
{
	printf("testing espeak_Terminate without espeak_Initialize\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_initialize()
{
	printf("testing espeak_Initialize\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_PLAYBACK, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

// endregion
// region espeak_Synth

static void
test_espeak_synth()
{
	printf("testing espeak_Synth\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_synth_no_voices(const char *path)
{
	printf("testing espeak_Synth in path with no voices\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, path, espeakINITIALIZE_DONT_EXIT) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	int res = espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL);
#if USE_ASYNC
	TEST_ASSERT(res == EE_OK);
#else
	TEST_ASSERT(res == EE_NOT_FOUND);
#endif
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

// endregion
// region espeak_ng_Synthesize

static void
test_espeak_ng_synthesize()
{
	printf("testing espeak_ng_Synthesize\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_ng_Synthesize(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == ENS_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_ng_synthesize_no_voices(const char *path)
{
	printf("testing espeak_ng_Synthesize in path with no voices\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, path, espeakINITIALIZE_DONT_EXIT) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	int res = espeak_ng_Synthesize(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL);
#if USE_ASYNC
	TEST_ASSERT(res == EE_OK);
#else
	TEST_ASSERT(res == ENS_VOICE_NOT_FOUND);
#endif
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_ng_Synchronize() == ENS_OK);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

// endregion
// region espeak_SetVoiceByName

static void
test_espeak_set_voice_by_name_null_voice()
{
	printf("testing espeak_SetVoiceByName(NULL)\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_SetVoiceByName("") == EE_NOT_FOUND);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_name_blank_voice()
{
	printf("testing espeak_SetVoiceByName(\"\")\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_SetVoiceByName("") == EE_NOT_FOUND);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_name_valid_voice()
{
	printf("testing espeak_SetVoiceByName(\"de\")\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_SetVoiceByName("de") == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "de") == 0);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "de") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "de") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_name_repeatedly_before_synthesis()
{
	printf("testing espeak_SetVoiceByName(\"en\") repeatedly before synthesis\n");

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);

	// Voice changes are only consumed by synthesis. Until then they must not pile up
	// in the wave command queue, or the queued voice copies leak.
	for (int i = 0; i < 4 * N_WCMDQ; ++i)
		TEST_ASSERT(espeak_SetVoiceByName("en") == EE_OK);
	TEST_ASSERT(WcmdqUsed() <= 2);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
	TEST_ASSERT(espeak_Synchronize() == EE_OK);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(WcmdqUsed() == 0);
}

static void
test_espeak_set_voice_by_name_invalid_voice()
{
	printf("testing espeak_SetVoiceByName(\"zzz\")\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_SetVoiceByName("zzz") == EE_NOT_FOUND);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_name_language_variant_intonation_parameter()
{
	printf("testing espeak_SetVoiceByName(\"!v/Annie\") (language variant; intonation)\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_SetVoiceByName("!v/Annie") == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

// endregion
// region espeak_SetVoiceByProperties

static void
test_espeak_set_voice_by_properties_empty()
{
	printf("testing espeak_SetVoiceByProperties: (none)\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	espeak_VOICE properties;
	memset(&properties, 0, sizeof(properties));

	TEST_ASSERT(espeak_SetVoiceByProperties(&properties) == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_properties_blank_language()
{
	printf("testing espeak_SetVoiceByProperties: languages=\"\"\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	espeak_VOICE properties;
	memset(&properties, 0, sizeof(properties));
	properties.languages = "";

	TEST_ASSERT(espeak_SetVoiceByProperties(&properties) == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_properties_with_valid_language()
{
	printf("testing espeak_SetVoiceByProperties: languages=\"mk\" (valid)\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	espeak_VOICE properties;
	memset(&properties, 0, sizeof(properties));
	properties.languages = "mk";

	TEST_ASSERT(espeak_SetVoiceByProperties(&properties) == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "mk") == 0);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "mk") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "mk") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static void
test_espeak_set_voice_by_properties_with_invalid_language()
{
	printf("testing espeak_SetVoiceByProperties: languages=\"zzz\" (invalid)\n");

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_RETRIEVAL, 0, NULL, 0) == 22050);
	TEST_ASSERT(event_list != NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	espeak_VOICE properties;
	memset(&properties, 0, sizeof(properties));
	properties.languages = "zzz";

	TEST_ASSERT(espeak_SetVoiceByProperties(&properties) == EE_NOT_FOUND);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	const char *test = "One two three.";
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == EE_OK);
#if !USE_ASYNC
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);
#endif

	TEST_ASSERT(espeak_Synchronize() == EE_OK);
	TEST_ASSERT(translator != NULL);
	TEST_ASSERT(strcmp(translator->dictionary_name, "en") == 0);
	TEST_ASSERT(p_decoder != NULL);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

static int
_test_espeak_ng_phoneme_events_cb(short *samples, int num_samples, espeak_EVENT *events) {
	char *out = events->user_data;
	size_t offset;
	(void) samples;
	(void) num_samples;
	for (espeak_EVENT *e = events; e->type != 0; e++) {
		if (e->type == espeakEVENT_PHONEME) {
			if (out[0] == 0) offset = 0;
			else {
				offset = strlen(out);
				out[offset++] = ' ';
			}
			strncpy(out + offset, e->id.string, sizeof(e->id.string));
		}
	}
	return 0;
}

static void
test_espeak_ng_phoneme_events(int enabled, int ipa) {
	printf("testing espeak_ng_SetPhonemeEvents(enabled=%d, ipa=%d)\n", enabled, ipa);

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	espeak_ng_InitializePath(NULL);
	espeak_ng_ERROR_CONTEXT context = NULL;
	TEST_ASSERT(espeak_ng_Initialize(&context) == ENS_OK);
	TEST_ASSERT(espeak_ng_InitializeOutput(0, 0, NULL) == ENS_OK);
	espeak_SetSynthCallback(_test_espeak_ng_phoneme_events_cb);
	TEST_ASSERT(espeak_ng_SetPhonemeEvents(enabled, ipa) == ENS_OK);

	char phoneme_events[256];
	memset(phoneme_events, 0, sizeof(phoneme_events));
	const char *test = "test";

	TEST_ASSERT(espeak_ng_Synthesize(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, phoneme_events) == ENS_OK);
	TEST_ASSERT(espeak_ng_Synchronize() == ENS_OK);
	if (enabled) {
		if (ipa) {
			TEST_ASSERT(strncmp(phoneme_events, "t ˈɛ s t  ", sizeof(phoneme_events)) == 0);
		} else {
			TEST_ASSERT(strncmp(phoneme_events, "t 'E s t _: _", sizeof(phoneme_events)) == 0);
		}
	} else {
		TEST_ASSERT(phoneme_events[0] == 0);
	}

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

// endregion

// region word event positions

static long _test_word_event_frames;
static int _test_word_event_out_of_range;

static int
_test_word_event_positions_cb(short *samples, int num_samples, espeak_EVENT *events) {
	if (samples == NULL)
		return 0;

	for (espeak_EVENT *e = events; e->type != espeakEVENT_LIST_TERMINATED; e++) {
		if (e->type != espeakEVENT_WORD)
			continue;
		// A word must lie within the audio its own buffer produced.
		if ((e->sample < _test_word_event_frames) ||
		    (e->sample > _test_word_event_frames + num_samples))
			_test_word_event_out_of_range++;
	}

	if (num_samples > 0)
		_test_word_event_frames += num_samples;
	return 0;
}

static void
test_word_event_positions(int rate) {
	printf("testing word event positions at rate=%d\n", rate);

	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);

	espeak_ng_InitializePath(NULL);
	espeak_ng_ERROR_CONTEXT context = NULL;
	TEST_ASSERT(espeak_ng_Initialize(&context) == ENS_OK);
	TEST_ASSERT(espeak_ng_InitializeOutput(0, 0, NULL) == ENS_OK);
	espeak_SetSynthCallback(_test_word_event_positions_cb);
	TEST_ASSERT(espeak_ng_SetParameter(espeakRATE, rate, 0) == ENS_OK);

	_test_word_event_frames = 0;
	_test_word_event_out_of_range = 0;

	const char *test = "The quick brown fox jumps over the lazy dog.";
	TEST_ASSERT(espeak_ng_Synthesize(test, strlen(test)+1, 0, POS_CHARACTER, 0, espeakCHARS_AUTO, NULL, NULL) == ENS_OK);
	TEST_ASSERT(espeak_ng_Synchronize() == ENS_OK);

	// Above espeakRATE_MAXIMUM libsonic compresses each buffer after the events
	// have been recorded against the uncompressed audio, so without rescaling
	// the positions run past the audio that was handed to this callback.
	TEST_ASSERT(_test_word_event_frames > 0);
	TEST_ASSERT(_test_word_event_out_of_range == 0);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
	TEST_ASSERT(event_list == NULL);
	TEST_ASSERT(translator == NULL);
	TEST_ASSERT(p_decoder == NULL);
}

// endregion

// region mark events

static int _test_mark_events_count;
static const char *_test_mark_events_name;

static int
_test_mark_events_cb(short *samples, int num_samples, espeak_EVENT *events) {
	(void) samples;
	(void) num_samples;
	for (espeak_EVENT *e = events; e->type != espeakEVENT_LIST_TERMINATED; e++) {
		if ((e->type != espeakEVENT_MARK) && (e->type != espeakEVENT_PLAY))
			continue;
		// Don't read the name here, it is only valid if it points into namedata.
		if (_test_mark_events_count++ == 0)
			_test_mark_events_name = e->id.name;
	}
	return 0;
}

static void
test_mark_events(const char *text, unsigned int flags, const char *expected)
{
	printf("testing mark events (%s)\n", expected ? expected : "none");

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) == 22050);
	TEST_ASSERT(espeak_SetVoiceByName("en") == EE_OK);
	espeak_SetSynthCallback(_test_mark_events_cb);

	_test_mark_events_count = 0;
	_test_mark_events_name = NULL;
	TEST_ASSERT(espeak_Synth(text, strlen(text)+1, 0, POS_CHARACTER, 0, flags, NULL, NULL) == EE_OK);

	// A \001<n>M or \001<n>U command in the text must not produce an event
	// whose name points outside namedata.
	if (expected == NULL) {
		TEST_ASSERT(_test_mark_events_count == 0);
	} else {
		TEST_ASSERT(_test_mark_events_count == 1);
		TEST_ASSERT(strcmp(_test_mark_events_name, expected) == 0);
	}

	TEST_ASSERT(espeak_Terminate() == EE_OK);
}

// endregion

static void
test_espeak_text_to_phonemes_16bit()
{
	printf("testing espeak_TextToPhonemes with 16-bit input\n");

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) == 22050);
	TEST_ASSERT(espeak_SetVoiceByName("en") == EE_OK);

	const void *input = "One two three";
	const char *phonemes = espeak_TextToPhonemes(&input, espeakCHARS_UTF8, 0);
	TEST_ASSERT(phonemes != NULL);
	TEST_ASSERT(phonemes[0] != 0);
	TEST_ASSERT(input == NULL);
	char *expected = strdup(phonemes);
	TEST_ASSERT(expected != NULL);

	const char text[] = "O\0n\0e\0 \0t\0w\0o\0 \0t\0h\0r\0e\0e\0\0";
	input = text;
	phonemes = espeak_TextToPhonemes(&input, espeakCHARS_16BIT, 0);
	TEST_ASSERT(phonemes != NULL);
	TEST_ASSERT(strcmp(phonemes, expected) == 0);
	TEST_ASSERT(input == NULL);

	free(expected);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
}

static void
test_espeak_set_parameter_punctuation_and_capitals()
{
	printf("testing espeak_SetParameter with espeakPUNCTUATION and espeakCAPITALS\n");

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) == 22050);

	TEST_ASSERT(espeak_SetParameter(espeakPUNCTUATION, espeakPUNCT_ALL, 0) == EE_OK);
	TEST_ASSERT(espeak_GetParameter(espeakPUNCTUATION, 1) == espeakPUNCT_ALL);
	TEST_ASSERT(espeak_SetParameter(espeakCAPITALS, 2, 0) == EE_OK);
	TEST_ASSERT(espeak_GetParameter(espeakCAPITALS, 1) == 2);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
}

static char *
number_options_phonemes(const char *voice, const char *text, int options)
{
	TEST_ASSERT(espeak_SetVoiceByName(voice) == EE_OK);
	TEST_ASSERT(espeak_SetNumberOptions(options) == EE_OK);
	const void *input = text;
	const char *phonemes = espeak_TextToPhonemes(&input, espeakCHARS_UTF8, 0);
	TEST_ASSERT(phonemes != NULL);
	char *result = strdup(phonemes);
	TEST_ASSERT(result != NULL);
	return result;
}

static int
count_phoneme_marker(const char *phonemes, const char *marker)
{
	int count = 0;
	size_t marker_length = strlen(marker);

	while ((phonemes = strstr(phonemes, marker)) != NULL) {
		count++;
		phonemes += marker_length;
	}
	return count;
}

static void
test_number_suffix_uses_voice(const char *number_phonemes, const char *voice_phonemes)
{
	const char *voice_suffix = strchr(voice_phonemes, ')');
	size_t number_length = strlen(number_phonemes);
	size_t suffix_length;

	/* TextToPhonemes may include a voice marker when the active phoneme table
	 * differs from the voice. The dotted number already contains its language
	 * switches, so compare only the standalone pronunciation itself.
	 */
	if (voice_suffix != NULL)
		voice_suffix++;
	else
		voice_suffix = voice_phonemes;
	suffix_length = strlen(voice_suffix);

	TEST_ASSERT(suffix_length > 0);
	TEST_ASSERT(number_length >= suffix_length);
	TEST_ASSERT(strcmp(number_phonemes + number_length - suffix_length, voice_suffix) == 0);
}

static void
test_number_uses_english(const char *number_phonemes, const char *english_phonemes)
{
	const char *marker = NULL;
	const char *p = number_phonemes;

	/* Use the last English table switch: preceding Latin text may itself
	 * temporarily use English before the numeric segment. */
	while ((p = strstr(p, "(en)")) != NULL) {
		marker = p;
		p += 4;
	}

	TEST_ASSERT(marker != NULL);
	marker += 4;
	while (*marker == ' ' || *marker == '\t')
		marker++;
	TEST_ASSERT(strncmp(marker, english_phonemes, strlen(english_phonemes)) == 0);
}

static void
test_time_separator_option_case(const char *text, int should_remove_colon)
{
	char *default_output = number_options_phonemes("fa", text, 0);
	char *time_output = number_options_phonemes("fa", text, espeakNUMBER_TIME_WITHOUT_COLON);

	if (should_remove_colon) {
		TEST_ASSERT(strcmp(default_output, time_output) != 0);
	} else {
		TEST_ASSERT(strcmp(default_output, time_output) == 0);
	}

	free(default_output);
	free(time_output);
}

static void
test_espeak_number_options()
{
	printf("testing configurable number-reading options\n");
	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) == 22050);

	TEST_ASSERT(espeak_SetNumberOptions(espeakNUMBER_OPTIONS_MASK) == EE_OK);
	TEST_ASSERT(espeak_SetNumberOptions(0x20) == EE_INTERNAL_ERROR);
	TEST_ASSERT(espeak_SetNumberOptions(0) == EE_OK);

	char *default_decimal = number_options_phonemes("fa", "1.55", 0);
	char *whole_decimal = number_options_phonemes("fa", "1.55", espeakNUMBER_DECIMAL_AS_NUMBER);
	TEST_ASSERT(strcmp(default_decimal, whole_decimal) != 0);

	/* Recognized clock formats: one/two digit hours, 24-hour time,
	 * optional AM/PM, optional seconds, and Persian digits. */
	test_time_separator_option_case("8:41", 1);
	test_time_separator_option_case("08:41", 1);
	test_time_separator_option_case("20:41", 1);
	test_time_separator_option_case("8:41 PM", 1);
	test_time_separator_option_case("12:34:56", 1);
	test_time_separator_option_case("۸:۴۱", 1);

	/* Network addresses, ports, identifiers, and invalid times keep their
	 * normal colon pronunciation even while the clock option is enabled. */
	test_time_separator_option_case("192.168.1.1:8080", 0);
	test_time_separator_option_case("example.com:443", 0);
	test_time_separator_option_case("192.168.1.1:53", 0);
	test_time_separator_option_case("192.168.1.1:08:41", 0);
	test_time_separator_option_case("2001:db8::8:41", 0);
	test_time_separator_option_case("25:61", 0);
	test_time_separator_option_case("13:00 PM", 0);

	/* The identifier option must pronounce the dot and keep the suffix. */
	char *dotted_identifier = number_options_phonemes("fa", "m4.ir", espeakNUMBER_PRESERVE_DOT);
	char *identifier_prefix = number_options_phonemes("fa", "m4", espeakNUMBER_PRESERVE_DOT);
	char *number_with_trailing_dot = number_options_phonemes("fa", "m4.", espeakNUMBER_PRESERVE_DOT);
	char *undotted_identifier = number_options_phonemes("fa", "m4ir", espeakNUMBER_PRESERVE_DOT);
	char *plain_ip = number_options_phonemes("fa", "192.168.1.1", 0);
	char *preserved_ip = number_options_phonemes("fa", "192.168.1.1", espeakNUMBER_PRESERVE_DOT);
	TEST_ASSERT(strcmp(dotted_identifier, identifier_prefix) != 0);
	TEST_ASSERT(strcmp(dotted_identifier, number_with_trailing_dot) != 0);
	TEST_ASSERT(strcmp(dotted_identifier, undotted_identifier) != 0);
	/* A multi-letter Latin suffix is translated as a whole English word,
	 * not spelled as individual letter names (for example, "com"). */
	char *dotted_com = number_options_phonemes("fa", "m4.com", espeakNUMBER_PRESERVE_DOT);
	char *native_english_com = number_options_phonemes("en", "com", 0);
	char *spelled_com = number_options_phonemes("fa", "m4.c.o.m", espeakNUMBER_PRESERVE_DOT);
	TEST_ASSERT(strstr(dotted_com, native_english_com) != NULL);
	TEST_ASSERT(strcmp(dotted_com, spelled_com) != 0);
	TEST_ASSERT(strcmp(dotted_com, identifier_prefix) != 0);

	/* Ordinary dotted numeric addresses must not be affected by this option. */
	TEST_ASSERT(strcmp(plain_ip, preserved_ip) == 0);

	char *english_number = number_options_phonemes("fa", "125", espeakNUMBER_ENGLISH);
	char *native_english_number = number_options_phonemes("en", "125", 0);
	// The Persian voice must switch to the English phoneme table for this
	// number, then switch back. TextToPhonemes exposes those table changes
	// as (en) and (fa) markers; compare the actual English pronunciation.
	const size_t native_english_length = strlen(native_english_number);
	TEST_ASSERT(strncmp(english_number, "(en)", 4) == 0);
	TEST_ASSERT(strlen(english_number) == native_english_length + 8);
	TEST_ASSERT(strncmp(english_number + 4, native_english_number, native_english_length) == 0);
	TEST_ASSERT(strcmp(english_number + 4 + native_english_length, "(fa)") == 0);

	/* Number words use English, while decimal and identifier dots keep the
	 * original Persian voice's pronunciation and phoneme table. */
	char *english_decimal = number_options_phonemes("fa", "12.5", espeakNUMBER_ENGLISH);
	char *english_dotted_identifier = number_options_phonemes("fa", "4.ir",
		espeakNUMBER_ENGLISH | espeakNUMBER_PRESERVE_DOT);
	char *native_english_25 = number_options_phonemes("en", "25", 0);
	char *english_letter_number = number_options_phonemes("fa", "A.25",
		espeakNUMBER_ENGLISH);
	char *english_word_number = number_options_phonemes("fa", "سلام.25",
		espeakNUMBER_ENGLISH);
	char *english_latin_word_number = number_options_phonemes("fa", "word.25",
		espeakNUMBER_ENGLISH);
	char *auto_letter_number = number_options_phonemes("fa", "A.25",
		espeakNUMBER_AUTO_DETECT);
	char *auto_word_number = number_options_phonemes("fa", "سلام.25",
		espeakNUMBER_AUTO_DETECT);
	char *english_letter_number_2 = number_options_phonemes("fa", "B.123",
		espeakNUMBER_ENGLISH);
	char *english_long_word_number = number_options_phonemes("fa", "longword.67",
		espeakNUMBER_ENGLISH);
	char *english_persian_word_number = number_options_phonemes("fa", "کلمه.89",
		espeakNUMBER_ENGLISH);
	char *auto_letter_number_2 = number_options_phonemes("fa", "B.123",
		espeakNUMBER_AUTO_DETECT);
	char *auto_long_word_number = number_options_phonemes("fa", "longword.67",
		espeakNUMBER_AUTO_DETECT);
	char *auto_persian_word_number = number_options_phonemes("fa", "کلمه.89",
		espeakNUMBER_AUTO_DETECT);
	char *native_english_123 = number_options_phonemes("en", "123", 0);
	char *native_english_67 = number_options_phonemes("en", "67", 0);
	char *native_english_89 = number_options_phonemes("en", "89", 0);
	char *english_dotted_com = number_options_phonemes("fa", "12.com",
		espeakNUMBER_ENGLISH | espeakNUMBER_PRESERVE_DOT);
	char *english_dotted_org = number_options_phonemes("fa", "123.org",
		espeakNUMBER_ENGLISH | espeakNUMBER_PRESERVE_DOT);
	char *english_dotted_long = number_options_phonemes("fa", "12345.org",
		espeakNUMBER_ENGLISH | espeakNUMBER_PRESERVE_DOT);
	char *voice_ir = number_options_phonemes("fa", "ir", 0);
	char *voice_com = number_options_phonemes("fa", "com", 0);
	char *voice_org = number_options_phonemes("fa", "org", 0);
	char *voice_iran = number_options_phonemes("fa", "ایران", 0);
	char *english_dotted_persian = number_options_phonemes("fa", "4.ایران",
		espeakNUMBER_ENGLISH | espeakNUMBER_PRESERVE_DOT);
	char *auto_dotted_persian = number_options_phonemes("fa", "4.ایران",
		espeakNUMBER_AUTO_DETECT | espeakNUMBER_PRESERVE_DOT);
	char *auto_dotted_identifier = number_options_phonemes("fa", "4.ir",
		espeakNUMBER_AUTO_DETECT | espeakNUMBER_PRESERVE_DOT);
	char *jbo_suffix = number_options_phonemes("jbo", "na", 0);
	char *english_dotted_jbo = number_options_phonemes("jbo", "4.na",
		espeakNUMBER_ENGLISH | espeakNUMBER_PRESERVE_DOT);
	TEST_ASSERT(strncmp(english_decimal, "(en)", 4) == 0);
	TEST_ASSERT(count_phoneme_marker(english_decimal, "(fa)") >= 2);
	TEST_ASSERT(count_phoneme_marker(english_decimal, "(en)") >= 2);
	TEST_ASSERT(strncmp(english_dotted_identifier, "(en)", 4) == 0);
	/* Letter/word.number must send only the numeric token through the
	 * configured number language, in both English and auto-detect modes. */
	test_number_uses_english(english_letter_number, native_english_25);
	test_number_uses_english(english_word_number, native_english_25);
	test_number_uses_english(english_latin_word_number, native_english_25);
	test_number_uses_english(auto_letter_number, native_english_25);
	test_number_uses_english(auto_word_number, native_english_25);
	test_number_uses_english(english_letter_number_2, native_english_123);
	test_number_uses_english(english_long_word_number, native_english_67);
	test_number_uses_english(english_persian_word_number, native_english_89);
	test_number_uses_english(auto_letter_number_2, native_english_123);
	test_number_uses_english(auto_long_word_number, native_english_67);
	test_number_uses_english(auto_persian_word_number, native_english_89);
	/* The suffix must match normal translation by the original voice. */
	test_number_suffix_uses_voice(english_dotted_identifier, voice_ir);
	test_number_suffix_uses_voice(english_dotted_com, voice_com);
	test_number_suffix_uses_voice(english_dotted_org, voice_org);
	test_number_suffix_uses_voice(english_dotted_long, voice_org);
	TEST_ASSERT(strncmp(auto_dotted_identifier, "(en)", 4) == 0);
	test_number_suffix_uses_voice(auto_dotted_identifier, voice_ir);
	/* Unicode suffixes keep both the original-voice dot and word. */
	TEST_ASSERT(strncmp(english_dotted_persian, "(en)", 4) == 0);
	TEST_ASSERT(strstr(english_dotted_persian, "noq1te:") != NULL);
	test_number_suffix_uses_voice(english_dotted_persian, voice_iran);
	TEST_ASSERT(strncmp(auto_dotted_persian, "(en)", 4) == 0);
	TEST_ASSERT(strstr(auto_dotted_persian, "noq1te:") != NULL);
	test_number_suffix_uses_voice(auto_dotted_persian, voice_iran);
	/* A voice that treats periods as word-internal must still split number.word. */
	TEST_ASSERT(strncmp(english_dotted_jbo, "(en)", 4) == 0);
	test_number_suffix_uses_voice(english_dotted_jbo, jbo_suffix);

	/* Auto detect follows the Unicode digit script, not the current voice. */
	char *auto_latin = number_options_phonemes("fa", "125", espeakNUMBER_AUTO_DETECT);
	char *auto_persian = number_options_phonemes("fa", "۱۲۵", espeakNUMBER_AUTO_DETECT);
	char *voice_persian = number_options_phonemes("fa", "۱۲۵", 0);
	char *auto_arabic = number_options_phonemes("fa", "١٢٥", espeakNUMBER_AUTO_DETECT);
	char *native_arabic = number_options_phonemes("ar", "125", 0);
	char *auto_fullwidth = number_options_phonemes("fa", "１２５", espeakNUMBER_AUTO_DETECT);
	char *auto_mixed = number_options_phonemes("fa", "1۲5", espeakNUMBER_AUTO_DETECT);
	char *voice_mixed = number_options_phonemes("fa", "1۲5", 0);
	TEST_ASSERT(strncmp(auto_latin, "(en)", 4) == 0);
	TEST_ASSERT(strcmp(auto_persian, voice_persian) == 0);
	TEST_ASSERT(strncmp(auto_arabic, "(ar)", 4) == 0);
	TEST_ASSERT(strstr(auto_arabic, native_arabic) != NULL);
	TEST_ASSERT(strncmp(auto_fullwidth, "(en)", 4) == 0);
	TEST_ASSERT(strcmp(auto_mixed, voice_mixed) == 0);
	free(native_english_25);
	free(english_letter_number);
	free(english_word_number);
	free(english_latin_word_number);
	free(auto_letter_number);
	free(auto_word_number);
	free(english_letter_number_2);
	free(english_long_word_number);
	free(english_persian_word_number);
	free(auto_letter_number_2);
	free(auto_long_word_number);
	free(auto_persian_word_number);
	free(native_english_123);
	free(native_english_67);
	free(native_english_89);
	free(auto_latin);
	free(auto_persian);
	free(voice_persian);
	free(auto_arabic);
	free(native_arabic);
	free(auto_fullwidth);
	free(auto_mixed);
	free(voice_mixed);

	free(default_decimal);
	free(whole_decimal);
	free(dotted_identifier);
	free(identifier_prefix);
	free(number_with_trailing_dot);
	free(undotted_identifier);
	free(plain_ip);
	free(preserved_ip);
	free(dotted_com);
	free(native_english_com);
	free(spelled_com);
	free(english_number);
	free(native_english_number);
	free(english_decimal);
	free(english_dotted_identifier);
	free(english_dotted_com);
	free(english_dotted_org);
	free(english_dotted_long);
	free(voice_ir);
	free(voice_com);
	free(voice_org);
	free(voice_iran);
	free(english_dotted_persian);
	free(auto_dotted_persian);
	free(auto_dotted_identifier);
	free(jbo_suffix);
	free(english_dotted_jbo);

	TEST_ASSERT(espeak_SetNumberOptions(0) == EE_OK);
	TEST_ASSERT(espeak_Terminate() == EE_OK);
}

int
main(int argc, char **argv)
{
	(void)argc; // unused parameter

	char *progdir = strdup(argv[0]);

	// Path separator on windows may be both '/' and '\'
	char *dir;
	if ((dir = strrchr(progdir, PATHSEP)) != NULL) *dir = 0;
	else if ((dir = strrchr(progdir, '/')) != NULL) *dir = 0;

	test_espeak_terminate_without_initialize();
	test_espeak_initialize();
	test_espeak_text_to_phonemes_16bit();
	test_espeak_set_parameter_punctuation_and_capitals();
	test_espeak_number_options();

	test_espeak_synth();
	test_espeak_synth(); // Check that this does not crash when run a second time.
	test_espeak_synth_no_voices(progdir);
	test_espeak_synth();

	test_espeak_ng_synthesize();
	test_espeak_ng_synthesize(); // Check that this does not crash when run a second time.
	test_espeak_ng_synthesize_no_voices(progdir);
	test_espeak_ng_synthesize();

	test_espeak_set_voice_by_name_null_voice();
	test_espeak_set_voice_by_name_blank_voice();
	test_espeak_set_voice_by_name_valid_voice();
	test_espeak_set_voice_by_name_repeatedly_before_synthesis();
	test_espeak_set_voice_by_name_invalid_voice();
	test_espeak_set_voice_by_name_language_variant_intonation_parameter();

	test_espeak_set_voice_by_properties_empty();
	test_espeak_set_voice_by_properties_blank_language();
	test_espeak_set_voice_by_properties_with_valid_language();
	test_espeak_set_voice_by_properties_with_invalid_language();

	test_espeak_ng_phoneme_events(0, 0);
	test_espeak_ng_phoneme_events(1, 0);
	test_espeak_ng_phoneme_events(1, 1);

	test_word_event_positions(espeakRATE_NORMAL); // libsonic idle
	test_word_event_positions(900);               // libsonic compressing

	test_mark_events("hello \001" "99999M world \001" "99999U again", espeakCHARS_AUTO, NULL);
	test_mark_events("<speak>hello <mark name=\"m1\"/> world \001" "4000M again</speak>", espeakCHARS_AUTO | espeakSSML, "m1");

	free(progdir);

	return EXIT_SUCCESS;
}
