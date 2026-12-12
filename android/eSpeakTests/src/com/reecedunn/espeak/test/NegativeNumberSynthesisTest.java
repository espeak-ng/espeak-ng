// SPDX-License-Identifier: Apache-2.0
package com.reecedunn.espeak.test;

import android.os.Bundle;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;

import androidx.test.ext.junit.runners.AndroidJUnit4;

import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.util.Locale;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class NegativeNumberSynthesisTest extends TextToSpeechTestCase {
    private long wavSize(String input) throws Exception {
        File wav = File.createTempFile("negative", ".wav", getContext().getCacheDir());
        CountDownLatch done = new CountDownLatch(1);
        AtomicBoolean success = new AtomicBoolean();
        getEngine().setOnUtteranceProgressListener(new UtteranceProgressListener() {
            @Override public void onStart(String id) {}
            @Override public void onDone(String id) {
                success.set(true);
                done.countDown();
            }
            @Override public void onError(String id) { done.countDown(); }
        });
        try {
            assertEquals(TextToSpeech.SUCCESS,
                    getEngine().synthesizeToFile(input, new Bundle(), wav, wav.getName()));
            assertTrue("TTS timeout: " + input, done.await(10, TimeUnit.SECONDS));
            assertTrue("TTS error: " + input, success.get());
            assertTrue("No audio: " + input, wav.length() > 44);
            return wav.length();
        } finally {
            wav.delete();
        }
    }

    @Test
    public void russianSignIsSpokenOnce() throws Exception {
        assertTrue(getEngine().setLanguage(new Locale("ru")) >= TextToSpeech.LANG_AVAILABLE);
        long positive = wavSize("1");
        long spoken = wavSize("минус 1");
        assertTrue(spoken > positive);
        // Consecutive requests can differ by a few samples. Keep the
        // tolerance well below the duration of a missing or repeated word.
        double tolerance = (spoken - positive) / 10.0;
        assertEquals(spoken, wavSize("-1"), tolerance);
        assertEquals(spoken, wavSize("−1"), tolerance);
        // The native dictionary alone misses the sign next to a parenthesis.
        assertEquals(wavSize("( минус 1)"), wavSize("(-1)"), tolerance);
    }
}
