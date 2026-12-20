Lab Report Questions

1. Why is it critical that the Watchdog Timer runs on its own independent oscillator, separate from the main system clock? - It allows the watchdog to keep running even if the main system clock fails, so it can still reset the microcontroller and recover the system.

2. What is the difference between `eeprom_write_word` and `eeprom_update_word`? Why is the update version generally preferred for saving settings? - The write function always writes the value, while the update function only writes when the value is different. The update function is preferred because it reduces EEPROM wear and avoids unnecessary writes.

3. What other interrupts are still active in `SLEEP_MODE_IDLE` that could also wake the CPU? Why is it important to choose a sleep mode that keeps necessary peripherals running? - Enabled timer and external interrupts can also wake up the CPU. Keeping necessary peripherals running allows the robot to respond to commands and events while saving power.