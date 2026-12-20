// Servo driver - adapted from the angle commands in the Arduino example.
// Timer1 is already free-running at 2 MHz for the ultrasonic Input Capture.
// Use Compare Match A to toggle PC2 (Arduino A2) without changing Timer1 mode.
#include "servo.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#define SERVO_PIN PC2
#define SERVO_PERIOD_TICKS 40000U // 20 ms at 0.5 us per tick
#define SERVO_MIN_TICKS 2000U    // 1 ms
#define SERVO_MAX_TICKS 4000U    // 2 ms

static volatile uint16_t requested_ticks = 3000U;
static uint16_t active_ticks = 3000U;
static uint8_t pulse_high = 0;

void servo_init(void) {
    DDRC |= (1 << SERVO_PIN);
    PORTC &= ~(1 << SERVO_PIN);
    // Call after sensor_init(), before sei(). Do not reset TCNT1 or TCCR1B.
    OCR1A = (uint16_t)(TCNT1 + 200U);
    TIFR1 = (1 << OCF1A);
    TIMSK1 |= (1 << OCIE1A);
}

void servo_write(uint8_t angle) {
    if (angle > 180) angle = 180;
    uint16_t ticks = SERVO_MIN_TICKS +
        (uint16_t)(((uint32_t)(SERVO_MAX_TICKS - SERVO_MIN_TICKS) * angle) / 180U);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        requested_ticks = ticks;
    }
}

ISR(TIMER1_COMPA_vect) {
    // Schedule the next edge relative to the previous compare (wrap is intentional).
    if (!pulse_high) {
        active_ticks = requested_ticks;
        PORTC |= (1 << SERVO_PIN);
        OCR1A = (uint16_t)(OCR1A + active_ticks);
        pulse_high = 1;
    } else {
        PORTC &= ~(1 << SERVO_PIN);
        OCR1A = (uint16_t)(OCR1A + SERVO_PERIOD_TICKS - active_ticks);
        pulse_high = 0;
    }
}
