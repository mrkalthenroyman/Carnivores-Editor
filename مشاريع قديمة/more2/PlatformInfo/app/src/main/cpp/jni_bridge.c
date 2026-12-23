/*
 * jni_bridge.c
 * ------------
 * التطبيقات على أندرويد لا تبدأ من main()، بل من Java.
 * لذلك نضمّن main.c كما هو (بدون أي تعديل) بعد إعادة تسمية main،
 * ثم نوفر دالة JNI تستدعيه وتعيد نص التقرير إلى Java.
 */
#include <jni.h>
#include <stdio.h>
#include <unistd.h>

/* نعيد تسمية main لتصبح دالة عادية نستدعيها بأنفسنا */
#define main platform_info_main
#include "main.c"
#undef main

JNIEXPORT jstring JNICALL
Java_com_example_platforminfo_MainActivity_getReport(JNIEnv *env, jobject thiz, jstring work_dir)
{
    char buffer[2048];
    size_t length;
    FILE *file;
    const char *path;

    (void)thiz;

    /* على أندرويد المجلد الحالي للقراءة فقط، فننتقل إلى مجلد التطبيق الخاص */
    path = (*env)->GetStringUTFChars(env, work_dir, NULL);
    if (path == NULL)
    {
        return NULL;
    }
    if (chdir(path) != 0)
    {
        (*env)->ReleaseStringUTFChars(env, work_dir, path);
        return (*env)->NewStringUTF(env, "Error: cannot enter app directory");
    }
    (*env)->ReleaseStringUTFChars(env, work_dir, path);

    /* نشغّل برنامجك الأصلي: يجمع المعلومات ويكتب platform_info.txt */
    if (platform_info_main() != 0)
    {
        return (*env)->NewStringUTF(env, "Error: platform_info_main failed");
    }

    /* نقرأ الملف الذي أنشأه البرنامج لنعرضه في الشاشة */
    file = fopen(OUTPUT_FILE_NAME, "r");
    if (file == NULL)
    {
        return (*env)->NewStringUTF(env, "Error: cannot read report file");
    }
    length = fread(buffer, 1, sizeof(buffer) - 1, file);
    buffer[length] = '\0';
    fclose(file);

    return (*env)->NewStringUTF(env, buffer);
}
