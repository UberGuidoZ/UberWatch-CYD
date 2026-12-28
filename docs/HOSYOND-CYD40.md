# Hosyond CYD 4.0 port

UberWatch builds for the Hosyond/LCDWiki E32R40T-style ESP32 4.0-inch CYD from a port made for the original.

- `cyd40`: ST7796S 320x480, 40 MHz SPI
- `cyd40-fast`: same hardware, 80 MHz experimental SPI clock
- XPT2046 shared display SPI, backlight GPIO27
- Speaker: GPIO26 DAC, GPIO4 active-low amplifier, four saved volume levels
- Battery voltage and estimated percent: ADC GPIO34
- Sound enable/mute UI and alert chirp use original local implementation

**Not tried in this edition.** The 80 MHz clock may be unstable depending on the panel.

To keep the settings on the board, flash the parts separately, not one merged file at offset zero.
