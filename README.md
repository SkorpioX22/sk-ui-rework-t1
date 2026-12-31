# SK UI Rework for Heltec Mesh Node T1

![SK UI Rework title and illustrated Heltec Mesh Node T1 showing the Night Red home screen](media/01-sk-ui-rework.png)

SK UI Rework is community firmware that gives the Heltec Mesh Node T1 a two-button launcher, an outdoor dashboard, and tools for finding your way back and recording trips. It builds on Meshtastic **2.8.3**, retaining its mesh networking and existing phone, web, and CLI interfaces. This is an independent preview build for the **Heltec Mesh Node T1 (nRF52840)** only.

**[Try the tour and flash your T1](https://davecuylercruz.com/t1rework/)** · **[Download 2.0 Preview 1](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/tag/v2.0.0-preview.1)** · **[Firmware source](https://github.com/SkorpioX22/sk-ui-rework-t1/tree/firmware/7354a81)** · **[Press images](media/README.md)**

## What's new in 2.0 Preview 1

**Build `2.8.3.7354a81`** brings faster screen updates, 14 themes and a new way to check performance directly on the T1.

| Startup in the simulator | Launcher timing from a physical T1 |
| --- | --- |
| ![Mountain animation finishes with an SK monogram and Meshtastic credit](media/sk-boot.png) | ![USB screen capture showing five frames across 127 ms, 31 FPS and 6837 microseconds peak SPI time](media/launcher-timing.png) |

- **Motion:** A mountain outline turns into the SK monogram at startup. The launcher glides between apps, the menu highlight follows your selection, and a line fills while you hold a button. Use **Settings → Reduce motion** for instant transitions.
- **Preferences:** The palette, button layout and reduced-motion option survive a restart. Switch palettes in **Settings → Display** without reflashing.
- **Diagnostics:** Open **Settings → Diagnostics** and tap through accelerometer and gyro readings, GNSS and compass status, free heap, dashboard FPS, sensor readiness and the last launcher move. Enable **Sensors → Monitor** for IMU readings. Monitoring stays opt-in after reboot.
- **Display:** The T1 sends changed regions in batches using SPI1 EasyDMA. One launcher move on a Phosphor T1 recorded **5 frames over 127 ms**, about **31 FPS**. That's one transition, not a sustained rate. [See the driver changes, timing method and limitations](DISPLAY.md).

The [web flasher](https://davecuylercruz.com/t1rework/) previews startup and the two-button controls. Select any theme to start the tour, or skip straight to installation.

## What’s on the T1

Home shows location-fix status, altitude when available, battery, mesh activity, and unread messages. The launcher puts seven apps one tap away. Alerts, footer bands, and menu highlights follow the current palette.

| App | What it does |
| --- | --- |
| **Messages** | Open the inbox, read and reply to messages, compose a new message, and open threads or channels. |
| **Mesh** | Browse nodes and their details, open a direct message from a peer, view network activity, and use native node management. |
| **Navigation** | View GNSS position and magnetic heading, calibrate the compass, set declination, save a start and up to five named waypoints, and get direct bearing and distance back to a saved point. Open recorded breadcrumbs without leaving the launcher. |
| **Trip** | Start, pause, resume, and save a GNSS track. View active time, filtered distance, average and peak speed, estimated ascent/descent, and a breadcrumb plot. Navigate to the first point and export the saved track as GPX over USB. |
| **Sensors** | Opt into motion and step estimates, review activity and gyro readiness, adjust the step threshold, and open compass calibration. Motion monitoring starts off after reboot. |
| **Utilities** | Use the stopwatch with lap timing, countdown, sunrise/noon/sunset and day length, GNSS clock, coordinate conversion, and distance/bearing between saved points. |
| **Settings** | Change the display theme or swap the buttons. Access Bluetooth, GPS, radio, power, system, classic screens, and other native Meshtastic settings. |

Meshtastic still handles LoRa, channel and direct messaging, discovery, telemetry, encryption, BLE, USB, device configuration, battery reporting, and sleep. The rework adds its own interface and tools on top. Some advanced settings intentionally open the original Meshtastic menus.

![Two-dimensional T1 with the compass and breadcrumb displays enlarged beside it](media/02-field-tools.png)

## Buttons

| Button | Tap | Hold |
| --- | --- | --- |
| **1 — Upper** | Previous | Back |
| **2 — Lower** | Next | Select |

From Home, tap **2** to open the launcher at Messages, or tap **1** to open it at Settings. Move the highlight, hold **2** to open it, and hold **1** to return. The [virtual T1](https://davecuylercruz.com/t1rework/) lets you practice the controls and compass before connecting hardware.

## Install or roll back

1. Back up your Meshtastic settings, channels, and keys. Keep the backup private.
2. Choose one of 14 themes in the [web flasher](https://davecuylercruz.com/t1rework/) or download one `.uf2` from the [GitHub release](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/tag/v2.0.0-preview.1). Every image has the same features. Saved theme preferences apply when the firmware's startup palette matches the one recorded in settings.
3. Connect the T1 with a USB data cable and double-press its rear power button to enter the bootloader. Check the new drive’s `INFO_UF2.TXT` for `Board-ID: mesh-node-t1` and `SoftDevice: S140 6.1.1`. Stop if either differs.
4. In desktop Chrome or Edge, choose **Flash** and select the T1 drive. For manual installation, copy the chosen `.uf2` to that drive. Keep USB connected until the device restarts.
5. To roll back, use the same procedure with `firmware-heltec-mesh-node-t1-2.8.3.65961e2.uf2` from the nRF52840 bundle on the [official Meshtastic release](https://github.com/meshtastic/firmware/releases/tag/v2.8.3.65961e2). Restore your configuration backup if needed. See [Heltec’s T1 quick start](https://wiki.heltec.org/docs/devices/open-source-hardware/nrf52840-series/mesh-node-t1/mesh_qs) for the bootloader procedure.

The [original preview](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/tag/v0.1.0-preview.1) is also available for rollback.

### Startup themes

| Minimal Dark | Alpine | Daylight | Night Red |
| --- | --- | --- | --- |
| ![Minimal Dark](media/themes/minimal-dark.png) | ![Alpine](media/themes/alpine.png) | ![Daylight](media/themes/daylight.png) | ![Night Red](media/themes/night-red.png) |

| Glacier | Forest | Amber | Tactical | Ocean |
| --- | --- | --- | --- | --- |
| ![Glacier](media/themes/glacier.png) | ![Forest](media/themes/forest.png) | ![Amber](media/themes/amber.png) | ![Tactical](media/themes/tactical.png) | ![Ocean](media/themes/ocean.png) |
| **Lavender** | **Solar** | **Monochrome** | **Sakura** | **Phosphor** |
| ![Lavender](media/themes/lavender.png) | ![Solar](media/themes/solar.png) | ![Monochrome](media/themes/monochrome.png) | ![Sakura](media/themes/sakura.png) | ![Phosphor](media/themes/phosphor.png) |

## Record and export a trip

Acquire a receiver fix, choose **Trip → Start trip**, and use **Live stats** or **Breadcrumbs** to follow progress. Choose **Stop and save** when finished. The recorder stores up to 128 points and retains one completed trip; export it before replacing it. Sampling follows the T1’s published GNSS fixes and existing position/sleep settings. Guidance points directly toward a saved position; it does not calculate routes.

Connect the running T1 over USB and close other apps using its serial port. Run from the firmware source checkout:

```sh
python -m pip install meshtastic
python bin/field-trip-to-gpx.py --port COM3 trip.gpx
```

Replace `COM3` with your device’s port. The exporter can also convert a previously downloaded file with `--input fieldtrip.dat`. GPX formatting has been checked; downloading a newly recorded track from physical hardware still needs an end-to-end test.

## Build from source

The firmware is [GPLv3](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/firmware/7354a81/LICENSE), based on [Meshtastic `v2.8.3.65961e2`](https://github.com/meshtastic/firmware/releases/tag/v2.8.3.65961e2). Build revision `7354a815f1259ddec2b3deb6fd8bc1dde010fc54` and the public source snapshot share Git tree `b30d8a89ddbc1556ba845566b43f39c13115cd61`. Git-derived version strings can differ when rebuilding the snapshot. For bundled submodules and packaging instructions, use [source-7354a81.zip](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/download/v2.0.0-preview.1/source-7354a81.zip).

```sh
git clone --recurse-submodules --branch firmware/7354a81 \
  https://github.com/SkorpioX22/sk-ui-rework-t1.git sk-t1-firmware
cd sk-t1-firmware
python -m pip install platformio==6.1.19
python -m platformio run -e heltec-mesh-node-t1
```

The application UF2 is in `.pio/build/heltec-mesh-node-t1/`. Source builds default to Night Red. The release packager checks the application partition, verifies the binary, and changes the two-digit startup ID in the `SK2THEME:04:END` marker. See `BUILD.txt` and `package-v2.py` in the source archive.

## Preview status and feedback

The Phosphor image booted on a physical T1 and preserved its identity, channels and configuration. Twenty focused host tests passed. Browser tests used simulated drives for all 14 images. Physical browser flashing, panel tearing, IMU behavior, outdoor navigation accuracy, GPX transfer, phone and live mesh regression testing remain open. The full native suite has not been confirmed against this revision.

**DM `olcreeps` on Discord** with bugs or suggestions. If an action unexpectedly opens the stock UI, include your theme, which screen you started on, exactly what you tapped or held, and what appeared. Keep keys, private messages, and precise locations out of reports.

The illustrations reuse the launch artwork. Display content is reconstructed with representative data. Heltec and Meshtastic are credited for the hardware and firmware this community project builds on.
