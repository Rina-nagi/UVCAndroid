#ifndef PIKAPO_USB_AUDIO_H
#define PIKAPO_USB_AUDIO_H
#include <stddef.h>
#include <stdint.h>

typedef struct pikapo_usb_audio pikapo_usb_audio;
typedef struct {
    int control, streaming, alternate, endpoint, packet_bytes, rate, channels, set_frequency;
} pikapo_audio_format;
typedef struct {
    uint64_t bytes, bad_packets, transfer_errors, dropped;
    int terminal;
} pikapo_audio_statistics;
enum pikapo_audio_step { PIKAPO_AUDIO_CONNECTION, PIKAPO_AUDIO_CLAIM, PIKAPO_AUDIO_ALTERNATE,
    PIKAPO_AUDIO_FREQUENCY, PIKAPO_AUDIO_SUBMIT };

pikapo_usb_audio *pikapo_audio_open(int fd, const pikapo_audio_format *format, int *step, int *error);
int pikapo_audio_read(pikapo_usb_audio *stream, unsigned char *buffer, size_t capacity);
void pikapo_audio_stats(pikapo_usb_audio *stream, pikapo_audio_statistics *statistics);
void pikapo_audio_close(pikapo_usb_audio *stream);
#endif
