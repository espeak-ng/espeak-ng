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

// Ordinary Khalkha Mongolian text that the acceptance tests of the mn voice
// measure: statements, questions, an exclamation, commas and numbers.

#pragma once

enum { MONGOLIAN_SENTENCE_COUNT = 12 };

static const char *const mongolian_sentences[MONGOLIAN_SENTENCE_COUNT] = {
	"Сайн байна уу? Таны нэр хэн бэ?",
	"Өнөөдөр цаг агаар сайхан байна.",
	"Монгол улсын нийслэл Улаанбаатар хот.",
	"Би маргааш өглөө 8 цагт ажилдаа явна.",
	"Энэ ном 25000 төгрөгийн үнэтэй.",
	"Манай гэр бүл таван хүнтэй.",
	"Хүүхдүүд сургуульдаа явж, шинэ зүйл сурч байна.",
	"Та цай уух уу, эсвэл кофе уух уу?",
	"2024 оны 7 дугаар сарын 11-нд наадам эхэлнэ.",
	"Говьд тэмээ, хангайд сарлаг элбэг байдаг.",
	"Баярлалаа, дараа уулзъя!",
	"Цас орж, зам халтиргаатай болсон тул болгоомжтой яваарай.",
};
