// sensor.c
// TODO: Include necessary headers (avr/io, avr/interrupt, util/delay, gpio.h, sensor.h)
#include "sensor.h"
#include "gpio.h"

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <util/atomic.h>
// TODO: Define Trig pin connections.
#define TRIG_PIN 0
#define ECHO_PIN 0
// TODO: Define volatile global variables for pulse_width and measurement_complete flag.
static volatile uint16_t pulse_width = 0;
static volatile uint8_t measurement_complete = 0;

static uint16_t start_time = 0;
static volatile uint8_t waiting_for_rising = 1;

ISR(TIMER1_CAPT_vect) {
    // TODO: Implement the state machine logic from the diagram above.

    if (waiting_for_rising) {
        // Rising edge: start of echo pulse
        start_time = ICR1;

        // Switch to falling edge detection
        TCCR1B &= ~(1 << ICES1);
        waiting_for_rising = 0;
    }
    else {
        // Falling edge: end of echo pulse
        pulse_width = (uint16_t)(ICR1 - start_time);
        measurement_complete = 1;
        TIMSK1 &= ~(1 << ICIE1); // Ignore edges until the next trigger.

        // Switch back to rising edge
        TCCR1B |= (1 << ICES1);
        waiting_for_rising = 1;
    }
    // Use a static variable to remember if you're waiting for a rising or falling edge.
    // If rising edge: store ICR1 in start_time, reconfigure ICU for falling edge.
    // If falling edge: pulse_width = ICR1 - start_time, set flag, reconfigure ICU for rising edge.
}

void sensor_init(void) {
    // TODO: Use your GPIO driver to set Trig pin as output and Echo (PB0) as input.
    gpio_set_direction(GPIO_PORT_C, TRIG_PIN, GPIO_PIN_OUTPUT);
	gpio_set_direction(GPIO_PORT_B, ECHO_PIN, GPIO_PIN_INPUT);
	
	gpio_write(GPIO_PORT_C, TRIG_PIN, GPIO_PIN_LOW);
    // Timer1 Configuration for ICU
    TCCR1A = 0;
    TCNT1 = 0;
    // We need a tick rate that won't overflow the 16-bit timer for our max sensor range.
    // Max range ~400cm => ~23ms echo. A prescaler of 8 gives a 0.5µs tick and max time of ~32ms. Perfect.
    // TODO: Set Timer1 prescaler to 8 (CS11 bit in TCCR1B).
	// TODO: Configure the ICU to trigger on a RISING edge initially (ICES1 bit in TCCR1B).
    TCCR1B = (1 << CS11) | (1 << ICES1);
    // TODO: Enable the Input Capture Interrupt (ICIE1 bit in TIMSK1).
	TIMSK1 &= ~(1 << ICIE1); // Enabled only when a measurement starts.
    
}
// TODO: Implement the other functions defined in sensor.h
// Cancel any unfinished measurement and re-arm rising edge detection.
void sensor_cancel(void) {
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TIMSK1 &= ~(1 << ICIE1);
        TCCR1B |= (1 << ICES1);
        TIFR1 = (1 << ICF1);
        waiting_for_rising = 1;
        measurement_complete = 0;
    }
}

// Generate 10 microsecond trigger pulse.
void sensor_trigger(void) {
    // Reset edge detection even if the previous echo never arrived.
    sensor_cancel();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TIFR1 = (1 << ICF1);
        TIMSK1 |= (1 << ICIE1);
    }
    // Direct bit operations avoid racing the servo ISR on PORTC.
    PORTC |= (1 << TRIG_PIN);
    _delay_us(10); // Required ultrasonic trigger pulse, not a navigation delay.
    PORTC &= ~(1 << TRIG_PIN);
}

// Check whether measurement is complete
uint8_t sensor_is_measurement_complete(void) {
    return measurement_complete;
}

// Retrieve pulse width atomically
uint16_t sensor_get_pulse_width(void) {
    uint16_t result;

    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        result = pulse_width;
        measurement_complete = 0;
    }

    return result;
}
