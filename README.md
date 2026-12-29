# CBI ESP32-S3 Music Player

Firmware/design notes (v1.1.0) for the ESP32-S3 N16R8 player with 1.9-inch ST7789,
PCM5102A, microSD and five physical buttons. The firmware is organized into
four Home apps: **Music** (SD library), **Radio** (on-device quick presets),
**YTMusic** (on-device online search and stream playback), and **Settings**
(Wi-Fi, display, lyrics, sound, storage, about), plus a local browser control
page.

## YTMusicServer đi kèm

Mã nguồn server YouTube Music chạy trên Termux/LAN/Cloudflare Tunnel nằm trong
[`ytmusicserver/`](ytmusicserver/) và được đóng gói cùng firmware trong repo này.
Xem hướng dẫn cài đặt, API phân trang/tìm kiếm theo danh mục, Web UI và cách
kết nối ESP32-S3 tại [`ytmusicserver/README.md`](ytmusicserver/README.md).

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
- **Home** has Music, Radio, YTMusic and Settings. **Music** always opens the SD library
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
  and YouTube Music tracks (via YTMusicServer) can also be started from the
  browser dashboard. The stream-title/artist metadata (ICY/ID3) is parsed and
  shown on Now Playing.
- **YTMusic on-device search**: Home → YTMusic connects to YTMusicServer
  automatically: a custom configured `ytmServer` URL is tried first, otherwise
  it broadcasts a `YTMUSRV?` UDP probe on port 8766 and falls back through the
  last active URL, the configured NVS `ytmServer` URL, the persisted Cloudflare
  `publicUrl`, and `http://192.168.0.5:8765`. `/api/status` is verified before
  loading `/api/feed?tab=trending&page=0&limit=10&meta=1`; the working base URL
  and server-reported public URL are persisted in NVS (`ytmActive`,
  `ytmPublic`). Results are paginated 10 tracks per page and only **3 pages
  (30 tracks) stay in RAM** at a time. Pressing Down on the last loaded track
  fetches the next page automatically (`page=1,2,...`), evicting the page
  farthest from the current selection; pressing Up at the top fetches the
  previous page, reusing it from RAM instantly when it is still cached.
  Playing a track automatically advances to the next track when it ends
  (loading the next page when needed), and if the stream stops around the
  middle of the track it reloads the same track from 0 s up to 2 times before
  moving on. Results can be browsed with Up/Down and played with Select.
  `RIGHT` opens the on-device search keyboard (same 7-row keypad, `GO` runs
  `/api/search?q=...&limit=10&page=0&meta=1`); `LEFT` returns Home. Holding
  Select on the loading/results screen opens
  **SERVER ADDRESS** to enter an IP or Cloudflare link (pre-filled with the
  current `ytmServer` value; `DEL`, `CLEAR`, `DOT`, `GO`; `GO` saves to NVS and
  reconnects). Bare `192.168.0.5` becomes `http://192.168.0.5:8765`, while a
  bare `….trycloudflare.com` host becomes `https://….trycloudflare.com`.
  Playing a result streams `/stream/<id>.mp3`, sets title/artist for Now
  Playing, requests `/lyrics/<id>.lrc` first (falling back to LRCLIB), and
  downloads `/cover/<id>.jpg?size=256` on a dedicated `ytm-cover` worker task
  so the cover appears in the Now Playing art box once fetched (JPEG stays in
  RAM while playing; the placeholder shows `YTMUSIC` until then or if the
  cover is unavailable). Cloudflare Quick Tunnel URLs still change when the server restarts,
  so the last `publicUrl` is only a fallback until the device can refresh it
  from `/api/status` on the LAN.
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
- **Tìm nhạc trực tuyến (YTMusicServer)**: the browser dashboard's search card
  queries a YTMusicServer instance directly from the browser (CORS enabled):
  `/api/feed?tab=trending|vpop|usuk|lofi|ballad|remix&page=N&limit=20&meta=1`
  for suggestions and `/api/search?q=...&tab=<category>&page=N&limit=20&meta=1`
  for free-text search. A **Trang tiếp theo →** button appears while the server
  reports `hasMore`. Clicking a category chip while the search box still has a
  query re-searches that query inside the chosen category instead of replacing
  it with the generic trending feed (V-Pop → `vpop`, US-UK → `us-uk`, Lo-Fi →
  `lofi`, Ballad → `ballad`, Remix → `remix`). The server's built-in Web UI
  has the same next-page button, category-aware search and auto-next playback.
  Results show cover art, title, artist, album and duration. **Phát** sends the track's stream URL to
  the player (`/api/control` action `url`, with `name`, `artist`, `saveUrl`,
  `lyricUrl` and `coverUrl`, so the TFT Now Playing also downloads and shows
  the cover); **Lưu SD** opens the existing Save sheet pointed at the server's
  `/download/<id>.mp3` URL (which has `Content-Length`) and passes `lyricUrl`
  plus `coverUrl`; the sheet offers **Lưu kèm lời bài hát .lrc** and **Lưu kèm
  ảnh bìa .jpg** options, and the firmware stores `<name>.jpg` (validated as
  JPEG, max 2 MB) beside the MP3. `/api/save/options` also exposes `coverUrl`
  for a currently playing YTMusic stream. For YTMusic playback from the
  dashboard, a state poll notices when the ESP32 stream ends and automatically
  sends the next track from the loaded list (or loads the next page first).
  The server URL defaults to `http://192.168.0.5:8765` and can be changed
  in the card's open **Kết nối máy chủ (IP / Cloudflare)** section: enter a LAN
  IP (`192.168.0.5`, `192.168.0.5:8765`) or paste a Cloudflare link
  (`https://….trycloudflare.com`). Both the browser and firmware normalize
  bare IPs/hosts to `http://`/`https://` (adding `:8765` for LAN hosts) before
  saving; the value is persisted in NVS as `ytmServer` via `/api/control`
  action `ytm_server` and shared with the TFT server screen, while `/api/state`
  reports `ytmServer` plus the TFT-discovered `ytmActive`/`ytmPublic` URLs.
  A Quick Tunnel URL also works when the browser is away from the LAN, but
  changes each time the tunnel restarts. Legacy `/audius`, `/radio`,
  `/catalog` routes remain available.
- The browser dashboard polls `/api/state` every 1.5 seconds and fetches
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
- MP3/WAV/FLAC/M4A/OGG playback from SD, online MP3/AAC streams, YouTube
  Music (via YTMusicServer), Audius, Radio Browser, SomaFM, Radio Paradise and
  SmoothLounge are integrated. HLS playlist links may be catalogued but
  decoder compatibility depends on stream details.
- ESP32-S3 does not support Bluetooth Classic A2DP. Use an external transmitter
  if Bluetooth headphone output is required.

## Lưu vào SD, Nhạc đã lưu và Quản lý SD (Web UI v1.1.0)

The single offline web page (`/`, stored in flash as `PROGMEM` `ADMIN_PAGE_HTML`
in `src/web_ui.h`; inline CSS/JS/SVG only, no CDN or external fonts) keeps the
original control cards in the **Điều khiển** tab and adds two touch-first areas:

- **Save to SD (Now Playing / Đang phát)**: the SD-download icon opens a bottom
  sheet with the current source (or `Đã có trên SD` lock when a local track is
  playing), up to 6 quick recent online sources, and editable FAT32-safe
  filename (prefilled from `Artist - Title`, extension guessed from URL/HTTP
  `Content-Type`). Destination folder is chosen from real SD folders. If the
  source has cached lyrics, `Lưu kèm lời bài hát .lrc (nếu có)` is checked by
  default and written next to the audio with the same basename. Before download
  the UI probes the link (HTTP HEAD/GET metadata), then checks SD mount, folder
  and duplicates. Duplicate names offer `Hủy` / `Đổi tên tự động (_1, _2…)` /
  `Ghi đè`. Confirming pushes one job through the existing `webJobQueue`
  (`JOB_SAVE`) using the new `src/main.cpp` network path: 4 KB buffered HTTP
  read → temp `.part` on SD → rename only on 100 % success. Network errors or
  cancel remove the temp file. The control card and sheet poll
  `/api/save/status` for `Lưu SD → Đang lưu X% (Hủy) → Đã lưu / Lỗi` and refresh
  the SD library, folder list and saved-music badge automatically after save.
- **Saved music (Nhạc đã lưu)**: the SD+notes icon (with optional count badge)
  opens a slide-in drawer without interrupting playback. It walks the SD card
  for firmware-supported audio (`.mp3`, `.wav`, `.flac`, `.m4a`, `.ogg`), shows
  folder/size and a `.lrc` badge, with filename search and folder filter chips.
  Tap plays immediately (`/api/sd/play`); the per-item `⋮` menu offers Play now,
  preview `.lrc`, open the folder in **Quản lý SD**, and Delete (with a checkbox
  to delete the matching `.lrc`). Empty states offer `Gắn lại SD`. The firmware
  has no play queue, so queue actions are intentionally omitted.
- **Quản lý SD** tab: storage card (mount status `Đã gắn`/`Chưa gắn`/`Lỗi`,
  used/total bar, free space, counts of folders/audio/`.lrc`, safe
  `Ngắt an toàn (Unmount)` and `Gắn lại (Remount)`), horizontally scrollable
  filter chips (`Tất cả | Nhạc | Lời (.lrc) | Thư mục | Tệp tạm (.part/.tmp) |
  Khác`), breadcrumb + Up, search, sort (name, size, type, newest by SD
  timestamp), list/grid toggle, and pagination (`48` items per page, `Tải thêm`).
  Per-type inline SVG icons, size/child count and badges. Tapping a folder opens
  it; tapping audio plays it immediately; `.lrc`/`.txt` files under 64 KB open a
  read-only preview; other files show info. `⋮` context actions: Play now (audio),
  Download to phone (streamed in 4 KB chunks), Rename (extension enforced;
  offers to rename the matching `.lrc`), Move (folder picker), Copy (buffered in
  4 KB, checks free space, temp `.part` then rename), Info (path, size, format),
  Delete (confirmation; asks to delete matching `.lrc`; deleting the current
  track stops playback). `Chọn`/long-press enters multi-select with a sticky bar
  (Chọn tất cả, Bỏ chọn, Di chuyển, Xóa). FAB (+): create folder, upload files
  from phone (multi-file streaming multipart directly to SD via WebServer upload
  callbacks → `.part` → rename, never buffering the whole file; per-file percent
  progress and Cancel), clean temp files (`.part`/`.tmp`), rescan library.

### New HTTP APIs (`src/main.cpp`)

- Save flow: `GET /api/save/options`, `POST /api/save/probe`,
  `GET /api/save/probe_result?id=`, `POST /api/save/check`,
  `POST /api/save/start` (`url`, `folder`, `filename`, `dupe`,
  `withLyric`), `GET /api/save/status`, `POST /api/save/cancel`.
- Saved library: `GET /api/saved?q=&folder=`.
- SD manager: `GET /api/sd/storage`, `GET /api/sd/list`
  (`path`, `filter`, `sort`, `order`, `q`, `offset`, `limit` ≤ 50),
  `GET /api/sd/folders?exclude=`, `GET /api/sd/preview?path=`,
  `GET /api/sd/download?path=`, `POST /api/sd/mkdir`, `POST /api/sd/rename`,
  `POST /api/sd/move`, `POST /api/sd/copy`, `POST /api/sd/delete`,
  `POST /api/sd/clean_temp`, `POST /api/sd/play`, `POST /api/sd/unmount`,
  `POST /api/sd/remount`, `POST /api/sd/rescan`, `POST /api/sd/upload?folder=`.
- `/api/state` now also returns `trackPath` and `sourceUrl` so the UI can show
  the SD file and detect an online source eligible for saving.

### Safety and limits

- All SD paths go through `sdNormalizePath()`: rejects `..`, `\`, NUL bytes,
  empty/dot segments, system names (`.`, hidden names, `System Volume
  Information`, `wifi.txt`, `wifi.json`, `config.json`, `settings.json`,
  `cbi-config.json`, `cbi-player.json`), overlong paths and FAT32-illegal
  characters. Those system files are hidden from listings and protected from
  rename/move/copy/delete/overwrite. Moving/copying a folder into itself or its
  own subfolder is refused (`into_self`); same-card moves use direct `rename`.
- SD access is serialized with the `sdMutex` semaphore; metadata/status use
  `saveMutex`. Mutating SD operations and save jobs are mutually exclusive with
  `downloadBusy` (HTTP 409 when busy); uploads/renames/deletes/save jobs stop
  local SD playback first so I2S reads are not corrupted. `webJobQueue` still
  has `maxWebJobs = 4`; only one download/save job runs at a time.
- **Not directly saveable**: HLS/playlist links (`.m3u8`, `.m3u`, `.pls`),
  live/ICY streams, `text/html`, JSON, non-audio content types, unknown-length
  non-chunked responses, files over 25 MB, unsupported/wrong schemes and
  sources when Wi-Fi is disconnected. Probe returns a clear reason and locks the
  save button. Note that a remote server may ignore a range/HEAD request and
  send metadata only until the probe closes the connection.
- Uploads/copies write through `.part` and rename on completion; copies check
  free space and preserve at least 64 KB headroom. Deleting/cleaning asks for
  confirmation; temp files are limited to `.part`/`.tmp`.
- Saved-music results are capped (300 tracks / 2000 visited entries / depth 6);
  SD listing walks one folder per page; storage stats walk capped at 2000
  entries / depth 7. Preview only supports `.lrc`/`.txt` below 64 KB.
- All UI assets are inline and offline-friendly: no CDN, external font, JS or
  CSS. The page is stored as a PROGMEM raw string and served with `send_P`.

## Tasks and current limitations

Audio, UI, and WebServer state have a single main-loop owner, while Wi-Fi, LwIP,
the lyric-lookup worker (`lyricWorkerTask`), the YTMusic search/discovery
worker (`ytmWorkerTask`), and the web network worker
(`networkWorkerTask`) run in separate FreeRTOS tasks. Remote catalog searches
(Internet Archive capped at 4 results/20 s and 128 KB metadata per item, Radio
Browser, Audius), Audius/Radio stream resolution, and `/download` /
`/api/download` run asynchronously through `webJobQueue` (`maxWebJobs = 4`)
and report progress via `/job` and `/api/job`, marshaling playback commands
back to the main loop over `playbackQueue`. YTMusicServer search/feed requests
are made by the browser dashboard directly, and by the ESP32's `ytmWorkerTask`
for the on-device YTMusic screen; the selected stream, SD save download and
optional `.lrc` fetch pass through the firmware. Only `/preset`,
`/radio/custom`, `/api/control?action=url`, and the TFT YTMusic result
selection call `playRadio()`; the web handlers run from the main loop, while
asynchronous resolution jobs post playback commands through `playbackQueue`.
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
