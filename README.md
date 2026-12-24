# CBI ESP32-S3 Music Player

Firmware/design notes (v1.1.0) for the ESP32-S3 N16R8 player with 1.9-inch ST7789,
PCM5102A, microSD and five physical buttons. The firmware is organized into
three Home apps: **Music** (SD library), **Radio** (on-device quick presets),
and **Settings** (Wi-Fi, display, lyrics, sound, storage, about), plus a local
browser control page.

## GPIO map

| Function | GPIO | Notes |
| --- | ---: | --- |
| TFT SCK / MOSI | 12 / 11 | FSPI / SPI2_HOST, DMA enabled |
| TFT CS / DC / RESET / BLK | 10 / 9 / 8 / 21 | BLK PWM requires a compatible TFT backlight input/driver |
| SD SCK / MOSI / MISO / CS | 17 / 18 / 16 / 15 | HSPI / SPI3_HOST, separate from TFT |
| PCM5102A BCLK / LRCK / DIN | 4 / 5 / 6 | I2S; DAC SCK is tied to GND |
| TPA6132A2 CTRL / DET | 47 / 48 | Optional; exact carrier must expose these pins |
| Up / Down / Left / Right / Select | 38 / 39 / 40 / 41 / 42 | Switch to GND, `INPUT_PULLUP` |
| Battery ADC1 | 1 | Through 100k/100k divider from LiPo |
| USB D− / D+ | 19 / 20 | Native USB CDC serial/logging (GPIO19/20) |
| UART0 TX / RX | 43 / 44 | Reserve for recovery/debug |

This pin map assumes GPIO38/48 are free on the exact N16R8 carrier. Some
DevKitC variants use them for onboard RGB, and GPIO39–42 may be occupied by
external JTAG. Check the board schematic and pin labels before soldering.
Avoid GPIO0, 3, 45 and 46 for fixed button pulls/loads because they are
strapping pins. Do not connect to the module's octal flash/PSRAM signals
(GPIO26–37, exact assignments depend on the module). GPIO19/20 are USB; the
build enables `ARDUINO_USB_MODE=1` and `ARDUINO_USB_CDC_ON_BOOT=1` so `Serial`
logs go out over native USB on a bare N16R8 module. Keep UART0 free for
recovery if native USB is busy.

The configured panel is portrait 170×320, rotation 0, ST7789, with 35-pixel
column offsets. Panel vendors vary; verify the visible area, rotation/offset
direction, and whether the BLK pin accepts a PWM logic signal before final
assembly. GPIO21 is PWM for BL only when the TFT exposes a suitable logic-level
backlight input. Do not drive an LED directly from the GPIO. If backlight is
tied high on the board, brightness needs a driver/trace change.

Battery measurement requires a 100k/100k divider from battery positive to
GPIO1, with common ground; never connect LiPo voltage directly to GPIO. Add a
100 nF capacitor from GPIO1 to GND to filter switching noise on the divider.
The percentage is a rough voltage estimate, not a fuel-gauge reading. Use a
LiPo charger/protection circuit (with a protected cell and charging path) for
portable operation.

## Audio and storage wiring

- ESP32 GPIO4/5/6 connect to PCM5102A BCLK/LRCK/DIN. For the GY-PCM5102 purple
  board, feed VIN with 5 V, never 5 V into A3V3. Ground the DAC SCK pin for
  three-wire I2S PLL operation; do not leave it floating.
- Take analog LOUT–AGND–ROUT (or L–G–R) into the TPA6132A2 single-ended input
  arrangement. Confirm the exact breakout schematic and LP/LN/RP/RN labels:
  the TI single-ended arrangement grounds the `+` inputs and feeds signals to
  the corresponding `−` inputs. Do not infer polarity from ambiguous silkscreen.
- PCM5102A output can reach 2.1 Vrms. Start with low TPA gain and cap software
  volume to avoid clipping and unsafe headphone level. The firmware caps
  software volume at level 14 of 21 and persists it in Preferences. Put the
  amplifier maker's bypass capacitors close to its supply; 100–470 µF plus
  100 nF near the amp is a useful bulk/ceramic pair. If using two headphone
  jacks, add 4.7–10 Ω in series with each L/R branch and verify load/thermal
  limits.
- Optional TPA CTRL (GPIO47) is driven low during boot and high after startup,
  muting the amplifier during boot. DET (GPIO48, `INPUT_PULLUP`) is read once
  per second and assumed active-low (plugged = LOW); it is only shown on the
  About screen and does not automatically mute audio. Verify the actual
  breakout polarity before relying on it.
- Do not connect PCM5102A outputs directly to headphones.
- A bare microSD socket needs 3.3 V and 3.3 V logic. A module with regulator
  and level shifters may accept 5 V; follow its schematic and verify the
  module's supply before connecting. Format cards FAT32. The firmware mounts
  SD at a conservative 10 MHz with `SD.begin(Pins::sdCs, sdSpi, 10000000, "/sd", 10)`
  (`max_files = 10`, enough for recursive folder scans); after confirming short
  wiring and a stable card, the frequency can be raised carefully. UTF-8 long
  filenames and full uppercase/lowercase Vietnamese glyph coverage of
  `u8g2_font_unifont_t_vietnamese1` should be verified on the actual hardware.

## Firmware behavior

- TFT DMA uses FSPI/SPI2_HOST; SD uses HSPI/SPI3_HOST. Input scanning runs in a
  small FreeRTOS task and posts button events to the main/UI loop. The SELECT
  button emits a short press on release, and emits a long-press event after
  850 ms, so holding SELECT never triggers play/pause/play before navigating.
  UI redraws are dirty-driven at about 30 FPS; I2S uses DMA.
- **Home** has Music, Radio and Settings. **Music** always opens the SD library
  (even when a track is already playing; it highlights the active local track)
  and scans recursively up to 3 folder levels, supporting `.mp3`, `.wav`,
  `.flac`, `.m4a` and `.ogg` (decoder support depends on format/sample rate;
  target 48 kHz or lower), sorting tracks by path up to 200 tracks. In
  **Library**, `LEFT` returns Home, selecting the currently playing local track
  opens Now Playing without restarting it, and holding `SELECT` stops active
  playback (or returns Home with a notice when stopped).
- **Now Playing**: Up/Down adjusts volume, Left/Right changes local tracks
  (using `currentTrackIndex`), Select pauses/resumes, and holding Select stops
  radio or returns Home while keeping local playback running. A progress bar
  updates only during active local playback. Album art is read from a
  same-name `.jpg` beside the track, scaled to fit 130×130 (max 1040×1040 px
  because TJpgDec scales up to 1/8 with round-up sizing; larger images show
  `COVER TOO BIG`, and 521–1040 px images snap to 1/8 scale, ~66–130 px), and can be disabled in Settings or the
  web page.
- **Radio**: Home → Radio lists quick presets on-device (SomaFM Groove Salad,
  Secret Agent, Left Coast 70s, Radio Paradise, SmoothLounge). Radio streams
  and Audius tracks can also be started from the browser dashboard. The
  stream-title/artist metadata (ICY/ID3) is parsed and shown on Now Playing.
- **Lyrics**: Up/Down, Left/Right and Select keep working while timed lyrics
  are visible. Timed LRC appears after 15 seconds without input when available
  in Now Playing; changing local tracks while lyrics are visible keeps the
  lyric view active while the next file loads. Lyric size, color, alignment,
  layout (5 lines, or 3 lines automatically at text size 3 to fit the
  170×320 panel), scrolling, enable and timing offset are adjustable in
  Settings → Display → Lyric settings and in the browser dashboard. On the
  device, select **Offset** and use Left/Right to adjust ±50 ms (range
  ±60,000 ms); the value is saved to Preferences. Lyric offset is stored as a
  signed 32-bit millisecond value.
- Local `.lrc` files are UTF-8; metadata tags are skipped, multiple timestamps
  on one line are expanded, lines are sorted by timestamp, and up to 200 lines
  are kept. If a local `.lrc` is missing, LRCLIB exact `/api/get` and fallback
  `/api/search` are queried from a background FreeRTOS worker (so TLS waits do
  not block the UI/audio loop). Pending local `.lrc` / `.lrc.miss` writes are
  queued (up to 6 entries) and flushed when local SD playback stops or switches
  to radio so audio reads are not interrupted; if the queue fills, the oldest
  entry is flushed immediately. Uploading a `.lrc` file removes any matching
  `.lrc.miss` marker.
- **Wi-Fi portal**: SSID `music DIY by khaidz`, password `music1234`, reachable
  at `http://music.local` (mDNS) when on the same LAN or `http://192.168.4.1`
  on the AP. The on-screen keyboard accepts up to 32-byte SSIDs and 63-char
  WPA2 passwords. It uses a single shared async scan cache, joins/saves up to 8
  networks (cleaning stale NVS keys), deletes saved networks, shows an AP QR
  code, controls playback/settings and searches/downloads online audio and
  covers. The AP is disabled after a stable
  new Wi-Fi connection (500 ms SSID match) and reboot; connection attempts
  time out after 20 s. If the AP was disabled for a saved network and that
  network is lost for 30 s, the hotspot is automatically brought back so the
  device remains reachable. Hotspot can also be toggled manually; if it is
  turned off while no station network is connected, it comes back on after
  30 s as well.
- **Settings → About** shows firmware version, board/display/DAC, current IP
  (STA or AP), free heap, free PSRAM, headphone-detect state and AP state.
  Brightness cycles through 20–100 % on-device; the web slider is limited to
  5–100 % so the panel cannot be left completely black.
- The browser dashboard polls `/api/state` every 3 seconds and fetches
  `/api/tracks` only when `libraryVersion` or `trackCount` changes, preserving
  scroll position and focused controls while dragging. Admin/status text is
  UTF-8; catalog, radio and Audius result pages include UTF-8 charset/meta
  tags. Uploads are restricted to allowed audio/lyric/cover extensions and
  FAT32-safe filenames and cleaned up on failure; downloads are limited to
  25 MB (covers 2 MB, verified by JPEG magic bytes), run one at a time via
  `/api/download` + `/api/job`, and write through a temporary `.part` file. The URL
  submitted to `/download` or `/api/download` must start with `https://`; only
  redirect targets may switch to `http://`. HTTP downloads/searches follow
  manual redirects and decode `Transfer-Encoding: chunked`.
- MP3/WAV/FLAC/M4A/OGG playback from SD, online MP3/AAC streams, Audius,
  Radio Browser, SomaFM, Radio Paradise and SmoothLounge are integrated. HLS
  playlist links may be catalogued but decoder compatibility depends on stream
  details.
- ESP32-S3 does not support Bluetooth Classic A2DP. Use an external transmitter
  if Bluetooth headphone output is required.

## Tasks and current limitations

Audio, UI, and WebServer state have a single main-loop owner, while Wi-Fi, LwIP,
the lyric-lookup worker (`lyricWorkerTask`), and the web network worker
(`networkWorkerTask`) run in separate FreeRTOS tasks. Remote catalog searches
(Internet Archive capped at 4 results/20 s and 128 KB metadata per item, Radio
Browser, Audius), Audius/Radio stream resolution, and `/download` /
`/api/download` run asynchronously through `webJobQueue` (`maxWebJobs = 4`)
and report progress via `/job` and `/api/job`, marshaling playback commands
back to the main loop over `playbackQueue`. Only `/preset`, `/radio/custom`, and
`/api/control?action=url` call `playRadio()` directly on the web handler.
Running multiple concurrent TLS connections (stream + lyric worker + web
worker) increases internal DRAM pressure, so only one SD download is permitted
at a time (`downloadBusy`).

SD upload, download and rescans stop local playback before accessing the card.
Do not write/rescan the SD while a local track is open. Radio playback streams
from Wi-Fi and is unaffected by local SD operations.

## Security note

All HTTPS requests currently use `WiFiClientSecure::setInsecure()` so server
certificates are not validated. This is a DIY/convenience tradeoff suitable
only for trusted home networks and non-sensitive streams; do not expose the
player's admin page to the public internet or send credentials you care about
over untrusted networks. If hardened HTTPS is needed, install a CA bundle or
pinned certificate and remove `setInsecure()`.

## Flash and setup

`platformio.ini` uses `qio_opi`, 16 MB flash, OPI PSRAM, USB CDC on boot
(`monitor_dtr = 0`, `monitor_rts = 0`) and a custom table with two 5 MB OTA app
slots plus SPIFFS. The project uses C++20
and pinned library versions (`GFX Library for Arduino@1.5.0`,
`ESP32-audioI2S@4.0.0`, `TJpg_Decoder@1.1.0`, `ArduinoJson@7.4.2`,
`U8g2@2.36.17`, `QRCode`). See `platformio.ini` for the exact dependencies.

Before soldering: verify the exact carrier's GPIO map, TPA6132A2 LP/LN/RP/RN
polarity, ST7789 dimensions/offset/rotation and BLK PWM compatibility, SD
supply (3.3 V vs 5 V module), the 100 nF battery-divider capacitor and LiPo
charger/protection circuit. Then test in order: TFT DMA, SD mount at 10 MHz,
PCM5102A I2S at low volume, TPA/jacks and headphone-detect polarity, then
Wi-Fi + stream + lyrics + portal upload/download, checking audio continuity
and free heap/PSRAM.

## Online source probe (2026-12-21)

- Audius unauthenticated search returned JSON and a track stream endpoint
  redirected to audio/mpeg during a read-only probe. Stream resolution
  disables redirect following and reads the `Location` header (accepting
  `http://` or `https://` resolved targets).
- Radio Browser returned station JSON including VOV3; VOV3 resolved to HLS.
- SomaFM, Radio Paradise and SmoothLounge test links returned MP3 data.
- Free Music Archive is not integrated because its API was shut down and
  direct hotlink playback is disallowed; see
  [FMA developer guidance](https://freemusicarchive.org/app-developers/).
- Audius does not promise 320 kbps, and not every track is streamable/downloadable.
