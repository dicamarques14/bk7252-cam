#include "app/motors.h"

#include <sys/cdefs.h>

#include "board.h"

#ifdef MOTOR_PAN_PINS

#include <FreeRTOS.h>
#include <task.h>

#include "hardware/gpio.h"

#define count_of(x) (sizeof(x) / sizeof(x[0]))

// The step time of the stock firmware for moves to a stored position.
constexpr uint32_t STEP_MS = 2;
// The last step stays on for this long, so the rotor comes to rest.
constexpr uint32_t SETTLE_MS = 10;
// Kept free at both ends of the travel.
constexpr int END_MARGIN = 4;

constexpr unsigned COILS = 4;

// Half-steps, bit n = coil n. The stock firmware drives tilt with the complement of this table, three coils on in
// every other step. The field turns the same way with these, for less current.
static constexpr uint8_t HALF_STEPS[] = {0b0001, 0b0011, 0b0010, 0b0110, 0b0100, 0b1100, 0b1000, 0b1001};

static constexpr gpio_num_t PINS[MOTOR_AXES][COILS] = {MOTOR_PAN_PINS, MOTOR_TILT_PINS};
static constexpr int        RANGES[MOTOR_AXES]      = {MOTOR_PAN_RANGE, MOTOR_TILT_RANGE};

static TaskHandle_t s_task = nullptr;

// Changed only inside a critical section.
static int       s_position[MOTOR_AXES] = {};
static bool      s_zeroed[MOTOR_AXES]   = {};
static MotorAxis s_axis                 = MotorAxis::Pan;
static int       s_target               = 0; // of s_axis
static bool      s_moving               = false;

static void set_coils(const int axis, const uint8_t coils) {
    // Off before on, so no more coils are on than the step needs.
    for (unsigned i = 0; i < COILS; i++) {
        if (!(coils & (1u << i))) gpio_put(PINS[axis][i], false);
    }
    for (unsigned i = 0; i < COILS; i++) {
        if (coils & (1u << i)) gpio_put(PINS[axis][i], true);
    }
}

static __dead2 void motors_task(__unused void *params) {
    int powered = -1; // the axis with a coil on

    for (;;) {
        taskENTER_CRITICAL();
        const int axis  = static_cast<int>(s_axis);
        const int delta = s_target - s_position[axis];
        taskEXIT_CRITICAL();

        if (powered >= 0 && (delta == 0 || powered != axis)) {
            vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));
            set_coils(powered, 0);
            powered = -1;
            continue; // a new move may have come during the delay
        }

        if (delta == 0) {
            taskENTER_CRITICAL();
            const bool done = s_target == s_position[static_cast<int>(s_axis)];
            if (done) s_moving = false;
            taskEXIT_CRITICAL();
            if (done) ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }

        powered = axis;
        for (unsigned i = 0; i < count_of(HALF_STEPS); i++) {
            set_coils(axis, HALF_STEPS[delta > 0 ? i : count_of(HALF_STEPS) - 1 - i]);
            vTaskDelay(pdMS_TO_TICKS(STEP_MS));
        }

        taskENTER_CRITICAL();
        s_position[axis] += delta > 0 ? 1 : -1;
        taskEXIT_CRITICAL();
    }
}

static StaticTask_t s_task_tcb;
static StackType_t  s_task_stack[configMINIMAL_STACK_SIZE * 2];

void motors_start() {
    for (const auto &pins : PINS) {
        // The configuration write also clears the output level.
        for (const gpio_num_t pin : pins) gpio_config(pin, GPIO_OUT);
    }

    // clang-format off
    s_task = xTaskCreateStatic(
        motors_task,
        "motors",
        count_of(s_task_stack),
        nullptr,
        configMAX_PRIORITIES - 4,
        s_task_stack,
        &s_task_tcb
    );
    // clang-format on
}

static int clamp(const int value, const int low, const int high) {
    return value < low ? low : value > high ? high : value;
}

void motor_move(const MotorAxis axis, int cycles) {
    const int i = static_cast<int>(axis);

    taskENTER_CRITICAL();
    const int limit    = s_zeroed[i] ? RANGES[i] : MOTOR_BLIND_CYCLES;
    const int low      = s_zeroed[i] ? END_MARGIN : -RANGES[i];
    const int high     = s_zeroed[i] ? RANGES[i] - END_MARGIN : RANGES[i];
    const int position = s_position[i];

    int target = clamp(position + clamp(cycles, -limit, limit), low, high);
    // An axis that is outside the limits, as it is right after it was zeroed, never moves against the request.
    if (cycles == 0 || (cycles > 0 ? target < position : target > position)) target = position;

    s_axis   = axis;
    s_target = target;
    s_moving = true;
    taskEXIT_CRITICAL();

    xTaskNotifyGive(s_task);
}

void motor_stop() {
    taskENTER_CRITICAL();
    s_target = s_position[static_cast<int>(s_axis)];
    taskEXIT_CRITICAL();
}

bool motor_set_zero(const MotorAxis axis) {
    const int i = static_cast<int>(axis);

    taskENTER_CRITICAL();
    const bool idle = !s_moving;
    if (idle) {
        s_position[i] = 0;
        s_zeroed[i]   = true;
        s_target      = s_position[static_cast<int>(s_axis)];
    }
    taskEXIT_CRITICAL();
    return idle;
}

MotorState motor_state() {
    MotorState state;
    taskENTER_CRITICAL();
    state.moving = s_moving;
    for (int i = 0; i < MOTOR_AXES; i++) {
        state.axes[i].position = s_position[i];
        state.axes[i].range    = RANGES[i];
        state.axes[i].zeroed   = s_zeroed[i];
    }
    taskEXIT_CRITICAL();
    return state;
}

#else

void motors_start() {}

#endif // MOTOR_PAN_PINS
