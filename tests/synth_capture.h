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

// The audio the library produces for one text, for the tests that inspect,
// compare or time synthesized speech.

#pragma once

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>

enum synth_capture_result {
	SYNTH_CAPTURE_COMPLETE,
	SYNTH_CAPTURE_LIBRARY_ERROR,
	SYNTH_CAPTURE_OVER_LIMIT,
	SYNTH_CAPTURE_OUT_OF_MEMORY
};

// Start from a zeroed struct. The capture owns `samples` and reuses the
// allocation from one text to the next, until synth_capture_free().
struct synth_capture {
	short *samples;
	size_t count;
	size_t capacity;
	size_t limit; // synthesis is stopped once more samples than this arrive; 0 = no limit
	int sample_rate;
	enum synth_capture_result result;
};

static int synth_capture_append(short *wav, int numsamples, espeak_EVENT *events)
{
	// Every event of a text, the list terminator included, carries the
	// user_data that was given to espeak_Synth.
	struct synth_capture *capture = events->user_data;

	for (; events->type != espeakEVENT_LIST_TERMINATED; events++) {
		if (events->type == espeakEVENT_SAMPLERATE)
			capture->sample_rate = events->id.number;
	}
	if (wav == NULL || numsamples <= 0)
		return 0;

	size_t count = capture->count + (size_t)numsamples;
	if (capture->limit != 0 && count > capture->limit) {
		capture->result = SYNTH_CAPTURE_OVER_LIMIT;
		return 1;
	}
	if (count > capture->capacity) {
		size_t capacity = count * 2;
		short *samples = realloc(capture->samples, capacity * sizeof(short));
		if (samples == NULL) {
			capture->result = SYNTH_CAPTURE_OUT_OF_MEMORY;
			return 1;
		}
		capture->samples = samples;
		capture->capacity = capacity;
	}
	memcpy(capture->samples + capture->count, wav, (size_t)numsamples * sizeof(short));
	capture->count = count;
	return 0;
}

// Synchronous mode: espeak_Synth returns when the whole text has been
// delivered, on the calling thread. Returns the sample rate.
static inline int synth_capture_initialize(void)
{
	int sample_rate = espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0);
	espeak_SetSynthCallback(synth_capture_append);
	return sample_rate;
}

// Speaks a zero-terminated text with the current voice. `flags` are those of
// espeak_Synth.
static inline enum synth_capture_result
synth_capture_speak(struct synth_capture *capture, const char *text, unsigned int flags)
{
	capture->count = 0;
	capture->sample_rate = espeak_ng_GetSampleRate();
	capture->result = SYNTH_CAPTURE_COMPLETE;

	if (espeak_Synth(text, strlen(text) + 1, 0, POS_CHARACTER, 0, flags, NULL, capture) != EE_OK)
		return SYNTH_CAPTURE_LIBRARY_ERROR;
	if (espeak_Synchronize() != EE_OK)
		return SYNTH_CAPTURE_LIBRARY_ERROR;
	return capture->result;
}

static inline void synth_capture_free(struct synth_capture *capture)
{
	free(capture->samples);
	memset(capture, 0, sizeof(*capture));
}
