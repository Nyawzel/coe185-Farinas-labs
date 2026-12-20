// uart.c
// TODO: Include necessary headers (avr/io, stdio, uart.h)
#include <avr/io.h>
#include <stdio.h>
#include "uart.h"

// TODO: Define F_CPU and BAUD, and calculate UBRR_VAL
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#define BAUD 9600
#define UBRR_VAL ((F_CPU / (16UL * BAUD)) - 1)

// Function to be linked to stdout for printf.
static int uart_putchar(char c, FILE *stream) {
    // TODO: Wait for the UDRE0 flag in UCSR0A to be set.
    while (!(UCSR0A & (1 << UDRE0)));

    // TODO: Write the character 'c' to the UDR0 register.
    UDR0 = c;

    return 0;
}

// TODO: Create the FILE stream object using FDEV_SETUP_STREAM.
static FILE uart_stream =
    FDEV_SETUP_STREAM(uart_putchar, NULL, _FDEV_SETUP_WRITE);

void uart_init(void) {
    // TODO: Set the baud rate in UBRR0H and UBRR0L.
    UBRR0H = (uint8_t)(UBRR_VAL >> 8);
    UBRR0L = (uint8_t)UBRR_VAL;

    // TODO: Enable the transmitter (TXEN0) in UCSR0B.
    UCSR0B = (1 << TXEN0) | (1 << RXEN0) | (1 << RXCIE0);

    // TODO: Set the frame format to 8 data, 1 stop bit
    // (UCSZ01, UCSZ00 in UCSR0C).
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

// TODO: Implement uart_get_stream to return a pointer to your stream object.
FILE* uart_get_stream(void) {
    return &uart_stream;
}