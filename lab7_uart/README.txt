Lab Report Questions

1. Explain the purpose of the UDRE0 flag. Why is it important to wait for it to be set before writing a new character to UDR0? What could happen if you didn't? - The UDRE0 flag tells us if the data register is ready to accept another character. Without waiting for it, some characters may be lost during transmission.

2. What is the purpose of the LDFLAGS line added to the Makefile? Why is this necessary to make printf work correctly? - The LDFLAGS line links the libraries needed for formatted output, especially floating-point values. This allows printf to display values correctly.

3. What is the main advantage of an interrupt-driven approach compared to a polling approach? - An interrupt-driven approach allows the robot to perform other tasks without constantly checking for incoming commands. It automatically processes a command whenever one is received.