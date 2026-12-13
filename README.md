# tiny coworker 🤖

A little desk bot that watches what you're doing on your laptop and judges you for it.

- **working** (code, docs, Arduino IDE…) → happy
- **doom-scrolling** (Instagram, Shorts, X…) → angry, then it starts crying if you keep going
- **away from the laptop** → it naps 💤
- **open the laptop** → it wakes up the second the screen comes on

## What you need

| Part | Notes |
|---|---|
| ESP32 DevKit V1 | any ESP32 dev board with the usual 30/38 pins works |
| 1.28" round display, GC9A01 (240×240) | the SPI version with 7 pins |
| 7 female–female jumper wires | |
| USB cable | data cable, not a charge-only one |
| *(optional)* perfboard | to mount the display like in the video |

## Wiring

![wiring diagram](wiring.svg)

| ESP32 | Display |
|---|---|
| 3V3 | VCC |
| GND | GND |
| G18 | SCL |
| G23 | SDA |
| G2 | DC |
| G27 | CS |
| G4 | RST |

## Upload the code

1. Install the **Arduino IDE**.
2. Add ESP32 support: *Settings → Additional boards manager URLs* →
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`, then *Boards Manager* → install **esp32 by Espressif**.
3. *Library Manager* → install **Adafruit GC9A01A** (it pulls in Adafruit GFX too).
4. Open `round_bot/round_bot.ino`, pick board **ESP32 Dev Module** and your USB port, click **Upload**.

The face starts animating straight away. Tap the **BOOT** button to poke it.

## Make it react to your screen (macOS)

Keep the bot plugged in over USB and run:

```bash
python3 laptop/deskbot_link.py          # Ctrl+C to stop
python3 laptop/deskbot_link.py --dry    # test without the bot: prints what it sees
```

The first time, macOS asks to let Terminal control System Events and your browser. Click **OK**, otherwise it can't see which site you're on.

Edit the lists at the top of `deskbot_link.py` to choose which apps and sites count as work and which count as doom-scrolling.

## Bonus: Pomodoro timer

Add a potentiometer (middle pin → **G32**, outer pins → **3V3** and **GND**). Turn it to set focus minutes (5–60), tap BOOT to start or pause, hold BOOT for 1 s to cancel. The bot cheers when a session ends.

## Troubleshooting

- **Blank or flickering screen:** check every wire is pushed in fully. Long jumper wires get noisy, so the code runs the display at 8 MHz.
- **No port in Arduino IDE:** try another USB cable. Some boards also need the CP210x or CH340 driver.
- **The bot never reacts:** run the script with `--dry` and check it prints the app or site you're on.

