// SPDX-License-Identifier: Apache-2.0
package com.reecedunn.espeak;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** NVDA's contextual negative-number rules. Other punctuation stays with eSpeak. */
final class NegativeNumbers {
    private static final class Rule {
        final String word;
        final Pattern pattern;

        Rule(String word, Pattern pattern) {
            this.word = word;
            this.pattern = pattern;
        }
    }

    private final Map<String, Rule> rules = new HashMap<>();

    void load(InputStream data) throws IOException {
        final Map<String, Pattern> patterns = new HashMap<>();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(data, "UTF-8"))) {
            String line;
            while ((line = reader.readLine()) != null) {
                if (line.startsWith("#") || line.isEmpty()) {
                    continue;
                }
                String[] fields = line.split("\t");
                Pattern pattern = patterns.get(fields[2]);
                if (pattern == null) {
                    // Make Unicode matching explicit on both Android and the host JVM.
                    pattern = Pattern.compile(fields[2].replace("\\w", "[\\p{L}\\p{M}\\p{N}_]")
                            .replace("\\d", "\\p{Nd}"));
                    patterns.put(fields[2], pattern);
                }
                rules.put(fields[0], new Rule(fields[1], pattern));
            }
        }
    }

    static String dictionaryKey(Locale locale) {
        String language = locale.getLanguage();
        if (language.equals("iw")) {
            language = "he";
        }
        String country = locale.getCountry();
        if (country.isEmpty()) {
            // eSpeak exposes these voices without a country.
            switch (language) {
                case "pt": country = "PT"; break;
                case "nb": country = "NO"; break;
                case "nn": country = "NO"; break;
                case "zh": country = "CN"; break;
            }
        }
        return country.isEmpty() ? language : language + "_" + country;
    }

    /** Return null for unchanged text. Compose the offset maps in synthesis order. */
    UnicodeNormalization.Result prepare(String input, Locale locale, boolean normalize, boolean ssml) {
        UnicodeNormalization.Result original = normalize ? UnicodeNormalization.normalize(input) : null;
        String text = original == null ? input : original.text;
        // Never rewrite XML attributes, embedded voices, or say-as content.
        if (ssml || (text.indexOf('-') < 0 && text.indexOf('−') < 0)) {
            return original;
        }
        String key = dictionaryKey(locale);
        Rule rule = rules.get(key);
        if (rule == null && key.contains("_")) {
            rule = rules.get(key.substring(0, key.indexOf('_')));
        }
        if (rule == null) {
            return original;
        }
        Matcher signs = rule.pattern.matcher(text);
        if (!signs.find()) {
            return original;
        }

        StringBuilder out = new StringBuilder(text.length());
        int[] offsets = new int[text.length() + 1];
        int from = 0;
        do {
            int sign = signs.start();
            int needed = text.length() + out.length() - from + rule.word.length() + 2;
            if (needed > offsets.length) {
                offsets = Arrays.copyOf(offsets, Math.max(needed, offsets.length * 2));
            }
            while (from < sign) {
                offsets[out.length()] = from;
                out.append(text.charAt(from++));
            }
            if (sign > 0 && !Character.isWhitespace(text.charAt(sign - 1))) {
                offsets[out.length()] = sign;
                out.append(' ');
            }
            // The spoken word covers just the sign. Inserted spaces have zero width.
            offsets[out.length()] = sign;
            out.append(rule.word);
            from = signs.end();
            Arrays.fill(offsets, out.length() - rule.word.length() + 1, out.length() + 1, from);
            if (!Character.isWhitespace(text.charAt(from))) {
                out.append(' ');
            }
        } while (signs.find());
        while (from < text.length()) {
            offsets[out.length()] = from;
            out.append(text.charAt(from++));
        }
        offsets[out.length()] = from;
        if (original != null) {
            for (int i = 0; i <= out.length(); ++i) {
                offsets[i] = original.toOriginalOffset(offsets[i]);
            }
        }
        return new UnicodeNormalization.Result(out.toString(), Arrays.copyOf(offsets, out.length() + 1));
    }
}
