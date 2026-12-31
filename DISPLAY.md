# How the T1 updates its display

The T1 has a 160 × 80 ST7735 display. A full RGB565 frame contains 12,800 pixels, or 25,600 bytes. At 8 MHz, those bytes alone take 25.6 ms to send. A 30 FPS frame has about 33 ms for drawing, commands, transfers and scheduling. Keeping unchanged pixels off the wire matters.

## From individual bytes to strips

The first preview already clipped updates horizontally. Its `pushImage()` call still went through TFT_eSPI's generic pixel loop. On this nRF52 build, `transfer16()` sent each pixel as two single-byte calls. A full redraw could invoke the byte transfer routine 25,600 times.

In 2.0 the dashboard retains Meshtastic's monochrome drawing buffers. [TFTDisplay.cpp](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/firmware/7354a81/src/graphics/TFTDisplay.cpp) turns them into color as it sends each update:

1. Compare the current and previous buffers in strips of eight rows. Each column byte represents eight vertical pixels. XOR identifies changed bits, including pixels that need to be erased.
2. Include changes that the monochrome buffer misses. A moving selection, a warning color or a shifted page can change the visible result even when the glyphs stay put. [T1Colors.h](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/firmware/7354a81/src/graphics/draw/T1Colors.h) computes a bounding rectangle for each affected strip. It can include unchanged pixels inside that rectangle.
3. Convert just that rectangle to RGB565 in display byte order. Reuse one **2,560-byte** staging buffer, enough for 160 × 8 pixels. No additional full-color framebuffer is needed.
4. Start one TFT transaction, set the address window for each rectangle and send its pixels with a single blocking SPI1 EasyDMA transfer. Wait for completion before reusing the buffer. End the transaction after the last rectangle.

| Example | Pixel payload | Bulk pixel transfers |
| --- | ---: | ---: |
| Full redraw | 25,600 bytes | 10 |
| Page shift with both status bands unchanged | 17,920 bytes | 8 |
| One full-width progress line | 320 bytes | 1 |
| No visible change | 0 bytes | 0 |

These examples omit window commands. The display stays on SPI1 and LoRa retains its original bus. The transfers block while the hardware sends each strip. There is no asynchronous double buffering or panel scan synchronization.

## Timing the motion

[T1Dashboard.cpp](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/firmware/7354a81/src/graphics/draw/T1Dashboard.cpp) uses elapsed time for movement. A new input replaces the pending move. The target durations are 120 ms for launcher movement, 90 ms for menu movement, 100 ms for opening a page and 80 ms for Back. A page shift affects rows 12–67, leaving the status and footer bands stationary.

[Screen.cpp](https://github.com/SkorpioX22/sk-ui-rework-t1/blob/firmware/7354a81/src/graphics/Screen.cpp) requests 30 FPS during motion and accounts for time already spent drawing before scheduling the next frame. The dashboard returns to a lower rate for idle screens. Live instruments refresh separately.

## Repeat the on-device check

With the default button layout and reduced motion off, start at Home. Tap **2** for Messages, then tap **1** to wrap to Settings. Let the move finish. Hold **2** to open Settings, tap **1** to wrap to Diagnostics, hold **2**, then tap **1** for **Last launcher move**.

![Monochrome USB capture of the T1 timing page](media/launcher-timing.png)

One Phosphor T1 running `2.8.3.7354a81` recorded five updates over 127 ms. The first and last completed writes span four intervals: `4 ÷ 0.127 ≈ 31.5 FPS`. Peak SPI time was **6,837 µs** for one update, summed across its window commands and transfers. The counter excludes drawing time from that SPI figure.

This is a short sample of firmware writes. It does not measure physical panel scanout, button latency or sustained performance. The USB mirror captures monochrome drawing data, so it cannot establish whether the panel tears. There is no matched pre-upgrade benchmark.

[View the source changes since the original preview](https://github.com/SkorpioX22/sk-ui-rework-t1/compare/c121c58df5ac6cc68060ec873df6bcd9f8f5d77b...2b9049778) · [Try the virtual T1](https://davecuylercruz.com/t1rework/)
