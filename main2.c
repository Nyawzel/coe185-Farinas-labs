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
typedef enum { SCAN_RIGHT, SCAN_45, SCAN_FRONT, START_FORWARD,
               FORWARD, TURN_LEFT, TURN_RIGHT, CORNER_LEFT,
               CHECK_FRONT } RobotState;
volatile RobotState currentState = SCAN_RIGHT;

volatile uint16_t g_target_distance_cm = 15; // Default value
uint16_t EEMEM g_target_distance_eeprom;
#define DISTANCE_THRESHOLD_CM 6
#define MOTOR_SPEED 120      // Calibrate to 30 cm/s
#define INNER_SPEED 95        // Slower wheel during wall correction
#define TURN_SPEED 140
#define ROBOT_SPEED_CM_S 30UL
#define FRONT_STOP_CM 25U
#define FRONT_MARGIN_CM 20U
#define DIAGONAL_STOP_CM 10U
#define SIDE_STOP_CM 5U
#define MAX_FORWARD_MS 3000UL
#define CORRECTION_MS 350UL   // Rescan sooner after a wall correction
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
    uint16_t saved_distance = eeprom_read_word(&g_target_distance_eeprom);
    // Keep the stored target within the usable wall-following range.
    if (saved_distance == 0xFFFF || saved_distance < 10 || saved_distance > 24) {
        eeprom_update_word(&g_target_distance_eeprom, g_target_distance_cm);
    } else {
        g_target_distance_cm = saved_distance;
    }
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

static uint16_t right_cm, diagonal_cm, front_cm;
static uint32_t servo_time, ping_time, move_time, move_ms, turn_time;
static uint8_t ping_pending;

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
    currentState = SCAN_RIGHT;
    look(SERVO_RIGHT);
}

static uint8_t valid_distance(uint16_t cm) {
    return cm > SENSOR_FAULT && cm < NO_ECHO;
}

// Stop straight movement and correct the direction as soon as the wall
// distance leaves the allowed range. Both wheels still move forward.
void wall_follower_fsm(uint16_t distance_cm) {
    if (distance_cm == SENSOR_FAULT || distance_cm <= SIDE_STOP_CM) {
        start_scan();
        return;
    }
    if (distance_cm == NO_ECHO ||
        distance_cm > g_target_distance_cm + DISTANCE_THRESHOLD_CM) {
        currentState = TURN_RIGHT;
        motor_set_speeds(MOTOR_SPEED, INNER_SPEED);
    } else if (distance_cm + DISTANCE_THRESHOLD_CM < g_target_distance_cm) {
        currentState = TURN_LEFT;
        motor_set_speeds(INNER_SPEED, MOTOR_SPEED);
    } else {
        currentState = FORWARD;
        motor_set_speed(MOTOR_SPEED);
    }
    motor_forward();

    // After a correction, rescan front soon because heading has changed.
    if (currentState != FORWARD) {
        uint32_t elapsed = get_system_ticks() - move_time;
        if (move_ms > elapsed + CORRECTION_MS)
            move_ms = elapsed + CORRECTION_MS;
    }
}

// One approximate 45-degree pivot, followed by another front reading.
static void turn_corner(void) {
    motor_stop();
    currentState = CORNER_LEFT;
    motor_set_speed(TURN_SPEED);
    turn_time = get_system_ticks();
    motor_turn_left();
    // The sensor remains facing front throughout the pivot.
    printf("Turn left ~45 degrees\n");
}

// Original non-blocking superloop, with three scan positions added.
static void navigation_update(uint32_t now) {
    uint16_t cm;

    // Turn by one calibrated step, then stop and check front again.
    if (currentState == CORNER_LEFT) {
        if (now - turn_time >= TURN_45_MS) {
            motor_stop();
            motor_set_speed(0);
            currentState = CHECK_FRONT;
            look(SERVO_FRONT);
        }
        return;
    }

    // End forward movement when its distance-based time budget expires.
    if ((currentState == FORWARD || currentState == TURN_LEFT ||
         currentState == TURN_RIGHT) && now - move_time >= move_ms) {
        start_scan();
        return;
    }

    if (!read_distance(now, &cm)) return;
    if (cm == SENSOR_FAULT) { start_scan(); return; }

    switch (currentState) {
        case SCAN_RIGHT:
            right_cm = cm;
            currentState = SCAN_45;
            look(SERVO_45);
            break;

        case SCAN_45:
            diagonal_cm = cm;
            currentState = SCAN_FRONT;
            look(SERVO_FRONT);
            break;

        case SCAN_FRONT:
            front_cm = cm;
            printf("R:%u 45:%u F:%u cm\n", right_cm, diagonal_cm, front_cm);
            if (!valid_distance(right_cm) && !valid_distance(diagonal_cm) &&
                !valid_distance(front_cm)) {
                start_scan(); // No usable feedback in any direction.
            } else if (front_cm <= FRONT_STOP_CM ||
                       diagonal_cm <= DIAGONAL_STOP_CM || right_cm <= SIDE_STOP_CM) {
                turn_corner();
            } else {
                // Time = (front distance - stopping allowance) / speed.
                // Unknown front range permits only a short cautious step.
                move_ms = (front_cm == NO_ECHO) ? 500UL :
                    ((uint32_t)(front_cm - FRONT_MARGIN_CM) * 1000UL) / ROBOT_SPEED_CM_S;
                if (move_ms > MAX_FORWARD_MS) move_ms = MAX_FORWARD_MS;
                printf("Forward budget: %lu ms\n", (unsigned long)move_ms);
                currentState = START_FORWARD;
                look(SERVO_RIGHT); // Monitor the wall while driving.
            }
            break;

        case START_FORWARD:
            // Begin movement only after the servo has returned to the wall.
            move_time = get_system_ticks();
            wall_follower_fsm(cm);
            break;

        case FORWARD:
        case TURN_LEFT:
        case TURN_RIGHT:
            // Each right-side measurement may interrupt straight motion.
            wall_follower_fsm(cm);
            break;

        case CHECK_FRONT:
            if (cm <= FRONT_STOP_CM) turn_corner();
            else start_scan(); // Confirm clearance with a full scan.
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
    printf("Lab 11 - Simple Wall Follower\n");
    settings_load();
    wdt_enable(WDTO_1S);
    start_scan();

    while (1) {
        navigation_update(get_system_ticks());
        // "Pat the dog" at the end of every loop iteration.
        wdt_reset();
    }
}
