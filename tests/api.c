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

// region synth position

static char _test_synth_position_words[64];
static long _test_synth_position_samples;

static int
_test_synth_position_cb(short *samples, int num_samples, espeak_EVENT *events) {
	(void) samples;
	_test_synth_position_samples += num_samples;
	for (const espeak_EVENT *e = events; e->type != espeakEVENT_LIST_TERMINATED; e++) {
		if (e->type != espeakEVENT_WORD)
			continue;
		size_t len = strlen(_test_synth_position_words);
		snprintf(_test_synth_position_words + len, sizeof(_test_synth_position_words) - len,
		         "%s%d", len ? " " : "", e->text_position);
	}
	return 0;
}

static void
_test_synth_position_run(const char *test, unsigned int position, espeak_POSITION_TYPE position_type,
                         unsigned int end_position, unsigned int flags)
{
	_test_synth_position_words[0] = 0;
	_test_synth_position_samples = 0;
	TEST_ASSERT(espeak_Synth(test, strlen(test)+1, position, position_type, end_position, flags, NULL, NULL) == EE_OK);
}

static void
_test_synth_position_init(void)
{
	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) == 22050);
	TEST_ASSERT(espeak_SetVoiceByName("en") == EE_OK);
	espeak_SetSynthCallback(_test_synth_position_cb);
}

// expected_words lists the text_position of each word event, e.g. "1 7".
static void
test_synth_end_position(const char *test, unsigned int flags, unsigned int end_position, const char *expected_words)
{
	printf("testing espeak_Synth end position %u of \"%s\"\n", end_position, test);

	_test_synth_position_init();
	_test_synth_position_run(test, 0, POS_CHARACTER, 0, flags | espeakCHARS_AUTO);
	long full_text_samples = _test_synth_position_samples;

	_test_synth_position_run(test, 0, POS_CHARACTER, end_position, flags | espeakCHARS_AUTO);
	TEST_ASSERT(strcmp(_test_synth_position_words, expected_words) == 0);
	// The cut text ends with a different pause and intonation, so it may be a little
	// longer than the whole text. A repeated clause goes over the margin.
	TEST_ASSERT(_test_synth_position_samples <= full_text_samples + full_text_samples / 10);

	TEST_ASSERT(espeak_Terminate() == EE_OK);
}

static void
test_synth_start_position(unsigned int position, espeak_POSITION_TYPE position_type, const char *expected_words)
{
	printf("testing espeak_Synth start position %u (type %d)\n", position, position_type);

	_test_synth_position_init();
	_test_synth_position_run("hello there", position, position_type, 0, espeakCHARS_AUTO);
	TEST_ASSERT(strcmp(_test_synth_position_words, expected_words) == 0);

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

	test_synth_start_position(0, POS_CHARACTER, "1 7");
	test_synth_start_position(1, POS_CHARACTER, "1 7");
	test_synth_start_position(2, POS_CHARACTER, "7");
	test_synth_start_position(7, POS_CHARACTER, "7");
	test_synth_start_position(2, POS_WORD, "7");
	test_synth_end_position("hello there", 0, 6, "1");
	test_synth_end_position("hello there", 0, 7, "1 7");
	test_synth_end_position("hello, there", 0, 7, "1");
	test_synth_end_position("hello, there", 0, 8, "1 8");
	test_synth_end_position("h\xc3\xa9llo there", 0, 6, "1");
	test_synth_end_position("h\xc3\xa9llo there", 0, 7, "1 7");
	test_synth_end_position("<speak>hello.<break/> There again</speak>", espeakSSML, 22, "8");

	free(progdir);

	return EXIT_SUCCESS;
}
