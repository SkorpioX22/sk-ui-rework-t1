First public preview of **SK UI Rework** for the **Heltec Mesh Node T1 (nRF52840)**, based on Meshtastic 2.8.3.

### What’s included

- A two-button dashboard and seven apps: Messages, Mesh, Navigation, Trip, Sensors, Utilities, and Settings.
- Magnetic compass, GNSS position, saved waypoints, direct return guidance, a trip recorder, breadcrumbs, and USB GPX export.
- Opt-in motion estimates, stopwatch, countdown, sun times, GNSS clock, and coordinate tools.
- Four startup palettes and an interactive virtual T1 in the [web flasher](https://davecuylercruz.com/t1rework/).
- Navigation fixes for Back, gyroscope and calibration menus; clipped display updates for the T1 screen.

### Install

Back up your device, then use the [web flasher](https://davecuylercruz.com/t1rework/) or download one theme’s application UF2 below. Follow the [README](https://github.com/SkorpioX22/sk-ui-rework-t1#install-or-roll-back) for bootloader checks and stock recovery. The four images have the same features and differ only in startup palette.

`SHA256SUMS.txt` covers the firmware and corresponding GPLv3 source archive. The release hub’s automatic Source code downloads contain the README and artwork; for the firmware, download **`source-c8d25ad.zip`** or check out the **`firmware/c8d25ad`** branch.

### Preview testing

Night Red booted on the bench T1 and retained its identity, channels, and settings. Several menu returns were verified on-device. Outdoor GNSS, physical motion readings, full phone/mesh regression, and a fresh hardware GPX transfer remain unverified. Please DM **`olcreeps` on Discord** with issues or suggestions, particularly actions that unexpectedly open stock Meshtastic UI.

### Heltec news showcase

Download **`sk-ui-rework-press-kit.zip`** for four 2400 × 1350 images, captions, a short news blurb, and credit information. Display content is illustrated from the launch artwork.
