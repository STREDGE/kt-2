#pragma once
#if defined(__ANDROID__)
#include <android/log.h>
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TomskFist", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "TomskFist", __VA_ARGS__)
#else
#include <cstdio>
#define LOGI(...) (std::fprintf(stdout, __VA_ARGS__), std::fputc('\n', stdout))
#define LOGE(...) (std::fprintf(stderr, __VA_ARGS__), std::fputc('\n', stderr))
#endif
