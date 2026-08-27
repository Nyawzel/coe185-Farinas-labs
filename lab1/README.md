# Lab 1: Bare-Metal Foundation

## Student

Name: [Hanzel Isaac L. Fariñas]
ID: [2023-0075]

## Files

main.c, gpio.h, gpio.c, Makefile

## Build

make clean && make all && make flash

## Hardware

LED on PD2 (D2) via 220Ω
M on PB3 (D11), S on PB4 (D12), U on PB5 (D13)

## Expected Behavior

M: --
S: ...
U: ..-

## Lab Questions

Q1: Explain the purpose of |= and &= ~ for setting/clearing bits. Why is this safer than writing a full value?

|= is used to set a specific bit to 1 without changing the other bits. On the other hand, &= ~ is used to clear a specific bit to 0 while keeping the other bits unchanged. This is safer than writing a full value because writing an entire value to a register could accidentally change the other pins that are using the same register.

Q2: Why is the button logic "active low"? What is the role of the internal pull-up resistor?

The button is active low because the input reads LOW when the button is pressed. The internal pull-up resistor keeps the input normally at HIGH when the button is not pressed. When the button is pressed, it connects the pin to ground, causing the input to become LOW. The pull-up resistor also prevents the input from floating and producing unpredictable readings.

Q3: What is the major limitation of _delay_ms() in a complex application?

The major limitation is that _delay_ms() blocks the CPU while it waits. During the delay, the program cannot immediately perform other tasks or respond to other inputs. This can become a problem in more complex applications where multiple tasks need to run at the same time. A timer or non-blocking timing method would be more suitable in those situations.

Q4: What happens if you forget to enable the pull-up resistor?

Without the pull-up resistor, the button input can become floating when the button is not pressed. This means the input voltage is not reliably HIGH or LOW, so the Arduino may read random or unstable values. As a result, the program might detect a button press even when the button has not actually been pressed.

Q5: What does static do in the GPIO driver and why is it important?

"static" makes the variables only accessible inside gpio.c. This is important because it keeps the low-level GPIO register information private to the GPIO driver instead of allowing other files such as main.c to access it directly. This provides encapsulation and makes the program more organized, since main.c only needs to use the GPIO functions without knowing the internal details of how they work.

Q6: How would you add a button for the letter 'A' (.-)?

First, I would define another button pin. For example, if PB2 is used, I would configure PB2 as an input and enable its internal pull-up resistor. Then, inside the main while loop, I would check whether the button reads LOW. When it is pressed, the program would call dot() followed by dash(), with a short delay afterward. This would produce the Morse code .-, which represents the letter A.

Q7: How would you add a second LED on PD3 that blinks simultaneously?

To add a second LED on PD3, I would first define PD3 as the port and pin for the second LED and configure it as an output using the GPIO driver. After that, the second LED can be controlled together with the first LED on PD2. When the program turns the first LED on, it would also turn the second LED on, and when the first LED is turned off, the second LED would also be turned off. Because both LEDs use the same delay and switching sequence, they would blink at the same time and have the same Morse-code timing.

Q8: What is the purpose of the header guard in gpio.h?

The header guard prevents the contents of gpio.h from being included more than once during compilation. Without a header guard, including the same header multiple times could cause compilation errors such as duplicate declarations or definitions. It basically makes sure that the header file is only included once.

Q9: Why is Git used instead of zip files? What are the benefits of version control?

Git is used because it keeps track of changes to the project over time, while a zip file is basically just a snapshot of the project at one moment. With Git, you can see what changes were made, go back to an older working version, work on different features using branches, collaborate with other people, keep a history of changes, and recover files if something goes wrong. For example, if a new change breaks the program, Git allows you to return to a previous working version instead of searching through multiple zip files. Overall, Git makes the project easier to manage, track, and collaborate on.