#define F_CPU 16000000UL
#include <util/delay.h>
#include "gpio.h"

#define LED_PORT GPIO_PORT_D
#define LED_PIN  2
#define M_BUTTON_PORT GPIO_PORT_B
#define M_BUTTON_PIN  3
#define S_BUTTON_PORT GPIO_PORT_B
#define S_BUTTON_PIN  4
#define U_BUTTON_PORT GPIO_PORT_B
#define U_BUTTON_PIN  5

#define DOT_LENGTH_MS 250
#define DASH_LENGTH_MS (DOT_LENGTH_MS * 3)

void dot(void) {
gpio_write(LED_PORT, LED_PIN, GPIO_PIN_HIGH);
_delay_ms(DOT_LENGTH_MS);
gpio_write(LED_PORT, LED_PIN, GPIO_PIN_LOW);
_delay_ms(DOT_LENGTH_MS);
}

void dash(void) {
gpio_write(LED_PORT, LED_PIN, GPIO_PIN_HIGH);
_delay_ms(DASH_LENGTH_MS);
gpio_write(LED_PORT, LED_PIN, GPIO_PIN_LOW);
_delay_ms(DOT_LENGTH_MS);
}

int main(void) {
gpio_set_direction(LED_PORT, LED_PIN, GPIO_PIN_OUTPUT);
gpio_set_direction(M_BUTTON_PORT, M_BUTTON_PIN, GPIO_PIN_OUTPUT);
//gpio_set_pullup(M_BUTTON_PORT, M_BUTTON_PIN, 1);
gpio_set_direction(S_BUTTON_PORT, S_BUTTON_PIN, GPIO_PIN_OUTPUT);
//gpio_set_pullup(S_BUTTON_PORT, S_BUTTON_PIN, 1);
gpio_set_direction(U_BUTTON_PORT, U_BUTTON_PIN, GPIO_PIN_OUTPUT);
//gpio_set_pullup(U_BUTTON_PORT, U_BUTTON_PIN, 1);

while (1) {
if (gpio_read(M_BUTTON_PORT, M_BUTTON_PIN) == GPIO_PIN_LOW) {
dot(); dash(); _delay_ms(DOT_LENGTH_MS * 2);
}
if (gpio_read(S_BUTTON_PORT, S_BUTTON_PIN) == GPIO_PIN_LOW) {
dash(); dot(); dot(); dot(); _delay_ms(DOT_LENGTH_MS * 2);
}
if (gpio_read(U_BUTTON_PORT, U_BUTTON_PIN) == GPIO_PIN_LOW) {
dash(); dot(); dash(); dot; _delay_ms(DOT_LENGTH_MS * 2);
}
}
return 0;
}