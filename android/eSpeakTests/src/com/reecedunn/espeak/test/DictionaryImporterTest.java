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

package com.reecedunn.espeak.test;

import android.content.ContentResolver;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.res.AssetFileDescriptor;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.test.mock.MockContentProvider;
import android.test.mock.MockContentResolver;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;

import com.reecedunn.espeak.CheckVoiceData;
import com.reecedunn.espeak.DictionaryImporter;
import com.reecedunn.espeak.FileUtils;

import org.junit.After;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

import static org.hamcrest.MatcherAssert.assertThat;
import static org.hamcrest.Matchers.*;

@RunWith(AndroidJUnit4.class)
public class DictionaryImporterTest
{
    private static final String AUTHORITY = "test.dictionary";

    private static final class ServedFile extends MockContentProvider
    {
        private final String name;
        private final File content;

        ServedFile(Context context, String name, byte[] data) throws IOException
        {
            super(context);
            this.name = name;
            if (data == null) {
                this.content = null;
            } else {
                this.content = File.createTempFile("served", null, context.getCacheDir());
                FileUtils.write(this.content, data);
            }
        }

        @Override
        public Cursor query(Uri uri, String[] projection, String selection, String[] args, String order)
        {
            final MatrixCursor cursor = new MatrixCursor(new String[] { OpenableColumns.DISPLAY_NAME });
            cursor.addRow(new Object[] { name });
            return cursor;
        }

        @Override
        public AssetFileDescriptor openTypedAssetFile(Uri uri, String mimeType, Bundle opts)
        {
            return open();
        }

        @Override
        public AssetFileDescriptor openTypedAssetFile(Uri uri, String mimeType, Bundle opts, CancellationSignal signal)
        {
            return open();
        }

        private AssetFileDescriptor open()
        {
            if (content == null) {
                throw new SecurityException("access denied");
            }
            try {
                return new AssetFileDescriptor(
                        ParcelFileDescriptor.open(content, ParcelFileDescriptor.MODE_READ_ONLY),
                        0, AssetFileDescriptor.UNKNOWN_LENGTH);
            } catch (FileNotFoundException e) {
                throw new IllegalStateException(e);
            }
        }
    }

    private Context target;
    private Context context;

    @Before
    public void setUp()
    {
        target = InstrumentationRegistry.getInstrumentation().getTargetContext();
        final MockContentResolver resolver = new MockContentResolver(target);
        context = new ContextWrapper(target) {
            @Override
            public ContentResolver getContentResolver()
            {
                return resolver;
            }

            @Override
            public File getDir(String name, int mode)
            {
                return super.getDir("test_" + name, mode);
            }
        };
        FileUtils.rmdir(dataPath());
        dataPath().mkdirs();
    }

    @After
    public void tearDown()
    {
        if (context != null) {
            FileUtils.rmdir(dataPath());
        }
    }

    private File dataPath()
    {
        return CheckVoiceData.getDataPath(context);
    }

    private Uri serve(String name, byte[] data) throws IOException
    {
        final MockContentResolver resolver = (MockContentResolver) context.getContentResolver();
        resolver.addProvider(AUTHORITY, new ServedFile(target, name, data));
        return Uri.parse("content://" + AUTHORITY + "/document");
    }

    @Test
    public void testAcceptsDictionaryName()
    {
        assertThat(DictionaryImporter.isDictionaryName("fa_dict"), is(true));
    }

    @Test
    public void testRejectsOtherNames()
    {
        assertThat(DictionaryImporter.isDictionaryName(null), is(false));
        assertThat(DictionaryImporter.isDictionaryName("_dict"), is(false));
        assertThat(DictionaryImporter.isDictionaryName("fa_rules"), is(false));
        assertThat(DictionaryImporter.isDictionaryName("fa_dict.txt"), is(false));
    }

    @Test
    public void testImportCopiesTheFile() throws Exception
    {
        final byte[] data = { 1, 2, 3, 4, 5 };
        assertThat(DictionaryImporter.importDictionary(context, serve("zz_dict", data)), is(true));
        assertThat(FileUtils.readBinary(new File(dataPath(), "zz_dict")), is(data));
        assertThat(new File(dataPath(), "zz_dict.tmp").exists(), is(false));
    }

    @Test
    public void testImportReplacesAnExistingFile() throws Exception
    {
        FileUtils.write(new File(dataPath(), "zz_dict"), new byte[] { 9, 9, 9, 9, 9, 9, 9 });
        final byte[] data = { 1, 2 };
        assertThat(DictionaryImporter.importDictionary(context, serve("zz_dict", data)), is(true));
        assertThat(FileUtils.readBinary(new File(dataPath(), "zz_dict")), is(data));
    }

    @Test
    public void testImportRejectsAnotherFileName() throws Exception
    {
        assertThat(DictionaryImporter.importDictionary(context, serve("zz_rules", new byte[] { 1 })), is(false));
        assertThat(new File(dataPath(), "zz_rules").exists(), is(false));
    }

    @Test
    public void testImportKeepsTheOldFileWhenAccessIsDenied() throws Exception
    {
        final byte[] old = { 7, 7, 7 };
        FileUtils.write(new File(dataPath(), "zz_dict"), old);
        assertThat(DictionaryImporter.importDictionary(context, serve("zz_dict", null)), is(false));
        assertThat(FileUtils.readBinary(new File(dataPath(), "zz_dict")), is(old));
    }

    @Test
    public void testImportRemovesTheTemporaryFileWhenTheReplaceFails() throws Exception
    {
        final File blocker = new File(dataPath(), "zz_dict");
        assertThat(new File(blocker, "child").mkdirs(), is(true));
        assertThat(DictionaryImporter.importDictionary(context, serve("zz_dict", new byte[] { 1 })), is(false));
        assertThat(new File(dataPath(), "zz_dict.tmp").exists(), is(false));
    }

    @Test
    public void testRejectsPathSeparatorsAndHiddenNames()
    {
        assertThat(DictionaryImporter.isDictionaryName("../fa_dict"), is(false));
        assertThat(DictionaryImporter.isDictionaryName("a\\fa_dict"), is(false));
        assertThat(DictionaryImporter.isDictionaryName(".fa_dict"), is(false));
    }
}
