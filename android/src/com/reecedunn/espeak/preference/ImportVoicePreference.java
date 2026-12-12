/*
 * Copyright (C) 2013 Reece H. Dunn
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

package com.reecedunn.espeak.preference;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.AsyncTask;
import android.preference.Preference;
import android.util.AttributeSet;
import android.widget.Toast;

import com.reecedunn.espeak.DictionaryImporter;
import com.reecedunn.espeak.DownloadVoiceData;
import com.reecedunn.espeak.R;

public class ImportVoicePreference extends Preference {
    public static final int REQUEST_CODE = 0x6469;

    public ImportVoicePreference(Context context, AttributeSet attrs, int defStyle) {
        super(context, attrs, defStyle);
        setLayoutResource(R.layout.information_view);
    }

    public ImportVoicePreference(Context context, AttributeSet attrs) {
        this(context, attrs, 0);
    }

    public ImportVoicePreference(Context context) {
        this(context, null);
    }

    public void setDescription(int resId) {
        callChangeListener(getContext().getString(resId));
    }

    @Override
    protected void onClick() {
        final Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        ((Activity) getContext()).startActivityForResult(intent, REQUEST_CODE);
    }

    public static void onActivityResult(final Context context, int requestCode, int resultCode, Intent data) {
        if (requestCode != REQUEST_CODE || resultCode != Activity.RESULT_OK || data == null) {
            return;
        }
        final Uri source = data.getData();
        if (source == null) {
            return;
        }
        new AsyncTask<Object, Object, Boolean>() {
            @Override
            protected Boolean doInBackground(Object... objects) {
                return DictionaryImporter.importDictionary(context, source);
            }

            @Override
            protected void onPostExecute(Boolean imported) {
                if (imported) {
                    context.sendBroadcast(new Intent(DownloadVoiceData.BROADCAST_LANGUAGES_UPDATED));
                } else {
                    Toast.makeText(context, R.string.import_voice_failed, Toast.LENGTH_LONG).show();
                }
            }
        }.execute();
    }
}
