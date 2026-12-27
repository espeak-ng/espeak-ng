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

#include "config.h"
#include "test_assert.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "spect.h"

// markers, amp_adjust, then two formant and four peak fields per peak
#define N_FRAME_FIELDS_AFTER_NX (2 + N_PEAKS * 6)

static void put_u16(FILE *f, unsigned value)
{
	fputc(value & 0xff, f);
	fputc((value >> 8) & 0xff, f);
}

static void put_u32(FILE *f, uint32_t value)
{
	put_u16(f, value & 0xffff);
	put_u16(f, value >> 16);
}

// Write an eSpeak-format spectrum file holding a single frame which declares
// nx spectrum points and carries samples 16-bit data points after its header.
static void write_spect_file(const char *fname, unsigned nx, unsigned samples)
{
	FILE *f = fopen(fname, "wb");
	unsigned ix;

	TEST_ASSERT(f != NULL);
	put_u32(f, FILEID1_SPECTSEQ);
	put_u32(f, FILEID2_SPECTSEQ);
	put_u32(f, 0);   // no name
	put_u16(f, 1);   // one frame
	put_u16(f, 100); // amplitude
	put_u16(f, 0);   // max_y, 0 asks the loader to derive it
	put_u16(f, 0);   // unused

	for (ix = 0; ix < 40; ix++)
		fputc(0, f); // time, pitch, length and dx as 80-bit floats
	put_u16(f, nx);
	for (ix = 0; ix < N_FRAME_FIELDS_AFTER_NX; ix++)
		put_u16(f, 0);
	for (ix = 0; ix < samples; ix++)
		put_u16(f, ix & 0xffff);
	fclose(f);
}

// nx is an unsigned short, so a frame may declare more than SHRT_MAX
// spectrum points. The loop that fills the buffer must index it with a
// type wide enough to reach the end of the allocation.
static void test_wide_frame_stays_in_bounds(void)
{
	const char *fname = "spect_bounds_wide.spc";
	SpectSeq *spect;

	write_spect_file(fname, 0x8000, 0x8000 + 2);
	spect = SpectSeqCreate();
	TEST_ASSERT(spect != NULL);
	TEST_ASSERT(LoadSpectSeq(spect, fname) == ENS_OK);
	TEST_ASSERT(spect->numframes == 1);
	TEST_ASSERT(spect->frames[0]->nx == 0x8000);
	TEST_ASSERT(spect->frames[0]->spect[0x7fff] == 0x7fff);
	SpectSeqDestroy(spect);
	remove(fname);
}

static void test_truncated_frame_rejected(void)
{
	const char *fname = "spect_bounds_short.spc";
	SpectSeq *spect;

	write_spect_file(fname, 64, 8);
	spect = SpectSeqCreate();
	TEST_ASSERT(spect != NULL);
	TEST_ASSERT(LoadSpectSeq(spect, fname) == ENS_UNEXPECTED_EOF);
	SpectSeqDestroy(spect);
	remove(fname);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	test_wide_frame_stays_in_bounds();
	test_truncated_frame_rejected();
	return 0;
}
