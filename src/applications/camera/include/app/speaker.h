#pragma once

#include <stddef.h>
#include <stdint.h>

// The speaker behind the amplifier on SPEAKER_AMP_PIN: signed 16-bit samples, 8 kHz mono. The DAC and the amplifier
// run and the memory (about 10 KB) is taken only between speaker_start() and speaker_stop(). Not at the same time as
// the microphone.

constexpr uint32_t SPEAKER_SAMPLE_RATE = 8000;

// Returns false, leaving nothing on, when the speaker or the microphone is in use, or there is no memory or no DMA
// channel.
bool speaker_start();

// Hands over samples to play, waiting while the buffer (0.3 s) is full. Silence is played when they come too late.
// Returns false when the hardware does not take them.
bool speaker_write(const int16_t *samples, size_t count);

// Waits for the samples to end, then switches everything off. Only for the caller speaker_start() returned true to.
void speaker_stop();

// Plays a tone and returns when it has ended. Returns false when the speaker did not start.
bool speaker_beep(unsigned hz, unsigned ms);
