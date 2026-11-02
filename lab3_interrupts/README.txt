Lab Report Questions

1. Explain the complete sequence of events, from the physical button press to the LED changing state, mentioning the roles of the hardware (INT0), the ISR, the volatile flag, and the main loop tasks.
- When the button is pressed, the signal on PD2 changes from HIGH to LOW, triggering the INT0 interrupt. The ISR then sets the volatile flag to 1 to notify the main loop. The `task_process_button_press()` function checks and clears the flag, applies the debounce logic, and toggles the blinking state. Finally, `task_blink_led()` uses this state to either blink the LED or turn it off.

2. Why is the debounce logic handled in the main loop task (`task_process_button_press`) instead of directly inside the ISR with a `_delay_ms()`? Refer to the "Golden Rule of ISRs."
- Debouncing is handled in the main loop because ISRs should be short and execute quickly. Using `_delay_ms()` inside the ISR would block execution and delay other interrupts. By handling debouncing in the main loop using the system tick timer, the program remains responsive without blocking other tasks.

3. The `EICRA` register can be configured to trigger on "any logical change." What is a potential disadvantage of this mode for a simple push-button compared to "falling edge"?
- Using any logical change can trigger an interrupt when the button is both pressed and released. This may cause unnecessary interrupts or multiple state changes. Falling-edge detection is better for this application because it detects the HIGH-to-LOW transition when the button is pressed.