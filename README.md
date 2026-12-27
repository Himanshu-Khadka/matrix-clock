
<img width="480" height="141" alt="4a9a87fb-7511-491a-b403-34354b3114de" src="https://github.com/user-attachments/assets/f7e475c6-c7ac-4d60-a45e-4c811c1ee002" />



# Matrix clock

Firmware for an ESP32-C3 Super Mini with an 8x32 MAX7219 matrix, a MAX98357A amplifier, three TTP223 touch sensors and a restart button. `preview.gif` shows what the matrix does.

## Before you flash

- **Matrix:** this code is for the kind with VCC, GND, DIN, CS and CLK pins (MAX7219). It does not work with a matrix that only has 5V, GND and DIN.
- **Restart button:** between GPIO 8 and GND. Don't hold it while uploading, because GPIO 8 has to be high for that.
- **Amplifier:** join SD to 3V3 and leave GAIN open. With SD open, some MAX98357A boards never switch on.
- **Touch sensors:** power from 3V3, with pads A and B left open.

## Flash it: Arduino IDE

No extra libraries are needed.

1. Install the **esp32** boards by Espressif in Boards Manager (tested with 3.3.13 and 4.0.0).
2. Unzip, then open `MatrixClock/MatrixClock.ino`.
3. Tools > Board: **MakerGO ESP32 C3 SuperMini**. It fits other Super Mini boards too.
4. Tools > Partition Scheme: **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**. It leaves room for a second copy, which updates need.
5. Pick the port and press Upload. If the port doesn't show up, hold BOOT, tap RST, let go of BOOT and try again.

## Flash it: ready-made file

`MatrixClock-factory.bin` is attached to every release.

```
python -m esptool --chip esp32c3 write-flash 0x0 MatrixClock-factory.bin
```

This also clears any saved settings.

To keep the saved settings on a clock that has only ever been flashed by USB, write just the program. `MatrixClock.bin` is attached to every release too:

```
python -m esptool --chip esp32c3 write-flash 0x10000 MatrixClock.bin
```

Versions before 1.4 may say they can't reach GitHub, or can't find it. Flash those once more by USB. After that you never need the cable: if GitHub is out of reach, the page takes the file.

## First use

1. The matrix says Hello, Booting, then scrolls the clock's own Wi-Fi name and password. They are also printed on the serial port at 115200 baud.
2. Join that Wi-Fi on your phone. The page should pop up; if not, open http://192.168.4.1.
3. Under Settings, connect the clock to your home Wi-Fi. That is where the time and weather come from.

On your home Wi-Fi the same page is at http://matrixclock.local. Without home Wi-Fi, the clock takes the time from your phone when you open the page, and loses it when the power goes.

## Updates

The clock looks at the newest release of the repo named in `version.h`, one minute after it starts and then once an hour. If there is a newer one, it installs it and restarts. Settings and alarms stay.

- It waits while something rings, a timer runs, or an alarm is less than 10 minutes away.
- It asks GitHub's API for the newest version and the SHA-256 fingerprint of its file, over a checked connection. A download that doesn't match the fingerprint is thrown away.
- A new version has to run for 45 seconds and reach your Wi-Fi. If it crashes, or can't get online within 10 minutes, the old version comes back and that release is skipped.
- Name lookups go to your router first. If it doesn't answer, the clock asks 1.1.1.1 and 8.8.8.8.
- If the clock can't get to GitHub at all, download `MatrixClock.bin` from the newest release and give it to the clock with Settings > Install a file. A damaged or wrong file is refused, and a version that doesn't work is undone.
- Settings > Updates shows the version, checks right away, and can turn automatic installing off.
- A copy you upload from the Arduino IDE has build number 0. It tells you about releases but installs one only when you press Install, so it never overwrites what you are testing. The ready-made file updates by itself.

### Setting up the repo

1. The repo has to be **public**, because the clock downloads without a password.
2. It should be called `Himanshu-Khadka/matrix-clock`. For another name, change `FW_REPO` in `MatrixClock/version.h` before you flash.
3. Put everything in this folder at the top of the repo, `.github` included.

### Publishing a new version

Push a change to `main`. GitHub runs the tests, builds the firmware and publishes it as a release, and the clocks pick it up within the hour. If a test or the build fails, nothing is published. The Actions tab shows how it went. Anyone who can push to the repo can change what your clock runs.

## Controls

| | Tap | Hold |
| --- | --- | --- |
| Sensor 1 | next screen | show the Wi-Fi name and password |
| Sensor 2 | start or pause the timer | cancel the timer |
| Sensor 3 | brightness | show the next alarm |
| Any, while an alarm rings | snooze | stop |
| Any, while the timer rings | stop | stop |

The restart button restarts the program. Settings, alarms and a running timer survive it, and a power cut too.

## If something looks wrong

| What you see | What to do |
| --- | --- |
| Picture upside down | Settings > Turn the picture upside down |
| Letters scrambled in each block | Settings > Other matrix type |
| No sound from Play | Read the line under Play. "Stuck" names a pin that touches something it shouldn't. "Leaving the clock's board" means the fault is after the board: join the amp's SD pin to 3V3 (some amp boards stay off while it is open), then check 5 V on VIN, GND, DIN to GPIO 5, BCLK to 7, LRC to 20, and the speaker wires |
| Restarts when an alarm rings | Use a 5 V 2 A charger, lower the volume, check the capacitor at the amp |
| Won't join home Wi-Fi | It must be a 2.4 GHz network. Check the password |
| Only every second touch works | That sensor is set to toggle: open its pad B |
| "Couldn't reach GitHub" | The page says why. "The internet doesn't answer": other devices on that Wi-Fi should be able to open 1.1.1.1; if they can, move the clock closer. "No name server found": something on the network blocks lookups. "Secure connection failed": press the restart button and try again. Settings > Install a file works without any of these |
| Weather missing | It needs home Wi-Fi and tries again every minute |

## Changing it

| File | What it does |
| --- | --- |
| `config.h` | pins and limits |
| `MatrixClock.ino` | start-up and the main loop |
| `app` | what rings, what each touch does |
| `schedule` | alarms, the timer, time changes |
| `display`, `canvas`, `font.h` | everything on the matrix |
| `synth`, `sound` | the alarm sounds |
| `online`, `api`, `page.h` | Wi-Fi, weather and the web page |
| `update`, `ota` | reading releases, installing them, going back |
| `version.h` | build number and repo |
| `storage` | saving to flash |

- Page: edit `web/index.html`, then run `python tools/build_page.py`. GitHub also does this for each release.
- Letters: edit `tools/make_font.py` and run it.
- Tests on a PC: `test/run.sh`. Try the page on a PC: `python test/page_server.py`.

Weather and place search come from Open-Meteo, free for non-commercial use. The page's font is Manrope (SIL Open Font License, see `web/OFL.txt`).
