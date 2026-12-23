package com.example.platforminfo;

import android.app.Activity;
import android.graphics.Typeface;
import android.os.Bundle;
import android.widget.ScrollView;
import android.widget.TextView;

public class MainActivity extends Activity {

    static {
        // يحمّل libplatforminfo.so المبنية من كود C
        System.loadLibrary("platforminfo");
    }

    // الدالة مكتوبة بلغة C داخل jni_bridge.c
    private native String getReport(String workDir);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        TextView text = new TextView(this);
        text.setTypeface(Typeface.MONOSPACE);
        text.setTextSize(15);
        text.setTextIsSelectable(true);
        int pad = (int) (16 * getResources().getDisplayMetrics().density);
        text.setPadding(pad, pad, pad, pad);

        // نمرّر مجلد التطبيق الخاص ليكتب فيه البرنامج الملف platform_info.txt
        text.setText(getReport(getFilesDir().getAbsolutePath()));

        ScrollView scroll = new ScrollView(this);
        scroll.addView(text);
        setContentView(scroll);
    }
}
