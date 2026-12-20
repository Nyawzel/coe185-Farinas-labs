#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

void motor_init(void);
void motor_forward(void);
void motor_backward(void);
void motor_turn_left(void);
void motor_turn_right(void);
void motor_stop(void);
void motor_set_speed(uint8_t speed);
void motor_set_speeds(uint8_t left, uint8_t right);

#endif
