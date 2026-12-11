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

#include "config.h"
#include "test_assert.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "spect.h"

#define FRAME_NX 0x8001 // more harmonics than a signed 16-bit counter can index

static void put_u32(FILE *f, uint32_t value)
{
	int ix;

	for (ix = 0; ix < 4; ix++)
		TEST_ASSERT(fputc((value >> (ix*8)) & 0xff, f) != EOF);
}

static void put_u16(FILE *f, unsigned int value)
{
	TEST_ASSERT(fputc(value & 0xff, f) != EOF);
	TEST_ASSERT(fputc((value >> 8) & 0xff, f) != EOF);
}

// Write a single-frame eSpeak formant sequence whose frame declares FRAME_NX
// harmonics and supplies 'n_data' of them.
static void write_spectseq(const char *fname, unsigned int n_data)
{
	FILE *f;
	unsigned int ix;

	f = fopen(fname, "wb");
	TEST_ASSERT(f != NULL);

	put_u32(f, FILEID1_SPECTSEQ);
	put_u32(f, FILEID2_SPECTSEQ);
	put_u32(f, 0);  // no name
	put_u16(f, 1);  // one frame
	put_u16(f, 100); // amplitude
	put_u16(f, 1);  // max_y
	put_u16(f, 0);  // unused

	for (ix = 0; ix < 40; ix++) // time, pitch, length, dx
		TEST_ASSERT(fputc(0, f) != EOF);
	put_u16(f, FRAME_NX);
	put_u16(f, 0);   // markers
	put_u16(f, 100); // amp_adjust
	for (ix = 0; ix < 9*6; ix++) // formant and peak data
		put_u16(f, 0);

	for (ix = 0; ix < n_data; ix++)
		put_u16(f, ix & 0x7fff);

	fclose(f);
}

static void scratch_path(char *out, size_t n, const char *name)
{
	const char *dir = getenv("TMPDIR");

	snprintf(out, n, "%s/spect_bounds_%s.spect", (dir != NULL && dir[0] == '/') ? dir : "/tmp", name);
}

static void test_large_frame_read(void)
{
	char fname[512];
	SpectSeq *spect;

	scratch_path(fname, sizeof(fname), "large");
	write_spectseq(fname, FRAME_NX);

	spect = SpectSeqCreate();
	TEST_ASSERT(spect != NULL);
	TEST_ASSERT(LoadSpectSeq(spect, fname) == ENS_OK);
	TEST_ASSERT(spect->numframes == 1);
	TEST_ASSERT(spect->frames[0]->nx == FRAME_NX);
	TEST_ASSERT(spect->frames[0]->spect[FRAME_NX-1] == ((FRAME_NX-1) & 0x7fff));
	SpectSeqDestroy(spect);
	remove(fname);
}

static void test_large_frame_truncated(void)
{
	char fname[512];
	SpectSeq *spect;

	scratch_path(fname, sizeof(fname), "truncated");
	write_spectseq(fname, 100);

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

	test_large_frame_read();
	test_large_frame_truncated();
	return 0;
}
