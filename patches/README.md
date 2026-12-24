# Patched Library Files

`GFX Library for Arduino@1.5.0` calls `spiFrequencyToClockDiv(freq)` (1 argument),
while `framework-arduinoespressif32@3.3.9` requires
`spiFrequencyToClockDiv(spi_t *spi, uint32_t freq)` (2 arguments).

The patched files in `GFX_Library_for_Arduino/src/databus/` update:

- `Arduino_ESP32SPI.cpp`: pass `_spi` as the first argument (lines 130, 177).
- `Arduino_ESP32SPIDMA.cpp`: pass `nullptr` as the first argument (line 63).

After installing PlatformIO dependencies, copy these files into:
`.pio/libdeps/esp32-s3-devkitc-1/GFX Library for Arduino/src/databus/`
