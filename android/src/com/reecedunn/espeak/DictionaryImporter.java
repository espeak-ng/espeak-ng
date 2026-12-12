/*
 * Copyright (C) 2026 eSpeak NG contributors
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

package com.reecedunn.espeak;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;

public final class DictionaryImporter {
    private static final String SUFFIX = "_dict";
    private static final String TEMPORARY_SUFFIX = ".tmp";

    private DictionaryImporter() {
    }

    public static boolean isDictionaryName(String name) {
        return name != null
                && name.length() > SUFFIX.length()
                && name.endsWith(SUFFIX)
                && name.indexOf('/') < 0
                && name.indexOf('\\') < 0
                && !name.startsWith(".");
    }

    public static boolean importDictionary(Context context, Uri source) {
        final String name = displayName(context, source);
        if (!isDictionaryName(name)) {
            return false;
        }
        try (InputStream stream = context.getContentResolver().openInputStream(source)) {
            if (stream == null) {
                return false;
            }
            return replace(new File(CheckVoiceData.getDataPath(context), name),
                    FileUtils.readBinary(new BufferedInputStream(stream)));
        } catch (IOException | SecurityException e) {
            return false;
        }
    }

    private static boolean replace(File destination, byte[] data) throws IOException {
        final File temporary = new File(destination.getPath() + TEMPORARY_SUFFIX);
        try {
            FileUtils.write(temporary, data);
            return temporary.renameTo(destination);
        } finally {
            temporary.delete();
        }
    }

    private static String displayName(Context context, Uri source) {
        try (Cursor cursor = context.getContentResolver().query(
                source, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                return cursor.getString(0);
            }
        } catch (RuntimeException e) {
            return null;
        }
        return null;
    }
}
