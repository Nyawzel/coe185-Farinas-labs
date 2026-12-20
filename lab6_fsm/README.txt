Lab Report Questions

1. Why is separating the FSM's state transition logic from its state action logic a good software design practice? - It makes the code easier to understand, modify, and debug. The transition logic decides what state the robot should enter, while the action logic determines what the robot should do.

2. What is another type of turn the robot could make? What are its advantages and disadvantages? - Another type is a single-wheel turn, where one motor stops while the other moves forward. It allows smoother turns and reduces overcorrection, but it requires more space compared to a pivot turn.

3. How could you implement a non-blocking delay using the system tick from Lab 2? - Instead of using `_delay_ms(50)`, we can compare the current system tick with the previous tick. Once 50 milliseconds have passed, the sensor can take another measurement. This allows the robot to perform other tasks while waiting.