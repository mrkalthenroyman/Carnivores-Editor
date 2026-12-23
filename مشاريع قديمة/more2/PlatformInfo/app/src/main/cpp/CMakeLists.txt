cmake_minimum_required(VERSION 3.22.1)
project(platforminfo C)

# main.c يُضمَّن من داخل jni_bridge.c، لذلك نترجم ملف الجسر فقط
add_library(platforminfo SHARED jni_bridge.c)

target_compile_options(platforminfo PRIVATE -Wall -Wextra)
