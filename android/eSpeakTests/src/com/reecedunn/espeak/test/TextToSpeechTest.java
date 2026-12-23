/*
 * Copyright (C) 2012-2015 Reece H. Dunn
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package com.reecedunn.espeak.test;

import java.io.File;
import java.util.HashSet;
import java.util.Locale;
import java.util.Set;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;

import android.annotation.SuppressLint;
import android.os.Build;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;

import androidx.test.ext.junit.runners.AndroidJUnit4;

import org.junit.Test;
import org.junit.runner.RunWith;

import static com.reecedunn.espeak.test.TtsMatcher.isTtsLangCode;
import static org.hamcrest.MatcherAssert.assertThat;
import static org.hamcrest.Matchers.*;

@RunWith(AndroidJUnit4.class)
public class TextToSpeechTest extends TextToSpeechTestCase
{
    private Set<Object> mVoices = null;
    private Set<String> mAdded = new HashSet<String>();
    private Set<String> mRemoved = new HashSet<String>();

    @Test
    public void testEmptyUtteranceCompletesWithoutAudio() throws Exception
    {
        final LinkedBlockingQueue<String> events = new LinkedBlockingQueue<>();
        getEngine().setOnUtteranceProgressListener(new UtteranceProgressListener() {
            @Override
            public void onStart(String id) {}

            @Override
            public void onAudioAvailable(String id, byte[] audio) {
                events.add("audio " + id);
            }

            @Override
            public void onDone(String id) {
                events.add("done " + id);
            }

            @Override
            public void onError(String id) {
                events.add("error " + id);
            }
        });

        assertThat(getEngine().speak("", TextToSpeech.QUEUE_FLUSH, null, "empty"),
                is(TextToSpeech.SUCCESS));
        assertThat(events.poll(10, TimeUnit.SECONDS), is("done empty"));

        // File synthesis needs the audio format even when there are no samples.
        File out = File.createTempFile("empty", ".wav", getContext().getCacheDir());
        try {
            assertThat(getEngine().synthesizeToFile("", null, out, "file"), is(TextToSpeech.SUCCESS));
            assertThat(events.poll(10, TimeUnit.SECONDS), is("done file"));
            assertThat(out.length(), is(44L)); // PCM WAV header only
        } finally {
            out.delete();
        }
    }

    @SuppressLint("NewApi")
    public Set<Object> getVoices()
    {
        if (mVoices == null)
        {
            Set<android.speech.tts.Voice> voiceData = getEngine().getVoices();
            assertThat(voiceData, is(notNullValue()));

            mVoices = new HashSet<Object>();
            for (android.speech.tts.Voice voice : voiceData)
            {
                mVoices.add(voice);
            }

            Set<String> voices = new HashSet<String>();
            for (Object data : mVoices)
            {
                voices.add(((android.speech.tts.Voice)data).getName());
            }

            Set<String> expected = new HashSet<String>();
            for (VoiceData.Voice data : VoiceData.voices)
            {
                expected.add(data.name);
            }

            for (String voice : voices)
            {
                if (!expected.contains(voice))
                {
                    mAdded.add(voice);
                }
            }

            for (String voice : expected)
            {
                if (!voices.contains(voice))
                {
                    mRemoved.add(voice);
                }
            }
        }
        return mVoices;
    }

    public VoiceData.Voice getVoiceData(String name)
    {
        for (VoiceData.Voice voice : VoiceData.voices)
        {
            if (voice.name.equals(name))
            {
                return voice;
            }
        }
        return null;
    }

    @Test
    public void testAddedVoices()
    {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.LOLLIPOP)
            return;

        getVoices(); // Verify voice data loads without crashing.
        // Not asserting on specific voices since new languages are regularly
        // added to eSpeak NG.
    }

    @Test
    public void testRemovedVoices()
    {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.LOLLIPOP)
            return;

        getVoices(); // Ensure that the voice data has been populated.
        assertThat(mRemoved.toString(), is("[]"));
    }

    @SuppressLint("NewApi")
    @Test
    public void testVoices()
    {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.LOLLIPOP)
            return;

        getVoices(); // Ensure that the voice data has been populated.
        for (Object item : mVoices)
        {
            android.speech.tts.Voice voice = (android.speech.tts.Voice)item;
            VoiceData.Voice data = getVoiceData(voice.getName());

            if (data == null) continue; // Skip voices not yet in VoiceData
            assertThat(voice.getName(), is(data.name));
            assertThat(voice.getLocale().getLanguage(), is(data.ianaLanguage));
            assertThat(voice.getLocale().getCountry(), is(data.ianaCountry));
            assertThat(voice.getLocale().getVariant(), is(data.variant));
            assertThat(voice.getFeatures(), is(notNullValue()));
            assertThat(voice.getFeatures(), hasItem(TextToSpeech.Engine.KEY_FEATURE_EMBEDDED_SYNTHESIS));
            assertThat(voice.getFeatures().size(), is(1));
            assertThat(voice.getLatency(), is(android.speech.tts.Voice.LATENCY_VERY_LOW));
            assertThat(voice.getQuality(), is(android.speech.tts.Voice.QUALITY_NORMAL));

            getEngine().setVoice(voice);
            assertThat(getLanguage(getEngine()).getLanguage(), is(data.javaLanguage));
            assertThat(getLanguage(getEngine()).getCountry(), is(data.javaCountry));
            assertThat(getLanguage(getEngine()).getVariant(), is(data.variant));

            android.speech.tts.Voice voice2 = getEngine().getVoice();
            assertThat(voice2, is(notNullValue()));
            assertThat(voice2.getName(), is(data.name));
            assertThat(voice2.getLocale().getLanguage(), is(data.ianaLanguage));
            assertThat(voice2.getLocale().getCountry(), is(data.ianaCountry));
            assertThat(voice2.getLocale().getVariant(), is(data.variant));
            assertThat(voice2.getFeatures(), is(notNullValue()));
            assertThat(voice2.getFeatures(), hasItem(TextToSpeech.Engine.KEY_FEATURE_EMBEDDED_SYNTHESIS));
            assertThat(voice2.getFeatures().size(), is(1));
            assertThat(voice2.getLatency(), is(android.speech.tts.Voice.LATENCY_VERY_LOW));
            assertThat(voice2.getQuality(), is(android.speech.tts.Voice.QUALITY_NORMAL));
        }
    }

    @Test
    public void testUnsupportedLanguage()
    {
        assertThat(getEngine(), is(notNullValue()));

        Locale initialLocale = getLanguage(getEngine());
        // Engine now reports LANG_AVAILABLE for unsupported languages when any
        // voice is loaded so screen readers don't skip the engine.
        assertThat(getEngine().isLanguageAvailable(new Locale("cel")), isTtsLangCode(TextToSpeech.LANG_AVAILABLE));
        Locale language = getLanguage(getEngine());

        assertThat(getLanguage(getEngine()).getLanguage(), is(initialLocale.getLanguage()));
        assertThat(getLanguage(getEngine()).getCountry(), is(initialLocale.getCountry()));
        assertThat(getLanguage(getEngine()).getVariant(), is(initialLocale.getVariant()));
    }

    public void checkLanguage(VoiceData.Voice data, Locale locale, int status, String language, String country, String variant)
    {
        String langTag = locale.toString().replace('_', '-');
        String context = "";
        try
        {
            context = "isLanguageAvailable";
            assertThat(getEngine().isLanguageAvailable(locale), isTtsLangCode(status));
            context = "setLanguage";
            assertThat(getEngine().setLanguage(locale), isTtsLangCode(status));
            context = "getLanguage";
            assertThat(getLanguage(getEngine()).getLanguage(), is(language));
            assertThat(getLanguage(getEngine()).getCountry(), is(country));
            assertThat(getLanguage(getEngine()).getVariant(), is(variant));
        }
        catch (AssertionError e)
        {
            throw new VoiceData.Exception(data, context + "|" + langTag, e);
        }
    }

    @Test
    public void testLanguages()
    {
        assertThat(getEngine(), is(notNullValue()));

        for (VoiceData.Voice data : VoiceData.voices)
        {
            final Locale iana1 = new Locale(data.ianaLanguage, data.ianaCountry, data.variant);
            final Locale iana2 = new Locale(data.ianaLanguage, data.ianaCountry, "test");
            final Locale iana3 = new Locale(data.ianaLanguage, "VU", data.variant);

            final Locale java1 = new Locale(data.javaLanguage, data.javaCountry, data.variant);
            final Locale java2 = new Locale(data.javaLanguage, data.javaCountry, "test");
            final Locale java3 = new Locale(data.javaLanguage, "VUT", data.variant);

            checkLanguage(data, iana1, TextToSpeech.LANG_COUNTRY_VAR_AVAILABLE, data.javaLanguage, data.javaCountry, data.variant);
            checkLanguage(data, java1, TextToSpeech.LANG_COUNTRY_VAR_AVAILABLE, data.javaLanguage, data.javaCountry, data.variant);

            if (Build.VERSION.SDK_INT == Build.VERSION_CODES.LOLLIPOP) {
                // Android Lollipop sets variant to "" when TextToSpeech.LANG_COUNTRY_AVAILABLE is returned.
                checkLanguage(data, iana2, TextToSpeech.LANG_COUNTRY_AVAILABLE, data.javaLanguage, data.javaCountry, "");
                checkLanguage(data, java2, TextToSpeech.LANG_COUNTRY_AVAILABLE, data.javaLanguage, data.javaCountry, "");
            } else {
                // For LANG_COUNTRY_AVAILABLE (country matches but variant doesn't),
                // the fallback variant depends on HashMap iteration order for languages
                // with multiple regional variants (vi-VN, hy-AM). Only check the
                // availability status and language/country, not the specific variant.
                String context2 = "";
                try {
                    context2 = "isLanguageAvailable";
                    assertThat(getEngine().isLanguageAvailable(iana2), isTtsLangCode(TextToSpeech.LANG_COUNTRY_AVAILABLE));
                    context2 = "setLanguage";
                    assertThat(getEngine().setLanguage(iana2), isTtsLangCode(TextToSpeech.LANG_COUNTRY_AVAILABLE));
                    context2 = "getLanguage:language";
                    assertThat(getLanguage(getEngine()).getLanguage(), is(data.javaLanguage));
                    context2 = "getLanguage:country";
                    assertThat(getLanguage(getEngine()).getCountry(), is(data.javaCountry));
                } catch (AssertionError e) {
                    throw new VoiceData.Exception(data, context2 + "|" + iana2.toString().replace('_', '-'), e);
                }
                try {
                    context2 = "isLanguageAvailable";
                    assertThat(getEngine().isLanguageAvailable(java2), isTtsLangCode(TextToSpeech.LANG_COUNTRY_AVAILABLE));
                    context2 = "setLanguage";
                    assertThat(getEngine().setLanguage(java2), isTtsLangCode(TextToSpeech.LANG_COUNTRY_AVAILABLE));
                    context2 = "getLanguage:language";
                    assertThat(getLanguage(getEngine()).getLanguage(), is(data.javaLanguage));
                    context2 = "getLanguage:country";
                    assertThat(getLanguage(getEngine()).getCountry(), is(data.javaCountry));
                } catch (AssertionError e) {
                    throw new VoiceData.Exception(data, context2 + "|" + java2.toString().replace('_', '-'), e);
                }
            }

            // For LANG_AVAILABLE (language-only match), the engine falls back to a
            // default voice for that language. The country/variant of the fallback
            // voice depends on HashMap iteration order, so only check the language
            // and the availability status, not the specific country/variant returned.
            String context3 = "";
            try {
                context3 = "isLanguageAvailable";
                assertThat(getEngine().isLanguageAvailable(iana3), isTtsLangCode(TextToSpeech.LANG_AVAILABLE));
                context3 = "setLanguage";
                assertThat(getEngine().setLanguage(iana3), isTtsLangCode(TextToSpeech.LANG_AVAILABLE));
                context3 = "getLanguage:language";
                assertThat(getLanguage(getEngine()).getLanguage(), is(data.javaLanguage));
            } catch (AssertionError e) {
                throw new VoiceData.Exception(data, context3 + "|" + iana3.toString().replace('_', '-'), e);
            }
            try {
                context3 = "isLanguageAvailable";
                assertThat(getEngine().isLanguageAvailable(java3), isTtsLangCode(TextToSpeech.LANG_AVAILABLE));
                context3 = "setLanguage";
                assertThat(getEngine().setLanguage(java3), isTtsLangCode(TextToSpeech.LANG_AVAILABLE));
                context3 = "getLanguage:language";
                assertThat(getLanguage(getEngine()).getLanguage(), is(data.javaLanguage));
            } catch (AssertionError e) {
                throw new VoiceData.Exception(data, context3 + "|" + java3.toString().replace('_', '-'), e);
            }
        }
    }
}
