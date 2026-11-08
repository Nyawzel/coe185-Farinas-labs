LAB REPORT QUESTIONS

1. 
   IN1       IN2       Motor Action
   
   HIGH      LOW       Forward
   LOW       HIGH      Backward
   LOW       LOW       Coast
   HIGH      HIGH      Brake

2. In non-inverting mode, increasing the PWM value increases the duty cycle and motor speed. In inverting mode, the output is reversed. Increasing the PWM value decreases the duty cycle, causing the motor to slow down instead of speed up.

3. f_PWM = F_CPU / (Prescaler x 256)
   f_PWM = 16,000,000 / (64 x 256)
   f_PWM = 976.56 Hz

   Yes, this frequency is audible becauseit is within the typical human hearingrange of 20 Hz to 20,000 Hz. Using a PWM frequency above human hearing is generally preferred because it reduces audible motor humming and whining, allowing quieter operation.