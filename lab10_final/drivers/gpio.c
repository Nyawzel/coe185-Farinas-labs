#include "gpio.h"

static volatile uint8_t* ddr_reg[] = {&DDRB, &DDRC, &DDRD};
static volatile uint8_t* port_reg[] = {&PORTB, &PORTC, &PORTD};
static volatile uint8_t* pin_reg[] = {&PINB, &PINC, &PIND};

void gpio_set_direction(GpioPort_t port, uint8_t pin, GpioDirection_t dir) {
if (dir == GPIO_PIN_OUTPUT)
*ddr_reg[port] |= (1 << pin);
else
*ddr_reg[port] &= ~(1 << pin);
}

void gpio_write(GpioPort_t port, uint8_t pin, GpioValue_t val) {
if (val == GPIO_PIN_HIGH)
*port_reg[port] |= (1 << pin);
else
*port_reg[port] &= ~(1 << pin);
}

void gpio_set_pullup(GpioPort_t port, uint8_t pin, uint8_t enable) {
gpio_write(port, pin, enable ? GPIO_PIN_HIGH : GPIO_PIN_LOW);
}

GpioValue_t gpio_read(GpioPort_t port, uint8_t pin) {
return (*pin_reg[port] & (1 << pin)) ? GPIO_PIN_HIGH : GPIO_PIN_LOW;
}