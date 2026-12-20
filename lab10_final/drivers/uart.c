// TODO: Include headers, define F_CPU, BAUD, and UBRR_VAL.
#include <avr/io.h>
#include <stdio.h>
#include "uart.h"

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#define BAUD 9600
#define UBRR_VAL ((F_CPU / (16UL * BAUD)) - 1)

// TODO: Move the static uart_putchar() function here.
static int uart_putchar(char c, FILE *stream) {
    while (!(UCSR0A & (1 << UDRE0)));
    UDR0 = c;
    return 0;
}

// TODO: Move the static FILE stream object here.
static FILE uart_stream =
    FDEV_SETUP_STREAM(uart_putchar, NULL, _FDEV_SETUP_WRITE);

// TODO: Move the uart_init() implementation here.
void uart_init(void) {
    UBRR0H = (uint8_t)(UBRR_VAL >> 8);
    UBRR0L = (uint8_t)UBRR_VAL;

    UCSR0B = (1 << TXEN0) | (1 << RXEN0) | (1 << RXCIE0);

    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

// TODO: Implement uart_get_stream().
FILE* uart_get_stream(void) {
    return &uart_stream;
}
