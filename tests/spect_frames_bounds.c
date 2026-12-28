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

// Regression test: LookupSpect() appended the frames of a VowelEnding sequence
// to the main FMT sequence without checking the room left in its own
// frames_buf[N_SEQ_FRAMES]. The phoneme compiler bounds each sequence on its
// own but not their sum, so a vowel and an ending whose frame counts add up to
// more than N_SEQ_FRAMES wrote past the end of that array, and returned a frame
// count that overran frame_lengths[N_SEQ_FRAMES] in DoSpect2() as well. Run
// under AddressSanitizer to see the out-of-bounds write.

#include "config.h"
#include "test_assert.h"

#include <stdlib.h>
#include <string.h>

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>

#include "phoneme.h"
#include "synthdata.h"
#include "synthesize.h"

// Two scratch sequences in the loaded phondata image. Nothing is synthesized
// after they are written, so overwriting the real spectra there is harmless.
#define FMT_ADDR   8
#define FMT2_ADDR  (FMT_ADDR + (int)sizeof(SPECT_SEQ))

static void write_sequence(int addr, int n_frames)
{
	SPECT_SEQ *seq = (SPECT_SEQ *)&wavefile_data[addr];

	memset(seq, 0, sizeof(*seq));
	seq->n_frames = n_frames;
	for (int ix = 0; ix < n_frames; ix++)
		seq->frame[ix].length = 32;
}

static int lookup_frames(int n_main, int n_ending)
{
	PHONEME_TAB this_ph;
	PHONEME_LIST plist;
	FMT_PARAMS fmt_params;
	int n_frames = -1;

	memset(&this_ph, 0, sizeof(this_ph));
	memset(&plist, 0, sizeof(plist));
	memset(&fmt_params, 0, sizeof(fmt_params));

	this_ph.type = phVOWEL;
	fmt_params.fmt_addr = FMT_ADDR;
	fmt_params.fmt2_addr = FMT2_ADDR;
	fmt_params.std_length = 200;

	write_sequence(FMT_ADDR, n_main);
	write_sequence(FMT2_ADDR, n_ending);

	TEST_ASSERT(LookupSpect(&this_ph, 2, &fmt_params, &n_frames, &plist) != NULL);
	return n_frames;
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	TEST_ASSERT(espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) == 22050);
	TEST_ASSERT(espeak_ng_SetVoiceByName("en") == ENS_OK);
	// set up the voice and load the phoneme data
	TEST_ASSERT(espeak_Synth("a", 2, 0, POS_CHARACTER, 0, espeakCHARS_UTF8, NULL, NULL) == EE_OK);
	TEST_ASSERT(espeak_Synchronize() == EE_OK);

	// a vowel and an ending that fit are appended in full: the first frame of
	// the ending replaces the last frame of the main sequence
	TEST_ASSERT(lookup_frames(5, 4) == 8);

	// these do not fit, and must not be written past the end of frames_buf
	TEST_ASSERT(lookup_frames(20, 10) <= N_SEQ_FRAMES);
	TEST_ASSERT(lookup_frames(N_SEQ_FRAMES, N_SEQ_FRAMES) <= N_SEQ_FRAMES);

	espeak_Terminate();
	return 0;
}
