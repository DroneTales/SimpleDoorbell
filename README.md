# Simple Doorbell for Apple Home

![License: GPL v3](https://img.shields.io/badge/license-GPL--3.0-blue)
![Platform: ESP32-C3](https://img.shields.io/badge/platform-ESP32--C3-informational)
![Connectivity: 433 MHz + Wi-Fi](https://img.shields.io/badge/connectivity-433%20MHz%20%2B%20Wi--Fi-informational)
![Firmware: HomeSpan](https://img.shields.io/badge/firmware-HomeSpan-success)
![OTA: enabled](https://img.shields.io/badge/OTA-enabled-success)
![Apple Home: HomeKit](https://img.shields.io/badge/Apple%20Home-HomeKit-success)

Here you will find the firmware and build guide for a DIY doorbell compatible with Apple Home. It turns an inexpensive 433 MHz wireless doorbell into a native HomeKit accessory with an ESP32-C3 SuperMini and HomeSpan: doorbell notifications, HomePod sound and a local chime you can mute from the Home app. No camera, no Homebridge; for the camera variant, see [VideoDoorbell](https://github.com/DroneTales/VideoDoorbell). Questions are welcome in my [Telegram channel](https://t.me/drone_tales).

<img width="1280" height="640" alt="Simple Doorbell for Apple Home" src=".github/social-preview.png" />

**Components used**

- Wireless doorbell (433 MHz, 2×AA receiver, 12 V transmitter; any model with a discrete chime trigger) - 1 pc.
- ESP32-C3 SuperMini (ESP32C3FN4, 4 MB flash) - 1 pc.
- 5 V 1 A USB power supply (phone charger and USB cable) - 1 pc.
- Hookup wire - 4 thin wires: signal in, signal out, 3.3 V, GND.
- Double-sided tape - as needed.

**Tools**

- Soldering iron, sharp knife or cutter, multimeter. An oscilloscope helps to find the trigger trace.

**Arduino libraries used**

- esp32 by Espressif Systems (board) 3.3.12
- HomeSpan 2.1.8

**Arduino IDE settings**

- Board: ESP32C3 Dev Module
- ESP CDC On Boot: Enabled
- CPU Frequency: 80MHz (WiFi)
- Core Debug Level: None
- Erase All Flash Before Sketch Upload: Disabled
- Flash frequency: 80Mhz
- Flash Mode: QIO
- Flash Size: 4MB (32Mb)
- JTAG Adapter: Disabled
- Partition Scheme: No FS 4MB (2MB APP x2)
- Upload Speed: 921600
- Zigbee Mode: Disabled
- Programmer: Esptool

### Videos

1. [Apple Home: A Smart Doorbell — Cheap and Cheerful](https://youtu.be/UexestUQARw) — the complete build: modifying the receiver, wiring the ESP32-C3, flashing and HomeKit setup. Russian audio, English subtitles available.

## Features

- Native HomeKit doorbell over WiFi (HAP), paired directly with Apple Home.
- Standard doorbell notifications on iPhone, iPad and Apple Watch.
- Optional HomePod doorbell sound, controlled from the Home app.
- The original chime remains available; it can be enabled or muted remotely and by automation.
- The chime is played asynchronously in a separate FreeRTOS task, so HomeSpan keeps polling while it sounds.
- The chime state is stored in NVS and survives reboots.
- If enabled, the local chime keeps working even when WiFi or HomeKit is unavailable.
- OTA firmware updates over WiFi; the default OTA password is `homespan-ota` and can be changed in the sketch.
- Small, cheap and open source (GPL-3.0).

## How it works

The wireless doorbell has a radio receiver, a sound chip and a speaker. When the transmitter button is pressed, the radio section outputs a single pulse of about 0.8 s at about 3 V. Originally this pulse goes through a PCB trace to a transistor that starts the sound chip.

The modification cuts that trace and inserts the ESP32:

- the radio output becomes an **input** to the ESP (GPIO3);
- the chime trigger becomes an **output** from the ESP (GPIO10).

The ESP detects the pulse and sends a HomeKit doorbell event. If the sound switch is on, a background task drives GPIO10 for 250 ms to play the original chime; the chime chip then plays its melody as usual.

```
wireless button ──433 MHz──► receiver radio ──[cut trace]──► chime trigger ──► sound chip ──► speaker
                                    │                              ▲
                                    │ GPIO3                        │ GPIO10
                                    ▼                              │
                             ESP32-C3 SuperMini ───────────────────┘
                                    │
                                    └── 2.4 GHz WiFi ──► Apple Home (notifications, HomePod)
```

The ESP is powered from a 5 V USB supply. The receiver board is powered from the ESP's 3.3 V regulator instead of its original 2×AA batteries (the receiver draws about 50 mA).

## Hardware modification

> **There is no schematic for this modification.** The exact PCB layout depends on the doorbell model and batch; the video is the reference. Verify the signal with a multimeter or oscilloscope before cutting anything. Proceed at your own risk.

1. Open the receiver, remove the PCB and the speaker.
2. Locate the sound chip and the transistor that triggers it. In the author's unit, the radio output drives the transistor input through a short PCB trace.
3. Verify the signal: power the receiver from 3 V and press the transmitter button. The radio output should show a single pulse of about 0.8 s and about 3 V. The receiver draws about 50 mA.
4. Cut the trace between the radio output and the transistor input. Check with a multimeter that the two sides are no longer connected.
5. Solder the wires:

   | ESP32-C3 SuperMini | Receiver board | Direction |
   |---|---|---|
   | GPIO3 | radio output side of the cut | input, ~3 V pulse |
   | GPIO10 | chime trigger side (transistor) | output, 250 ms HIGH |
   | 3V3 | receiver V+ (battery +) | power |
   | GND | receiver GND (battery −) | ground |

6. Remove the battery contacts. The receiver is now powered from the ESP.
7. Power the ESP from 5 V USB, mount it with double-sided tape inside the receiver, and route the USB cable.

Pin summary:

| GPIO | Function |
|---|---|
| GPIO8 | Onboard status LED |
| GPIO9 | Onboard BOOT button, used as the HomeSpan control button |
| GPIO3 | Ring input from the receiver radio |
| GPIO10 | Chime trigger output |

Notes:

- The receiver is a 3 V board. Do not power it from 5 V.
- ESP32-C3 GPIOs are 3.3 V and are not 5 V tolerant. If your receiver is a 5 V board, power it from 5 V and add a divider on the signal; never connect its output directly to GPIO3.
- The cut trace is essential: without it, the radio still triggers the chime directly and the ESP cannot mute it.
- Check the chime trigger path before soldering GPIO10. If the transistor base is driven without a series resistor, add one (about 1 kΩ) in series to limit the base current. If the receiver already has a resistor between the cut and the base, do not add a second one.
- GPIO10 floats until `setup()` configures it as an output. If the chime clicks briefly at power-up, add a 10 kΩ pull-down from GPIO10 to GND.
- Keep the 433 MHz antenna away from the ESP32 antenna and metal parts; test the range after assembly.

## Firmware

The sketch uses HomeSpan 2.x and the ESP32 core. The compiled firmware uses about 1.5 MB of the 2 MB OTA partition (75%) and 51 KB of RAM.

The firmware version is defined once as `FIRMWARE_VERSION` (`1.0.4.0`) and used in every `FirmwareRevision` characteristic. This is the HAP firmware revision exposed to HomeKit controllers. `homeSpan.setSketchVersion()` additionally publishes it in the HomeSpan mDNS record and serial log; it is not a HomeKit value and does not change what the Home app displays. Bump the constant whenever the firmware changes; users build or download the current sketch from the repository.

### Flashing

1. Open `SimpleDoorbell.ino` in the Arduino IDE.
2. Select **ESP32C3 Dev Module**, the correct port, and the settings above.
3. Upload over USB. The first installation, and any change of the partition scheme, must be done over USB because the partition table is written over the serial connection.
4. Open the Serial Monitor at **115200** baud to see HomeSpan logs (optional).

Optional command-line build:

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc,CPUFreq=80,FlashMode=qio,FlashSize=4M,PartitionScheme=no_fs,UploadSpeed=921600" .
```

### Configuration

The main constants are at the top of the sketch:

| Constant | Default | Purpose |
|---|---|---|
| `BELL_BUTTON_SIGNAL_DURATION` | 500 ms | Minimum HIGH pulse on GPIO3 that counts as a ring. The original receiver outputs about 800 ms; lower this value if your receiver's pulse is shorter. |
| `BELL_SIGNAL_DURATION` | 250 ms | Length of the chime trigger pulse on GPIO10. |
| `STATUS_LED_PIN` | GPIO8 | Onboard status LED. |
| `CONTROL_PIN` | GPIO9 | BOOT button used by HomeSpan. |
| `BELL_BUTTON_PIN` | GPIO3 | Ring input from the receiver. |
| `BELL_SIGNAL_PIN` | GPIO10 | Chime trigger output. |

Behaviour:

- The local chime switch is **off by default** after flashing or a factory reset. Turn it on in the Home app to hear the original chime.
- The switch state is stored in NVS and survives reboots.
- A valid ring is a HIGH pulse of at least `BELL_BUTTON_SIGNAL_DURATION` (500 ms); shorter pulses are ignored as noise.
- The chime is played by a separate task, so HomeSpan keeps polling while it sounds.
- The HomeKit event is sent on every ring regardless of the chime switch.
- Repeated rings are processed independently by design; there is no cooldown.

### Firmware structure

- `FIRMWARE_VERSION` — single source of the firmware version.
- `Doorbell` — HomeKit `Service::Doorbell` with a `ProgrammableSwitchEvent` characteristic.
- `DoorbellSwitch` — HomeKit `Service::Switch`; stores the local chime setting in NVS.
- `RingInterrupt()` — GPIO3 interrupt handler; measures the pulse, ignores noise shorter than `BELL_BUTTON_SIGNAL_DURATION`, and notifies the chime task.
- `DoorbellSignalTask()` — FreeRTOS task; waits for a notification and pulses GPIO10 for 250 ms when the chime is enabled.
- `loop()` — sends the HomeKit doorbell event; the chime itself is handled by the task.
- `MarkOtaValid()` — polling callback; marks the OTA image valid after the first poll.
- `IsOtaPending()` — checks whether the running image is still `PENDING_VERIFY`.
- `Reboot()` — restarts the device; used to trigger OTA rollback.

### Pairing code

The default code is **512-34-594** (digits `51234594`), set with `homeSpan.setPairingCode("51234594")`.

- To change it permanently, edit that line and reflash.
- HomeSpan also allows changing the code at runtime (setup page or the `S` serial command). This sketch calls `setPairingCode()` on every boot, so the compiled-in code is restored after a reboot. For a permanent change, edit the sketch.
- During WiFi setup, leave the pairing code field blank to keep the compiled-in code.

### OTA updates

OTA is enabled with `homeSpan.enableOTA()` in `setup()`, before `homeSpan.begin()`. The sketch uses the **No FS 4MB (2MB APP x2)** partition scheme: two 2 MB application partitions, so OTA writes the inactive one while the current firmware keeps running.

The device's mDNS hostname is **`Doorbell-<accessory ID>`** (the serial log prints it as `HostName: Doorbell-<accessory ID>.local`). `<accessory ID>` is the 12 hex characters of the accessory ID. HomeSpan uses this name for the OTA network port; the Home app display name stays `DroneTales Simple Doorbell Bridge`.

#### Updating over WiFi

1. Power the doorbell and make sure it is connected to the same network as your computer.
2. In the Arduino IDE, open **Tools → Port** and select the doorbell's **network port** (named `Doorbell-<accessory ID>` after the device joins WiFi). It is not a serial port. After upgrading from a build with the old `HomeSpan-...` hostname, select the new port.
3. Upload the sketch. On the first OTA upload the IDE asks for the OTA password: **`homespan-ota`**. The IDE keeps the password in memory for the rest of the session.
4. The device reboots into the new firmware. WiFi credentials and HomeKit pairing are preserved.

The first installation — and any change of the partition scheme — must be done over USB, because the partition table is written over the serial connection. OTA also requires the device to be online; if WiFi is unavailable, use USB.

#### Changing the OTA password

The default OTA password is **`homespan-ota`**. To change it in the sketch, pass a password to `enableOTA()` before `homeSpan.begin()`:

```cpp
homeSpan.enableOTA("my-new-password");
```

The password must be 1–32 characters. HomeSpan hashes it before use, but the plaintext is still compiled into the firmware; for a secret password, use the HomeSpan CLI `O` command, which stores only a hash in NVS. A password set in the sketch takes precedence over the NVS value and does not change it. The default password is public — change it if the doorbell is on a shared network.

#### Safety checks

With the default `safeLoad` enabled, HomeSpan rejects OTA images that are not HomeSpan sketches. After an OTA reboot, the new sketch must also call `homeSpan.enableOTA()`; if it does not, the device rolls back to the previous firmware. This sketch calls `enableOTA()`, so OTA updates work with these safety checks.

#### Rollback

The sketch includes `SpanRollback.h`, so an OTA image is not marked valid automatically. It stays `PENDING_VERIFY` until `MarkOtaValid()` calls `homeSpan.markSketchOK()` after the first `homeSpan.poll()`.

If the new firmware crashes before that point, the bootloader rolls back to the previous valid firmware on the next reboot. If `xTaskCreate()` fails while the image is still `PENDING_VERIFY`, the sketch calls `Reboot()`, which triggers the same rollback. If it fails on a USB image (or an already valid OTA image), the sketch does not reboot: the interrupt remains attached and HomeKit still receives rings, but the local chime is skipped.

Every firmware uploaded via OTA must include `SpanRollback.h` and call `markSketchOK()`; otherwise the Arduino core validates it before `setup()` and rollback is not possible. USB uploads are not affected. Once the sketch is marked valid, a later crash no longer rolls back.

## HomeKit setup

### 1. Configure WiFi

HomeSpan does not start the setup access point automatically in this build, so use the control button (the onboard **BOOT** button, not **RESET**):

1. Power the device.
2. Press and hold the control button for about **3 seconds**, until the LED starts blinking; release. The device enters command mode, and the LED shows the current menu item (1 blink).
3. Short-press the button twice to move to menu item 3 (the LED blinks 2, then 3 times). Menu item 3 is **WiFi setup**.
4. Press and hold for about **3 seconds**, until the LED blinks rapidly; release. The setup access point starts.
5. On your phone, connect to the **`HomeSpan-Setup`** WiFi network. Password: **`homespan`**.
6. The setup page should open automatically; if it does not, open [http://192.168.4.1](http://192.168.4.1).
7. Select your **2.4 GHz** WiFi network, enter its password, and leave the pairing code field blank. Save.
8. The device reboots, joins the network, and the LED indication changes.

> The ESP32-C3 supports 2.4 GHz WiFi only. If the LED is hidden after assembly, you can also configure WiFi over USB: open the Serial Monitor at 115200 baud and type `W`.

### 2. Add to Apple Home

1. Open the **Home** app → **+** → **Add Accessory** → **More Options**.
2. Select **DroneTales Simple Doorbell Bridge**.
3. Enter the pairing code: **512-34-594** (or the code you set in the sketch).
4. Assign a room and a name (for example, "Front Door").
5. If prompted, choose whether the **HomePod** should play the doorbell sound. You can change this later in the accessory settings.
6. The bridge exposes two accessories: **Simple Doorbell** and **Simple Doorbell Sound Switch**. You can rename them and assign them to rooms in the Home app.

### 3. Enable the local chime

The sound switch is off by default. Turn on **Simple Doorbell Sound Switch** to make the original chime play. The setting is saved on the device.

### 4. HomePod and notifications

- The firmware sends a HomeKit doorbell event on every ring. Whether you get a notification depends on the Home app notification settings.
- The HomePod doorbell sound is a HomeKit setting for the accessory. Enable or disable it during setup or later in the accessory settings.
- The sound switch mutes the **local chime only**. It does not mute iPhone notifications or the HomePod. To silence the HomePod at night, disable its doorbell sound or use a Focus; to silence the local chime, automate the switch.

### 5. Command mode and reset

In command mode, short presses cycle through the menu; a ~3 s hold selects the item. The LED blinks the item number.

| Blinks | Action |
|---|---|
| 1 | Exit command mode |
| 2 | Reboot |
| 3 | Start WiFi setup access point |
| 4 | Delete HomeKit pairing data |
| 5 | Erase WiFi credentials |

To perform a **factory reset**, hold the control button for about **10 seconds**. This erases WiFi credentials, HomeKit pairing data and stored characteristic values; the local chime returns to off.

### 6. Serial console

For diagnostics, connect USB and open a serial terminal at **115200** baud. HomeSpan accepts commands such as `?` (help), `W` (WiFi setup) and `F` (factory reset). The device prints its IP address and status at boot.

## Using the doorbell

- Press the wireless button: the original chime plays (if enabled) and Apple Home gets a doorbell event.
- Turn the sound switch off to mute the local chime — for example, at night. Automate it with a time-based automation.
- The chime setting survives reboots.
- If WiFi is unavailable, the local chime (when enabled) still works; HomeKit notifications resume when the device reconnects.
- To reconfigure WiFi, use command mode item 3; to start over, do a factory reset.

## Troubleshooting

| Problem | What to check |
|---|---|
| No `HomeSpan-Setup` network | Enter command mode (hold ~3 s), select item 3 (3 blinks), hold ~3 s. Alternatively use the serial command `W`. |
| The accessory does not appear in the Home app | Phone and device on the same subnet; 2.4 GHz network; wait 1–2 minutes; check the serial log for the device's IP address. |
| "Unable to add accessory" | Wrong pairing code; the code was changed; delete pairing data (command mode item 4) and retry. |
| No notifications | Home app notification settings; a home hub is needed for remote access; check that the device is online. |
| No local chime | The sound switch is off by default; check the GPIO10 wiring, the transistor side of the cut, and the common ground. |
| Notification works, no chime | Same as above; also check that the chime trigger pulse is long enough (`BELL_SIGNAL_DURATION`). |
| Chime works, no notification | Check the GPIO3 wiring (radio side); the pulse may be shorter than 500 ms — lower `BELL_BUTTON_SIGNAL_DURATION`. |
| Random rings | Noise on GPIO3; keep wires short, add a 100 nF capacitor from GPIO3 to GND, and check the receiver's ground. |
| Device reboots when the chime plays | Weak 5 V supply or bad ground; use a 1 A supply and check the 3.3 V regulator. |
| USB upload fails | Hold **BOOT**, press and release **RESET**, release **BOOT**, then upload again. |
| No OTA network port in the Arduino IDE | The device must be connected to WiFi and on the same subnet as the computer; wait a minute; check the serial log for `Starting OTA Server`. |
| OTA upload fails with an authentication error | Use the OTA password (default `homespan-ota`); if it was changed, use the new password, or connect USB and set a new one with the CLI `O` command. |
| OTA upload is rejected or the device rolls back | The new sketch must be a HomeSpan sketch and must call `homeSpan.enableOTA()`; check that the partition scheme includes OTA. |
| OTA sketch does not fit | The OTA app partition is 2 MB; the current firmware uses about 1.5 MB. |
| After OTA the device returns to the previous firmware | The new image crashed before `markSketchOK()`, does not call `markSketchOK()`, or does not call `enableOTA()`; check the serial log and the new sketch. |
| After OTA the device keeps booting a crashing image | The new image does not include `SpanRollback.h`; add it and call `markSketchOK()` after the first poll. |

## Notes and limitations

- **No camera and no video.** HomeKit sees a doorbell only. For video, see [VideoDoorbell](https://github.com/DroneTales/VideoDoorbell).
- **OTA updates** use the No FS 4MB (2MB APP x2) partition scheme; the OTA app partition is 2 MB, and the current firmware uses about 75% of it.
- If the chime task cannot be created on a USB or already-valid image, HomeKit notifications still work; only the local chime is skipped.
- **No schematic.** PCB layouts vary between doorbell models; identify the trace yourself.
- The receiver is a 3 V board; the ESP32-C3 is not 5 V tolerant.
- The local chime is off by default after flashing or a factory reset.
- The pairing code is compiled into the firmware; edit the sketch for a permanent change.
- Remote access requires a home hub (HomePod or Apple TV); the HomePod doorbell sound requires a HomePod.
- This is a DIY project, not an Apple-certified HomeKit accessory.
- The setup access point and the control button are provided by HomeSpan; see its documentation for more options.

## Project layout

```
.
├── SimpleDoorbell.ino   # firmware
├── README.md
├── LICENSE              # GPL-3.0
└── .github/
    ├── social-preview.png
    ├── FUNDING.yml
    └── ISSUE_TEMPLATE/
        ├── bug_report.md
        └── feature_request.md
```

## See also

- [VideoDoorbell](https://github.com/DroneTales/VideoDoorbell) — the camera variant
- [HomeSpan](https://github.com/HomeSpan/HomeSpan) — HomeKit implementation for ESP32
- [Telegram channel](https://t.me/drone_tales)

## License

This project is licensed under the **GNU General Public License v3.0**. See [LICENSE](LICENSE).

Apple Home, HomeKit, HomePod, iPhone and iPad are trademarks of Apple Inc. This project is not affiliated with Apple.
