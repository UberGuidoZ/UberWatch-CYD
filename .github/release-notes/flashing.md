## Flashing

`cyd32c` is the 3.2" capacitive ESP32-2432S032C. If the board does not connect, hold **BOOT** while plugging in the cable.

Everything in one file. This also erases the settings on the board:

```sh
esptool.py --chip esp32 --baud 921600 write_flash 0x0 uberwatch-cyd32c-full.bin
```

Or in parts, which keeps the settings:

```sh
esptool.py --chip esp32 --baud 921600 write_flash 0x1000 uberwatch-cyd32c-bootloader.bin 0x8000 uberwatch-cyd32c-partitions.bin 0xe000 uberwatch-cyd32c-boot_app0.bin 0x10000 uberwatch-cyd32c-firmware.bin
```

`SHA256SUMS.txt` has a checksum for every file.
