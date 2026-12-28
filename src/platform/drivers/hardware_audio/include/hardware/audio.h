#ifndef _HARDWARE_AUDIO_H
#define _HARDWARE_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The ADC and the DAC share clocks and set-up, so only one of them runs at a time. Take the block before either start,
// and give it back after the stop. audio_reserve() returns false while someone else has it.
bool audio_reserve(void);
void audio_release(void);

// Powers the microphone path and samples it at 8 kHz. The caller reads the FIFO at audio_adc_fifo_addr(), usually with
// a GDMA channel in GDMA_MODE_AUDIO that is already armed. Not safe to call from two tasks at once.
void audio_adc_start(void);
void audio_adc_stop(void);

// A 32-bit read takes one sample pair: the left channel, signed 16-bit, in the low half.
uint32_t audio_adc_fifo_addr(void);

// Powers the speaker path and plays at 8 kHz what is written to the FIFO at audio_dac_fifo_addr(), usually by a GDMA
// channel in GDMA_MODE_AUDIO that is already armed. An amplifier is for the caller to switch.
void audio_dac_start(void);
void audio_dac_stop(void);

// A 32-bit write is one sample pair, signed 16-bit: the left channel in the low half, the right one in the high half.
uint32_t audio_dac_fifo_addr(void);

#ifdef __cplusplus
}
#endif

#endif // _HARDWARE_AUDIO_H
