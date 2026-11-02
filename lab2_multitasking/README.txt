LAB REPORT QUESTIONS

1. What is the role of the volatile keyword, and what might happen if you removed it from the system_ticks declaration?
- The volatile keyword tells the compiler that system_ticks can change at any time because it is updated by an interrupt. Without it, the compiler might optimize the variable's access and fail to read its updated value, causing incorrect timing or preventing the LED from blinking properly.

2. Why is a static variable used for last_toggle_time inside task_blink_status_led()? What would happen if it were a regular local variable?
- The static keyword allows last_toggle_time to remember its value between function calls. This helps the program track when the LED was last toggled. If it were a regular local variable initialized to zero, it would reset every time the function runs, causing the LED timing to work incorrectly.

3. This framework is cooperative. What does that mean for how you must write your task functions? What is the main risk of this approach if one task takes too long to execute?
- Cooperative means that tasks share the CPU by running quickly and returning control to the main loop. Each task must avoid blocking delays so other tasks can execute. If one task takes too long, it can delay the others and make the system less responsive.
  