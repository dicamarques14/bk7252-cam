#pragma once

#include <stdint.h>

// The pan and tilt steppers, on MOTOR_PAN_PINS and MOTOR_TILT_PINS. Distances are in cycles of eight half-steps.
// Only one motor runs at a time, and no coil is left on after a move.
//
// There is no limit switch and the position is not known after a boot. Until motor_set_zero() is called for an axis,
// one move is at most MOTOR_BLIND_CYCLES long, so a move against the end stop is short. After it the axis stays
// inside its travel.

enum class MotorAxis : uint8_t { Pan, Tilt };

constexpr int MOTOR_AXES         = 2;
constexpr int MOTOR_BLIND_CYCLES = 32;

struct MotorState {
    bool moving;
    struct {
        int  position; // from the zero point, or from where the axis was at boot
        int  range;    // the whole travel
        bool zeroed;
    } axes[MOTOR_AXES];
};

// Starts the task that drives the coils. Call it once at boot; nothing moves.
void motors_start();

// Moves an axis by `cycles`, cut to what is allowed. Returns at once. A move that is still running, of any axis, is
// replaced.
void motor_move(MotorAxis axis, int cycles);

// Stops after the cycle under way, at most about 20 ms.
void motor_stop();

// Declares the present position to be the end stop on the negative side. Returns false while a motor moves.
bool motor_set_zero(MotorAxis axis);

MotorState motor_state();
