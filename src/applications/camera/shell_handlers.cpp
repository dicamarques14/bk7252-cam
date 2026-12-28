#include "shell_handlers.h"
#include <stdio.h>
#include <string.h>

#include "board.h"

#include "shell/commands_common.h"
#include "shell/commands_platform.h"
#include "shell/commands_freertos.h"
#include "shell/commands_beken.h"
#include "shell/commands_wifi.h"
#include "shell/commands_telnet.h"
#include "shell/commands_flash_kv.h"
#include "shell/Parser.h"
#include "shell/Shell.h"
#include "app/config.h"
#include "app/main_task.h"
#include "app/motors.h"
#include "app/speaker.h"
#include "app/version.h"
#include "app/white_led.h"


static int help(__unused int intc, __unused const char *argv[]) {
    print_command_help(shell_handlers);
    return 0;
}

static int version(__unused int argc, __unused const char *argv[]) {
    print_version();
    return 0;
}

static int command_config_reset(__unused int argc, __unused const char *argv[]) {
    const int err = config_reset();
    if (err) {
        printf("config reset failed: %d\r\n", err);
        return 1;
    }
    main_task_config_changed();
    const uint8_t *mac = g_config.mac;
    printf("config reset, MAC: %02x:%02x:%02x:%02x:%02x:%02x\r\n", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return 0;
}

#ifdef MOTOR_PAN_PINS
static int command_motor(const int argc, const char *argv[]) {
    static constexpr const char *names[MOTOR_AXES] = {"pan", "tilt"};

    if (argc == 1) {
        const MotorState state = motor_state();
        for (int i = 0; i < MOTOR_AXES; i++) {
            printf("%s: %d, travel %d, %s\r\n", names[i], state.axes[i].position, state.axes[i].range,
                   state.axes[i].zeroed ? "zeroed" : "not zeroed");
        }
        printf("%s\r\n", state.moving ? "moving" : "idle");
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "stop") == 0) {
        motor_stop();
        return 0;
    }

    const bool zero = argc == 3 && strcmp(argv[1], "zero") == 0;
    for (int i = 0; i < MOTOR_AXES && argc == 3; i++) {
        if (strcmp(argv[zero ? 2 : 1], names[i]) != 0) continue;

        const auto axis = static_cast<MotorAxis>(i);
        if (zero) {
            if (motor_set_zero(axis)) return 0;
            printf("a motor is moving\r\n");
            return 1;
        }
        const auto cycles = take_int(argv[2]);
        if (cycles.is_err()) break;
        motor_move(axis, cycles.r);
        return 0;
    }

    printf("Usage: motor [stop | zero pan|tilt | pan|tilt <cycles>]\r\n");
    return 1;
}
#endif // MOTOR_PAN_PINS

#ifdef WHITE_LED_PIN
static int command_light(const int argc, const char *argv[]) {
    if (argc == 2 && strcmp(argv[1], "on") == 0) {
        white_led_set(true);
    } else if (argc == 2 && strcmp(argv[1], "off") == 0) {
        white_led_set(false);
    } else if (argc != 1) {
        printf("Usage: light [on|off]\r\n");
        return 1;
    }
    printf("light: %s\r\n", white_led_is_on() ? "on" : "off");
    return 0;
}
#endif // WHITE_LED_PIN

#ifdef SPEAKER_AMP_PIN
static int command_beep(const int argc, const char *argv[]) {
    const int hz = argc > 1 ? take_int(argv[1]).ok_or(0) : 1000;
    const int ms = argc > 2 ? take_int(argv[2]).ok_or(0) : 300;
    if (hz < 50 || hz > 3500 || ms < 1 || ms > 5000) {
        printf("Usage: beep [hz 50-3500] [ms 1-5000]\r\n");
        return 1;
    }
    if (!speaker_beep(hz, ms)) {
        printf("the speaker is busy or did not start\r\n");
        return 1;
    }
    return 0;
}
#endif // SPEAKER_AMP_PIN

const Shell::Handler shell_handlers[] = {
    {"help", help, "list the commands"},
    {"version", version, "print firmware version"},
    {"reboot", command_reboot, "perform reboot"},
    {"dump32", command_dump32, "32-bit word dump of memory: [addr]"},
    {"flash_dump", command_flash_dump, "hex dump flash: <addr> [size]"},
    {"chip_id", command_chip_id, "print chip and device IDs"},
    {"partitions", command_partitions, "find and print partitions table"},
    {"stack", command_stack, "mode stacks: address, size and usage"},
    {"tasks", command_tasks, "FreeRTOS tasks: state, stack and CPU use"},
    {"free", command_free, "heap statistics"},
    {"uptime", command_uptime, "time since boot"},
    {"date",command_date, "UTC date and time; -s to set"},
    {"go", command_jump, "jump to address: <addr|app|iram|bootloader>"},
    {"kv", command_flash_kv, "flash key-value store: <dump|erase>"},
    {"config_reset", command_config_reset, "reset the camera settings to defaults"},
    {"wifi", command_wifi, "Wi-Fi control; see wifi help"},
    {"ping", command_ping, "ICMP echo: <ip> [-c N] [-W ms]"},
    {"nslookup", command_nslookup, "DNS lookup: <name>"},
    {"connect", command_connect, "TCP client: <ip>:<port> [text]"},
    {"exit", command_telnet_exit, "close the Telnet session"},
    {"i2c", command_i2c, "I2C control; see i2c --help"},
    {"gpio", command_gpio, "GPIO control; run gpio for usage"},
    {"cpu_speed", command_cpu_speed, nullptr},
#ifdef MOTOR_PAN_PINS
    {"motor", command_motor, "pan and tilt: [stop | zero pan|tilt | pan|tilt <cycles>]"},
#endif
#ifdef WHITE_LED_PIN
    {"light", command_light, "white light: [on|off]"},
#endif
#ifdef SPEAKER_AMP_PIN
    {"beep", command_beep, "play a tone: [hz] [ms]"},
#endif
    // required at the end
    {nullptr, nullptr, nullptr},
};
