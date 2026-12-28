#include "hardware/audio.h"
#include "board.h"
#include "hardware/icu.h"
#include "hardware/sctrl.h"
#include "platform/cpu.h"
#include "soc/audio.h"
#include "soc/sctrl.h"

#include <stdbool.h>

// Gain of the stock camera firmware; the maximum is 124.
#define MIC_PGA (99)

// Values of the stock camera firmware for the audio part of the analog die. ctrl8 starts with both ADC channels
// powered down (bits 20 and 21). A board can set its own ctrl8 and digital gain (0x2D is 0 dB) in board.h.
#ifndef MIC_ANALOG_CTRL8
#define MIC_ANALOG_CTRL8 (0x0033187C)
#endif
#ifndef MIC_DIGITAL_GAIN
#define MIC_DIGITAL_GAIN (0x2D)
#endif
#define ANALOG_CTRL8_VALUE  (MIC_ANALOG_CTRL8)
#define ANALOG_CTRL9_VALUE  (0x82204607)
#define ANALOG_CTRL10_VALUE (0x808011A7)

// The DAC part, from the stock firmware of the XY-SA_V1.6 board: ctrl8 with an analog gain of 26 and both ADC channels
// powered down, ctrl9 with the DAC channels, their drivers and the differential output on.
#define ANALOG_CTRL8_DAC_VALUE (0x00335868)
#define ANALOG_CTRL9_DAC_VALUE (0xE3A04647)
// Digital gain of the same firmware at its usual volume; 0x2D is 0 dB.
#define DAC_DIGITAL_GAIN (0x2A)

static bool s_reserved = false;

// Another task may use the same SPI link to the analog die, and a write that comes before the previous one has
// retired is lost, so the write and its wait are one step.
static void analog_write(volatile uint32_t *reg, const uint32_t value) {
    GLOBAL_INT_DECLARATION();
    GLOBAL_INT_DISABLE();
    sctrl_analog_set(reg, value);
    GLOBAL_INT_RESTORE();
}

static void analog_adc_power(const bool on) {
    typeof(hw_sctrl->analog_ctrl8) reg = {.v = ANALOG_CTRL8_VALUE};
    reg.adc_l_pwd                      = !on;
    reg.adc_r_pwd                      = !on;
    analog_write(&hw_sctrl->analog_ctrl8.v, reg.v);
}

static void analog_dac_mute(const bool mute) {
    typeof(hw_sctrl->analog_ctrl8) reg = {.v = ANALOG_CTRL8_DAC_VALUE};
    reg.dac_mute_en                    = mute;
    analog_write(&hw_sctrl->analog_ctrl8.v, reg.v);
}

bool audio_reserve(void) {
    GLOBAL_INT_DECLARATION();
    GLOBAL_INT_DISABLE();
    const bool reserved = !s_reserved;
    s_reserved          = true;
    GLOBAL_INT_RESTORE();
    return reserved;
}

void audio_release(void) { s_reserved = false; }

// Powers the block and leaves the ADC and the DAC off, both rates at 8 kHz.
static void audio_power_up(void) {
    icu_audio_power_up();
    sctrl_audio_block_enable(true);

    // All blocks off, both rates at 8 kHz.
    hw_audio->config.v = 0;
    for (unsigned i = 0; i < 3; i++) {
        hw_audio->dtmf_config[i] = 0;
    }
    hw_audio->dac_config0.v = 0;
    hw_audio->dac_config1   = 0;
    hw_audio->dac_config2   = 0;

    hw_write_fields(hw_audio->adc_config0,
        .hpf2_coef_b2 = 0x3A22,
        .hpf2_bypass = 1,
        .digital_gain = MIC_DIGITAL_GAIN,
    );
    hw_audio->adc_config1 = 0x8BBF3A22;
    hw_audio->adc_config2 = 0xC9E6751C;
    hw_audio->fifo_config = 0x210;
    hw_audio->agc_config0 = 0x4A019465;
    hw_audio->agc_config1 = 0x02016C01;

    typeof(hw_audio->agc_config2) agc = {.v = 0x0F020940};
    agc.manual_pga                    = MIC_PGA;
    hw_audio->agc_config2.v           = agc.v;

    hw_audio->extend_config.manual_fracmod     = 0;
    hw_audio->extend_config.dac_manual_fracmod = 0;
    hw_audio->fifo_status                      = hw_audio->fifo_status;

    analog_write(&hw_sctrl->analog_ctrl9.v, ANALOG_CTRL9_VALUE);
    analog_write(&hw_sctrl->analog_ctrl10.v, ANALOG_CTRL10_VALUE);
}

void audio_adc_start(void) {
    audio_power_up();

    hw_write_fields(hw_audio->config,
        .adc_en = 1,
        .line_in_en = 1,
    );
    analog_adc_power(true);
}

void audio_adc_stop(void) {
    analog_adc_power(false);
    hw_audio->config.v = 0;
    sctrl_audio_block_enable(false);
    icu_audio_power_down();
}

void audio_dac_start(void) {
    audio_power_up();
    analog_dac_mute(true);

    hw_write_fields(hw_audio->dac_config0,
        .hpf2_bypass = 1,
        .hpf1_bypass = 1,
        .digital_gain = DAC_DIGITAL_GAIN,
    );
    analog_write(&hw_sctrl->analog_ctrl9.v, ANALOG_CTRL9_DAC_VALUE);

    hw_write_fields(hw_audio->config,
        .dac_en = 1,
    );
    analog_dac_mute(false);
}

void audio_dac_stop(void) {
    analog_dac_mute(true);
    hw_audio->config.v = 0;
    analog_write(&hw_sctrl->analog_ctrl9.v, ANALOG_CTRL9_VALUE);
    sctrl_audio_block_enable(false);
    icu_audio_power_down();
}

uint32_t audio_dac_fifo_addr(void) { return (uint32_t)&hw_audio->dac_fifo; }

uint32_t audio_adc_fifo_addr(void) { return (uint32_t)&hw_audio->adc_fifo; }
