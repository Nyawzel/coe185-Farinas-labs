Lab Report Questions

1. What is the primary purpose of a header (.h) file in a modular C project? What kind of information should go in it, and what should not? - A header file allows different source files to access a module's functions. It should contain function declarations, constants, and necessary definitions, but not function implementations or private variables.

2. In sensor.c, what does the static keyword do to the pulse_width variable, and why is this good practice for a driver module? - The static keyword makes the variable accessible only within sensor.c. This prevents other files from directly modifying it and keeps the driver organized and protected.

3. Explain what the $(wildcard *.c) function does in the Makefile. Why is this a more scalable approach than manually listing every source file? - It automatically finds all .c files in the current directory. This makes the project easier to maintain because we don't have to manually update the Makefile whenever we add a new source file.