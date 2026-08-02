# font_lib
A minimalistic font and graphics library for small microcontrollers.

I know there are many out there already but none of them ticked all the boxes for me. So far we got:

  - [x] Easy to use python tool based on freetype to convert (almost) any font format to the internally used bitmap-font
  - [x] Anti-aliasing, variable width and UTF-8 support for emojis / icons
  - [x] Support for 1, 4 and 8 bit / pixel mode
  - [x] SDL2 simulator
  - [x] The embedded library is usable with small microcontrollers with < 32 kB program memory
  - [x] The font is stored either in a header file (together with the program code) or in a binary `.fnt` file, which can be __streamed__ from SD-card, which allows to draw huge fonts with little extra ram besides the framebuffer
  - [x] The framebuffer is organized with the same memory layout as the target display controller chip, such that the content can be sent out directly over DMA
  - [x] SSD1306 (1 bit) and SSD1322 (4 bit) are supported so far
  - [x] Bits per pixel and framebuffer size are defined at compile time
  - [x] Low level graphics: line, ellipse. Both can be anti-aliased
  - [x] Rectangle, filled rectangle, rectangle with rounded corners, filled ellipse
  - [x] Higher level graphics: updateable label, message box, button, progress bar
  - [x] Re-usable screen manager (which screen is shown) and event system (short / long button push events, encoder events)
  - [x] Re-usable menu system
  - [ ] How to jump between screen
  - [ ] Dynamically defined widgets (immediate mode?) This is useful to dynamically adjust plot settings for example.


# Simulator
Try out the included demo program on a linux PC.

Make sure `libsdl2` and [`platform.io`](https://docs.platformio.org/en/latest/core/installation/methods/installer-script.html#installation-installer-script) are installed.

Then compile and run the simulator with

```bash
pio run
.pio/build/native/program
```

![Screenshot of the included demo](util/screenshot.png)

Use the function keys to switch between different demos.
  * `F1` the font and drawing functions.
  * `F2` demos the UI widget system

You can type and the text should change.

The keys `left`, `up`, `right` will change the horizontal alignment, `1234` changes the vertical alignment and anchor position. These are following the [Pillow Image Font conventions](https://pillow.readthedocs.io/en/stable/handbook/text-anchors.html#text-anchors).

Try to change `FB_BPP`, `FB_WIDTH` and `FB_HEIGHT` in `platform.ini`. The demo program should adapt.

Try to convert a font-file with `util/font_converter.py` and replace the included demo font `src/vollkorn.c`.

Nice collection of tiny pixel fonts:

  * https://github.com/IT-Studio-Rech/bdf-fonts
  * https://github.com/olikraus/u8g2/wiki/fntlistall
