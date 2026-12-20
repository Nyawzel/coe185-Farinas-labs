// motor.c - Implementation
#include <avr/io.h> // REQUIRED for hardware registers
#include "motor.h"
#include "gpio.h"

// TODO: Define all the motor pin connections using #define (PD4, PD7, PB1, PB2)
#define IN1 4  // PD4 - Left Motor A
#define IN2 7  // PD7 - Left Motor B
#define IN3 1  // PB1 - Right Motor A
#define IN4 2  // PB2 - Right Motor B

void motor_init(void) {
    // TODO: Use gpio_set_direction to configure all IN1-IN4 pins as outputs.
    // Configure all direction pins as outputs
    gpio_set_direction(GPIO_PORT_D, IN1, GPIO_PIN_OUTPUT);
    gpio_set_direction(GPIO_PORT_D, IN2, GPIO_PIN_OUTPUT);
    gpio_set_direction(GPIO_PORT_B, IN3, GPIO_PIN_OUTPUT);
    gpio_set_direction(GPIO_PORT_B, IN4, GPIO_PIN_OUTPUT);
	
	// Also set PWM pins as outputs (REQUIRED for hardware PWM to override thepin)
    gpio_set_direction(GPIO_PORT_B, 3, GPIO_PIN_OUTPUT); // ENA (OC2A)
    gpio_set_direction(GPIO_PORT_D, 3, GPIO_PIN_OUTPUT); // ENB (OC2B)

    // Configure Timer2 for Fast PWM mode
    // TODO: Set WGM21 and WGM20 for Fast PWM in TCCR2A.
    // TODO: Set COM2A1 and COM2B1 for non-inverting output on OC2A and OC2B in TCCR2A.
	TCCR2A = (1 << WGM21) | (1 << WGM20) | (1 << COM2A1) | (1 << COM2B1);
    // TODO: Set prescaler (e.g., 64) using CS22 bit in TCCR2B.
	TCCR2B = (1 << CS22);
    // Set initial speed (duty cycle) to 0. OCR2A/B can be 0-255.
    OCR2A = 0; // Left motor speed
    OCR2B = 0; // Right motor speed
}

void motor_set_speed(uint8_t speed) {
    OCR2A = speed;
    OCR2B = speed;
}

// Independent wheel speeds for gentle wall-following corrections.
void motor_set_speeds(uint8_t left, uint8_t right) {
    OCR2A = left;
    OCR2B = right;
}

void motor_forward(void) {
    // TODO: Use gpio_write to set IN1=H, IN2=L, IN3=H, IN4=L
	 gpio_write(GPIO_PORT_D, IN1, 1);
    gpio_write(GPIO_PORT_D, IN2, 0);
    gpio_write(GPIO_PORT_B, IN3, 1);
    gpio_write(GPIO_PORT_B, IN4, 0);
}
// TODO: Implement the rest of the functions (backward, left, right, stop).

void motor_backward(void) {
    gpio_write(GPIO_PORT_D, IN1, 0);
    gpio_write(GPIO_PORT_D, IN2, 1);
    gpio_write(GPIO_PORT_B, IN3, 0);
    gpio_write(GPIO_PORT_B, IN4, 1);
}

void motor_turn_left(void) {
    gpio_write(GPIO_PORT_D, IN1, 0);
    gpio_write(GPIO_PORT_D, IN2, 1);
    gpio_write(GPIO_PORT_B, IN3, 1);
    gpio_write(GPIO_PORT_B, IN4, 0);
}

void motor_turn_right(void) {
    gpio_write(GPIO_PORT_D, IN1, 1);
    gpio_write(GPIO_PORT_D, IN2, 0);
    gpio_write(GPIO_PORT_B, IN3, 0);
    gpio_write(GPIO_PORT_B, IN4, 1);
}

void motor_stop(void) {
    gpio_write(GPIO_PORT_D, IN1, 0);
    gpio_write(GPIO_PORT_D, IN2, 0);
    gpio_write(GPIO_PORT_B, IN3, 0);
    gpio_write(GPIO_PORT_B, IN4, 0);
}

