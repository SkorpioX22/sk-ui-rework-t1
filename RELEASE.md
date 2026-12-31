**Heltec Mesh Node T1 (nRF52840) only.** This community preview is based on Meshtastic 2.8.3. The device reports `2.8.3.7354a81`.

**[Try the virtual T1 and web flasher](https://davecuylercruz.com/t1rework/)** · [Installation and recovery](https://github.com/SkorpioX22/sk-ui-rework-t1#install-or-roll-back) · [Firmware source](https://github.com/SkorpioX22/sk-ui-rework-t1/tree/firmware/7354a81)

### What's new

- A mountain outline transforms into the SK monogram during startup. The launcher, menu highlight, Back gesture and message banner use shorter transitions. A progress line shows when a hold is about to register.
- Choose from 14 palettes, including Glacier, Forest, Amber, Tactical, Ocean, Lavender, Solar, Monochrome, Sakura and Phosphor. Theme, button layout and reduced-motion preferences survive reboot.
- Open **Settings → Diagnostics** for sensor readings, GNSS and compass status, heap space and launcher timing. Motion monitoring still starts off.
- The dashboard clips changed regions, converts them to RGB565 and sends each strip using SPI1 EasyDMA. The LoRa bus mapping is unchanged. [See how the display driver works](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/main/DISPLAY.md).

### Install

Back up settings, channels and keys first. Use the web flasher or download **one** `.uf2` matching your preferred startup theme. Confirm `Board-ID: mesh-node-t1` and `SoftDevice: S140 6.1.1` in `INFO_UF2.TXT` before copying. Keep USB connected until restart. [Original preview for rollback](https://github.com/SkorpioX22/sk-ui-rework-t1/releases/tag/v0.1.0-preview.1).

`SHA256SUMS.txt` covers all 14 UF2s and `source-7354a81.zip`. Use that ZIP for the firmware, pinned submodules and packaging script. GitHub's automatic source archives contain the release hub.

### Validation

The Phosphor image booted on a T1 and preserved identity, channels and configuration. One launcher move registered five updates over 127 ms, about 31 FPS. Twenty focused host tests passed. All 14 browser writes were tested with simulated drives. Physical browser flashing, panel tearing, outdoor navigation, live IMU behavior, GPX transfer, full native tests and phone and mesh regression checks remain open.
