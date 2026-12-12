// SPDX-License-Identifier: GPL-3.0-or-later
// Symbol processing based on NVDA's characterProcessing.py (NV Access and contributors).
package com.reecedunn.espeak;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** One compiled symbols.dic. All indices are UTF-16 boundaries. */
final class NvdaSymbols {
    enum Level { NONE, SOME, MOST, ALL, CHAR }

    private static final class Rule {
        final String word;
        final Level threshold;
        final String preserve;

        Rule(String[] fields) {
            word = fields[2];
            threshold = Level.valueOf(fields[3].toUpperCase(java.util.Locale.ROOT));
            preserve = fields[4];
        }

        // NVDA replacements can refer to captures relative to the rule's
        // outer group. For example, French dates speak all three components.
        String expand(Matcher match, int group) {
            if (word.indexOf('\\') < 0) {
                return word;
            }
            StringBuilder result = new StringBuilder();
            for (int i = 0; i < word.length(); i++) {
                char c = word.charAt(i);
                if (c != '\\') {
                    result.append(c);
                } else {
                    char ref = word.charAt(++i);
                    if (ref == '\\') {
                        result.append(ref);
                    } else {
                        String value = match.group(group + ref - '0');
                        if (value != null) {
                            result.append(value);
                        }
                    }
                }
            }
            return result.toString();
        }
    }

    private final Map<Integer, Rule> single = new HashMap<>();
    private final Map<String, Rule> multiple = new HashMap<>();
    private final List<String> longestFirst;
    private final Pattern context;
    private final List<Rule> groups = new ArrayList<>();

    NvdaSymbols(InputStream data, NvdaSymbols english) throws IOException {
        if (english != null) {
            single.putAll(english.single);
            multiple.putAll(english.multiple);
        }
        // Keep a single matcher for ordered context rules. Null slots
        // represent captures inside a rule, not separate alternatives.
        StringBuilder expressions = new StringBuilder();
        groups.add(null);
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(data, "UTF-8"))) {
            String line;
            while ((line = reader.readLine()) != null) {
                if (line.isEmpty() || line.startsWith("#")) {
                    continue;
                }
                String[] fields = line.split("\t");
                Rule rule = new Rule(fields);
                String key = fields[1];
                switch (fields[0]) {
                    case "control":
                        single.put(Integer.parseInt(key), rule);
                        break;
                    case "literal":
                        if (key.codePointCount(0, key.length()) == 1) {
                            single.put(key.codePointAt(0), rule);
                        } else {
                            multiple.put(key, rule);
                        }
                        break;
                    default:
                        if (expressions.length() != 0) {
                            expressions.append('|');
                        }
                        expressions.append('(').append(key).append(')');
                        groups.add(rule);
                        int count = Integer.parseInt(fields[0]);
                        for (int i = 1; i < count; ++i) {
                            groups.add(null);
                        }
                }
            }
        }
        // Android and the host JVM have different defaults for Unicode
        // character classes. In particular, Ту-154 must stay a model name.
        context = Pattern.compile(expressions.toString()
                .replace("\\w", "[\\p{L}\\p{M}\\p{N}_]")
                .replace("\\W", "[^\\p{L}\\p{M}\\p{N}_]")
                .replace("\\d", "\\p{Nd}").replace("\\D", "\\P{Nd}"));
        longestFirst = new ArrayList<>(multiple.keySet());
        Collections.sort(longestFirst, (a, b) -> b.length() - a.length());
    }

    UnicodeNormalization.Result prepare(String input, Level level, boolean normalize) {
        UnicodeNormalization.Result normalized = normalize ? UnicodeNormalization.normalize(input) : null;
        String text = normalized == null ? input : normalized.text;
        Output output = new Output(text);
        Matcher match = context.matcher(text);
        boolean found = match.find();
        int trailing = text.length();
        while (trailing > 0 && text.charAt(trailing - 1) == ' ') {
            --trailing;
        }

        for (int start = 0; start < text.length();) {
            while (found && match.start() < start) {
                found = match.find();
            }
            if (found && match.start() == start) {
                int group = 1;
                while (match.start(group) < 0) {
                    ++group;
                }
                Rule rule = groups.get(group);
                output.symbol(start, match.end(), rule, rule.expand(match, group), level);
                start = match.end();
                continue;
            }
            if (start == trailing && text.length() - trailing >= 2) {
                output.replace(start, text.length(), "");
                break;
            }
            int cp = text.codePointAt(start);
            int width = Character.charCount(cp);
            int end = start + width;
            Rule rule = single.get(cp);
            if (rule != null) {
                int run = end;
                while (run < text.length() && text.codePointAt(run) == cp) {
                    run += width;
                }
                int count = (run - start) / width;
                if (count >= 4) {
                    if (level.compareTo(rule.threshold) >= 0) {
                        output.replace(start, run, "  " + count + " " + rule.word + " ");
                    } else if (rule.preserve.equals("never")) {
                        output.replace(start, run, " ");
                    }
                    start = run;
                    continue;
                }
            }
            for (String literal : longestFirst) {
                if (text.startsWith(literal, start)) {
                    rule = multiple.get(literal);
                    end = start + literal.length();
                    break;
                }
            }
            if (rule != null) {
                output.symbol(start, end, rule, rule.word, level);
            }
            start = end;
        }
        return output.finish(normalized);
    }

    /** Lazily copy unchanged runs and map an expansion to the input it consumed. */
    private static final class Output {
        private final String text;
        private StringBuilder out;
        private int[] offsets;
        private int copied;

        Output(String text) {
            this.text = text;
        }

        void symbol(int start, int end, Rule rule, String word, Level level) {
            boolean speak = level.compareTo(rule.threshold) >= 0;
            boolean keep = rule.preserve.equals("always") || (!speak && rule.preserve.equals("norep"));
            if (speak && !word.isEmpty()) {
                replace(start, end, " " + word + (keep ? text.substring(start, end) : " "));
            } else if (!keep && (end != start + 1 || text.charAt(start) != ' ')) {
                replace(start, end, " ");
            }
        }

        private void copyUntil(int end) {
            for (; copied < end; ++copied) {
                offsets[out.length()] = copied;
                out.append(text.charAt(copied));
            }
        }

        void replace(int start, int end, String value) {
            if (out == null) {
                out = new StringBuilder(text.length());
                offsets = new int[text.length() + 1];
            }
            int needed = out.length() + start - copied + value.length() + text.length() - end + 1;
            if (needed > offsets.length) {
                offsets = Arrays.copyOf(offsets, Math.max(needed, offsets.length * 2));
            }
            copyUntil(start);
            int base = out.length();
            out.append(value);
            // Leading spaces have zero width. The first spoken word covers
            // the entire matched run, including repeated or astral symbols.
            int first = base;
            while (first < out.length() && out.charAt(first) == ' ') {
                ++first;
            }
            Arrays.fill(offsets, base, Math.min(first + 1, out.length()), start);
            Arrays.fill(offsets, Math.min(first + 1, out.length()), out.length(), end);
            copied = end;
        }

        UnicodeNormalization.Result finish(UnicodeNormalization.Result normalized) {
            if (out == null) {
                return normalized;
            }
            copyUntil(text.length());
            offsets[out.length()] = text.length();
            if (normalized != null) {
                for (int i = 0; i <= out.length(); ++i) {
                    offsets[i] = normalized.toOriginalOffset(offsets[i]);
                }
            }
            return new UnicodeNormalization.Result(out.toString(), Arrays.copyOf(offsets, out.length() + 1));
        }
    }
}
