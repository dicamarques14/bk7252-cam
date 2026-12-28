#include "app/speaker.h"

#include "board.h"

#ifdef SPEAKER_AMP_PIN

#include <string.h>

#include <FreeRTOS.h>
#include <task.h>

#include "hardware/audio.h"
#include "hardware/gdma.h"
#include "hardware/gpio.h"

// The DMA reads one 32-bit word per sample, both channels, from a ring and interrupts after each chunk of 20 ms.
constexpr size_t CHUNK_SAMPLES = 160;
constexpr size_t CHUNKS        = 16;
constexpr size_t DMA_WORDS     = CHUNK_SAMPLES * CHUNKS;
constexpr size_t CHUNK_BYTES   = CHUNK_SAMPLES * sizeof(uint32_t);

// Silence before the first sample, and after a gap: time for the amplifier to wake up and for data to pile up.
constexpr uint32_t LEAD_SAMPLES = CHUNK_SAMPLES * 5;

constexpr uint32_t POLL_MS  = 10;
constexpr uint32_t STALL_MS = 1000; // longer than the whole ring

namespace {

struct Speaker {
    uint32_t          dma[DMA_WORDS]; // first, so it has the alignment of the heap block
    volatile uint32_t played;         // samples the DMA has read, in whole chunks
    uint32_t          written;        // where the next sample goes, counted like `played`
    int               channel;
};

Speaker *volatile g_speaker = nullptr;

// Runs in the DMA interrupt. Clears the chunk that was played, so it is silent if nothing new is written to it. Two
// chunks that end while interrupts are off, as during a flash erase, count as one; the sound may then be broken up
// until it ends.
void on_chunk(int) {
    Speaker *speaker = g_speaker;
    if (!speaker) return;

    const uint32_t played = speaker->played;
    memset(&speaker->dma[played % DMA_WORDS], 0, CHUNK_BYTES);
    speaker->played = played + CHUNK_SAMPLES;
}

} // namespace

bool speaker_start() {
    if (!audio_reserve()) return false;

    auto *speaker = static_cast<Speaker *>(pvPortMalloc(sizeof(Speaker)));
    if (!speaker) {
        audio_release();
        return false;
    }
    memset(speaker, 0, sizeof(Speaker));

    speaker->channel = gdma_reserve_channel();
    if (speaker->channel < 0) {
        vPortFree(speaker);
        audio_release();
        return false;
    }

    const auto          buffer = reinterpret_cast<uint32_t>(speaker->dma);
    const gdma_config_t config = {
        .src =
            {
                .mode          = GDMA_MODE_DTCM,
                .addr          = buffer,
                .loop_addr     = buffer,
                .loop_end_addr = buffer + sizeof(speaker->dma),
                .incr          = true,
                .dw            = GDMA_DATA_WIDTH_32,
                .interval      = 0,
            },
        .dst =
            {
                .mode          = GDMA_MODE_AUDIO,
                .addr          = audio_dac_fifo_addr(),
                .loop_addr     = 0,
                .loop_end_addr = 0,
                .incr          = false,
                .dw            = GDMA_DATA_WIDTH_32,
                .interval      = 0,
            },
        .repeat   = true,
        .finish   = on_chunk,
        .h_finish = nullptr,
    };

    g_speaker = speaker; // the interrupt may come from here on
    if (gdma_configure(speaker->channel, &config) != 0 || gdma_start(speaker->channel, CHUNK_BYTES) != 0) {
        g_speaker = nullptr;
        gdma_release_channel(speaker->channel);
        vPortFree(speaker);
        audio_release();
        return false;
    }

    audio_dac_start();
    gpio_config(SPEAKER_AMP_PIN, GPIO_OUT);
    gpio_put(SPEAKER_AMP_PIN, true);
    return true;
}

bool speaker_write(const int16_t *samples, size_t count) {
    Speaker *speaker = g_speaker;
    if (!speaker) return false;

    uint32_t waited = 0;
    while (count > 0) {
        const uint32_t played = speaker->played;

        // The chunk at `played` is on its way out, so the earliest place for a sample is the one after it.
        if (speaker->written < played + CHUNK_SAMPLES) speaker->written = played + LEAD_SAMPLES;

        size_t room = played + DMA_WORDS - speaker->written;
        if (room == 0) {
            if (waited >= STALL_MS) return false;
            vTaskDelay(pdMS_TO_TICKS(POLL_MS));
            waited += POLL_MS;
            continue;
        }
        waited = 0;

        if (room > count) room = count;
        for (size_t i = 0; i < room; i++) {
            const auto sample = static_cast<uint16_t>(samples[i]);

            speaker->dma[(speaker->written + i) % DMA_WORDS] = static_cast<uint32_t>(sample) << 16 | sample;
        }
        speaker->written += room;
        samples += room;
        count -= room;
    }
    return true;
}

void speaker_stop() {
    Speaker *speaker = g_speaker;
    if (!speaker) return;

    for (uint32_t waited = 0; speaker->played < speaker->written && waited < STALL_MS; waited += POLL_MS) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }

    gpio_put(SPEAKER_AMP_PIN, false);
    audio_dac_stop();
    gdma_stop(speaker->channel);
    g_speaker = nullptr;
    vTaskDelay(1); // a transfer under way still reads the buffer
    gdma_release_channel(speaker->channel);
    vPortFree(speaker);
    audio_release();
}

bool speaker_beep(const unsigned hz, const unsigned ms) {
    // One period of a sine at a quarter of full scale.
    static constexpr int16_t SINE[32] = {
        0, 1561,  3061,  4445,  5657,  6652,  7391,  7846,  8000,  7846,  7391,  6652,  5657,  4445,  3061,  1561,
        0, -1561, -3061, -4445, -5657, -6652, -7391, -7846, -8000, -7846, -7391, -6652, -5657, -4445, -3061, -1561,
    };

    if (!speaker_start()) return false;

    // The phase is a fraction of the period in 32 bits; the top five pick the table entry.
    const auto step  = static_cast<uint32_t>((static_cast<uint64_t>(hz) << 32) / SPEAKER_SAMPLE_RATE);
    uint32_t   phase = 0;
    bool       ok    = true;
    for (uint32_t left = ms * (SPEAKER_SAMPLE_RATE / 1000); left > 0 && ok;) {
        int16_t      block[64];
        const size_t count = left < 64 ? left : 64;
        for (size_t i = 0; i < count; i++) {
            block[i] = SINE[phase >> 27];
            phase += step;
        }
        ok = speaker_write(block, count);
        left -= count;
    }
    speaker_stop();
    return ok;
}

#endif // SPEAKER_AMP_PIN
