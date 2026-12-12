// SPDX-License-Identifier: Apache-2.0
package com.reecedunn.espeak;

import android.content.res.AssetManager;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;

import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.IOException;

import static com.reecedunn.espeak.NvdaSymbols.Level.*;
import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class NvdaSymbolsTest {
    private AssetManager assets;
    private NvdaSymbols english;
    private NvdaSymbols russian;

    @Before
    public void load() throws IOException {
        assets = InstrumentationRegistry.getInstrumentation().getTargetContext().getAssets();
        english = new NvdaSymbols(assets.open("nvda/en.tsv"), null);
        russian = new NvdaSymbols(assets.open("nvda/ru.tsv"), english);
    }

    private String process(NvdaSymbols symbols, String text, NvdaSymbols.Level level) {
        UnicodeNormalization.Result result = symbols.prepare(text, level, false);
        return result == null ? text : result.text;
    }

    @Test
    public void levelsAndPreservation() {
        assertEquals("1 2", process(russian, "1+2", NONE));
        assertEquals("1 плюс 2", process(russian, "1+2", SOME));
        assertEquals("1-2 Ту-154", process(russian, "1-2 Ту-154", SOME));
        assertEquals("1 дефис-2", process(russian, "1-2", MOST));
        assertEquals("Да!", process(russian, "Да!", MOST));
        assertEquals("Да восклицательный знак!", process(russian, "Да!", ALL));
        assertEquals("$5", process(russian, "$5", MOST));
        assertEquals(" доллар 5", process(russian, "$5", ALL));
        assertEquals("a b", process(english, "a b", ALL));
    }

    @Test
    public void complexRulesWinOverLiterals() throws IOException {
        assertEquals("( минус 1,5)", process(russian, "(-1,5)", NONE));
        assertEquals("x равно  минус 2", process(russian, "x=-2", SOME));
        assertEquals("1.5", process(english, "1.5", ALL));
        assertEquals("don't", process(english, "don't", SOME));
        NvdaSymbols french = new NvdaSymbols(assets.open("nvda/fr.tsv"), english);
        assertEquals(" 19 barre oblique 02 barre oblique 2023 ",
                process(french, "19/02/2023", ALL));
    }

    @Test
    public void repeatedSymbolsAndEscapes() {
        assertEquals("  4 звёздочка ", process(russian, "****", SOME));
        assertEquals(" ", process(russian, "****", NONE));
        assertEquals("----", process(russian, "----", SOME));
        assertEquals(" точка точка точка...", process(russian, "...", ALL));
        assertEquals(" решётка ", process(russian, "#", SOME));
        assertEquals(" обратная косая черта ", process(russian, "\\", MOST));
        assertEquals("a", process(english, "a    ", ALL));
    }

    @Test
    public void expansionsMapToOriginalText() {
        String input = "😀 𝘅＋１２ **** end";
        UnicodeNormalization.Result result = russian.prepare(input, SOME, true);
        assertEquals("😀 x плюс 12   4 звёздочка  end", result.text);
        int plus = result.text.indexOf("плюс");
        assertEquals("＋", input.substring(result.toOriginalOffset(plus), result.toOriginalOffset(plus + 4)));
        int count = result.text.indexOf('4');
        assertEquals("****", input.substring(result.toOriginalOffset(count), result.toOriginalOffset(count + 1)));
        assertEquals(input.indexOf("end"), result.toOriginalOffset(result.text.indexOf("end")));
        assertEquals(input.length(), result.toOriginalOffset(result.text.length()));
        for (int i = 1; i <= result.text.length(); ++i) {
            assertTrue(result.toOriginalOffset(i) >= result.toOriginalOffset(i - 1));
        }
    }

    @Test
    public void allDictionariesCompileOnAndroid() throws IOException {
        int count = 0;
        for (String file : assets.list("nvda")) {
            if (file.endsWith(".tsv")) {
                NvdaSymbols symbols = new NvdaSymbols(assets.open("nvda/" + file), english);
                assertNotNull(file, symbols.prepare("1+2 x=-1 ****", ALL, false));
                ++count;
            }
        }
        assertEquals(61, count);
    }
}
