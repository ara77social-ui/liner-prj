#pragma once

#if defined(__ANDROID__)
#include <android/log.h>

#define HM_LOG_TAG "HorizonM"
#define HM_LOGD(fmt, ...) __android_log_print(ANDROID_LOG_DEBUG, HM_LOG_TAG, fmt, ##__VA_ARGS__)
#define HM_LOGI(fmt, ...) __android_log_print(ANDROID_LOG_INFO,  HM_LOG_TAG, fmt, ##__VA_ARGS__)
#define HM_LOGW(fmt, ...) __android_log_print(ANDROID_LOG_WARN,  HM_LOG_TAG, fmt, ##__VA_ARGS__)
#define HM_LOGE(fmt, ...) __android_log_print(ANDROID_LOG_ERROR, HM_LOG_TAG, fmt, ##__VA_ARGS__)
#else
#include <cstdio>

#define HM_LOGD(fmt, ...) std::fprintf(stdout, "[D][HorizonM] " fmt "\n", ##__VA_ARGS__)
#define HM_LOGI(fmt, ...) std::fprintf(stdout, "[I][HorizonM] " fmt "\n", ##__VA_ARGS__)
#define HM_LOGW(fmt, ...) std::fprintf(stderr, "[W][HorizonM] " fmt "\n", ##__VA_ARGS__)
#define HM_LOGE(fmt, ...) std::fprintf(stderr, "[E][HorizonM] " fmt "\n", ##__VA_ARGS__)
#endif
