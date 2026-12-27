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

#include <stdlib.h>
#include <string.h>

#include "compiledict.h"
#include "translate.h"

#define GUARD_SIZE 16
#define GUARD_BYTE 0x5a

typedef struct {
	char buf[80];
	char guard[GUARD_SIZE];
} GuardedBuf;

static void guarded_init(GuardedBuf *g)
{
	memset(g->buf, GUARD_BYTE, sizeof(g->buf));
	memset(g->guard, GUARD_BYTE, sizeof(g->guard));
}

static int guard_intact(const GuardedBuf *g)
{
	size_t i;
	for (i = 0; i < GUARD_SIZE; i++)
		if ((unsigned char)g->guard[i] != GUARD_BYTE)
			return 0;
	return 1;
}

// the match template of "_) xeno (@", as CompileRule() lays it out:
// the letters after the group name, the line number, then the contexts
static char rule_with_linenum[] = {
	'e', 'n', 'o',
	RULE_LINENUM, 1 + (6696 % 255), 1 + (6696 / 255),
	RULE_PRE_ATSTART,
	RULE_POST, '@',
	0
};

static char rule_plain[] = {
	'e', 'n', 'o', 'p', 'h', 'o',
	RULE_POST, '@', 'b', 'c', 'd', 'e', 'f', 'g',
	0
};

static void test_rule_with_linenum(void)
{
	GuardedBuf g;

	guarded_init(&g);
	DecodeRule("x", 1, rule_with_linenum, 0, g.buf, sizeof(g.buf));
	TEST_ASSERT(strstr(g.buf, "6696") != NULL);
	TEST_ASSERT(strstr(g.buf, "_) xeno (@") != NULL);
	TEST_ASSERT(strlen(g.buf) < sizeof(g.buf));
	TEST_ASSERT(guard_intact(&g));
}

static void test_long_rule_not_truncated(void)
{
	GuardedBuf g;

	guarded_init(&g);
	DecodeRule("x", 1, rule_plain, 0, g.buf, sizeof(g.buf));
	TEST_ASSERT(strstr(g.buf, "xenopho (@bcdefg") != NULL);
	TEST_ASSERT(strlen(g.buf) < sizeof(g.buf));
	TEST_ASSERT(guard_intact(&g));
}

static void test_small_destination(void)
{
	GuardedBuf g;

	guarded_init(&g);
	DecodeRule("x", 1, rule_with_linenum, 0, g.buf, 12);
	TEST_ASSERT(strlen(g.buf) < 12);
	TEST_ASSERT((unsigned char)g.buf[12] == GUARD_BYTE);
	TEST_ASSERT(guard_intact(&g));
}

int
main(int argc, char **argv)
{
	(void)argc; // unused parameter
	(void)argv; // unused parameter

	test_rule_with_linenum();
	test_long_rule_not_truncated();
	test_small_destination();
	return EXIT_SUCCESS;
}
