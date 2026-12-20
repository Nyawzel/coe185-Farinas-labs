// main.c - Lab 11, simplified from the Lab 10 application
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
typedef enum { SCAN_RIGHT, SCAN_FRONT, CORNER_LEFT,
               CHECK_FRONT } RobotState;
volatile RobotState currentState = SCAN_RIGHT;

#define TARGET_DISTANCE_CM 30U // Desired right-wall distance
volatile uint16_t g_target_distance_cm = TARGET_DISTANCE_CM;
uint16_t EEMEM g_target_distance_eeprom;
// Small straight-driving trim; adjust by 2-5 PWM after a straight test.
#define LEFT_SPEED 90        // Base left motor PWM (0-255)
#define RIGHT_SPEED 85       // Base right motor PWM (0-255)
#define MIN_DRIVE_PWM 65     // Raise if a wheel stalls at low PWM

// Continuous wall correction (PWM units per cm).
#define WALL_KP 2
#define WALL_KD 2            // Gentler response to changes between scans
#define MAX_TREND_CM 2       // Limit the effect of noisy measurements
#define WALL_DEADBAND_MM 10  // Ignore small errors near the target
#define TREND_DEADBAND_MM 3  // Ignore small changes in noisy readings
#define MAX_LEFT_CORRECTION 10
#define MAX_RIGHT_CORRECTION 15  // Gentle, slightly stronger right steering
#define TURN_SPEED 125
#define FRONT_STOP_CM 35U     // Stop before an obstacle
#define SIDE_STOP_CM 12U      // Emergency wall clearance
#define UNKNOWN_FRONT_REDUCTION 8 // Slow both motors while preserving trim
#define TURN_45_MS 220UL      // Shorter pivot step; calibrate on the robot
#define SERVO_RIGHT 0
#define SERVO_FRONT 180
// Target time between front readings, including servo travel and echo time.
#define FRONT_NEAR_INTERVAL_MS 500UL
#define FRONT_MEDIUM_INTERVAL_MS 750UL
#define FRONT_FAR_INTERVAL_MS 1100UL
#define FRONT_VERY_FAR_INTERVAL_MS 1500UL
#define FRONT_SCAN_LEAD_MS 250UL // Start moving servo before next front check
#define SERVO_SETTLE_MS 200UL  // Increase if the sensor is still moving
#define PING_INTERVAL_MS 60UL
#define ECHO_TIMEOUT_MS 27UL
#define NO_ECHO 401U         // No echo: not a measured distance
#define SENSOR_FAULT 0U

void settings_load(void) {
    uint16_t saved_distance = eeprom_read_word(&g_target_distance_eeprom);
    // Replace any old EEPROM setting with the configured wall target.
    if (saved_distance != TARGET_DISTANCE_CM) {
        eeprom_update_word(&g_target_distance_eeprom, TARGET_DISTANCE_CM);
    }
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

static uint16_t right_cm, front_cm;
static uint32_t servo_time, ping_time, turn_time;
static uint8_t ping_pending;
static uint32_t last_front_at, front_interval_ms, previous_wall_at;
static uint8_t driving, wall_misses, front_unknown;
static uint16_t latest_range_mm, previous_wall_mm;
static uint8_t previous_wall_valid;
static int16_t last_correction;

// Point the sensor and wait for it to settle using the system tick.
static void look(uint8_t angle) {
    sensor_cancel();
    ping_pending = 0;
    servo_write(angle);
    servo_time = get_system_ticks();
}

// Return 1 when a new measurement is ready; otherwise return 0.
// The original Timer1 Input Capture driver still measures the echo.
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

static void start_scan(void) {
    motor_stop();
    motor_set_speed(0);
    driving = 0;
    previous_wall_valid = 0;
    wall_misses = 0;
    last_correction = 0;
    front_unknown = 0;
    front_interval_ms = FRONT_NEAR_INTERVAL_MS;
    currentState = SCAN_RIGHT;
    look(SERVO_RIGHT);
}

static uint8_t valid_distance(uint16_t cm) {
    return cm > SENSOR_FAULT && cm < NO_ECHO;
}

// Keep driving PWM within the usable range, without unsigned wraparound.
static uint8_t drive_pwm(int16_t pwm) {
    if (pwm < MIN_DRIVE_PWM) return MIN_DRIVE_PWM;
    if (pwm > 255) return 255;
    return (uint8_t)pwm;
}

// Apply the last steering correction while the sensor looks forward.
static void apply_steering(void) {
    int16_t reduction = front_unknown ? UNKNOWN_FRONT_REDUCTION : 0;
    int16_t left_base = LEFT_SPEED - reduction;
    int16_t right_base = RIGHT_SPEED - reduction;
    motor_set_speeds(drive_pwm(left_base + last_correction),
                     drive_pwm(right_base - last_correction));
    motor_forward();
}

// Adjust both wheel speeds on each valid right-wall measurement.
// Positive correction steers right; negative correction steers left.
static void wall_follower_fsm(uint32_t now) {
    int16_t error_mm = (int16_t)latest_range_mm -
                       (int16_t)(g_target_distance_cm * 10U);
    int16_t change_mm = previous_wall_valid ?
        (int16_t)latest_range_mm - (int16_t)previous_wall_mm : 0;
    // Scale the trend to a normal ping interval after a longer scan gap.
    uint32_t dt = now - previous_wall_at;
    if (previous_wall_valid && dt > PING_INTERVAL_MS)
        change_mm = (int16_t)(((int32_t)change_mm * (int32_t)PING_INTERVAL_MS) / (int32_t)dt);
    previous_wall_mm = latest_range_mm;
    previous_wall_at = now;
    previous_wall_valid = 1;

    if (change_mm > MAX_TREND_CM * 10) change_mm = MAX_TREND_CM * 10;
    if (change_mm < -MAX_TREND_CM * 10) change_mm = -MAX_TREND_CM * 10;

    // Suppress small errors and trends so the robot does not hunt around 30 cm.
    if (error_mm >= -WALL_DEADBAND_MM && error_mm <= WALL_DEADBAND_MM)
        error_mm = 0;
    if (change_mm >= -TREND_DEADBAND_MM && change_mm <= TREND_DEADBAND_MM)
        change_mm = 0;

    int32_t demand = (int32_t)WALL_KP * error_mm +
                     (int32_t)WALL_KD * change_mm;
    int16_t correction = (int16_t)((demand + (demand >= 0 ? 5 : -5)) / 10);
    if (correction > MAX_RIGHT_CORRECTION) correction = MAX_RIGHT_CORRECTION;
    if (correction < -MAX_LEFT_CORRECTION) correction = -MAX_LEFT_CORRECTION;

    last_correction = correction;
    if (driving) apply_steering();
}

// One approximate 45-degree pivot, followed by another front reading.
static void turn_corner(void) {
    motor_stop();
    driving = 0;
    currentState = CORNER_LEFT;
    look(SERVO_FRONT);
    motor_set_speed(TURN_SPEED);
    turn_time = get_system_ticks();
    motor_turn_left();
    // Point front during the pivot, then recheck after stopping.
    printf("Left pivot step\n");
}

// Farther measured front clearance gives more time for wall tracking.
// Missing echoes do not count as a measured clear path.
static uint32_t front_interval(uint16_t cm) {
    if (!valid_distance(cm) || cm < 60U) return FRONT_NEAR_INTERVAL_MS;
    if (cm < 100U) return FRONT_MEDIUM_INTERVAL_MS;
    if (cm < 150U) return FRONT_FAR_INTERVAL_MS;
    return FRONT_VERY_FAR_INTERVAL_MS;
}

// Keep moving while taking repeated wall readings between front checks.
// No calculated forward duration and no scheduled motor stops.
static void navigation_update(uint32_t now) {
    uint16_t cm;

    // Turn by one calibrated step, stop and check the front again.
    if (currentState == CORNER_LEFT) {
        if (now - turn_time >= TURN_45_MS) {
            motor_stop();
            motor_set_speed(0);
            currentState = CHECK_FRONT;
            look(SERVO_FRONT);
        }
        return;
    }

    // Revisit the front sooner near obstacles, later in measured open space.
    // Include the servo travel time in the front-check interval.
    if (driving && currentState == SCAN_RIGHT &&
        now - last_front_at >= front_interval_ms - FRONT_SCAN_LEAD_MS) {
        currentState = SCAN_FRONT;
        look(SERVO_FRONT);
        return;
    }

    if (!read_distance(now, &cm)) return;
    if (cm == SENSOR_FAULT) { start_scan(); return; }

    switch (currentState) {
        case SCAN_RIGHT:
            if (cm == NO_ECHO) {
                // Allow one missed side echo; do not hold a stale steering command.
                previous_wall_valid = 0;
                if (!driving || ++wall_misses >= 2 ||
                    !valid_distance(right_cm) || right_cm <= SIDE_STOP_CM + 3U) {
                    start_scan();
                    return;
                }
                last_correction = 0;
                apply_steering();
            } else {
                right_cm = cm;
                wall_misses = 0;
                if (cm <= SIDE_STOP_CM) {
                    printf("Side too close: %u cm\n", cm);
                    turn_corner();
                    return;
                }
                wall_follower_fsm(now);
            }
            // At startup, check the front before allowing any movement.
            // While driving, stay facing right and keep taking readings.
            if (!driving) {
                currentState = SCAN_FRONT;
                look(SERVO_FRONT);
            }
            break;

        case SCAN_FRONT:
            front_cm = cm;
            if (valid_distance(front_cm) && front_cm <= FRONT_STOP_CM) {
                printf("Front blocked: %u cm\n", front_cm);
                turn_corner();
                return;
            }
            // No front echo is unknown, not a measured clear path.
            // Drive cautiously only if the latest right reading is valid.
            front_unknown = (front_cm == NO_ECHO);
            if (front_unknown && (wall_misses || !valid_distance(right_cm))) {
                start_scan();
                return;
            }
            if (!driving) {
                last_correction = 0; // Start straight with calibrated motor trim.
                driving = 1;
            }
            apply_steering(); // Keep moving; retain the latest wall correction.
            last_front_at = now;
            front_interval_ms = front_interval(front_cm);
            currentState = SCAN_RIGHT;
            look(SERVO_RIGHT); // Take repeated wall readings until next front check.
            break;

        case CHECK_FRONT:
            if (valid_distance(cm) && cm <= FRONT_STOP_CM)
                turn_corner();
            else
                start_scan(); // Recheck both directions before driving again.
            break;

        case CORNER_LEFT:
            break;
    }
}

int main(void) {
    // Initialize the same Lab 10 drivers, plus the servo.
    uart_init();
    UCSR0B &= ~((1 << RXCIE0) | (1 << RXEN0)); // Autonomous, TX only
    stdout = uart_get_stream();
    system_tick_init();
    motor_init();
    sensor_init();
    servo_init(); // After sensor_init(): shares Timer1.
    motor_stop();
    sei();
    printf("Lab 11 - Adaptive Scan Wall Follower\n");
    settings_load();
    wdt_enable(WDTO_1S);
    start_scan();

    while (1) {
        navigation_update(get_system_ticks());
        // "Pat the dog" at the end of every loop iteration.
        wdt_reset();
    }
}
