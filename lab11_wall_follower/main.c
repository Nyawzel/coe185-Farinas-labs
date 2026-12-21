// main.c - Lab 11: right-wall follower (simplified)
#include "drivers/uart.h"
#include "drivers/motor.h"
#include "drivers/sensor.h"
#include "drivers/servo.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <avr/eeprom.h>
#include <util/atomic.h>
#include <stdint.h>
#include <stdio.h>

// Disable a watchdog left running after a watchdog reset before main().
void watchdog_init_early(void) __attribute__((naked, used, section(".init3")));
void watchdog_init_early(void) {
    MCUSR = 0;
    wdt_disable();
}

// --- FSM and Robot Parameters ---
typedef enum { SCAN_RIGHT, SCAN_45, SCAN_FRONT, START_FORWARD,
               FORWARD, TURN_LEFT, TURN_RIGHT, CORNER_LEFT,
               CHECK_FRONT, CORNER_RIGHT } RobotState;
volatile RobotState currentState = SCAN_RIGHT;
#define TARGET_DISTANCE_CM 20U // Desired right-wall distance
volatile uint16_t g_target_distance_cm = TARGET_DISTANCE_CM;
uint16_t EEMEM g_target_distance_eeprom;
#define DISTANCE_THRESHOLD_CM 6
// Both motors start each forward segment at the same PWM.
#define LEFT_SPEED 75   // Base left motor PWM (0-255)
#define RIGHT_SPEED 90   // Base right motor PWM (0-255)
#define MIN_DRIVE_PWM 75     // Raise if a wheel stalls at low PWM

// Continuous wall correction (PWM units per cm).
#define WALL_KP 2
#define WALL_KD 2           // Respond to change since previous reading
#define MAX_TREND_CM 4       // Limit the effect of noisy measurements
#define MAX_LEFT_CORRECTION 25
#define MAX_RIGHT_CORRECTION 30  // Stronger right steering
#define TURN_SPEED 75
#define KICK_PWM 150
#define KICK_MS 80UL
#define ROBOT_SPEED_CM_S 30UL // Estimated speed for travel timing; calibrate.
#define FRONT_STOP_CM 5U
#define FRONT_MARGIN_CM 8U
#define DIAGONAL_STOP_CM 13U
#define SIDE_STOP_CM 10U
#define RIGHT_CLEAR_CM 30U
#define RIGHT_DIAGONAL_CLEAR_CM 25U
#define MAX_FORWARD_MS 2000UL // Three-second maximum forward segment
#define CORRECTION_MS 500UL   // Rescan sooner after a wall correction
#define TURN_45_MS 300UL     // Calibrate on the actual robot
#define SERVO_RIGHT 0
#define SERVO_45 90
#define SERVO_FRONT 180
#define SERVO_SETTLE_MS 300UL
#define PING_INTERVAL_MS 60UL
#define ECHO_TIMEOUT_MS 27UL
#define NO_ECHO 401U         // No echo: not a measured distance
#define SENSOR_FAULT 0U

void settings_load(void) {
    // eeprom_update_word already skips writes when the value is unchanged.
    eeprom_update_word(&g_target_distance_eeprom, TARGET_DISTANCE_CM);
    g_target_distance_cm = TARGET_DISTANCE_CM;
    printf("Target distance set to %u cm\n", g_target_distance_cm);
}

// This ISR is automatically called by the hardware every 1ms.
volatile uint32_t system_ticks = 0;
ISR(TIMER0_COMPA_vect) { system_ticks++; }

uint32_t get_system_ticks(void) {
    uint32_t ticks;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { ticks = system_ticks; }
    return ticks;
}

void system_tick_init(void) {
    // Timer0 CTC mode, 1ms system tick at 16 MHz.
    TCCR0A = (1 << WGM01);
    OCR0A = 249;
    TCCR0B = (1 << CS01) | (1 << CS00);
    TIMSK0 |= (1 << OCIE0A);
}

static uint16_t right_cm, diagonal_cm;
static uint32_t servo_time, ping_time, move_time, move_ms, turn_time;
static uint8_t ping_pending;
static uint16_t latest_range_mm, previous_wall_mm;
static uint8_t previous_wall_valid;
static uint8_t kick_active;
static uint8_t right_pivot_used;
static uint8_t resume_left, resume_right;

// Point the sensor and wait for it to settle using the system tick.
static void look(uint8_t angle) {
    sensor_cancel();
    ping_pending = 0;
    servo_write(angle);
    servo_time = get_system_ticks();
}

// Return 1 when a new measurement is ready; otherwise return 0.
static uint8_t read_distance(uint32_t now, uint16_t *cm) {
    if (now - servo_time < SERVO_SETTLE_MS) return 0;
    if (ping_pending) {
        if (sensor_is_measurement_complete()) {
            uint16_t width = sensor_get_pulse_width();
            *cm = width / 116U;
            // Keep sub-centimeter resolution for steering; scans still use cm.
            latest_range_mm = (uint16_t)(((uint32_t)width * 10UL) / 116UL);
            if (*cm > 400) *cm = NO_ECHO;
        } else if (now - ping_time >= ECHO_TIMEOUT_MS) {
            sensor_cancel();
            *cm = NO_ECHO;
        } else return 0;
        ping_pending = 0;
        return 1;
    }
    if (now - ping_time < PING_INTERVAL_MS) return 0;
    ping_time = now;
    if (PINB & (1 << PB0)) { // Echo already high: do not trigger.
        *cm = SENSOR_FAULT;
        return 1;
    }
    sensor_trigger();
    ping_pending = 1;
    return 0;
}

// Enter a scanning state and point the sensor in the required direction.
static void scan_at(RobotState state, uint8_t angle) {
    currentState = state;
    look(angle);
}

static void stop_robot(void) {
    kick_active = 0;
    motor_stop();
    motor_set_speed(0);
}

static void start_scan(void) {
    stop_robot();
    previous_wall_valid = 0;
    scan_at(SCAN_RIGHT, SERVO_RIGHT);
}

static uint8_t valid_distance(uint16_t cm) {
    return cm > SENSOR_FAULT && cm < NO_ECHO;
}

// Limit a value to the specified range.
static int16_t clamp(int16_t value, int16_t low, int16_t high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

// Save the latest valid wall reading for the next correction.
static void remember_wall(void) {
    previous_wall_mm = latest_range_mm;
    previous_wall_valid = 1;
}

// PD steering: positive correction turns right, negative turns left.
void wall_follower_fsm(uint16_t cm) {
    if (cm == SENSOR_FAULT || cm <= SIDE_STOP_CM) {
        start_scan();
        return;
    }
    if (cm == NO_ECHO) {
        // Allow one missed echo if the last wall reading was safe.
        if (currentState != START_FORWARD && previous_wall_valid &&
            previous_wall_mm / 10U > SIDE_STOP_CM + 3U) {
            previous_wall_valid = 0;
        } else start_scan();
        return;
    }

    int16_t error_mm = (int16_t)latest_range_mm -
                       (int16_t)(g_target_distance_cm * 10U);
    int16_t change_mm = previous_wall_valid ?
        (int16_t)latest_range_mm - (int16_t)previous_wall_mm : 0;
    remember_wall();
    change_mm = clamp(change_mm, -MAX_TREND_CM * 10, MAX_TREND_CM * 10);

    // Calculate the correction in PWM units, rounding to the nearest unit.
    int32_t demand = (int32_t)WALL_KP * error_mm +
                     (int32_t)WALL_KD * change_mm;
    int16_t correction = (int16_t)((demand + (demand >= 0 ? 5 : -5)) / 10);
    if (correction > 0) correction += correction / 3;
    correction = clamp(correction, -MAX_LEFT_CORRECTION, MAX_RIGHT_CORRECTION);

    resume_left = clamp(LEFT_SPEED + correction, MIN_DRIVE_PWM, 255);
    resume_right = clamp(RIGHT_SPEED - correction, MIN_DRIVE_PWM, 255);
    if (!kick_active) motor_set_speeds(resume_left, resume_right);
    motor_forward();
    currentState = correction > 0 ? TURN_RIGHT :
                   correction < 0 ? TURN_LEFT : FORWARD;

    // Large distance errors shorten the movement budget before rescanning.
    int16_t error = (int16_t)cm - (int16_t)g_target_distance_cm;
    if (error > DISTANCE_THRESHOLD_CM || error < -DISTANCE_THRESHOLD_CM) {
        uint32_t limit = get_system_ticks() - move_time + CORRECTION_MS;
        if (move_ms > limit) move_ms = limit;
    }
}

// Estimate travel time, leaving the same stopping margin and 3-second cap.
static uint32_t forward_budget(uint16_t front_cm) {
    if (front_cm == NO_ECHO) return 500UL;
    uint32_t safe_ms = ((uint32_t)(latest_range_mm - FRONT_MARGIN_CM * 10U)
                        * 100UL) / ROBOT_SPEED_CM_S;
    return safe_ms > MAX_FORWARD_MS ? MAX_FORWARD_MS : safe_ms;
}

// One approximate 45-degree pivot, followed by another front reading.
static void turn_corner(void) {
    motor_stop();
    currentState = CORNER_LEFT;
    motor_set_speed(KICK_PWM);
    kick_active = 1;
    turn_time = get_system_ticks();
    motor_turn_left();
    printf("Turn left ~45 degrees\n");
}

// Right pivot uses the same initial kick and timing as the left pivot.
static void turn_corner_right(void) {
    motor_stop();
    currentState = CORNER_RIGHT;
    right_pivot_used = 1;
    motor_set_speed(KICK_PWM);
    kick_active = 1;
    turn_time = get_system_ticks();
    motor_turn_right();
    printf("Turn right ~45 degrees\n");
}

// Navigation FSM: scan, move, correct, and turn.
static void navigation_update(uint32_t now) {
    uint16_t cm;

    if (currentState == CORNER_LEFT || currentState == CORNER_RIGHT) {
        if (now - turn_time >= TURN_45_MS) {
            uint8_t was_right = (currentState == CORNER_RIGHT);
            stop_robot();
            if (was_right) start_scan();
            else scan_at(CHECK_FRONT, SERVO_FRONT);
        } else if (kick_active && now - turn_time >= KICK_MS) {
            motor_set_speed(TURN_SPEED);
            kick_active = 0;
        }
        return;
    }

    if ((currentState == FORWARD || currentState == TURN_LEFT ||
         currentState == TURN_RIGHT) && now - move_time >= move_ms) {
        start_scan();
        return;
    }

    if (kick_active && (currentState == FORWARD || currentState == TURN_LEFT ||
                        currentState == TURN_RIGHT) && now - move_time >= KICK_MS) {
        motor_set_speeds(resume_left, resume_right);
        kick_active = 0;
    }

    if (!read_distance(now, &cm)) return;
    if (cm == SENSOR_FAULT) {
        start_scan();
        return;
    }

    switch (currentState) {
        case SCAN_RIGHT:
            right_cm = cm;
            scan_at(SCAN_45, SERVO_45);
            break;

        case SCAN_45:
            diagonal_cm = cm;
            scan_at(SCAN_FRONT, SERVO_FRONT);
            break;

        case SCAN_FRONT:
            printf("R:%u 45:%u F:%u cm\n", right_cm, diagonal_cm, cm);
            // All directions returned no echo: cautiously advance, then rescan.
            if (right_cm == NO_ECHO && diagonal_cm == NO_ECHO &&
                cm == NO_ECHO) {
                move_ms = 200UL;
                look(SERVO_RIGHT);
                move_time = get_system_ticks();
                currentState = FORWARD;
                previous_wall_valid = 0;
                resume_left = LEFT_SPEED;
                resume_right = RIGHT_SPEED;
                kick_active = 1;
                motor_set_speeds(KICK_PWM, KICK_PWM);
                motor_forward();
                break;
            }
            if (!valid_distance(right_cm) && !valid_distance(diagonal_cm) &&
                !valid_distance(cm)) {
                start_scan(); // No usable feedback in any direction.
            } else if (!right_pivot_used && cm <= FRONT_STOP_CM &&
                       valid_distance(right_cm) && valid_distance(diagonal_cm) &&
                       right_cm >= RIGHT_CLEAR_CM &&
                       diagonal_cm >= RIGHT_DIAGONAL_CLEAR_CM) {
                turn_corner_right();
            } else if (cm <= FRONT_STOP_CM ||
                       diagonal_cm <= DIAGONAL_STOP_CM || right_cm <= SIDE_STOP_CM) {
                turn_corner();
            } else {
                move_ms = forward_budget(cm);
                printf("Forward budget: %lu ms\n", (unsigned long)move_ms);
                scan_at(START_FORWARD, SERVO_RIGHT);
            }
            break;

        case START_FORWARD:
            // Start with equal PWM, then correct on the next reading.
            if (!valid_distance(cm) || cm <= SIDE_STOP_CM) {
                start_scan();
                break;
            }
            remember_wall();
            right_pivot_used = 0;
            move_time = get_system_ticks();
            currentState = FORWARD;
            resume_left = LEFT_SPEED;
            resume_right = RIGHT_SPEED;
            kick_active = 1;
            motor_set_speeds(KICK_PWM, KICK_PWM);
            motor_forward();
            break;

        case FORWARD:
        case TURN_LEFT:
        case TURN_RIGHT:
            wall_follower_fsm(cm);
            break;

        case CHECK_FRONT:
            if (cm <= FRONT_STOP_CM) turn_corner();
            else start_scan(); // Confirm clearance with a full scan.
            break;

        case CORNER_LEFT:
        case CORNER_RIGHT:
            break;
    }
}

int main(void) {
    uart_init();
    UCSR0B &= ~((1 << RXCIE0) | (1 << RXEN0)); // Autonomous, TX only
    stdout = uart_get_stream();
    system_tick_init();
    motor_init();
    sensor_init();
    servo_init(); // After sensor_init(): shares Timer1.
    motor_stop();
    sei();
    printf("Lab 11 - Simple Wall Follower\n");
    settings_load();
    wdt_enable(WDTO_1S);
    start_scan();

    while (1) {
        navigation_update(get_system_ticks());
        wdt_reset();
    }
}
