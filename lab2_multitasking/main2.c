#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include "gpio.h"

// 'volatile' is critical. It tells the compiler that this variable can change
// at any time (by the ISR), so it must always be read from memory.
volatile uint32_t system_ticks = 0;

// This is the Interrupt Service Routine for Timer0 Compare Match A.
// This function is automatically called by the hardware every 1ms.
ISR(TIMER0_COMPA_vect) {
    system_ticks++;
}

// NEW: Thread-safe way to read the 32-bit tick counter on an 8-bit MCU
uint32_t get_system_ticks(void) {
    uint32_t ticks;
    cli(); // Briefly disable global interrupts
    ticks = system_ticks;
    sei(); // Re-enable global interrupts
    return ticks;
}

void system_tick_init(void) {
    // Configure Timer0 in CTC mode (WGM01 bit in TCCR0A).
	TCCR2A = (1 << WGM21);
    // Set the compare value in OCR0A to 249.
	OCR2A = 249;
    // Set the prescaler to 64 (CS01 and CS00 bits in TCCR0B).
	TCCR2B = (1 << CS22);
    // Enable the Timer0 Compare A interrupt (OCIE0A bit in TIMSK0).
    TIMSK2 |= (1 << OCIE2A);
	
    sei(); // Enable global interrupts. This must be called for any interrupt to work.
}

#define STATUS_LED_PORT GPIO_PORT_D
#define STATUS_LED_PIN 5
#define USER_BUTTON_PORT GPIO_PORT_D
#define USER_BUTTON_PIN 2

void task_blink_status_led(void) {
    static uint32_t last_toggle_time = 0;
    if ((get_system_ticks() - last_toggle_time) >= 500) { // 500ms interval
        // Toggle the LED using your gpio_write/gpio_read functions.
		uint8_t led_state = gpio_read(STATUS_LED_PORT, STATUS_LED_PIN);
		gpio_write(STATUS_LED_PORT, STATUS_LED_PIN, led_state == GPIO_PIN_HIGH ? GPIO_PIN_LOW : GPIO_PIN_HIGH);
        last_toggle_time = get_system_ticks();
    }
}

void task_poll_button(void) {
    static uint8_t last_button_state = GPIO_PIN_HIGH;
    uint8_t current_button_state = gpio_read(USER_BUTTON_PORT, USER_BUTTON_PIN);

    if (current_button_state == GPIO_PIN_LOW && last_button_state == GPIO_PIN_HIGH) {
        // Button was just pressed (falling edge). For now, we do nothing.
		gpio_write(GPIO_PORT_D, 6, led_state == GPIO_PIN_HIGH ? GPIO_PIN_LOW : GPIO_PIN_HIGH);
        // In a real app, you might set a flag here.
    }
    last_button_state = current_button_state;
}

int main(void) {
    // --- INITIALIZATION ---
    gpio_set_direction(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_OUTPUT);
    gpio_set_direction(USER_BUTTON_PORT, USER_BUTTON_PIN, GPIO_PIN_INPUT);
    gpio_set_pullup(USER_BUTTON_PORT, USER_BUTTON_PIN, 1);
    
    system_tick_init();

    // --- SUPERLOOP ---
    while (1) {
        task_blink_status_led();
        task_poll_button();
    }
    return 0;
}