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
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <espeak-ng/speak_lib.h>

#include "espeak_command.h"

static void test_text_is_terminated_when_size_excludes_nul(void)
{
	char text[3] = { 'a', 'b', 'c' };
	t_espeak_command *cmd = create_espeak_text(text, sizeof(text), 0, POS_CHARACTER, 0, 0, NULL);

	TEST_ASSERT(cmd != NULL);
	TEST_ASSERT(strcmp((const char *)cmd->u.my_text.text, "abc") == 0);
	delete_espeak_command(cmd);
}

static void test_mark_is_terminated_when_size_excludes_nul(void)
{
	char text[3] = { 'a', 'b', 'c' };
	t_espeak_command *cmd = create_espeak_mark(text, sizeof(text), "mark", 0, 0, NULL);

	TEST_ASSERT(cmd != NULL);
	TEST_ASSERT(strcmp((const char *)cmd->u.my_mark.text, "abc") == 0);
	delete_espeak_command(cmd);
}

static void test_wide_text_is_terminated_when_size_excludes_nul(void)
{
	wchar_t text[2] = { L'a', L'b' };
	t_espeak_command *cmd = create_espeak_text(text, sizeof(text), 0, POS_CHARACTER, 0, espeakCHARS_WCHAR, NULL);

	TEST_ASSERT(cmd != NULL);
	TEST_ASSERT(wcslen((const wchar_t *)cmd->u.my_text.text) == 2);
	delete_espeak_command(cmd);
}

static void test_wide_mark_is_terminated_when_size_excludes_nul(void)
{
	wchar_t text[2] = { L'a', L'b' };
	t_espeak_command *cmd = create_espeak_mark(text, sizeof(text), "mark", 0, espeakCHARS_WCHAR, NULL);

	TEST_ASSERT(cmd != NULL);
	TEST_ASSERT(wcslen((const wchar_t *)cmd->u.my_mark.text) == 2);
	delete_espeak_command(cmd);
}

static void test_wide_text_is_terminated_when_size_splits_a_character(void)
{
	wchar_t text[2] = { 0, L'b' };
	// Every byte of the first unit is nonzero, so the kept bytes stay nonzero on either byte order.
	memset(text, 'a', sizeof(wchar_t));
	t_espeak_command *cmd = create_espeak_text(text, sizeof(wchar_t) - 1, 0, POS_CHARACTER, 0, espeakCHARS_WCHAR, NULL);

	TEST_ASSERT(cmd != NULL);
	TEST_ASSERT(wcslen((const wchar_t *)cmd->u.my_text.text) == 1);
	delete_espeak_command(cmd);
}

static void test_text_is_rejected_when_terminator_would_overflow_size(void)
{
	const char text[] = "a";

	TEST_ASSERT(create_espeak_text(text, SIZE_MAX - 1, 0, POS_CHARACTER, 0, espeakCHARS_UTF8, NULL) == NULL);
}

int main(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	test_text_is_terminated_when_size_excludes_nul();
	test_mark_is_terminated_when_size_excludes_nul();
	test_wide_text_is_terminated_when_size_excludes_nul();
	test_wide_mark_is_terminated_when_size_excludes_nul();
	test_wide_text_is_terminated_when_size_splits_a_character();
	test_text_is_rejected_when_terminator_would_overflow_size();
	return 0;
}
