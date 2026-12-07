# Now Spinning - Module 4

## Project Summary
Now Spinning is a record-player-style concert notifier. It fetches upcoming concerts in New York City from the SeatGeek API. It is a 3D-printed record mounted on a servo rocking back and forth, and the closer the next show, the faster it rocks. The ESP-32 shows the artist, venue, and a countdown, and you can browse upcoming shows with the two ESP-32 buttons. It was inspired by wanting a cozy nudge to leave my room and go see live music.

Link to blog: [blog post](https://ceydat709.github.io/coms3930-design-documentation/modules/module-4.html)

## Project GIF
![Now Spinning demo](images/demo.gif)

## Source Code & Installation Instructions
To recreate this project, you will need:

Hardware:
- LilyGo TTGO T-Display ESP32
- USB-C cable
- SG90 (or Miuzei MS18) micro servo
- Female-to-male jumper wires (3, for the servo)
- A 3D-printed record horn and stand (STL files in `stl_files/`)

Other: 
- Paint

### Wiring
- Servo signal (orange/white) -> GPIO 27
- Servo power (red) -> 5V
- Servo ground (brown/black) -> GND

<img width="356" height="195" alt="SG90 servo pinout" src="https://github.com/user-attachments/assets/196472d7-5cfb-460a-9d6c-6072520a45c5" />

### Setup
1. Download the Arduino IDE [here](https://www.arduino.cc/en/software)
2. Install ESP32 board support by following the instructions [here](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)

### Install
1. Clone the GitHub repository
2. Open `now_spinning/now_spinning.ino` in the Arduino IDE
3. Install the required libraries from the Arduino Library Manager (Tools > Manage Libraries): `TFT_eSPI` (configured for the LilyGo T-Display), `ArduinoJson` (v7, by Benoit Blanchon), and `ESP32Servo`
4. Plug in your T-Display with the USB-C cable
5. Go to Tools > Board > esp32 and select `ESP32 Dev Module`
6. Go to Tools > Port and select your board's port
7. Click Upload
8. Open the Serial Monitor at 115200 baud to watch it connect and fetch shows

### Config
The file in this repo is set to my own settings, so near the top of the sketch change:
- `ssid` / `password` to your WiFi network. If your WiFi is spotty or has sign-in issues, use a phone hotspot instead.
- `SG_CLIENT_ID` to your free SeatGeek client ID. Register an app at the [SeatGeek developer portal](https://developer.seatgeek.com/login) to get one.
- `CITY` to your city

After connecting, the board syncs the time over NTP, which it needs for the countdown.

### Controls
- Left button (GPIO 0): next show
- Right button (GPIO 35): jump to a random show
- If WiFi or the API is unavailable, it falls back to a few built-in shows so the display is never empty

## How It Works
Connects to WiFi, syncs the time over NTP, then pulls upcoming NYC concerts from the SeatGeek API. It keeps just the artist, venue, and date (dropping duplicate acts) and maps the days until the next show to how fast the servo rocks the record.

## Presentation
For the class demo, the ESP32 ran on a phone hotspot with the 3D-printed record mounted on the servo horn, so it rocked in real time while showing upcoming shows on the display.

## References / Acknowledgments
- [SeatGeek Platform API](https://platform.seatgeek.com/)
- [TFT_eSPI library](https://github.com/Bodmer/TFT_eSPI)
- [ArduinoJson](https://arduinojson.org/)
- [ESP32Servo](https://github.com/madhephaestus/ESP32Servo)
- [Servo starter code provided in COMSBC3930](https://comsbc3930-fall-2026.notion.site/Lab-5-Web-APIs-41d350cc6f0580e0bc1cfbdd05e37823)
- Wiring photo from lecture slide 18
- Claude Code Opus 5.5 (AI support mentioned on blog page)
