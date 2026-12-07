#include "sensor.h" // Include all our drivers
#include <stdint.h>
#include <avr/interrupt.h>
#include "gpio.h"

// ... other includes ...

// System Tick from previous lab
volatile uint32_t system_ticks = 0;

// Timer0 Compare Match A Interrupt
ISR(TIMER0_COMPA_vect) {
    system_ticks++;
}

// Thread-safe system tick reading
uint32_t get_system_ticks(void) {
    uint32_t ticks;

    cli();
    ticks = system_ticks;
    sei();

    return ticks;
}

// Initialize Timer0 system tick
void system_tick_init(void) {
    TCCR0A = (1 << WGM01);
    OCR0A = 249;
    TCCR0B = (1 << CS01) | (1 << CS00);
    TIMSK0 |= (1 << OCIE0A);

    sei();
}


int main(void) {
    static uint32_t last_sensor_time = 0;
    
    // Use a debug LED on PD5
    gpio_set_direction(GPIO_PORT_D, 5, GPIO_PIN_OUTPUT);
    sensor_init();
    system_tick_init(); // From Lab 2
    sei(); // Enable global interrupts

    while (1) {
        // Non-blocking delay: trigger sensor every 60ms
        if ((get_system_ticks() - last_sensor_time) >= 60) {
            if (!sensor_is_measurement_complete()) {
                sensor_trigger();
            }
            last_sensor_time = get_system_ticks();
        }

        if (sensor_is_measurement_complete()) {
			uint16_t pw = sensor_get_pulse_width();
			uint16_t distance_cm = pw / 116; // Using integer division for approximation
            // A simple visual confirmation: blink the LED if we got a reading.
           
			if (distance_cm < 20) {
				gpio_write(GPIO_PORT_D, 5, GPIO_PIN_HIGH);
			}
            else {
				gpio_write(GPIO_PORT_D, 5, GPIO_PIN_LOW);
			}
            // We'll replace this with proper processing in Activity 5.2

        }
    }
}