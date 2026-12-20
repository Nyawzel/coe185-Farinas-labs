# Lab 11: Wall Following and Obstacle Avoidance

## Objective
To integrate the previous labs into an autonomous robot that follows a wall and avoids obstacles.

## How it works
The servo turns the ultrasonic sensor to the right and front to check the wall and the path. When an obstacle is detected, the robot stops, scans both sides, and turns towards a clearer path. It checks the front while moving and turning.

## Why sensor feedback is important
It allows the robot to adjust its movement based on actual distance readings instead of relying on fixed turning delays.

## Why the FSM is important
The FSM organizes the robot's actions, such as moving forward, correcting its direction, scanning, and avoiding obstacles.

## Expected result
The robot should follow the wall, avoid both obstacles, and pass all four checkpoints without manual control. Actual performance must be verified on the physical course.

## Setup
- Arduino UNO / ATmega328P, 16 MHz; native AVR C (not an Arduino sketch).
- Retain Lab 10 wiring: TRIG A0, ECHO D8, ENA D11, ENB D3, IN1 D4, IN2 D7, IN3 D9, IN4 D10.
- Add servo signal to A2 (PC2), with suitable regulated 5 V power for a 5 V servo and common ground. Do not power the servo from a GPIO pin. Keep motor battery power isolated from logic supply as required by the manual; all signal grounds must share a reference.
- `make` builds; `make flash` uploads. Edit COM12 in Makefile if necessary. Do not use `make install` (it writes fuses).
- Starts automatically after reset. No UART control commands are accepted.

## Calibration before the assessment
1. Lift the wheels off the ground before powering the robot. In main.c, set CALIBRATION_MODE to 1, build and upload. Motors remain stopped. At 9600 baud, verify the right (0 degrees), front (90 degrees), and left (180 degrees) sensor directions and readings. Swap SERVO_LEFT and SERVO_RIGHT if reversed; adjust angle constants or driver pulse endpoints if necessary. NO ECHO is not a measured distance.
2. Ensure the servo is not stalled against its mechanical limits. If the servo has not settled before readings, increase SERVO_SETTLE_MS.
3. Set CALIBRATION_MODE back to 0; build and upload. Test motor orientation and wall following at 15 cm. Adjust MOTOR_SPEED and INNER_SPEED for your actual motor stall speed and steering response. The EEPROM target is accepted only from 10 to 24 cm; erase/reset EEPROM if you need the default 15 cm again, or set a new default and clear saved value using your own programmer. No UART setting changes are accepted in this build.
4. Test each obstacle separately and then the full course. Keep a physical power switch accessible for safety. The robot stops and rescans if both sides are unavailable or there is no usable feedback. No echo can mean an open space or failed measurement; confirm sensor reliability before running.

## Technical report
The Lab 11 PDF has no official README questions. The above is a suggested short README, not a completed technical report. Submit a separate report containing the hardware schematic, software architecture (FSM and ISRs), and actual empirical debugging results. Record only results you have observed.
