#define F_CPU 16000000UL
#include <util/delay.h>
#include "motor.h"
int main(void) {
    motor_init();
    while(1) {
		motor_set_speed(175);
		motor_forward(); _delay_ms(2000);
        motor_stop(); _delay_ms(1000);
        motor_backward(); _delay_ms(2000);
        motor_stop(); _delay_ms(1000);
        motor_turn_left(); _delay_ms(1000);
        motor_stop(); _delay_ms(1000);
        motor_turn_right(); _delay_ms(1000);
        motor_stop(); _delay_ms(1000);
		
		motor_forward(); // Set direction once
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