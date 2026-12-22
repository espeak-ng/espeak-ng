/*
 * Copyright (C) 2005 to 2015 by Jonathan Duddington
 * email: jonsd@users.sourceforge.net
 * Copyright (C) 2015-2017 Reece H. Dunn
 * Copyright (C) 2021 Juho Hiltunen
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
 * along with this program; if not, see: <http://www.gnu.org/licenses/>.
 */

#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if USE_LIBSNDFILE
#include <samplerate.h>
#include <sndfile.h>
#endif

#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>
#include <espeak-ng/encoding.h>
#include <ucd/ucd.h>

#include "soundicon.h" 
#include "common.h"                // for GetFileLength
#include "error.h"                // for create_file_error_context
#include "speech.h"                   // for path_home, PATHSEP
#include "synthesize.h"                   // for samplerate

int n_soundicon_tab = 0;
SOUND_ICON soundicon_tab[N_SOUNDICON_TAB];


static espeak_ng_STATUS StoreSoundIcon(int index, unsigned char *p, int length);

// Returns 1 for mono 16 bit WAV at the synthesis sample rate, 0 if it needs conversion, -errno on error.
static int IsNativeFormat(const char *fname)
{
	int header[3];
	FILE *f = fopen(fname, "rb");

	if (f == NULL)
		return -errno;
	if (fseek(f, 20, SEEK_SET) == -1) {
		int error = errno;
		fclose(f);
		return -error;
	}
	for (int ix = 0; ix < 3; ix++)
		header[ix] = Read4Bytes(f);
	fclose(f);
	return header[0] == 0x10001 && header[1] == samplerate && header[2] == samplerate*2;
}

#if USE_LIBSNDFILE
#define MAX_CONVERTED_FRAMES ((INT_MAX - 44) / (2 * sizeof(float)))

static float *DecodeMono(const char *fname, sf_count_t *frames, int *rate)
{
	SF_INFO info = { 0 };
	SNDFILE *sf = sf_open(fname, SFM_READ, &info);

	if (sf == NULL)
		return NULL;
	if (info.frames <= 0 || info.channels <= 0 || (uint64_t)info.frames > MAX_CONVERTED_FRAMES) {
		sf_close(sf);
		return NULL;
	}
	float *mixed = malloc(info.frames * sizeof(float));
	float *frame = malloc(info.channels * sizeof(float));
	sf_count_t n = 0;
	while (mixed && frame && n < info.frames && sf_readf_float(sf, frame, 1) == 1) {
		float sum = 0;
		for (int ch = 0; ch < info.channels; ch++)
			sum += frame[ch];
		mixed[n++] = sum / info.channels;
	}
	int error = sf_error(sf);
	sf_close(sf);
	free(frame);
	if (mixed == NULL || n == 0 || error != SF_ERR_NO_ERROR) {
		free(mixed);
		return NULL;
	}
	*frames = n;
	*rate = info.samplerate;
	return mixed;
}

static float *ResampleMono(float *in, sf_count_t frames, int rate, sf_count_t *out_frames)
{
	if (rate == samplerate) {
		*out_frames = frames;
		return in;
	}
	double ratio = (double)samplerate / rate;
	double wanted = frames * ratio + 16;
	if (wanted > MAX_CONVERTED_FRAMES) {
		free(in);
		return NULL;
	}
	long capacity = (long)wanted;
	float *out = malloc(capacity * sizeof(float));
	SRC_DATA data = { .data_in = in, .input_frames = frames, .data_out = out,
	                  .output_frames = capacity, .src_ratio = ratio };
	int failed = out == NULL || src_simple(&data, SRC_SINC_MEDIUM_QUALITY, 1) != 0;
	free(in);
	if (failed) {
		free(out);
		return NULL;
	}
	*out_frames = data.output_frames_gen;
	return out;
}

static void PutLE(unsigned char *p, uint32_t value, int bytes)
{
	for (int ix = 0; ix < bytes; ix++)
		p[ix] = (value >> (8 * ix)) & 0xff;
}

static unsigned char *BuildWav(const float *samples, sf_count_t frames, int *length)
{
	uint32_t data_size = (uint32_t)frames * 2;
	unsigned char *p = malloc(44 + data_size);

	if (p == NULL)
		return NULL;
	memcpy(p, "RIFF", 4);
	PutLE(p + 4, 36 + data_size, 4);
	memcpy(p + 8, "WAVEfmt ", 8);
	PutLE(p + 16, 16, 4);
	PutLE(p + 20, 1, 2);
	PutLE(p + 22, 1, 2);
	PutLE(p + 24, samplerate, 4);
	PutLE(p + 28, samplerate * 2, 4);
	PutLE(p + 32, 2, 2);
	PutLE(p + 34, 16, 2);
	memcpy(p + 36, "data", 4);
	PutLE(p + 40, data_size, 4);
	for (sf_count_t ix = 0; ix < frames; ix++) {
		float v = samples[ix] * 32767.0f;
		if (v > 32767.0f)
			v = 32767.0f;
		else if (v < -32768.0f)
			v = -32768.0f;
		PutLE(p + 44 + 2 * ix, (uint32_t)(int16_t)lrintf(v), 2);
	}
	*length = 44 + data_size;
	return p;
}

static espeak_ng_STATUS ConvertSoundFile(const char *fname, unsigned char **data, int *length)
{
	// Decode a file with a known frame count to mono 16 bit WAV at the synthesis sample rate.
	sf_count_t frames = 0;
	sf_count_t out_frames = 0;
	int rate = 0;
	float *mono = DecodeMono(fname, &frames, &rate);

	if (mono == NULL)
		return EINVAL;
	float *out = ResampleMono(mono, frames, rate, &out_frames);
	if (out == NULL)
		return ENOMEM;
	*data = BuildWav(out, out_frames, length);
	free(out);
	return *data == NULL ? ENOMEM : ENS_OK;
}
#else
static espeak_ng_STATUS ConvertSoundFile(const char *fname, unsigned char **data, int *length)
{
	(void)fname;
	*data = NULL;
	*length = 0;
	return ENS_NOT_SUPPORTED;
}
#endif

static espeak_ng_STATUS LoadSoundFile(const char *fname, int index, espeak_ng_ERROR_CONTEXT *context)
{
	FILE *f;
	unsigned char *p;
	int length;
	char fname2[N_PATH_BUF];

	if (fname == NULL) {
		// filename is already in the table
		fname = soundicon_tab[index].filename;
	}

	if (fname == NULL)
		return EINVAL;

	if (fname[0] != '/') {
		// a relative path, look in espeak-ng-data/soundicons
		snprintf(fname2, sizeof(fname2), "%s%csoundicons%c%s", path_home, PATHSEP, PATHSEP, fname);
		fname = fname2;
	}

	int native = IsNativeFormat(fname);
	if (native < 0)
		return create_file_error_context(context, -native, fname);

	if (!native) {
		espeak_ng_STATUS status = ConvertSoundFile(fname, &p, &length);
		return status == ENS_OK ? StoreSoundIcon(index, p, length) : status;
	}

	f = fopen(fname, "rb");
	if (f == NULL)
		return create_file_error_context(context, errno, fname);

	length = GetFileLength(fname);
	if (length < 0) { // length == -errno
		fclose(f);
		return create_file_error_context(context, -length, fname);
	}
	if (length < 44) {
		fclose(f);
		return EINVAL;
	}
	if ((p = malloc(length)) == NULL) {
		fclose(f);
		return ENOMEM;
	}
	if (fread(p, 1, length, f) != (size_t)length) {
		int error = errno;
		fclose(f);
		free(p);
		return create_file_error_context(context, error, fname);
	}
	fclose(f);
	return StoreSoundIcon(index, p, length);
}

static espeak_ng_STATUS StoreSoundIcon(int index, unsigned char *p, int length)
{
	// The header's data-size field is untrusted, so bound it by the bytes read.
	unsigned int data_size = (unsigned int)p[40] | ((unsigned int)p[41] << 8)
	                       | ((unsigned int)p[42] << 16) | ((unsigned int)p[43] << 24);
	if (data_size > (unsigned int)(length - 44))
		data_size = length - 44;
	free(soundicon_tab[index].data);
	soundicon_tab[index].length = data_size / 2; // length in samples
	soundicon_tab[index].data = (char *) p;
	return ENS_OK;
}

int LookupSoundicon(int c)
{
	// Find the sound icon number for a punctuation character and load the audio file if it's not yet loaded
	int ix;

	for (ix = 0; ix < n_soundicon_tab; ix++) {
		if (soundicon_tab[ix].name == c) {
			if (soundicon_tab[ix].length == 0) { // not yet loaded, load now
				if (LoadSoundFile(NULL, ix, NULL) != ENS_OK) {
					return -1; // sound file is not available
				}
			}
			return ix;
		}
	}
	return -1;
}

int LoadSoundFile2(const char *fname)
{
	// Load a sound file into the sound icon table and memory
	// (if it's not already loaded)
	// returns -1 on error or the index of loaded file on success

	int ix;
	for (ix = 0; ix < n_soundicon_tab; ix++) {
		if (((soundicon_tab[ix].filename != NULL) && strcmp(fname, soundicon_tab[ix].filename) == 0)) {
			// the file information is found. If length = 0 it needs to be loaded to memory
			if (soundicon_tab[ix].length == 0) {
				if (LoadSoundFile(NULL, ix, NULL) != ENS_OK)
					return -1; // sound file is not available
			}
			return ix; // sound file already loaded to memory
		}
	}

	if (n_soundicon_tab >= N_SOUNDICON_TAB)
		return -1; // soundicon table is full

	// load the file into the current slot and increase index
	if (LoadSoundFile(fname, n_soundicon_tab, NULL) != ENS_OK)
		return -1;

	char *filename = (char *)realloc(soundicon_tab[n_soundicon_tab].filename, strlen(fname)+1);
	if (filename == NULL)
		return -1;
	soundicon_tab[n_soundicon_tab].filename = filename;
	strcpy(soundicon_tab[n_soundicon_tab].filename, fname);
	n_soundicon_tab++;
	return n_soundicon_tab - 1;
}
