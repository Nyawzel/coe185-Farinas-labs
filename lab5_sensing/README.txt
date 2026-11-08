Lab Report Questions

1. The hardware ICU is more accurate because it automatically captures the timer value when a signal changes. Unlike software polling, it is not affected by delays from other tasks or interrupts, allowing precise measurement of the echo pulse width.

2. The ICES1 bit must be toggled to capture both the rising and falling edges of the Echo pulse. Without toggling it, the timer would keep detecting the same edge, preventing accurate measurement of the pulse width.

3. Instead of using a blocking delay, the program can use the system tick to track elapsed time. The main loop continuously checks if 60 milliseconds have passed since the last measurement. Once the interval is reached, it triggers the sensor without stopping other tasks from running.