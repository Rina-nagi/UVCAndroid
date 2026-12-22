#include "usb_audio.h"
#include "libusb.h"
#include <android/log.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define TRANSFERS 4
#define PACKETS 8
#define QUEUE_MILLISECONDS 40

struct audio_slot {
    struct pikapo_usb_audio *owner;
    struct libusb_transfer *transfer;
    int pending;
};
struct pikapo_usb_audio {
    libusb_context *context;
    libusb_device_handle *handle;
    int fd, control_claimed, streaming_claimed, alternate_set;
    pikapo_audio_format format;
    pthread_mutex_t mutex;
    pthread_cond_t data;
    pthread_t thread;
    int has_thread, stopping, event_done, detached, pending;
    struct audio_slot slots[TRANSFERS];
    unsigned char *queue;
    size_t begin, size, limit;
    uint64_t reported_dropped;
    pikapo_audio_statistics statistics;
};

static void release_stream(pikapo_usb_audio *s) {
    for (int i = 0; i < TRANSFERS; i++) {
        struct libusb_transfer *t = s->slots[i].transfer;
        if (t) { free(t->buffer); libusb_free_transfer(t); }
    }
    if (s->alternate_set) libusb_set_interface_alt_setting(s->handle, s->format.streaming, 0);
    if (s->streaming_claimed) libusb_release_interface(s->handle, s->format.streaming);
    if (s->control_claimed) libusb_release_interface(s->handle, s->format.control);
    if (s->handle) libusb_close(s->handle);
    if (s->context) libusb_exit(s->context);
    if (s->fd >= 0) close(s->fd);
    pthread_cond_destroy(&s->data);
    pthread_mutex_destroy(&s->mutex);
    free(s->queue);
    free(s);
}
static void cancel_pending(pikapo_usb_audio *s) {
    for (int i = 0; i < TRANSFERS; i++)
        if (s->slots[i].pending) libusb_cancel_transfer(s->slots[i].transfer);
}
static void terminal(pikapo_usb_audio *s, int error) {
    if (!s->statistics.terminal) s->statistics.terminal = error;
    if (!s->stopping) { s->stopping = 1; cancel_pending(s); }
    pthread_cond_broadcast(&s->data);
}
static void append_packet(pikapo_usb_audio *s, const unsigned char *bytes, size_t count) {
    s->statistics.bytes += count;
    if (count > s->limit - s->size) {
        size_t dropped = (s->size + count - s->limit + 3) & ~(size_t)3;
        size_t queued = dropped < s->size ? dropped : s->size;
        s->begin = (s->begin + queued) % s->limit;
        s->size -= queued;
        bytes += dropped - queued;
        count -= dropped - queued;
        s->statistics.dropped += dropped;
    }
    size_t end = (s->begin + s->size) % s->limit;
    size_t first = count < s->limit - end ? count : s->limit - end;
    memcpy(s->queue + end, bytes, first);
    memcpy(s->queue, bytes + first, count - first);
    s->size += count;
}
static void receive_packets(pikapo_usb_audio *s, struct libusb_transfer *t) {
    for (int i = 0; i < t->num_iso_packets && !s->stopping; i++) {
        struct libusb_iso_packet_descriptor *p = &t->iso_packet_desc[i];
        if (p->status != LIBUSB_TRANSFER_COMPLETED || p->actual_length > p->length) {
            s->statistics.bad_packets++;
            continue;
        }
        unsigned char *bytes = libusb_get_iso_packet_buffer_simple(t, (unsigned int)i);
        if (bytes) append_packet(s, bytes, p->actual_length);
        else s->statistics.bad_packets++;
    }
}
static void LIBUSB_CALL audio_callback(struct libusb_transfer *t) {
    struct audio_slot *slot = t->user_data;
    pikapo_usb_audio *s = slot->owner;
    pthread_mutex_lock(&s->mutex);
    slot->pending = 0;
    s->pending--;
    if (!s->stopping) {
        if (t->status == LIBUSB_TRANSFER_COMPLETED) {
            receive_packets(s, t);
            if (!s->stopping) {
                int result = libusb_submit_transfer(t);
                if (result == 0) { slot->pending = 1; s->pending++; }
                else { s->statistics.transfer_errors++; if (result == LIBUSB_ERROR_NO_DEVICE) terminal(s, result); }
            }
        } else {
            if (t->status != LIBUSB_TRANSFER_CANCELLED) s->statistics.transfer_errors++;
            if (t->status == LIBUSB_TRANSFER_NO_DEVICE) terminal(s, LIBUSB_ERROR_NO_DEVICE);
        }
        if (!s->pending && !s->stopping) terminal(s, LIBUSB_ERROR_IO);
    }
    pthread_cond_broadcast(&s->data);
    pthread_mutex_unlock(&s->mutex);
}
static void *events(void *argument) {
    pikapo_usb_audio *s = argument;
    for (;;) {
        pthread_mutex_lock(&s->mutex);
        if (s->stopping && !s->pending) {
            s->event_done = 1;
            int detached = s->detached;
            pthread_cond_broadcast(&s->data);
            pthread_mutex_unlock(&s->mutex);
            if (detached) release_stream(s);
            return NULL;
        }
        pthread_mutex_unlock(&s->mutex);
        struct timeval timeout = {0, 20000};
        int result = libusb_handle_events_timeout_completed(s->context, &timeout, NULL);
        if (result < 0 && result != LIBUSB_ERROR_INTERRUPTED) {
            pthread_mutex_lock(&s->mutex);
            terminal(s, result);
            pthread_mutex_unlock(&s->mutex);
            usleep(20000);
        }
    }
}
static int claim(pikapo_usb_audio *s, int interface) {
    int result = libusb_detach_kernel_driver(s->handle, interface);
    if (result != 0 && result != LIBUSB_ERROR_NOT_FOUND) return result;
    return libusb_claim_interface(s->handle, interface);
}
static int prepare(pikapo_usb_audio *s, int *step) {
    int result = libusb_init(&s->context);
    if (result < 0) return result;
    result = libusb_wrap_sys_device(s->context, s->fd, &s->handle);
    if (result < 0) return result;
    *step = PIKAPO_AUDIO_CLAIM;
    result = claim(s, s->format.control);
    if (result < 0) return result;
    s->control_claimed = 1;
    result = claim(s, s->format.streaming);
    if (result < 0) return result;
    s->streaming_claimed = 1;
    *step = PIKAPO_AUDIO_ALTERNATE;
    result = libusb_set_interface_alt_setting(s->handle, s->format.streaming, s->format.alternate);
    if (result < 0) return result;
    s->alternate_set = 1;
    if (s->format.set_frequency) {
        *step = PIKAPO_AUDIO_FREQUENCY;
        unsigned char rate[3] = {s->format.rate & 255, (s->format.rate >> 8) & 255, (s->format.rate >> 16) & 255};
        result = libusb_control_transfer(s->handle, 0x22, 1, 0x100, s->format.endpoint, rate, 3, 100);
        if (result != 3) return result < 0 ? result : LIBUSB_ERROR_IO;
    }
    return 0;
}
static int submit(pikapo_usb_audio *s) {
    for (int i = 0; i < TRANSFERS; i++) {
        struct audio_slot *slot = &s->slots[i];
        slot->owner = s;
        slot->transfer = libusb_alloc_transfer(PACKETS);
        if (!slot->transfer) return LIBUSB_ERROR_NO_MEM;
        unsigned char *buffer = malloc((size_t)s->format.packet_bytes * PACKETS);
        if (!buffer) return LIBUSB_ERROR_NO_MEM;
        libusb_fill_iso_transfer(slot->transfer, s->handle, s->format.endpoint, buffer,
            s->format.packet_bytes * PACKETS, PACKETS, audio_callback, slot, 0);
        libusb_set_iso_packet_lengths(slot->transfer, s->format.packet_bytes);
    }
    if (pthread_create(&s->thread, NULL, events, s) != 0) return LIBUSB_ERROR_OTHER;
    s->has_thread = 1;
    int result = 0;
    pthread_mutex_lock(&s->mutex);
    for (int i = 0; i < TRANSFERS; i++) {
        result = libusb_submit_transfer(s->slots[i].transfer);
        if (result < 0) break;
        s->slots[i].pending = 1;
        s->pending++;
    }
    pthread_mutex_unlock(&s->mutex);
    return result;
}
pikapo_usb_audio *pikapo_audio_open(int fd, const pikapo_audio_format *format, int *step, int *error) {
    *step = PIKAPO_AUDIO_CONNECTION;
    *error = LIBUSB_ERROR_INVALID_PARAM;
    if (format->control < 0 || format->control > 255 || format->streaming < 0 || format->streaming > 255 ||
        format->control == format->streaming || format->alternate <= 0 || format->alternate > 255 ||
        format->endpoint < 0x81 || format->endpoint > 0x8f || format->packet_bytes < 1 || format->packet_bytes > 3072 ||
        format->rate <= 0 || format->rate > 0xffffff || (format->channels != 1 && format->channels != 2)) return NULL;
    pikapo_usb_audio *s = calloc(1, sizeof(*s));
    if (!s) { *error = LIBUSB_ERROR_NO_MEM; return NULL; }
    /* libusb_wrap_sys_device does not own the Android fd; callbacks may outlive Java close. */
    s->fd = fcntl(fd, F_DUPFD_CLOEXEC, 0);
    s->format = *format;
    pthread_mutex_init(&s->mutex, NULL);
    pthread_condattr_t condition;
    pthread_condattr_init(&condition);
    pthread_condattr_setclock(&condition, CLOCK_MONOTONIC);
    pthread_cond_init(&s->data, &condition);
    pthread_condattr_destroy(&condition);
    if (s->fd < 0) { *error = LIBUSB_ERROR_IO; release_stream(s); return NULL; }
    s->limit = ((((size_t)format->rate * format->channels * 2 * QUEUE_MILLISECONDS + 999) / 1000) + 3) & ~(size_t)3;
    s->queue = malloc(s->limit);
    if (!s->queue) { *error = LIBUSB_ERROR_NO_MEM; release_stream(s); return NULL; }
    *error = prepare(s, step);
    if (*error == 0) { *step = PIKAPO_AUDIO_SUBMIT; *error = submit(s); }
    if (*error < 0) { pikapo_audio_close(s); return NULL; }
    return s;
}
static struct timespec deadline(int millis) {
    struct timespec result;
    clock_gettime(CLOCK_MONOTONIC, &result);
    result.tv_nsec += millis * 1000000L;
    result.tv_sec += result.tv_nsec / 1000000000L;
    result.tv_nsec %= 1000000000L;
    return result;
}
static void report_dropped(pikapo_usb_audio *s) {
    uint64_t count = s->statistics.dropped - s->reported_dropped;
    if (!count) return;
    __android_log_print(ANDROID_LOG_WARN, "Pikapo", "采集卡声音缓冲丢了最旧的 %llu 字节（4 字节对齐；上限 %zu 字节），接着读",
        (unsigned long long)count, s->limit);
    s->reported_dropped = s->statistics.dropped;
}
int pikapo_audio_read(pikapo_usb_audio *s, unsigned char *buffer, size_t capacity) {
    struct timespec until = deadline(25);
    pthread_mutex_lock(&s->mutex);
    while (!s->size && !s->stopping) {
        if (pthread_cond_timedwait(&s->data, &s->mutex, &until) == ETIMEDOUT) break;
    }
    report_dropped(s);
    if (s->stopping) {
        int result = s->statistics.terminal ? s->statistics.terminal : LIBUSB_ERROR_INTERRUPTED;
        pthread_mutex_unlock(&s->mutex);
        return result;
    }
    size_t count = s->size < capacity ? s->size : capacity;
    size_t first = count < s->limit - s->begin ? count : s->limit - s->begin;
    memcpy(buffer, s->queue + s->begin, first);
    memcpy(buffer + first, s->queue, count - first);
    s->begin = (s->begin + count) % s->limit;
    s->size -= count;
    pthread_mutex_unlock(&s->mutex);
    return (int)count;
}
void pikapo_audio_stats(pikapo_usb_audio *s, pikapo_audio_statistics *statistics) {
    pthread_mutex_lock(&s->mutex);
    *statistics = s->statistics;
    pthread_mutex_unlock(&s->mutex);
}
void pikapo_audio_close(pikapo_usb_audio *s) {
    if (!s->has_thread) { release_stream(s); return; }
    struct timespec until = deadline(250);
    pthread_mutex_lock(&s->mutex);
    report_dropped(s);
    if (!s->stopping) { s->stopping = 1; cancel_pending(s); }
    pthread_cond_broadcast(&s->data);
    while (!s->event_done) {
        if (pthread_cond_timedwait(&s->data, &s->mutex, &until) == ETIMEDOUT) break;
    }
    int done = s->event_done;
    pthread_t thread = s->thread;
    if (!done) {
        s->detached = 1;
        __android_log_print(ANDROID_LOG_WARN, "Pikapo", "采集卡关声音等传输收尾到上限：还剩 %d 个，留给迟到回调", s->pending);
    }
    pthread_mutex_unlock(&s->mutex);
    if (done) { pthread_join(thread, NULL); release_stream(s); }
    else pthread_detach(thread);
}
