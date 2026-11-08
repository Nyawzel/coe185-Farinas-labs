#define F_CPU 16000000UL
#include <util/delay.h>
#include "motor.h"
int main(void) {
    motor_init();
    motor_forward(); // Set direction once
    while(1) {
        // Ramp speed up
        for (uint8_t i = 0; i < 255; i++) {
            motor_set_speed(i);
            _delay_ms(10);
        }
        // Ramp speed down
        for (uint8_t i = 255; i > 0; i--) {
            motor_set_speed(i);
            _delay_ms(10);
        }
    }
}