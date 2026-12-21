#ifndef UVC_STREAM_STATISTICS_H
#define UVC_STREAM_STATISTICS_H

#include <stdint.h>
#include <stdlib.h>

enum uvc_stat_field {
    UVC_STAT_NEGOTIATION, UVC_STAT_START, UVC_STAT_SPEED,
    UVC_STAT_REQUESTED, UVC_STAT_PROVIDED, UVC_STAT_ALT, UVC_STAT_MODE,
    UVC_STAT_BYTES, UVC_STAT_BAD, UVC_STAT_LAST_BAD,
    UVC_STAT_ERRORS, UVC_STAT_LAST_ERROR, UVC_STAT_FRAMES,
    UVC_STAT_DECODE, UVC_STAT_CONVERT, UVC_STAT_COUNT
};

typedef struct uvc_stream_statistics {
    unsigned references;
    int64_t values[UVC_STAT_COUNT] __attribute__((aligned(8)));
} uvc_stream_statistics_t;

static inline uvc_stream_statistics_t *uvc_stats_create(void) {
    uvc_stream_statistics_t *stats = (uvc_stream_statistics_t *) calloc(1, sizeof(*stats));
    if (stats) stats->references = 1;
    return stats;
}

static inline void uvc_stats_retain(uvc_stream_statistics_t *stats) {
    if (stats) __atomic_add_fetch(&stats->references, 1, __ATOMIC_RELAXED);
}

static inline void uvc_stats_release(uvc_stream_statistics_t *stats) {
    if (stats && __atomic_sub_fetch(&stats->references, 1, __ATOMIC_ACQ_REL) == 0) free(stats);
}

static inline int64_t uvc_stats_get(uvc_stream_statistics_t *stats, enum uvc_stat_field field) {
    return stats ? __atomic_load_n(&stats->values[field], __ATOMIC_RELAXED) : 0;
}

static inline void uvc_stats_set(uvc_stream_statistics_t *stats, enum uvc_stat_field field, int64_t value) {
    if (stats) __atomic_store_n(&stats->values[field], value, __ATOMIC_RELAXED);
}

static inline void uvc_stats_add(uvc_stream_statistics_t *stats, enum uvc_stat_field field, int64_t value) {
    if (stats) __atomic_fetch_add(&stats->values[field], value, __ATOMIC_RELAXED);
}

static inline void uvc_stats_bad(uvc_stream_statistics_t *stats, int status) {
    uvc_stats_set(stats, UVC_STAT_LAST_BAD, status);
    uvc_stats_add(stats, UVC_STAT_BAD, 1);
}

#endif
