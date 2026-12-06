## Now Spinning - Module 4 ##

## Project Summary
This project is an 

Link to blog: [blog post](https://ceydat709.github.io/coms3930-design-documentation/modules/module-2.html)

## Project GIF
![Ribbit & Throw demo](images/demo.gif)

## Source Code & Installation Instructions
To recreate this project, you will need:

Hardware:
- LilyGo TTGO T-Display ESP32 (headers soldered)
- USB-C cable
- Female-to-male wires (5)
- Jumper wires
- Headers

### Wiring
- ESP32 3V → + rail, GND → – rail
- Joystick: VRx → 39, VRy → 32, SW → 33, +5V → 3V, GND → GND
- Potentiometer: middle → 36, outer legs → 3V and GND
- Button: one side → 2, other side → GND

### Install
1. Clone the GitHub repository
2. Open `sensor-controller/sensor-controller.ino` in the Arduino IDE
3. Plug in your TTGO T-Display with the USB-C cable
4. Go to Tools > Board > esp32 and select `ESP32 Dev Module`
5. Go to Tools > Port and select the port your board is on
6. Click Upload to upload the sketch to your TTGO T-Display
7. Close the Arduino Serial Monitor (only one program can use the port at a time)
8. Open `processing/pottery_wheel/pottery_wheel.pde` in Processing
9. Click Run and play (check list of ports printed in the console and change `Serial.list()[5]` to the number of your board's port)

### Controls
- Joystick up/down: move your hands up and down the clay
- Joystick left/right: push the clay in / pull it out
- Potentiometer: wheel speed
- Button: next step (place clay, shape, open the top, fire)
- Joystick press: try a new glaze after firing

### Presentation
For the class showcase, the breadboard was placed inside a paper controller and the ESP32 was plugged into the laptop running the Processing sketch.

## References / Acknowledgments
- [Processing Serial library](https://processing.org/reference/libraries/serial/index.html)
- [coms3930-serial](https://github.com/ttseng/coms3930-serial) example code from class
- Border inspiration from [Pinterest](https://www.pinterest.com/pin/1073967842365902718/)
- Math used for the clay
    - Shaping: rings close to the hands change the most using `closeness = max(0, 1 - abs(i - handRing) / 4.0)`
    - Smoothing: each ring is blended toward the rings above and below it with [linear interpolation](https://en.wikipedia.org/wiki/Linear_interpolation) (`lerp()`)
 - Claude Code Opus 5.5 (AI support mentioned on blog page)
