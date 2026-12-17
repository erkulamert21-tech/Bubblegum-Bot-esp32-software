# Bubblegum ESP32-S3 firmware

Drives Bubblegum's 4-motor skid-steer base and 7-servo arm from **either**
a custom handheld ESP-NOW controller **or** a web page on any computer (Mac, Windows,
Chromebook, even a phone). Both work at the same time, so you can switch whenever you like. Compiles cleanly (no warnings) on ESP32 Arduino core 2.0.9,
board "ESP32S3 Dev Module". Core 3.x is supported through `#if` blocks but has not been compile-tested.

## Folder layout
```
platformio.ini            PlatformIO project (or copy files into an Arduino IDE sketch)
include/Config.h          EVERY pin, limit and servo spec. Start here.
include/Protocol.h        The packet format shared by robot + controller
include/Pwm.h             Tiny wrapper so PWM code works on core 2.x and 3.x
include/Drivetrain.h  src/Drivetrain.cpp   4 motors via 2x L298N
include/PCA9685.h     src/PCA9685.cpp      Servo board driver (no library needed)
include/Arm.h         src/Arm.cpp          7-joint arm logic
include/Radio.h       src/Radio.cpp        ESP-NOW receiver + WiFi hotspot
include/WebLink.h     src/WebLink.cpp      Web page server + WebSocket receiver
include/ControllerPage.h                   The web page baked into the firmware (generated)
web/controller.html       The browser controller (open it straight from your Mac)
tools/make_page.py        Re-generates ControllerPage.h after you edit the HTML
src/main.cpp              Ties it together: control loop, button mapping, failsafe
controller_example/       Firmware for an ESP32-based controller (sticks + buttons)
```

## Library needed
- **WebSockets** by Markus Sattler (links2004). PlatformIO installs it automatically.
  In Arduino IDE, install it from Library Manager.

## Using the browser controller (Mac / PC)
1. Power the robot. It creates a WiFi network: **Bubblegum-Robot**, password `bubblegum123`
   (change both in Config.h).
2. Join that network from the Mac. You'll have no internet while you're on it, which is normal.
3. Either double-click `web/controller.html`, or open Chrome/Safari to **http://192.168.4.1**.
   The robot serves the same page itself.
4. The header turns green ("Connected"). Press **Enter** (or the Arm button) to arm.
5. Drive with the on-screen sticks, the keyboard (WASD + IJKL, key list on the page), or a USB/Bluetooth
   Xbox/PlayStation gamepad plugged into the Mac.
- **Esc or Space = emergency stop.** If you switch tabs or close the page, the robot stops by itself after 0.3 s.
- After editing `web/controller.html`, run `python3 tools/make_page.py` before re-flashing so the robot serves the new version.
- If you use both controllers at once, they will fight over the robot. Use one at a time.

## Default wiring (placeholders, change in Config.h)
| Part | Signal | ESP32-S3 GPIO |
|---|---|---|
| L298N #1 ch A (front-left) | ENA / IN1 / IN2 | 4 / 5 / 6 |
| L298N #1 ch B (rear-left)  | ENB / IN3 / IN4 | 7 / 15 / 16 |
| L298N #2 ch A (front-right)| ENA / IN1 / IN2 | 17 / 18 / 21 |
| L298N #2 ch B (rear-right) | ENB / IN3 / IN4 | 10 / 11 / 12 |
| PCA9685 | SDA / SCL | 8 / 9 |

PCA9685 channels: 0 base (DS3225), 1 shoulder (DS3245SG), 2 elbow (DS3245SG),
3 wrist pitch (FS5115M), 4 wrist roll (FS5106B), 5 gripper (FS90), 6 aux (FS90).

**Power, important:**
- Pull the 5 V jumpers off ENA/ENB on both L298Ns, or the PWM pins will fight 5 V.
- Tie all grounds together: battery, both L298Ns, PCA9685, ESP32.
- PCA9685 VCC = 3.3 V from the ESP32 (logic). The servo power terminal (V+) needs its own
  beefy 5-6.8 V supply (a UBEC, 10 A+). Two DS3245SG can each pull roughly 3 A when stalled. Never power servos from the ESP32.
- The L298N drops about 2 V, so the 12 V motors see about 10 V.

## Controls
| Input | Action |
|---|---|
| START | Arm / disarm (boots **disarmed**) |
| Left stick | Drive: Y forward/back, X turn |
| L bumper (hold) | Slow mode (40 %) |
| Right stick, mode 0 | X base, Y shoulder |
| Right stick, mode 1 | X wrist roll, Y elbow |
| SELECT | Toggle right-stick mode |
| X / Y | Wrist pitch up / down |
| A / B | Gripper close / open |
| L3 / R3 | Aux servo - / + |
| R bumper | Arm returns to home pose |

Status LED: red = no controller, amber = connected but disarmed, green = armed.

## First-time bring-up
1. Flash the robot and open the serial monitor at 115200. Copy the printed `Robot MAC`.
2. Put that MAC into `ROBOT_MAC` in `controller_example/src/main.cpp`, then flash the controller.
3. **Arm off the robot, or arm near the home pose:** servos snap to `home_deg` at power-up.
4. Put the robot on blocks. Arm it and push forward. Any wheel spinning backwards: flip its `invert` in Config.h.
5. Find the lowest `MOTOR_MIN_DUTY` that still moves the robot on the floor.
6. Move each joint slowly to its real mechanical limits and set `min_deg`/`max_deg` so nothing binds.
   Check `range_deg` / pulse widths against each servo's datasheet (the DS32xx come in 180° and 270° versions).

---

# How the code works

## 1. The big picture
The robot is a loop that runs 100 times a second (`loop()` in main.cpp). Every tick it:
1. Asks the radio for the newest controller packet.
2. If no packet has arrived for 300 ms → **failsafe**: stop the motors, freeze the arm.
3. Otherwise it turns stick and button values into *targets*: a motor speed and joint speeds.
4. Calls `drive.update()` and `arm.update()`, which move the real hardware a small step toward those targets.

Separating "decide what we want" (step 3) from "move hardware toward it" (step 4) is the main pattern
in robot code. It's what makes smoothing, limits and failsafes easy to add.

## 2. The packet (Protocol.h)
The controller sends a 15-byte `ControlPacket` 50 times a second: four stick axes (-1000..1000),
a 16-bit `buttons` field where each bit is one button, a sequence number, and a checksum.
- `#pragma pack(1)` stops the compiler adding padding bytes, so both boards agree byte-for-byte.
- `magic`, `version` and `checksum` let the robot ignore junk or packets from an older controller build.
- Buttons as bits: `p.buttons & BTN_A` is non-zero when A is held.

## 3. Radio (Radio.cpp) and the browser link (WebLink.cpp)
ESP-NOW is Espressif's connectionless protocol: WiFi radio, no router, a few ms of latency.
`esp_now_register_recv_cb(onRecv)` tells the WiFi driver to call `onRecv` whenever a packet lands.
That callback runs in a **different task** from `loop()`. So the packet is copied inside
`portENTER_CRITICAL` / `portEXIT_CRITICAL`, a lock that stops `loop()` from reading half-written data.
`msSinceLastPacket()` drives the failsafe.

The robot also runs a WiFi **access point** (`WIFI_AP_STA` mode). ESP-NOW shares the same radio and channel,
so both links work together. The browser page builds the exact same 15-byte packet in JavaScript
(`buildPacket()` uses a `DataView`, little-endian, same checksum) and sends it as a binary **WebSocket**
message. `WebLink.cpp` hands those bytes to `radio::inject()`, so they pass through the same validation as
ESP-NOW packets. Everything after that is shared code. The robot sends a small JSON status back every
200 ms, which the page uses for its ARMED badge, motor bars and servo angles.

## 4. Turning sticks into commands (main.cpp)
- `axis()` applies a **deadzone** (sticks never rest at exactly 0) and a **squared curve** (half stick = quarter speed),
  which gives fine control near the center.
- **Edge detection:** `pressed = buttons & ~prevButtons` is only true on the tick a button goes down. That's why
  holding START toggles armed once, not 100 times a second.
- **Arcade drive:** `left = throttle + turn`, `right = throttle - turn`. If either goes past 1, both are scaled down
  together so the turn shape is kept.

## 5. Drivetrain (Drivetrain.cpp)
An L298N channel has two direction pins (IN1/IN2) and an enable pin (EN):
IN1 high + IN2 low = forward, the reverse = backward, both low = coast. Speed comes from **PWM** on EN:
switching on and off 1000 times a second, where the fraction of time "on" (duty) sets the average voltage.
- **Slew limiting** in `update()`: the output can only change by `DRIVE_RAMP_PER_MS` each millisecond. This stops
  instant full reverses that strip gears and brown out the ESP32.
- **MIN_DUTY**: geared motors don't move below about 15-20 % duty, so stick 0..1 is mapped onto MIN_DUTY..100 %.
- `Pwm.h` hides the API difference between Arduino-ESP32 core 2.x (`ledcSetup` + channel) and 3.x (`ledcAttach` by pin).

## 6. Servos & the PCA9685 (PCA9685.cpp, Arm.cpp)
A hobby servo wants a pulse every 20 ms (50 Hz). The pulse **width** sets the angle: about 500 µs at one end, about 2500 µs at the other.
The PCA9685 generates 16 of these in hardware. We only tell it over I2C (two wires, SDA/SCL) where to turn each
pulse off, on a 0-4095 tick scale. `begin()` sets the prescaler so one cycle = 20 ms. `writeMicroseconds()` converts
µs to ticks.

`Arm` uses **velocity control**: the stick sets how fast a joint moves, not where it is. Each tick:
`angle += speed × dt`, clamped to `[min_deg, max_deg]`. Let go and the joint holds where it is. That's much easier
to drive than position control, where letting go would snap the arm back to center. `goHome()` walks every joint
back at 40°/s. `written_[]` skips I2C writes when nothing changed.

## 7. Safety layers, summarized
1. Boots disarmed, and START must be pressed. E-STOP (Esc) always disarms; it never toggles.
2. Failsafe after 300 ms without a valid packet.
3. Checksum/magic/version reject corrupted packets.
4. Joint soft limits in Config.h.
5. Motor ramping.

## Ideas for next steps
- Send telemetry back to the controller (battery voltage, armed state) over ESP-NOW.
- Measure battery voltage with a divider on an ADC pin; cut motors when it's low.
- Inverse kinematics: move the gripper in x/y/z instead of joint-by-joint. This pairs well with the Isaac Sim model.
