# SK UI Rework for Heltec Mesh Node T1

![SK UI Rework title and illustrated Heltec Mesh Node T1 showing the Night Red home screen](media/01-sk-ui-rework.png)

SK UI Rework is community firmware that gives the Heltec Mesh Node T1 a two-button launcher, an outdoor dashboard, and tools for finding your way back and recording trips. It builds on Meshtastic **2.8.3**, retaining its mesh networking and existing phone, web, and CLI interfaces. This is an independent preview build for the **Heltec Mesh Node T1 (nRF52840)** only.

**[Interactive tour and web flasher](https://davecuylercruz.com/t1rework/)** · **[GitHub release and downloads](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/tag/v0.1.0-preview.1)** · **[Firmware source](https://github.com/SkorpioX22/sk-ui-rework-t1/tree/firmware/c8d25ad)** · **[Press images](media/README.md)**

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
2. Choose **Minimal Dark**, **Alpine**, **Daylight**, or **Night Red** in the [web flasher](https://davecuylercruz.com/t1rework/) or download the matching `.uf2` from the [GitHub release](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/tag/v0.1.0-preview.1). Every image uses the same firmware base; the selected palette is its startup default. On-device changes to the palette and swapped-button setting reset at reboot.
3. Connect the T1 with a USB data cable and double-press its rear power button to enter the bootloader. Check the new drive’s `INFO_UF2.TXT` for `Board-ID: mesh-node-t1` and `SoftDevice: S140 6.1.1`. Stop if either differs.
4. In desktop Chrome or Edge, choose **Flash** and select the T1 drive. For manual installation, copy the chosen `.uf2` to that drive. Keep USB connected until the device restarts.
5. To roll back, use the same procedure with `firmware-heltec-mesh-node-t1-2.8.3.65961e2.uf2` from the nRF52840 bundle on the [official Meshtastic release](https://github.com/meshtastic/firmware/releases/tag/v2.8.3.65961e2). Restore your configuration backup if needed. See [Heltec’s T1 quick start](https://wiki.heltec.org/docs/devices/open-source-hardware/nrf52840-series/mesh-node-t1/mesh_qs) for the bootloader procedure.

![All four startup palettes side by side on matching two-dimensional T1 illustrations](media/03-four-themes.png)

## Record and export a trip

Acquire a receiver fix, choose **Trip → Start trip**, and use **Live stats** or **Breadcrumbs** to follow progress. Choose **Stop and save** when finished. The recorder stores up to 128 points and retains one completed trip; export it before replacing it. Sampling follows the T1’s published GNSS fixes and existing position/sleep settings. Guidance points directly toward a saved position; it does not calculate routes.

Connect the running T1 over USB and close other apps using its serial port. Run from the firmware source checkout:

```sh
python -m pip install meshtastic
python bin/field-trip-to-gpx.py --port COM3 trip.gpx
```

Replace `COM3` with your device’s port. The exporter can also convert a previously downloaded file with `--input fieldtrip.dat`. GPX formatting has been checked; downloading a newly recorded track from physical hardware still needs an end-to-end test.

## Build from source

The firmware is GPLv3; see [LICENSE in the firmware tree](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/firmware/c8d25ad/LICENSE). It is based on [Meshtastic `v2.8.3.65961e2`](https://github.com/meshtastic/firmware/releases/tag/v2.8.3.65961e2). Release UF2s come from firmware commit `c8d25ad6a68c4214c2292a2416c912e082d39a93`. The release also includes a corresponding source archive with pinned submodules and build instructions.

```sh
git clone --recurse-submodules --branch firmware/c8d25ad \
  https://github.com/SkorpioX22/sk-ui-rework-t1.git sk-t1-firmware
cd sk-t1-firmware
python -m pip install platformio==6.1.19
python -m platformio run -e heltec-mesh-node-t1
```

The application UF2 is in `.pio/build/heltec-mesh-node-t1/`. To set a different default before compiling, change `style` in `src/graphics/draw/T1Dashboard.cpp`: `1` Minimal Dark, `2` Alpine, `3` Daylight, `4` Night Red. Published images share one linked build; see `BUILD.txt` in the source archive for how they were packaged.

## Preview status and feedback

Bench testing verified that the Night Red build booted, retained device identity/channels/settings, and returned correctly from several dashboard shortcuts. Physical IMU behavior, outdoor navigation accuracy, GPX transfer from a saved hardware trip, and full phone and live mesh regression testing remain open. The full native suite has not been confirmed against this release revision.

**DM `olcreeps` on Discord** with bugs or suggestions. If an action unexpectedly opens the stock UI, include your theme, which screen you started on, exactly what you tapped or held, and what appeared. Keep keys, private messages, and precise locations out of reports.

The illustrations reuse the launch artwork. Display content is reconstructed with representative data. Heltec and Meshtastic are credited for the hardware and firmware this community project builds on.
