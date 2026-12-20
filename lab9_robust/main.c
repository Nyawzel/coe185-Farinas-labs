// main.c - The final, clean application
// TODO: Include all the new driver headers (uart.h, motor.h, sensor.h).
#include "drivers/uart.h"
#include "drivers/motor.h"
#include "drivers/sensor.h"

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <avr/eeprom.h>
#include <avr/sleep.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdio.h>

// --- FSM and Robot Parameters ---
typedef enum { FORWARD, TURN_LEFT, TURN_RIGHT, IDLE } RobotState;
// Replace #define TARGET_DISTANCE_CM with a global variable
volatile uint16_t g_target_distance_cm = 15; // Default value
uint16_t EEMEM g_target_distance_eeprom;
#define DISTANCE_THRESHOLD_CM 6
#define MOTOR_SPEED 80 // Speed from 0-255
// Make currentState a volatile global so the ISR can modify it.
volatile RobotState currentState = IDLE; // Start in IDLE state

void settings_load(void) {
    uint16_t saved_distance = eeprom_read_word(&g_target_distance_eeprom);

    // If the read value is 0xFFFF (erased memory), it's the first run.
    if (saved_distance == 0xFFFF) {
        eeprom_update_word(&g_target_distance_eeprom, g_target_distance_cm);
    } else {
        g_target_distance_cm = saved_distance;
    }
    printf("Target distance set to %u cm\n", g_target_distance_cm);
}

// UART Receive Complete ISR
ISR(USART_RX_vect) {
    unsigned char command = UDR0;
    if (command == 's') { // 's' for start
        currentState = FORWARD;
        printf("COMMAND: START\n");
    } else if (command == 'p') { // 'p' for pause/stop
        currentState = IDLE;
        printf("COMMAND: STOP\n");
    } else if (command == '+') {
        g_target_distance_cm++;
    } else if (command == '-') {
        g_target_distance_cm--;
    } else if (command == 'w') {
        eeprom_update_word(&g_target_distance_eeprom, g_target_distance_cm);
    }
}


// 'volatile' is critical. It tells the compiler that this variable can change
// at any time (by the ISR), so it must always be read from memory.
volatile uint32_t system_ticks = 0;

// This is the Interrupt Service Routine for Timer0 Compare Match A.
// This function is automatically called by the hardware every 1ms.
ISR(TIMER0_COMPA_vect) {
    system_ticks++;
}

// NEW: Thread-safe way to read the 32-bit tick counter on an 8-bit MCU
uint32_t get_system_ticks(void) {
    uint32_t ticks;
    cli(); // Briefly disable global interrupts
    ticks = system_ticks;
    sei(); // Re-enable global interrupts
    return ticks;
}

void system_tick_init(void) {
    // Configure Timer0 in CTC mode (WGM01 bit in TCCR0A).
    TCCR0A = (1 << WGM01);

    // Set the compare value in OCR0A to 249.
    OCR0A = 249;

    // Set the prescaler to 64 (CS01 and CS00 bits in TCCR0B).
    TCCR0B = (1 << CS01) | (1 << CS00);

    // Enable the Timer0 Compare A interrupt (OCIE0A bit in TIMSK0).
    TIMSK0 |= (1 << OCIE0A);
}


void wall_follower_fsm(uint16_t distance_cm) {

    // 1. State Transition Logic
    switch (currentState) {
        case FORWARD:
            // TODO: If distance is too small, change state to TURN_LEFT
            if (distance_cm < g_target_distance_cm - DISTANCE_THRESHOLD_CM) {
                currentState = TURN_LEFT;
            }
            // TODO: If distance is too large, change state to TURN_RIGHT
            else if (distance_cm > g_target_distance_cm + DISTANCE_THRESHOLD_CM) {
                currentState = TURN_RIGHT;
            }
            break;
        case TURN_LEFT:
            // TODO: If distance is greater than target, change state back to FORWARD
            if (distance_cm > g_target_distance_cm) {
                currentState = FORWARD;
            }
            break;
        case TURN_RIGHT:
            // TODO: If distance is less than target, change state back to FORWARD
            if (distance_cm < g_target_distance_cm) {
                currentState = FORWARD;
            }
            break;
		case IDLE:
			motor_stop();
			break;
    }

    // 2. State Action Logic
    switch (currentState) {
        case FORWARD:
            motor_set_speed(MOTOR_SPEED);
            motor_forward();
            break;
        // TODO: Implement actions for TURN_LEFT (pivot away from wall)
        case TURN_LEFT:
            motor_set_speed(MOTOR_SPEED);
            motor_turn_left();
            break;
        // TODO: Implement actions for TURN_RIGHT (pivot towards wall)
        case TURN_RIGHT:
            motor_set_speed(MOTOR_SPEED);
            motor_turn_right();
            break;
        case IDLE:
            motor_stop();
            printf("Entering sleep mode. Send 's' to start.\n");
            _delay_ms(10); // Allow printf to finish before sleeping

            // Temporarily disable the 1ms System Tick interrupt (Timer0)
            // Otherwise, the tick interrupt will instantly wake the CPU up!
            TIMSK0 &= ~(1 << OCIE0A);

            // TODO: Set the sleep mode to SLEEP_MODE_IDLE.
            set_sleep_mode(SLEEP_MODE_IDLE);
            // TODO: Enable sleep mode.
            sleep_enable();
            // TODO: Enter sleep mode with sleep_cpu(). The program will halt here.
            sleep_cpu();
            // TODO: Disable sleep mode after waking up.
            sleep_disable();

            // Re-enable the System Tick interrupt now that we are awake
            TIMSK0 |= (1 << OCIE0A);

            printf("Woke up!\n");
            break;
    }
	printf("State: %d, Distance: %u cm\n", currentState, distance_cm);
}


int main(void) {
    // TODO: Initialize all drivers and enable global interrupts.
    uart_init();
    stdout = uart_get_stream();
    motor_init();
    sensor_init();
    system_tick_init();
    sei();

    printf("Robot Initialized.\n");
    settings_load();

    // Enable the watchdog timer with a 1-second timeout.
    wdt_enable(WDTO_1S);
    printf("Watchdog enabled.\n");

    sensor_trigger();
    uint32_t last_measurement_time = get_system_ticks();

    while (1) {
        // This is our non-blocking superloop
        if ((get_system_ticks() - last_measurement_time) >= 50) {

            if (sensor_is_measurement_complete()) {
                uint16_t distance_cm = sensor_get_pulse_width() / 116;
                wall_follower_fsm(distance_cm);

                // IMPORTANT: Reset the flag for the next measurement!
                // Already reset by sensor_get_pulse_width().
            }

            if (!sensor_is_measurement_complete()) {
                sensor_trigger();
            }

            last_measurement_time = get_system_ticks();
        }

        // "Pat the dog" at the end of every loop iteration.
        wdt_reset();
    }
}
