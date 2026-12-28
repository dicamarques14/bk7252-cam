#pragma once

// Board print: XY-SA_V1.6 (lightbulb pan/tilt camera)
// UART2, Camera: GC0329 on I2C1, IR LEDs, white LEDs, 2 steppers, speaker, 1 button, 1 LED. Pins taken from the stock firmware.

#define BOARD_SOC_CHIP bk7221u

// The UART the console (stdio, shell, bootloader) runs on: 1 or 2.
// UART1 cannot be used: P10 is the speaker amplifier enable.
#define BOARD_STDIO_UART (2)

// Held low from the start of main(): pan motor P2-P5, tilt motor P15 P18 P24 P26, IR P6 P7,
// speaker amplifier P10, white LEDs P23. All of them are active high.
#define BOARD_OUTPUT_LOW_PINS {2, 3, 4, 5, 15, 18, 24, 26, 6, 7, 10, 23}

// The watchdog runs from before main() with this period, so a hang during the start still resets
// the chip into the bootloader. The watchdog task takes over with its own shorter period.
#define BOOT_WATCHDOG_MS (30000)

#define LED_PIN                 (13)
#define LED_PIN_INVERTED        (1)
// The stock firmware switches P6 together with P7. Here P6 stays low.
#define FLASHLIGHT_PIN          (7)
#define FLASHLIGHT_PIN_INVERTED (0)
#define WHITE_LED_PIN           (23)
#define WHITE_LED_PIN_INVERTED  (0)
// Light sensor, a digital input without a pull, as in the stock firmware. 1 = dark; the polarity is inferred.
#define LIGHT_SENSOR_PIN        (22)
// Enable of the 8002A amplifier, active high. The sound comes from the DAC of the chip.
#define SPEAKER_AMP_PIN         (10)
// Microphone: ctrl8 with bit 14 set, unlike the default of audio.c, and a digital gain above 0 dB (0x2D).
#define MIC_ANALOG_CTRL8        (0x0033587C)
#define MIC_DIGITAL_GAIN        (0x3A)
// No KEY_PWR_PIN: the board has no power key.
#define KEY_MODE_PIN            (19)

// Steppers behind the ULN2803: the coils in the order of the positive direction, and the travel in cycles of eight
// half-steps.
#define MOTOR_PAN_PINS   {2, 4, 3, 5}
#define MOTOR_PAN_RANGE  (508)
#define MOTOR_TILT_PINS  {26, 24, 18, 15}
// Real tilt end measured at 124 on the hardware.
#define MOTOR_TILT_RANGE (128)

#define CAMERA_POWER_METHOD      "VDDRAM"
#define CAMERA_POWER_VDDRAM_VOLT SCTRL_VDDRAM_3V3
#define CAMERA_I2C               "i2c1"

// 0x1FF000 holds the device ID and keys of the stock firmware. This sector is outside every
// partition of the bootloader and blank from the factory.
#define FLASH_KV_ADDR 0x140000u

// The bootloader's `download` partition and the address of its table entry. The partition holds the file system of
// the stock firmware, which an update overwrites. The RF calibration of this unit lies inside the partition: ota.cpp
// never writes from there on.
#define OTA_DOWNLOAD_ADDR           0x142000
#define OTA_DOWNLOAD_PARTITION_SIZE 0x0BC000
#define OTA_RF_CALIBRATION_ADDR     0x1E0000
#define OTA_DOWNLOAD_ENTRY_ADDR     0x00D4DC
