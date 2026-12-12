// SPDX-License-Identifier: Apache-2.0
package com.reecedunn.espeak;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;

import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.IOException;
import java.util.Locale;

import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class NegativeNumbersTest {
    private static final Locale RU = new Locale("ru");
    private final NegativeNumbers numbers = new NegativeNumbers();

    @Before
    public void load() throws IOException {
        numbers.load(InstrumentationRegistry.getInstrumentation().getTargetContext()
                .getResources().openRawResource(R.raw.nvda_negative_numbers));
    }

    private String expand(String text, Locale locale) {
        UnicodeNormalization.Result result = numbers.prepare(text, locale, false, false);
        return result == null ? text : result.text;
    }

    @Test
    public void negativeNumbers() {
        assertEquals("минус 1", expand("-1", RU));
        assertEquals("минус 1", expand("−1", RU));
        assertEquals("температура минус 12,5", expand("температура -12,5", RU));
        assertEquals("( минус 1) + x= минус 2", expand("(-1) + x=-2", RU));
        assertEquals("1 минус 2", expand("1 -2", RU));
        assertEquals("минус $1", expand("-$1", RU));
    }

    @Test
    public void leaveOtherPunctuationAndSsmlAlone() {
        String text = "1-2 Ту-154 что-то 2026-12-12 - 1 + 5% _-1 минус 1";
        assertNull(numbers.prepare(text, RU, true, false));
        assertNull(numbers.prepare("<speak><prosody pitch=\"-1%\">-1</prosody></speak>", RU, true, true));
    }

    @Test
    public void selectRulesByVoice() {
        assertEquals("минус 1", expand("-1", new Locale("ru", "LV")));
        assertEquals("minus 1", expand("-1", Locale.US));
        assertEquals("moins 1", expand("-1", Locale.FRANCE));
        assertEquals("menos 1", expand("-1", new Locale("pt")));
        assertEquals("负 1", expand("-1", Locale.CHINESE));
        assertEquals("負 1", expand("-1", new Locale("zh", "HK")));
        assertEquals("ناقص ١", expand("-١", new Locale("ar")));
        assertEquals("အနုတ် 1", expand("-1", new Locale("my")));
        assertEquals("miinus ,5", expand("-,5", new Locale("fi")));
        assertEquals("-,5", expand("-,5", RU));
        assertEquals("-1", expand("-1", new Locale("zz")));
    }

    @Test
    public void offsetsIncludeOnlyOriginalSignAndDigits() {
        String input = "😀 𝘅=－１ и −2";
        UnicodeNormalization.Result result = numbers.prepare(input, RU, true, false);
        assertEquals("😀 x= минус 1 и минус 2", result.text);
        int start = result.text.indexOf("минус");
        assertEquals("－", input.substring(result.toOriginalOffset(start), result.toOriginalOffset(start + 5)));
        int digit = result.text.indexOf('1');
        assertEquals("１", input.substring(result.toOriginalOffset(digit), result.toOriginalOffset(digit + 1)));
        int last = result.text.lastIndexOf("минус");
        assertEquals("−", input.substring(result.toOriginalOffset(last), result.toOriginalOffset(last + 5)));
        assertEquals(input.length(), result.toOriginalOffset(result.text.length()));
        for (int i = 1; i <= result.text.length(); ++i) {
            assertTrue(result.toOriginalOffset(i) >= result.toOriginalOffset(i - 1));
        }
    }
}
