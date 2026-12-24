# WiFi Robot with LED Effects

Phone-controlled robot with a moving head, a waving arm and colourful LED effects.

**Board:** ESP32 Dev Module

## Photos

![WiFi Robot with LED Effects photo](images/photo.png)

## Circuit diagram

![WiFi Robot with LED Effects circuit diagram](images/circuit.png)

## How it works

- The web page has controls for driving, turning the head and moving the arm.
- 24 RGB LEDs show solid, rainbow, chase and pulse effects in any colour.

## Wiring

| Part | Part pin | GPIO |
|---|---|---|
| Motor driver 1 | RPWM / LPWM | 23 / 22 |
| Motor driver 2 | RPWM / LPWM | 33 / 32 |
| Head motor | Left / right | 18 / 19 |
| Arm servo (continuous rotation) | Signal | 21 |
| WS2812, 24 LEDs | DIN | 15 |

Also connect power and ground for every part.

## Libraries

Use the esp32 board package by Espressif, version 3.x.

Install these from the Arduino Library Manager:

- ESP Async WebServer (ESP32Async)
- Async TCP (ESP32Async)
- FastLED
- ESP32Servo

## Setup

1. Open [`wifi-robot-with-led-effects.ino`](wifi-robot-with-led-effects.ino) in the Arduino IDE and choose the board.
2. Replace these values in the code with your own:
   - `YOUR_WIFI_NAME`
   - `YOUR_WIFI_PASSWORD`
3. Upload the sketch and open the Serial Monitor to check that it starts.
