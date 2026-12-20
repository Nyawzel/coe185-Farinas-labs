// main.c - Wall Follower FSM Application
// TODO: Include all necessary headers for drivers, stdint, etc.
#include "gpio.h"
#include "motor.h"
#include "sensor.h"
#include <stdint.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include "uart.h"
#include <stdio.h>

// --- FSM and Robot Parameters ---
typedef enum { FORWARD, TURN_LEFT, TURN_RIGHT, IDLE } RobotState;
#define TARGET_DISTANCE_CM 15
#define DISTANCE_THRESHOLD_CM 6
#define MOTOR_SPEED 80 // Speed from 0-255
// Make currentState a volatile global so the ISR can modify it.
volatile RobotState currentState = IDLE; // Start in IDLE

// UART Receive Complete ISR
ISR(USART_RX_vect) {
    unsigned char command = UDR0;
    if (command == 's') { // 's' for start
        currentState = FORWARD;
        printf("COMMAND: START\n");
    } else if (command == 'p') { // 'p' for pause/stop
        currentState = IDLE;
        printf("COMMAND: STOP\n");
    }
}

void wall_follower_fsm(uint16_t distance_cm) {

    // 1. State Transition Logic
    switch (currentState) {
        case FORWARD:
            // TODO: If distance is too small, change state to TURN_LEFT
            if (distance_cm < TARGET_DISTANCE_CM - DISTANCE_THRESHOLD_CM) {
                currentState = TURN_LEFT;
            }
            // TODO: If distance is too large, change state to TURN_RIGHT
            else if (distance_cm > TARGET_DISTANCE_CM + DISTANCE_THRESHOLD_CM) {
                currentState = TURN_RIGHT;
            }
            break;
        case TURN_LEFT:
            // TODO: If distance is greater than target, change state back to FORWARD
            if (distance_cm > TARGET_DISTANCE_CM) {
                currentState = FORWARD;
            }
            break;
        case TURN_RIGHT:
            // TODO: If distance is less than target, change state back to FORWARD
            if (distance_cm < TARGET_DISTANCE_CM) {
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
    }
	printf("State: %d, Distance: %u cm\n", currentState, distance_cm);
}

int main(void) {
    // TODO: Initialize all drivers (motor_init, sensor_init) and enable global interrupts (sei).
	uart_init();
	stdout = uart_get_stream(); // Redirect stdout to our 	UART stream
    motor_init();
    sensor_init();
    sei();
	printf("Robot Initialized!\n");

    while (1) {
        // This is our non-blocking superloop
        if (!sensor_is_measurement_complete()) {
            sensor_trigger();
        }

        _delay_ms(50); // Slow down the loop to a reasonable sensing rate

        if (sensor_is_measurement_complete()) {
            uint16_t distance_cm = sensor_get_pulse_width() / 116;
            wall_follower_fsm(distance_cm);
            // IMPORTANT: Reset the flag for the next measurement!
            // Already reset by sensor_get_pulse_width().
        }
    }
}