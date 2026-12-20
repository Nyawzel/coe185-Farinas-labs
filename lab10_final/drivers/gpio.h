#ifndef GPIO_H
#define GPIO_H
#include <avr/io.h>
#include <stdint.h>

typedef enum { GPIO_PORT_B, GPIO_PORT_C, GPIO_PORT_D } GpioPort_t;
typedef enum { GPIO_PIN_INPUT, GPIO_PIN_OUTPUT } GpioDirection_t;
typedef enum { GPIO_PIN_LOW, GPIO_PIN_HIGH } GpioValue_t;

void gpio_set_direction(GpioPort_t port, uint8_t pin, GpioDirection_t dir);
void gpio_set_pullup(GpioPort_t port, uint8_t pin, uint8_t enable);
void gpio_write(GpioPort_t port, uint8_t pin, GpioValue_t val);
GpioValue_t gpio_read(GpioPort_t port, uint8_t pin);

#endif