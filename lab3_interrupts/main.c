#include <avr/io.h>
#include <avr/interrupt.h>
#include "gpio.h"

#define STATUS_LED_PORT GPIO_PORT_D
#define STATUS_LED_PIN 5
#define USER_BUTTON_PORT GPIO_PORT_D
#define USER_BUTTON_PIN 2
// --- Global Volatile Flag ---
// This flag is our communication channel between the ISR and main loop.
volatile uint8_t g_button_pressed_flag = 0;
// 'volatile' is critical. It tells the compiler that this variable can change
// at any time (by the ISR), so it must always be read from memory.
volatile uint32_t system_ticks = 0;

// --- NEW: ISR for External Interrupt 0 (INT0) ---
ISR(INT0_vect) {
    // Set the flag. That's it. Keep it fast!
    g_button_pressed_flag = 1;
}

// --- NEW: Initialization for External Interrupt 0 ---
void external_interrupt_init(void) {
    // Use our GPIO driver to configure the button pin.
    gpio_set_direction(GPIO_PORT_D, 2, GPIO_PIN_INPUT);
    gpio_set_pullup(GPIO_PORT_D, 2, 1);

    // Configure EICRA to trigger INT0 on a falling edge.
	EICRA |= (1 << ISC01);
    EICRA &= ~(1 << ISC00);
    
    // TODO: Enable the external interrupt for INT0 in the EIMSK register.
	EIMSK |= (1 << INT0);
}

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
	TCCR0A = (1 << WGM01);
    // Set the compare value in OCR0A to 249.
	OCR0A = 249;
    // Set the prescaler to 64 (CS01 and CS00 bits in TCCR0B).
	TCCR0B = (1 << CS01) | (1 << CS00);
    // Enable the Timer0 Compare A interrupt (OCIE0A bit in TIMSK0).
    TIMSK0 |= (1 << OCIE0A);

}

uint8_t g_led_is_blinking = 1;

void task_process_button_press(void) {
	static uint32_t last_debounce_time = 0;
	const uint16_t DEBOUNCE_DELAY_MS = 50;

	// Check if the ISR has signaled an event
	if (g_button_pressed_flag) {
	// ALWAYS clear the flag immediately to acknowledge the ISR
	// and throw away subsequent bounces
	g_button_pressed_flag = 0;

	// ONLY apply the state change if we are outside the debounce window
	if ((get_system_ticks() - last_debounce_time) > DEBOUNCE_DELAY_MS) {
			g_led_is_blinking = !g_led_is_blinking; // Toggle the application state
			last_debounce_time = get_system_ticks();      // Reset the debounce timer
		}
	}
}

void task_blink_led(void) {
	static uint8_t led_state = 0;
	static uint32_t last_toggle_time = 0;
	if (!g_led_is_blinking) {
	gpio_write(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_LOW);
		return;
	}
	if ((get_system_ticks() - last_toggle_time) >= 500) {
	// Toggle the LED using your GPIO driver
	    led_state = !led_state;
        gpio_write(STATUS_LED_PORT, STATUS_LED_PIN, led_state ? GPIO_PIN_HIGH : GPIO_PIN_LOW);
		last_toggle_time = get_system_ticks();
	}
}

int main(void) {
    // --- INITIALIZATION ---
    gpio_set_direction(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_OUTPUT);
    external_interrupt_init(); // Sets up button pin as well
    system_tick_init();
    
    sei(); // Enable global interrupts

    // --- SUPERLOOP ---
    while (1) {
        task_process_button_press(); // Check for and handle events
        task_blink_led(); // Update state based on events
    }
    return 0;
}