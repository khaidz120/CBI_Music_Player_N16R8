#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <algorithm>
#include <atomic>
#include <vector>
#include <memory>
#include <time.h>
#include <ArduinoJson.h>
#include <qrcode.h>
#include <U8g2lib.h>
#include <Arduino_GFX_Library.h>
#include <TJpg_Decoder.h>
#include <Audio.h>
#include "web_ui.h"
#include "ios_companion.h"
#include "bark_client.h"

namespace Pins {
constexpr int tftSck = 12, tftMosi = 11, tftCs = 10, tftDc = 9, tftReset = 8, tftBl = 21;
constexpr int sdSck = 17, sdMosi = 18, sdCs = 15, sdMiso = 16;
constexpr int i2sBclk = 4, i2sLrclk = 5, i2sData = 6;
constexpr int ampCtrl = 47, ampDetect = 48;
constexpr int keyUp = 38, keyDown = 39, keyLeft = 40, keyRight = 41, keySelect = 42;
}

constexpr uint16_t screenW = 170, screenH = 320;
constexpr uint8_t maxTracks = 200;
constexpr uint16_t maxLyrics = 200;
constexpr uint8_t maxSafeVolume = 14; // PCM5102A can output up to 2.1 Vrms; cap software volume
constexpr char firmwareVersion[] = "1.5.1";
constexpr char defaultYtmServerUrl[] = "http://192.168.0.5:8765";
constexpr char apSsid[] = "music DIY by khaidz";
constexpr char apPassword[] = "music1234";
SPIClass sdSpi(HSPI);
// On ESP32-S3, Arduino_ESP32SPIDMA passes spi_num directly to spi_bus_initialize().
// Arduino's FSPI macro is 0 (which collides with SPI1_HOST internal flash), so pass SPI2_HOST explicitly.
Arduino_DataBus *bus = new Arduino_ESP32SPIDMA(Pins::tftDc, Pins::tftCs,
    Pins::tftSck, Pins::tftMosi, GFX_NOT_DEFINED, SPI2_HOST, true);
Arduino_GFX *gfx = new Arduino_ST7789(bus, Pins::tftReset, 0, true,
    screenW, screenH, 35, 0, 35, 0);
int16_t jpgOffsetX = 0, jpgOffsetY = 0;
bool tftJpgOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (!w || !h || !bitmap) return true;
  // TJpg_Decoder::jd_output() already adds jpeg_x / jpeg_y before calling this callback.
  if (y >= 156 || x >= 150) return false;
  if (x + (int16_t)w <= 20 || y + (int16_t)h <= 26) return true;
  if (x + (int16_t)w > 150 || y + (int16_t)h > 156) return false;
  gfx->draw16bitRGBBitmap(x, y, bitmap, w, h);
  return true;
}

String tracks[maxTracks];
uint8_t trackCount = 0, selected = 0, currentTrackIndex = 0;
String currentTrackPath;   // actual file being played from SD (may be outside tracks[] window)
String currentSourceUrl;   // stream URL for the active radio/remote source
String currentSaveUrl;     // downloadable URL for the current remote source (when available)
String currentLyricUrl;    // .lrc URL for the current remote source (when available)
String currentCoverUrl;    // cover URL for the current YTMusic/remote track (when available)
String currentLrcRaw;      // raw .lrc text for the current track/stream (for "save with lyrics")
String ytmServerUrl = defaultYtmServerUrl; // configured YTMusicServer base URL (Web UI / fallback)
String ytmPublicUrl;       // last Cloudflare public URL reported by YTMusicServer /api/status
String ytmActiveBase;      // runtime server base URL currently connected (TFT + Web proxy)
bool ytmView = false;
enum YtmScreen : uint8_t { YTM_SCREEN_LOADING, YTM_SCREEN_RESULTS, YTM_SCREEN_KEYBOARD, YTM_SCREEN_SERVER_KEYBOARD };
YtmScreen ytmScreen = YTM_SCREEN_RESULTS;
constexpr uint8_t ytmTftLimit = 10;
constexpr uint8_t ytmPageSize = ytmTftLimit;
constexpr uint8_t ytmPageCacheSlots = 3;
constexpr uint8_t maxYtmTracks = ytmPageSize * ytmPageCacheSlots;
struct YtmTrack { String id, title, artist, album; uint32_t dur = 0; };
struct YtmPage { bool valid = false; uint16_t page = 0; uint8_t count = 0; bool hasMore = false; uint32_t lastUsed = 0; YtmTrack tracks[ytmPageSize]; };
YtmPage ytmPages[ytmPageCacheSlots];
uint8_t ytmTrackCount = 0;
uint16_t ytmTrackSelected = 0;
uint16_t ytmCurrentPage = 0;
bool ytmPageLoading = false;
bool ytmPageLoadingUp = false;
bool ytmAutoNextAfterLoad = false;
bool ytmPlayingFromList = false;
uint16_t ytmPlayingIndex = 0;
String ytmPlayingBase;
YtmTrack ytmPlayingTrack;
uint8_t ytmPlayRetries = 0;
uint32_t ytmPlaybackStartSec = 0;   // resume offset of the current YTM stream
uint32_t ytmMonLastSec = 0;         // last decoded position seen by the stream watchdog
uint32_t ytmMonLastAt = 0;          // last time the position advanced
String ytmQuery, ytmQueryInput, ytmServerInput, ytmStatusMsg;
uint8_t ytmKeyRow = 0, ytmKeyCol = 0;
uint32_t ytmRequestToken = 0;
uint8_t ytmLastReqType = 1;
String ytmLastReqQuery = "trending";
bool ytmResultOk = false;
uint32_t ytmLastAnim = 0;
enum YtmReqType : uint8_t { YTM_REQ_FEED = 1, YTM_REQ_SEARCH = 2 };
struct YtmRequest { uint8_t type = 0; uint32_t token = 0; uint8_t limit = ytmTftLimit; uint16_t page = 0; bool meta = true; String query, configuredUrl, activeBase, publicUrl; };
struct YtmResult { uint32_t token = 0; bool ok = false; uint16_t page = 0; bool hasMore = false; String error, activeBase, publicUrl; uint8_t trackCount = 0; YtmTrack tracks[ytmPageSize]; };
QueueHandle_t ytmRequestQueue = nullptr;
QueueHandle_t ytmResultQueue = nullptr;
uint32_t ytmRequestSeq = 0;
std::atomic<uint32_t> ytmLatestToken{0};
// TFT Now Playing cover: downloaded in a small worker task and kept in RAM
// while the YTMusic track is playing so the UI never blocks on the network.
struct YtmCoverRequest { uint32_t token = 0; String url; };
struct YtmCoverResult { uint32_t token = 0; bool ok = false; String data; };
QueueHandle_t ytmCoverRequestQueue = nullptr;
QueueHandle_t ytmCoverResultQueue = nullptr;
String ytmCoverJpeg;
uint32_t ytmCoverTokenSeq = 0;
std::atomic<uint32_t> ytmCoverLatestToken{0};
std::atomic<uint32_t> lyricLatestToken{0};
uint32_t lyricTokenSeq = 0;
constexpr uint8_t maxWebYtmJobs = 2;
struct WebYtmJob { bool used = false, done = false, ok = false; uint32_t id = 0, requestToken = 0, createdAt = 0, doneAt = 0; String error, activeBase, publicUrl; uint8_t trackCount = 0; YtmTrack tracks[maxYtmTracks]; };
WebYtmJob webYtmJobs[maxWebYtmJobs];
uint32_t nextWebYtmJobId = 1;
struct RecentSourcePick { String url, name; };
constexpr uint8_t maxRecentSources = 6;
RecentSourcePick recentSources[maxRecentSources];
uint8_t recentSourceCount = 0;
bool sdReady = false, isPlaying = false, paused = false, dirty = true;
bool sdUserUnmounted = false, sdMountError = false;
void sdLock();
void sdUnlock();
std::atomic<bool> downloadBusy{false}; // cross-core flag: web worker task <-> main loop
std::atomic<bool> pendingLibraryRescan{false};
uint32_t libraryVersion = 0;
std::atomic<uint32_t> coverVersion{0};
// Network commands from the web UI are queued (FIFO) and executed shortly
// after the HTTP 200 has been sent, so the browser never sees a dropped
// connection. A queue also keeps two fast commands from overwriting each
// other (ap_off followed by wifi) and re-resolves saved networks by SSID.
struct PendingNetAction { uint8_t action = 0; String ssid, password; uint32_t dueAt = 0; };
constexpr uint8_t maxPendingNetActions = 4;
PendingNetAction pendingNetActions[maxPendingNetActions];
uint8_t pendingNetActionCount = 0;
void queueNetAction(uint8_t action, const String &ssid = "", const String &password = "") {
  if (pendingNetActionCount >= maxPendingNetActions) return;
  PendingNetAction &entry = pendingNetActions[pendingNetActionCount++];
  entry.action = action; entry.ssid = ssid; entry.password = password; entry.dueAt = millis() + 150;
}
bool nowPlayingView = false;
bool homeView = false, watchfaceView = true, quickShadeView = false, notificationsView = false;
bool settingsView = false, radioMenuView = false;
uint8_t homeSelected = 0, settingsSelected = 0, radioSelected = 0;
uint8_t quickShadeSelected = 0, notificationsSelected = 0;
bool notificationDetail = false;
enum SettingsPage : uint8_t {
  SETTINGS_HOME = 0, SETTINGS_BLE = 1, SETTINGS_FIND = 2, SETTINGS_DISPLAY = 3,
  SETTINGS_STORAGE = 4, SETTINGS_ABOUT = 5, SETTINGS_LYRICS = 6
};
uint8_t settingsPage = SETTINGS_HOME;
String uiNotice;
uint32_t uiNoticeUntil = 0;
bool lyricsEnabled = true, showLyrics = false;
uint8_t lyricScale = 2, lyricAlign = 0, lyricColor = 0, lyricLayout = 0;
uint16_t lyricCount = 0, lyricIndex = 0;
bool lyricScroll = true, showAlbumArt = true;
// Expanded 2D lyric style settings (3D-only options are intentionally omitted).
uint8_t lyricFont = 0, lyricColorMode = 0, lyricColor2 = 0, lyricAppear = 0, lyricDisappear = 0, lyricMotion = 0;
uint8_t lyricSpacing = 100, lyricMaxChars = 60;
bool lyricUppercase = false;
uint16_t lyricShownIndex = 0xFFFF, lyricPrevIndex = 0xFFFF;
uint32_t lyricShownAt = 0, lyricPrevAt = 0;
uint8_t themeMode = 0;
uint8_t screenBrightness = 80;
uint8_t rememberedVolume = 8;
bool headphoneDetected = false;
uint32_t lastHeadphoneSample = 0;
// Display sleep / keep-awake. caffeine is deliberately RAM-only.
bool displayAsleep = false, caffeine = false, lyricAwake = false;
uint16_t screenTimeout = 60;
// iPhone companion / Find My settings.
bool bleEnabled = false, ancsEnabled = true, amsEnabled = false, bleBoost = false, findBeep = true;
uint8_t findMode = 0; // 0 auto, 1 Bark only, 2 BLE only
bool barkEnabled = false;
String barkServer = BarkClient::defaultServer;
String barkKey;
int barkJobId = 0;
bool barkBusy = false, barkLastOk = false;
int barkLastHttp = 0;
uint32_t barkLastAt = 0;
// Reverse Find ESP32 alarm (blinking screen + optional gentle headphone beep).
bool findAlarmActive = false, findBeepStarted = false, findBeepPlaying = false, findBeepFileReady = false;
uint32_t findAlarmStartedAt = 0, findAlarmUntil = 0, findAlarmNextBlink = 0, findBeepNextAt = 0;
uint8_t findAlarmPhase = 0;
int16_t findAlarmSavedVolume = -1;
constexpr uint32_t findAlarmDurationMs = 30000;
constexpr char findBeepPath[] = "/.cbi_findbeep.wav";
// Incoming ANCS notification popup overlay (does not destroy the underlying view).
bool notifPopupActive = false;
uint32_t notifPopupUid = 0, notifPopupShownAt = 0, notifPopupSeenSerial = 0;
uint8_t notifPopupCategory = 0;
uint32_t callOverlayDismissedUid = 0;
uint16_t uiBackground() { return themeMode == 1 ? WHITE : themeMode == 2 ? 0x0010 : 0x1082; }
uint16_t uiPanel() { return themeMode == 1 ? 0xD6FB : themeMode == 2 ? 0x0841 : 0x2104; }
uint16_t uiText() { return themeMode == 1 ? 0x2104 : themeMode == 2 ? 0xD6FB : WHITE; }
uint16_t uiMuted() { return themeMode == 1 ? 0x630C : 0x7BEF; }
uint16_t uiAccent() { return themeMode == 1 ? 0x253F : themeMode == 2 ? 0x4A9F : 0x07FF; }
void showUiNotice(const String &message, uint32_t durationMs) {
  uiNotice = message;
  uiNoticeUntil = millis() + durationMs;
  dirty = true;
}
struct LyricLine { uint32_t ms; String text; } lyrics[maxLyrics];
uint32_t lastFrame = 0, lastScreenInput = 0, lastLyricInput = 0;
uint32_t trackStartedAt = 0;
uint32_t pausedAt = 0, totalPausedMs = 0;
int32_t lyricOffsetMs = 0;
WebServer server(80);
File uploadFile;
bool uploadFailed = false, uploadRejected = false, uploadSawFile = false;
size_t uploadBytes = 0;
bool parseIntArg(const String &raw, long &out) {
  if (!raw.length()) return false;
  size_t i = (raw[0] == '-' || raw[0] == '+') ? 1 : 0;
  if (i >= raw.length() || raw.length() > 12) return false;
  for (size_t j = i; j < raw.length(); ++j) {
    if (!isdigit((unsigned char)raw[j])) return false;
  }
  out = raw.toInt();
  return true;
}
bool parseNonNegIntArg(const String &raw, int &out) {
  long value = 0;
  if (!parseIntArg(raw, value) || value < 0) return false;
  out = (int)value;
  return true;
}
bool parseBoolStrict(const String &raw, bool &out) {
  if (raw == "1" || raw.equalsIgnoreCase("true") || raw.equalsIgnoreCase("on")) { out = true; return true; }
  if (raw == "0" || raw.equalsIgnoreCase("false") || raw.equalsIgnoreCase("off")) { out = false; return true; }
  return false;
}
bool isValidScreenTimeout(long value) {
  return value == 0 || value == 30 || value == 60 || value == 120 || value == 300;
}
uint16_t nextScreenTimeout(uint16_t current) {
  switch (current) {
    case 0: return 30;
    case 30: return 60;
    case 60: return 120;
    case 120: return 300;
    default: return 0;
  }
}
bool allDigits(const String &raw) {
  if (!raw.length()) return false;
  for (size_t i = 0; i < raw.length(); ++i) if (!isdigit((unsigned char)raw[i])) return false;
  return true;
}
String uploadTempPath;
void playTrack(uint8_t index);
bool playSdFile(const String &path);
void playRadio(const String &url, const String &name, const String &saveUrl = "");
void requestStreamLyrics(const String &title, const String &artist, const String &lyricUrl = "");
int downloadToSd(const String &url, const String &path, uint32_t maxBytes, uint32_t timeoutMs = 120000);
void clearYtmCover();
void requestYtmCover(const String &url);
void clearPendingPlayback();
bool hasPendingPlayback();
void invalidateLyricRequests();
void ytmCancelRequest();
void playYtmTrack(const YtmTrack &t, uint16_t globalIndex, const String &base, bool replay, uint32_t startSec = 0);
void ytmHandleTrackEnded();
void drawPlaybackProgressBar(int16_t x, int16_t y, int16_t w, int16_t h,
                             uint16_t fillColor, uint16_t trackColor);
void togglePause();
void saveVolumePreference();
void setVolumeLevel(int volume, bool persist = true);
Audio audio;
bool radioMode = false, ytMusicMode = false, metadataPending = false, audioEnded = false;
struct PlaybackProgressInfo { uint32_t position; uint32_t duration; bool available; };
PlaybackProgressInfo getPlaybackProgress() {
  PlaybackProgressInfo p{0, 0, false};
  if (!isPlaying) return p;
  if (!radioMode) {
    uint32_t dur = audio.getAudioFileDuration();
    uint32_t pos = audio.getAudioCurrentTime();
    if (!dur) {
      uint32_t br = audio.getBitRate();
      uint32_t size = audio.getFileSize();
      if (br > 0 && size > 0) dur = (uint32_t)((uint64_t)size * 8 / br);
    }
    if (!dur) return p;
    if (pos > dur) pos = dur;
    p.position = pos; p.duration = dur; p.available = true;
    return p;
  }
  if (ytMusicMode && ytmPlayingFromList && ytmPlayingTrack.dur > 0) {
    uint32_t dur = ytmPlayingTrack.dur;
    uint32_t cur = audio.getAudioCurrentTime();
    uint32_t wall = totalPausedMs < millis() - trackStartedAt
                    ? (millis() - trackStartedAt - totalPausedMs) / 1000 : 0;
    uint32_t attempt = cur > 0 ? cur : wall;
    uint32_t pos = ytmPlaybackStartSec + attempt;
    if (pos > dur) pos = dur;
    p.position = pos; p.duration = dur; p.available = true;
  }
  return p;
}
char streamTitleBuffer[160] = {0};
char id3TitleBuffer[120] = {0}, id3ArtistBuffer[120] = {0};
bool id3TitlePending = false, id3ArtistPending = false;
uint32_t titleScrollAt = 0;
bool titleOverflow = false;
portMUX_TYPE metadataMux = portMUX_INITIALIZER_UNLOCKED;
String nowTitle, nowArtist;
Preferences prefs;
enum WifiUi : uint8_t { WIFI_UI_OFF, WIFI_UI_MENU, WIFI_UI_KEYBOARD, WIFI_UI_SCAN, WIFI_UI_QR, WIFI_UI_SAVED };
WifiUi wifiUi = WIFI_UI_OFF;
bool wifiConnecting = false, wifiWaitForDrop = false;
uint32_t wifiConnectStartedAt = 0, wifiConnectedAt = 0, wifiDownSince = 0;
bool restartAfterWifiConnect = false, playerApEnabled = true;
bool wifiScanInProgress = false; // on-device Wi-Fi screen waiting for shared scan
bool wifiScanActive = false;     // one shared asynchronous scan in progress
bool apiScanWaiting = false, apiScanReady = false;
uint32_t wifiScanStartedAt = 0;
String wifiSsid, wifiPassword, keyboardText;
String savedWifiSsids[8], savedWifiPasswords[8];
uint8_t savedWifiCount = 0, savedWifiSelected = 0;
uint32_t lastStatusRefresh = 0;
volatile uint8_t inputPollIntervalMs = 5;
uint8_t keyboardField = 0, keyRow = 0, keyCol = 0;
constexpr uint8_t maxWifiNetworks = 16;
String wifiNetworks[maxWifiNetworks]; bool wifiNetworkOpen[maxWifiNetworks] = {};
int32_t wifiNetworkRssi[maxWifiNetworks] = {};
uint8_t wifiNetworkCount = 0, wifiNetworkSelected = 0, wifiMenuSelected = 0;
QRCode wifiQr; uint8_t wifiQrBuffer[128];
const char *keyboardRows[] = {"ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "abcdefghijklm", "nopqrstuvwxyz", "0123456789", ".-_!@#$%&*+=?/:;", "DEL SPACE NEXT GO"};
constexpr uint8_t keyboardCmdCount = 4;
const uint8_t keyboardCmdStarts[keyboardCmdCount] = {0, 4, 10, 15};
String utf8Prefix(const String &value, size_t codepoints);
size_t utf8Count(const String &value);
String utf8Window(const String &value, size_t offset, size_t count);
size_t utf8CharBytes(const String &value, size_t i);
String utf8TruncateBytes(const String &value, size_t maxBytes);
String sdPath(String path);
void showUiNotice(const String &message, uint32_t durationMs = 2500);
void flushPendingLyricWrites();
void processPendingPlayback();
void pollWifiScan();
void startSharedWifiScan();
int16_t textPixelWidth(const String &text);
String utf8FitWidth(const String &value, int16_t maxWidth);
String marqueeWindowPixels(const String &text, size_t phase, int16_t maxWidth);
bool argEnabled(const String &value);
String htmlPageStart();
bool barkConfigured();
String lyricDisplayText(const String &raw);
void closeNotificationPopup();

struct Button { uint8_t pin; bool stableHigh = true, lastRead = true; uint32_t changedAt = 0; };
Button buttons[] = {{Pins::keyUp}, {Pins::keyDown}, {Pins::keyLeft},
                    {Pins::keyRight}, {Pins::keySelect}};
enum Key { UP, DOWN, LEFT, RIGHT, SELECT, MENU };
QueueHandle_t keyEventQueue = nullptr;
TaskHandle_t inputTaskHandle = nullptr;
bool selectHeld = false, selectLongSent = false;
uint32_t selectPressedAt = 0;
#if defined(ARDUINO_RUNNING_CORE) && (ARDUINO_RUNNING_CORE >= 0)
constexpr BaseType_t uiCoreId = ARDUINO_RUNNING_CORE;
#else
constexpr BaseType_t uiCoreId = 1;
#endif

String sdPath(String path) {
  path.replace("\\", "/");
  if (!path.startsWith("/")) path = "/" + path;
  return path;
}
void rememberRecentSource(const String &url, const String &name) {
  if (!url.startsWith("http://") && !url.startsWith("https://")) return;
  int existing = -1;
  for (uint8_t i = 0; i < recentSourceCount; ++i) {
    if (recentSources[i].url == url) { existing = i; break; }
  }
  if (existing < 0) {
    if (recentSourceCount < maxRecentSources) ++recentSourceCount;
    for (int i = (int)recentSourceCount - 1; i > 0; --i) recentSources[i] = recentSources[i - 1];
  } else {
    for (int i = existing; i > 0; --i) recentSources[i] = recentSources[i - 1];
  }
  recentSources[0].url = url;
  recentSources[0].name = name.length() ? name : String("Nguồn phát");
}

bool pressed(Button &b) {
  const bool reading = digitalRead(b.pin);
  if (reading != b.lastRead) { b.lastRead = reading; b.changedAt = millis(); }
  if (millis() - b.changedAt > 25 && reading != b.stableHigh) {
    b.stableHigh = reading;
    if (!reading) return true;
  }
  return false;
}

// Emit SELECT on release for a short press, or MENU after holding for 850 ms.
// This prevents a long press from triggering play/pause before navigating back.
bool readSelectEvent(Key &event) {
  Button &sel = buttons[4];
  pressed(sel);
  if (!sel.stableHigh) {
    if (!selectHeld) { selectHeld = true; selectPressedAt = millis(); selectLongSent = false; }
    else if (!selectLongSent && millis() - selectPressedAt >= 850) {
      selectLongSent = true; event = MENU; return true;
    }
  } else if (selectHeld) {
    selectHeld = false;
    if (!selectLongSent) { event = SELECT; return true; }
  }
  return false;
}

// The input task only samples GPIO and publishes key events. All UI/player
// mutations remain in loop(), which is the single owner of playback state.
void inputTask(void *parameter) {
  (void)parameter;
  for (;;) {
    for (uint8_t i = 0; i < 4; ++i) {
      if (pressed(buttons[i])) {
        Key event = static_cast<Key>(i);
        xQueueSend(keyEventQueue, &event, 0);
      }
    }
    Key selectEvent;
    if (readSelectEvent(selectEvent)) xQueueSend(keyEventQueue, &selectEvent, 0);
    vTaskDelay(pdMS_TO_TICKS(inputPollIntervalMs));
  }
}

void saveVolumePreference() {
  prefs.begin("cbi-player", false);
  prefs.putUChar("volume", constrain(audio.getVolume(), 0, (int)maxSafeVolume));
  prefs.putUChar("volmem", rememberedVolume);
  prefs.end();
}
void setVolumeLevel(int volume, bool persist) {
  // Clamp as a signed int: a uint8_t parameter would wrap -1 to 255 (max volume).
  uint8_t clamped = (uint8_t)constrain(volume, 0, (int)maxSafeVolume);
  audio.setVolume(clamped);
  if (clamped) rememberedVolume = clamped;
  if (persist) saveVolumePreference();
  dirty = true;
}

void flushPendingLyricWrites();
bool localLyricLookupPending = false;
bool localLyricMissExists = false;
bool localLyricGotId3Title = false;
bool localLyricGotId3Artist = false;
uint8_t localLyricSendCount = 0;
uint32_t localLyricWaitUntil = 0;
String localLyricTrackPath;
String localLyricSentTitle;
String localLyricSentArtist;

void resetLocalLyricLookup() {
  localLyricLookupPending = false;
  localLyricMissExists = false;
  localLyricGotId3Title = false;
  localLyricGotId3Artist = false;
  localLyricSendCount = 0;
  localLyricWaitUntil = 0;
  localLyricTrackPath = "";
  localLyricSentTitle = "";
  localLyricSentArtist = "";
}

void clearYtmCover() {
  ++ytmCoverTokenSeq;
  ytmCoverLatestToken.store(ytmCoverTokenSeq);
  ytmCoverJpeg = "";
  currentCoverUrl = "";
  if (ytmCoverRequestQueue) {
    YtmCoverRequest *stale = nullptr;
    while (xQueueReceive(ytmCoverRequestQueue, &stale, 0) == pdTRUE) delete stale;
  }
  if (ytmCoverResultQueue) {
    YtmCoverResult *stale = nullptr;
    while (xQueueReceive(ytmCoverResultQueue, &stale, 0) == pdTRUE) delete stale;
  }
}

void stopTrack() {
  audio.stopSong();
  invalidateLyricRequests();
  isPlaying = false;
  paused = false;
  radioMode = false;
  ytMusicMode = false;
  ytmPlayingFromList = false;
  ytmPageLoading = false;
  ytmAutoNextAfterLoad = false;
  ytmPlaybackStartSec = 0;
  ytmMonLastSec = 0;
  ytmMonLastAt = 0;
  ytmCancelRequest();
  nowTitle = ""; nowArtist = "";
  lyricCount = lyricIndex = 0;
  showLyrics = false;
  currentTrackPath = "";
  currentSourceUrl = "";
  currentSaveUrl = "";
  currentLyricUrl = "";
  currentCoverUrl = "";
  clearYtmCover();
  currentLrcRaw = "";
  portENTER_CRITICAL(&metadataMux); audioEnded = false; portEXIT_CRITICAL(&metadataMux);
  nowPlayingView = false;
  resetLocalLyricLookup();
  flushPendingLyricWrites();
}
void togglePause() {
  if (!isPlaying) return;
  if (!paused) { pausedAt = millis(); audio.pauseResume(); paused = true; }
  else { totalPausedMs += millis() - pausedAt; audio.pauseResume(); paused = false; }
}

// Backlight policy: stored brightness is always >= 5%; PWM is forced to 0
// only while displayAsleep. Find ESP32 temporarily blinks at full 100%.
void applyBacklight() {
  if (displayAsleep) { ledcWrite(Pins::tftBl, 0); return; }
  // PWM is never 0 while awake (>=5%); Find ESP32 blinks between 100% and 5%.
  uint8_t level = findAlarmActive ? (findAlarmPhase ? 100 : 5) : screenBrightness;
  ledcWrite(Pins::tftBl, (uint32_t)level * 255 / 100);
}

void setScreenBrightness(uint8_t percent) {
  // Never allow 0%: a fully black panel is hard to recover on-device.
  screenBrightness = constrain(percent, 5, 100);
  applyBacklight();
}

void resetLyricAnimation() {
  lyricShownIndex = lyricPrevIndex = 0xFFFF;
  lyricShownAt = lyricPrevAt = 0;
  titleScrollAt = 0;
}

void computeLyricIndex(uint32_t nowMs) {
  if (!lyricCount) { lyricIndex = 0; return; }
  int64_t elapsedMs = (int64_t)(nowMs - trackStartedAt) - (int64_t)totalPausedMs
                    - (paused ? (int64_t)(nowMs - pausedAt) : 0) + lyricOffsetMs;
  if (elapsedMs < 0) elapsedMs = 0;
  uint32_t elapsed = (uint32_t)elapsedMs;
  uint16_t idx = lyricIndex;
  if (idx >= lyricCount) idx = 0;
  if (elapsed < lyrics[0].ms) idx = 0;
  else {
    while (idx > 0 && lyrics[idx].ms > elapsed) --idx;
    while (idx + 1 < lyricCount && lyrics[idx + 1].ms <= elapsed) ++idx;
  }
  lyricIndex = idx;
}

// A physical first key while asleep is consumed by this wake path; it never
// reaches navigation. Lyrics visibility is intentionally preserved.
void wakeDisplay(bool fromUser = true) {
  uint32_t now = millis();
  lastScreenInput = now;
  lastLyricInput = now;
  if (!displayAsleep) return;
  displayAsleep = false;
  applyBacklight();
  computeLyricIndex(now);
  resetLyricAnimation();
  lastFrame = 0;
  dirty = true;
  (void)fromUser;
}

void sleepDisplay() {
  if (displayAsleep) return;
  displayAsleep = true;
  applyBacklight();
  dirty = false;
}

bool nextTrackIndexSafe(uint8_t &out) {
  if (!trackCount) return false;
  if (currentTrackIndex < trackCount) out = (uint8_t)((currentTrackIndex + 1) % trackCount);
  else out = 0;
  return true;
}
bool prevTrackIndexSafe(uint8_t &out) {
  if (!trackCount) return false;
  if (currentTrackIndex < trackCount) out = (uint8_t)((currentTrackIndex + trackCount - 1) % trackCount);
  else out = (uint8_t)(trackCount - 1);
  return true;
}

// ---------------------------------------------------------------------------
// Reverse Find ESP32: blinking full-bright screen + optional gentle beep.
// Beep is only generated/played when headphones are detected and findBeep is
// enabled; it uses a short low-amplitude WAV written to the SD card and played
// below maxSafeVolume.
// ---------------------------------------------------------------------------
bool ensureFindBeepFile() {
  if (findBeepFileReady) return true;
  if (!sdReady) return false;
  const uint32_t sampleRate = 16000, samples = 7200; // 0.45 s, 16-bit mono
  const uint32_t dataBytes = samples * 2;
  uint8_t header[44] = {0};
  auto put16 = [](uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)(v >> 8); };
  auto put32 = [](uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF); p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)((v >> 24) & 0xFF); };
  memcpy(header, "RIFF", 4); put32(header + 4, 36 + dataBytes); memcpy(header + 8, "WAVE", 4);
  memcpy(header + 12, "fmt ", 4); put32(header + 16, 16); put16(header + 20, 1); put16(header + 22, 1);
  put32(header + 24, sampleRate); put32(header + 28, sampleRate * 2); put16(header + 32, 2); put16(header + 34, 16);
  memcpy(header + 36, "data", 4); put32(header + 40, dataBytes);
  bool ok = true;
  sdLock();
  if (!sdReady) { sdUnlock(); return false; }
  File f = SD.open(findBeepPath, FILE_WRITE);
  if (!f) { sdUnlock(); return false; }
  if (f.write(header, sizeof(header)) != sizeof(header)) ok = false;
  int16_t buf[128];
  for (uint32_t done = 0; done < samples && ok; ) {
    size_t n = (size_t)min((uint32_t)128, samples - done);
    for (size_t i = 0; i < n; ++i) {
      uint32_t idx = done + (uint32_t)i;
      float t = (float)idx / (float)sampleRate;
      float envelope = sinf(3.14159265f * (float)idx / (float)samples);
      float wave = sinf(2.0f * 3.14159265f * 880.0f * t);
      buf[i] = (int16_t)(wave * envelope * 2600.0f); // gentle low-amplitude tone
    }
    if (f.write((const uint8_t *)buf, n * 2) != n * 2) ok = false;
    done += (uint32_t)n;
  }
  f.close();
  if (!ok) {
    if (sdReady) SD.remove(findBeepPath);
    sdUnlock();
    return false;
  }
  sdUnlock();
  findBeepFileReady = true;
  return true;
}

bool playFindBeepNow() {
  if (!findAlarmActive || !findBeep || !headphoneDetected) return false;
  if (!ensureFindBeepFile()) return false;
  // Keep the beep below maxSafeVolume even if the user had raised music volume.
  audio.setVolume((uint8_t)min(8, (int)maxSafeVolume - 1));
  findBeepPlaying = audio.connecttoFS(SD, findBeepPath);
  return findBeepPlaying;
}

void startFindAlarm() {
  uint32_t now = millis();
  if (displayAsleep) wakeDisplay(false);
  findAlarmActive = true;
  findAlarmStartedAt = now;
  findAlarmUntil = now + findAlarmDurationMs;
  findAlarmNextBlink = now;
  findBeepNextAt = now;
  findAlarmPhase = 0;
  lastScreenInput = now;
  lastLyricInput = now;
  if (findBeep && headphoneDetected && sdReady && !downloadBusy) {
    if (ensureFindBeepFile()) {
      if (!findBeepStarted) {
        findAlarmSavedVolume = (int16_t)audio.getVolume();
        stopTrack();
        findBeepStarted = true;
      }
      if (playFindBeepNow()) findBeepNextAt = now + 1900;
    }
  }
  applyBacklight();
  dirty = true;
}

void stopFindAlarm() {
  if (!findAlarmActive) return;
  findAlarmActive = false;
  findAlarmPhase = 0;
  findBeepPlaying = false;
  if (findBeepStarted) {
    stopTrack();
    if (findAlarmSavedVolume >= 0) {
      audio.setVolume((uint8_t)constrain((int)findAlarmSavedVolume, 0, (int)maxSafeVolume));
    }
  }
  findBeepStarted = false;
  findAlarmSavedVolume = -1;
  sdLock();
  if (sdReady && SD.exists(findBeepPath)) SD.remove(findBeepPath);
  sdUnlock();
  findBeepFileReady = false;
  applyBacklight();
  lastScreenInput = millis();
  lastLyricInput = lastScreenInput;
  dirty = true;
}

void updateFindAlarm(uint32_t now) {
  if (!findAlarmActive) return;
  if ((int32_t)(now - findAlarmUntil) >= 0) {
    stopFindAlarm();
    if (!displayAsleep) showUiNotice("Đã tắt tìm ESP32", 1800);
    return;
  }
  if ((int32_t)(now - findAlarmNextBlink) >= 0) {
    findAlarmNextBlink = now + 350;
    findAlarmPhase ^= 1;
    applyBacklight();
    dirty = true;
  }
  if (findBeepStarted && (int32_t)(now - findBeepNextAt) >= 0) {
    findBeepNextAt = now + 1900;
    playFindBeepNow();
  }
}

void sampleHeadphoneDetect() {
  // TPA6132A2 DET is typically open-drain/active-low; verify polarity on the
  // actual breakout. Only read state here (no automatic mute).
  headphoneDetected = digitalRead(Pins::ampDetect) == LOW;
}

void sortLyrics() {
  for (uint16_t i = 1; i < lyricCount; ++i) {
    LyricLine key = lyrics[i];
    int j = int(i) - 1;
    while (j >= 0 && lyrics[j].ms > key.ms) { lyrics[j + 1] = lyrics[j]; --j; }
    lyrics[j + 1] = key;
  }
}

void parseLyrics(const String &content) {
  lyricCount = lyricIndex = 0;
  lyricShownIndex = lyricPrevIndex = 0xFFFF; lyricShownAt = lyricPrevAt = 0;
  int start = 0;
  while (start < content.length()) {
    int end = content.indexOf('\n', start); if (end < 0) end = content.length();
    String row = content.substring(start, end); row.trim(); start = end + 1;
    if (row.startsWith("\xEF\xBB\xBF")) row.remove(0, 3);
    if (!row.length() || row[0] != '[') continue;
    uint32_t stamps[16]; uint8_t stampCount = 0; int cursor = 0;
    while (cursor < row.length() && row[cursor] == '[' && stampCount < 16) {
      int close = row.indexOf(']', cursor + 1); if (close < 0) break;
      int colon = row.indexOf(':', cursor + 1);
      if (colon < 0 || colon >= close || colon == cursor + 1 || colon + 1 >= close || !isDigit(row[colon + 1])) break;
      bool validMinutes = true;
      for (int i = cursor + 1; i < colon; ++i) if (!isDigit(row[i])) validMinutes = false;
      if (!validMinutes) break; // Skip metadata tags such as [ar:] and [ti:].
      String secText = row.substring(colon + 1, close);
      bool validSecs = secText.length() > 0;
      uint8_t secSeparators = 0;
      for (size_t i = 0; i < secText.length(); ++i) {
        char c = secText[i];
        if (isDigit(c)) continue;
        if ((c == '.' || c == ':') && secSeparators == 0) { ++secSeparators; continue; }
        validSecs = false; break;
      }
      if (!validSecs) break;
      secText.replace(":", ".");
      float secs = secText.toFloat();
      if (secs < 0 || secs >= 60) break;
      uint32_t mins = row.substring(cursor + 1, colon).toInt();
      stamps[stampCount++] = uint32_t((mins * 60.0f + secs) * 1000.0f + 0.5f);
      cursor = close + 1;
    }
    if (!stampCount) continue;
    String text = row.substring(cursor); text.trim();
    for (uint8_t i = 0; i < stampCount && lyricCount < maxLyrics; ++i)
      lyrics[lyricCount++] = {stamps[i], text};
    if (lyricCount >= maxLyrics) break;
  }
  sortLyrics();
}

void loadLyrics(const String &track) {
  lyricCount = lyricIndex = 0;
  if (!sdReady || downloadBusy) return;
  String path = sdPath(track); int dot = path.lastIndexOf('.');
  if (dot >= 0) path = path.substring(0, dot);
  String content;
  sdLock();
  if (sdReady) {
    File f = SD.open(path + ".lrc", FILE_READ);
    if (f) {
      size_t size = f.size();
      if (size > 65536) size = 65536;
      if (size > 0) content.reserve(size + 1);
      char buf[256];
      size_t total = 0;
      while (f.available() && total < 65536) {
        size_t want = sizeof(buf);
        if (want > 65536 - total) want = 65536 - total;
        size_t n = f.readBytes(buf, want);
        if (!n) break;
        total += n;
        content.concat(buf, n);
      }
      f.close();
    }
  }
  sdUnlock();
  if (content.length()) parseLyrics(content);
}

void persistWifiList() {
  prefs.begin("cbi-player", false);
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPassword);
  prefs.putUChar("wifiCount", savedWifiCount);
  for (uint8_t i = 0; i < savedWifiCount; ++i) {
    String ssidKey = "w" + String(i), passKey = "p" + String(i);
    prefs.putString(ssidKey.c_str(), savedWifiSsids[i]);
    prefs.putString(passKey.c_str(), savedWifiPasswords[i]);
  }
  // Remove stale entries left behind after deleting/reordering saved networks.
  for (uint8_t i = savedWifiCount; i < 8; ++i) {
    String ssidKey = "w" + String(i), passKey = "p" + String(i);
    prefs.remove(ssidKey.c_str());
    prefs.remove(passKey.c_str());
  }
  prefs.end();
}

void beginWifiConnection(bool restartAfter) {
  bool wasConnectedToSame = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == wifiSsid);
  restartAfterWifiConnect = restartAfter;
  WiFi.mode(playerApEnabled ? WIFI_AP_STA : WIFI_STA);
  WiFi.disconnect(false, false);
  if (playerApEnabled) WiFi.softAP(apSsid, apPassword);
  WiFi.begin(wifiSsid.c_str(), wifiPassword.c_str());
  wifiConnecting = true;
  wifiConnectStartedAt = millis();
  wifiConnectedAt = 0;
  wifiDownSince = 0;
  // If we were already associated with this exact SSID, wait until the old
  // link drops before accepting WL_CONNECTED as a fresh connection.
  wifiWaitForDrop = wasConnectedToSame;
  wifiUi = WIFI_UI_OFF;
  dirty = true;
}

void saveWifiAndConnect() {
  if (!wifiSsid.length()) return;
  int existing = -1;
  for (uint8_t i = 0; i < savedWifiCount; ++i) if (savedWifiSsids[i] == wifiSsid) { existing = i; break; }
  if (existing > 0) {
    for (int i = existing; i > 0; --i) { savedWifiSsids[i] = savedWifiSsids[i - 1]; savedWifiPasswords[i] = savedWifiPasswords[i - 1]; }
  } else if (existing < 0) {
    if (savedWifiCount < 8) ++savedWifiCount;
    for (int i = int(savedWifiCount) - 1; i > 0; --i) { savedWifiSsids[i] = savedWifiSsids[i - 1]; savedWifiPasswords[i] = savedWifiPasswords[i - 1]; }
  }
  savedWifiSsids[0] = wifiSsid; savedWifiPasswords[0] = wifiPassword;
  persistWifiList();
  beginWifiConnection(true);
}

void deleteSavedWifi(uint8_t index) {
  if (index >= savedWifiCount) return;
  String removed = savedWifiSsids[index];
  for (uint8_t i = index; i + 1 < savedWifiCount; ++i) {
    savedWifiSsids[i] = savedWifiSsids[i + 1];
    savedWifiPasswords[i] = savedWifiPasswords[i + 1];
  }
  --savedWifiCount;
  savedWifiSsids[savedWifiCount] = "";
  savedWifiPasswords[savedWifiCount] = "";
  if (wifiSsid == removed) {
    if (savedWifiCount) { wifiSsid = savedWifiSsids[0]; wifiPassword = savedWifiPasswords[0]; }
    else { wifiSsid = ""; wifiPassword = ""; }
  }
  if (savedWifiSelected >= savedWifiCount) savedWifiSelected = savedWifiCount ? savedWifiCount - 1 : 0;
  persistWifiList();
  dirty = true;
}

void enablePlayerHotspot(bool persist = true) {
  WiFi.mode(WIFI_AP_STA); WiFi.softAP(apSsid, apPassword);
  playerApEnabled = true;
  if (persist) {
    prefs.begin("cbi-player", false); prefs.putBool("apDisabled", false); prefs.end();
  }
  wifiDownSince = 0;
  dirty = true;
}

void connectSavedWifi(uint8_t index) {
  if (index >= savedWifiCount || !savedWifiSsids[index].length()) return;
  wifiSsid = savedWifiSsids[index]; wifiPassword = savedWifiPasswords[index];
  persistWifiList();
  beginWifiConnection(true);
}

void beginManualWifiEntry() {
  prefs.begin("cbi-player", true);
  wifiSsid = prefs.getString("ssid", ""); wifiPassword = prefs.getString("pass", "");
  prefs.end();
  keyboardField = 0; keyboardText = wifiSsid; keyRow = keyCol = 0;
  wifiUi = WIFI_UI_KEYBOARD; dirty = true;
}

// One asynchronous scan is shared by the on-device screen and the web API.
// Results are copied into the shared cache once, then WiFi.scanDelete() is
// called in a single place so the two consumers cannot erase each other's data.
void startSharedWifiScan() {
  if (wifiScanActive) return;
  wifiNetworkCount = 0;
  wifiNetworkSelected = 0;
  wifiScanActive = true;
  wifiScanStartedAt = millis();
  WiFi.scanNetworks(true, true);
  dirty = true;
}

void startWifiNetworkScan() {
  wifiNetworkCount = 0; wifiNetworkSelected = 0;
  wifiScanInProgress = true;
  wifiUi = WIFI_UI_SCAN; dirty = true;
  startSharedWifiScan();
}

void pollWifiScan() {
  if (!wifiScanActive) return;
  int found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) {
    if (millis() - wifiScanStartedAt > 15000) {
      WiFi.scanDelete();
      wifiScanActive = false;
      found = 0;
    } else return;
  } else {
    wifiScanActive = false;
    if (found > 0) {
      for (int i = 0; i < found && wifiNetworkCount < maxWifiNetworks; ++i) {
        String name = WiFi.SSID(i);
        if (!name.length()) continue;
        int existing = -1;
        for (uint8_t j = 0; j < wifiNetworkCount; ++j) {
          if (wifiNetworks[j] == name) { existing = j; break; }
        }
        int32_t rssi = WiFi.RSSI(i);
        bool open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
        if (existing >= 0) {
          if (rssi > wifiNetworkRssi[existing]) {
            wifiNetworkRssi[existing] = rssi;
            wifiNetworkOpen[existing] = open;
          }
          continue;
        }
        wifiNetworks[wifiNetworkCount] = name;
        wifiNetworkOpen[wifiNetworkCount] = open;
        wifiNetworkRssi[wifiNetworkCount] = rssi;
        ++wifiNetworkCount;
      }
    }
    WiFi.scanDelete();
  }
  if (found <= 0) wifiNetworkCount = 0;
  if (wifiScanInProgress) { wifiScanInProgress = false; wifiNetworkSelected = 0; }
  if (apiScanWaiting) { apiScanWaiting = false; apiScanReady = true; }
  dirty = true;
}

void drawWifiMenu() {
  gfx->fillScreen(BLACK); gfx->setTextSize(1);
  gfx->setTextColor(0x07FF); gfx->setCursor(8, 20); gfx->print("WI-FI CONNECTION");
  const char *items[] = {"Saved networks", "Scan for networks", "Manual Wi-Fi setup", "Show phone QR", "Enable hotspot"};
  for (uint8_t i = 0; i < 5; ++i) {
    uint16_t fill = i == wifiMenuSelected ? 0x2104 : BLACK;
    gfx->fillRoundRect(6, 38 + i * 37, 158, 31, 6, fill);
    gfx->drawRoundRect(6, 38 + i * 37, 158, 31, 6, i == wifiMenuSelected ? 0x07FF : 0x4208);
    gfx->setTextColor(i == wifiMenuSelected ? 0xFFE0 : WHITE);
    gfx->setCursor(12, 59 + i * 37); gfx->print(items[i]);
  }
  gfx->setTextColor(0x7BEF); gfx->setCursor(8, 237); gfx->print("SEL:ok LEFT:back");
  gfx->setCursor(8, 258); gfx->print(playerApEnabled ? "AP: ON  music DIY" : "AP: OFF (enable it)");
}

void drawSavedWifi() {
  gfx->fillScreen(BLACK); gfx->setTextSize(1);
  gfx->setTextColor(0x07FF); gfx->setCursor(8, 20); gfx->print("SAVED NETWORKS");
  if (!savedWifiCount) {
    gfx->setTextColor(WHITE); gfx->setCursor(8, 70); gfx->print("No saved networks yet");
    gfx->setTextColor(0x7BEF); gfx->setCursor(8, 98); gfx->print("Use Scan or Manual");
  } else {
    uint8_t first = savedWifiSelected > 6 ? savedWifiSelected - 6 : 0;
    for (uint8_t row = 0; row < 8 && first + row < savedWifiCount; ++row) {
      uint8_t i = first + row; int y = 43 + row * 29;
      if (i == savedWifiSelected) gfx->fillRoundRect(5, y - 15, 160, 25, 5, 0x2104);
      gfx->setTextColor(i == savedWifiSelected ? 0xFFE0 : WHITE);
      const char *prefix = i == savedWifiSelected ? "> " : "  ";
      gfx->setCursor(9, y); gfx->print(prefix);
      int16_t ssidWidth = 152 - (9 + textPixelWidth(prefix));
      if (ssidWidth < 8) ssidWidth = 8;
      gfx->print(utf8FitWidth(savedWifiSsids[i], ssidWidth));
      if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == savedWifiSsids[i]) { gfx->setTextColor(0x07E0); gfx->setCursor(154, y); gfx->print("*"); }
    }
  }
  gfx->setTextColor(0x7BEF); gfx->setCursor(8, 284); gfx->print("UP/DN  SEL connect");
  gfx->setCursor(8, 304); gfx->print("RIGHT:del LEFT:back");
}

void drawWifiScan() {
  gfx->fillScreen(BLACK); gfx->setTextSize(1); gfx->setTextColor(0x07FF);
  gfx->setCursor(8, 20); gfx->print("CHOOSE WI-FI");
  if (wifiScanInProgress && !wifiNetworkCount) {
    gfx->setTextColor(WHITE); gfx->setCursor(8, 72); gfx->print("Scanning...");
    gfx->setTextColor(0x7BEF); gfx->setCursor(8, 104); gfx->print("LEFT: cancel");
    return;
  }
  if (!wifiNetworkCount) {
    gfx->setTextColor(WHITE); gfx->setCursor(8, 72); gfx->print("No networks found");
    gfx->setTextColor(0x7BEF); gfx->setCursor(8, 104); gfx->print("LEFT back SEL rescan");
    return;
  }
  uint8_t first = wifiNetworkSelected > 5 ? wifiNetworkSelected - 5 : 0;
  for (uint8_t row = 0; row < 7 && first + row < wifiNetworkCount; ++row) {
    uint8_t i = first + row;
    gfx->setTextColor(i == wifiNetworkSelected ? 0xFFE0 : WHITE);
    const char *prefix = i == wifiNetworkSelected ? "> " : "  ";
    const char *suffix = wifiNetworkOpen[i] ? " OPEN" : " *";
    gfx->setCursor(8, 55 + row * 28); gfx->print(prefix);
    int16_t maxSsidWidth = screenW - 12 - textPixelWidth(prefix) - textPixelWidth(suffix);
    if (maxSsidWidth < 8) maxSsidWidth = 8;
    gfx->print(utf8FitWidth(wifiNetworks[i], maxSsidWidth));
    gfx->setTextColor(0x7BEF); gfx->print(suffix);
  }
  gfx->setTextColor(0x7BEF); gfx->setCursor(8, 270); gfx->print("UP/DN  SEL connect");
  gfx->setCursor(8, 294); gfx->print("LEFT: back");
}

void drawWifiQr() {
  gfx->fillScreen(WHITE); gfx->setTextSize(1); gfx->setTextColor(0x2104);
  gfx->setCursor(9, 20); gfx->print("SCAN TO JOIN WI-FI");
  String payload = "WIFI:T:WPA;S:" + String(apSsid) + ";P:" + String(apPassword) + ";;";
  if (qrcode_initText(&wifiQr, wifiQrBuffer, 3, ECC_LOW, payload.c_str()) == 0) {
    const int scale = 4, quiet = 4;
    const int size = (wifiQr.size + quiet * 2) * scale;
    const int left = (screenW - size) / 2, top = 38;
    gfx->fillRect(left, top, size, size, WHITE);
    for (uint8_t y = 0; y < wifiQr.size; ++y)
      for (uint8_t x = 0; x < wifiQr.size; ++x)
        if (qrcode_getModule(&wifiQr, x, y))
          gfx->fillRect(left + (x + quiet) * scale, top + (y + quiet) * scale, scale, scale, BLACK);
  }
  gfx->setTextColor(0x2104); gfx->setCursor(9, 208); gfx->print("music DIY by khaidz");
  gfx->setCursor(25, 222); gfx->print("Pass: music1234");
  gfx->setCursor(16, 240); gfx->print("Open 192.168.4.1");
  gfx->setTextColor(0x4208); gfx->setCursor(8, 294); gfx->print("LEFT/SELECT: back");
}

void drawHome() {
  gfx->fillScreen(uiBackground()); gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("CBI MUSIC PLAYER");
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 40); gfx->print("Ứng dụng");
  static const char *labels[] = {"MUSIC", "RADIO", "YTMUSIC", "THÔNG BÁO", "CÀI ĐẶT"};
  static const char *sub[] = {"Nhạc trên thẻ SD", "Đài radio", "Tìm nhạc online", "Thông báo iPhone", "6 nhóm cài đặt"};
  constexpr uint8_t homeItemCount = sizeof(labels) / sizeof(labels[0]);
  for (uint8_t i = 0; i < homeItemCount; ++i) {
    int y = 46 + i * 38;
    gfx->fillRoundRect(8, y, 154, 34, 9, i == homeSelected ? 0x2945 : uiPanel());
    gfx->drawRoundRect(8, y, 154, 34, 9, i == homeSelected ? uiAccent() : 0x4208);
    gfx->setTextColor(i == homeSelected ? 0xFFE0 : uiText()); gfx->setCursor(18, y + 14); gfx->print(labels[i]);
    gfx->setTextColor(uiMuted()); gfx->setCursor(18, y + 28); gfx->print(utf8FitWidth(sub[i], 136));
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 274); gfx->print("UP/DN chọn  SEL mở");
  gfx->setCursor(8, 296); gfx->print("LEFT: mặt đồng hồ");
}

void drawStatusBar(bool lightBackground = false) {
  // Wi-Fi screens draw on a fixed black/white background regardless of theme.
  const bool fixedBlack = !lightBackground && wifiUi != WIFI_UI_OFF;
  const uint16_t fg = lightBackground ? 0x2104 : (fixedBlack ? WHITE : uiText());
  const uint16_t muted = lightBackground ? 0x630C : (fixedBlack ? 0x7BEF : uiMuted());
  time_t now = time(nullptr);
  gfx->setTextSize(1); gfx->setTextColor(fg); gfx->setCursor(6, 11);
  if (now > 1700000000) {
    struct tm localTimeInfo;
    localtime_r(&now, &localTimeInfo);
    if (localTimeInfo.tm_hour < 10) gfx->print('0'); gfx->print(localTimeInfo.tm_hour);
    gfx->print(':'); if (localTimeInfo.tm_min < 10) gfx->print('0'); gfx->print(localTimeInfo.tm_min);
  } else gfx->print("--:--");

  const uint16_t icon = WiFi.status() == WL_CONNECTED ? (lightBackground ? 0x04A0 : 0x07E0) : muted;
  int bars = 0;
  if (WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI(); bars = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
  }
  for (int i = 0; i < 4; ++i) gfx->fillRect(136 + i * 4, 13 - i * 2, 2, 2 + i * 2, i < bars ? icon : (lightBackground ? 0xBDF7 : 0x4208));
  gfx->drawRoundRect(156, 2, 11, 12, 2, fg);
  gfx->drawFastVLine(159, 4, 3, fg); gfx->drawFastVLine(163, 4, 3, fg);
  gfx->drawFastHLine(159, 10, 5, sdReady ? icon : 0xF800);
}

void drawMenuRows(const char *title, const String &subtitle, const String *labels, const String *values,
                  uint8_t count, uint8_t selected, const char *hint1, const char *hint2,
                  int16_t top = 56, int16_t rowH = 34) {
  gfx->fillScreen(uiBackground()); gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print(title);
  if (subtitle.length()) { gfx->setTextColor(uiMuted()); gfx->setCursor(8, 40); gfx->print(utf8FitWidth(subtitle, 154)); }
  int16_t panelH = (int16_t)count * rowH + 8;
  gfx->fillRoundRect(6, top - 4, 158, panelH, 10, uiPanel());
  for (uint8_t i = 0; i < count; ++i) {
    int y = top + i * rowH;
    bool sel = i == selected;
    if (sel) gfx->fillRoundRect(10, y, 150, rowH - 4, 5, uiAccent());
    String label = utf8FitWidth(labels[i], values[i].length() ? 88 : 136);
    gfx->setTextColor(sel ? WHITE : uiText()); gfx->setCursor(15, y + rowH / 2 + 3); gfx->print(label);
    if (values[i].length()) {
      String value = utf8FitWidth(values[i], 58);
      int16_t vx = 156 - textPixelWidth(value);
      if (vx < 15 + textPixelWidth(label) + 3) vx = 15 + textPixelWidth(label) + 3;
      gfx->setTextColor(sel ? WHITE : uiAccent()); gfx->setCursor(vx, y + rowH / 2 + 3); gfx->print(value);
    }
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 280); gfx->print(utf8FitWidth(hint1, 156));
  gfx->setCursor(8, 302); gfx->print(utf8FitWidth(hint2, 156));
}

String timeoutLabel(uint16_t sec) {
  return sec == 0 ? String("TẮT") : (String(sec) + "s");
}

String findModeLabel(uint8_t mode) {
  return mode == 1 ? String("BARK ONLY") : (mode == 2 ? String("BLE ONLY") : String("AUTO"));
}

void drawSettings() {
  gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  if (settingsPage == SETTINGS_HOME) {
    static const char *labels[] = {"Wi-Fi", "BLE (iPhone)", "Find My", "Màn hình & lyric", "Lưu trữ & thư viện", "Giới thiệu"};
    static const char *values[] = {"", "", "", "", "", ""};
    // Show compact status hints on the right of the six groups.
    String vals[6];
    vals[0] = WiFi.isConnected() ? "OK" : (playerApEnabled ? "AP" : "OFF");
    vals[1] = bleEnabled ? (IosCompanion::isConnected() ? "BẬT" : "CHỜ") : "TẮT";
    vals[2] = barkConfigured() ? (barkEnabled ? "BẬT" : "OFF") : "CHƯA";
    vals[3] = timeoutLabel(screenTimeout);
    vals[4] = String(trackCount) + " bài";
    vals[5] = "v" + String(firmwareVersion);
    String lbl[6];
    for (uint8_t i = 0; i < 6; ++i) lbl[i] = labels[i];
    drawMenuRows("CÀI ĐẶT", "6 NHÓM CÀI ĐẶT", lbl, vals, 6, settingsSelected,
                 "UP/DN chọn  SEL mở", "LEFT: quay lại", 58, 32);
    return;
  }
  if (settingsPage == SETTINGS_BLE) {
    String lbl[4] = {"Xóa ghép nối", "Thông báo ANCS", "Dịch vụ AMS", "Tăng tốc BLE"};
    String vals[4];
    vals[0] = ">";
    vals[1] = ancsEnabled ? "BẬT" : "TẮT";
    vals[2] = amsEnabled ? "BẬT" : "TẮT";
    vals[3] = bleBoost ? "BẬT" : "TẮT";
    String status = String("BLE: ") + (bleEnabled ? (IosCompanion::isConnected() ? (IosCompanion::isLinkReady() ? "đã kết nối" : "đang bảo mật") : "đang chờ") : "tắt") +
                   (IosCompanion::isAncsReady() ? " | ANCS OK" : "");
    drawMenuRows("BLE (iPhone)", status, lbl, vals, 4, settingsSelected,
                 "SEL: đổi / xóa ghép nối", "LEFT: quay lại", 62, 36);
    return;
  }
  if (settingsPage == SETTINGS_FIND) {
    String lbl[3] = {"Chế độ tìm iPhone", "Bark Critical Alert", "Chuông khi tìm máy"};
    String vals[3];
    vals[0] = findModeLabel(findMode);
    vals[1] = barkEnabled ? (barkConfigured() ? "BẬT" : "THIẾU KEY") : "TẮT";
    vals[2] = findBeep ? "BẬT" : "TẮT";
    String status = String("Bark: ") + (barkConfigured() ? "đã cấu hình" : "chưa có key") +
                   (WiFi.isConnected() ? " | Wi-Fi OK" : " | Wi-Fi tắt");
    drawMenuRows("FIND MY", status, lbl, vals, 3, settingsSelected,
                 "SEL: đổi  (cấu hình Bark trên Web)", "LEFT: quay lại", 62, 38);
    return;
  }
  if (settingsPage == SETTINGS_DISPLAY) {
    static const char *themes[] = {"MIDNIGHT", "LIGHT", "OCEAN"};
    String lbl[5] = {"Giao diện", "Ảnh bìa", "Hẹn giờ tắt màn", "Lyric thức", "Kiểu lyric"};
    String vals[5];
    vals[0] = themes[themeMode % 3];
    vals[1] = showAlbumArt ? "BẬT" : "TẮT";
    vals[2] = timeoutLabel(screenTimeout);
    vals[3] = lyricAwake ? "BẬT" : "TẮT";
    vals[4] = ">";
    drawMenuRows("MÀN HÌNH & LYRIC", "Độ sáng & Giữ màn hình ở Quick Shade", lbl, vals, 5, settingsSelected,
                 "SEL: đổi / mở", "LEFT: quay lại", 62, 32);
    return;
  }
  if (settingsPage == SETTINGS_STORAGE) {
    gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
    gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("LƯU TRỮ & THƯ VIỆN");
    gfx->fillRoundRect(6, 46, 158, 128, 12, uiPanel());
    gfx->setTextColor(uiMuted()); gfx->setCursor(16, 68); gfx->print("THẺ SD");
    gfx->setTextColor(uiText()); gfx->setCursor(16, 96); gfx->print(sdReady ? "Trạng thái: sẵn sàng" : "Trạng thái: chưa gắn");
    gfx->setCursor(16, 122); gfx->print("Số bài: "); gfx->print(trackCount);
    gfx->setCursor(16, 148); gfx->print("Thư viện: v"); gfx->print(libraryVersion);
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 200); gfx->print("SEL: tải lại thư viện");
    gfx->setCursor(8, 224); gfx->print("Dùng trang Web để quản lý tệp");
    gfx->setCursor(8, 296); gfx->print("LEFT: quay lại");
    return;
  }
  if (settingsPage == SETTINGS_ABOUT) {
    gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
    gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("GIỚI THIỆU");
    gfx->fillRoundRect(6, 34, 158, 228, 12, uiPanel());
    gfx->setTextColor(uiAccent()); gfx->setCursor(14, 54); gfx->print("CBI Music v"); gfx->print(firmwareVersion);
    gfx->setTextColor(uiText());
    gfx->setCursor(14, 76); gfx->print("ESP32-S3 N16R8");
    gfx->setCursor(14, 96); gfx->print("ST7789 170x320");
    gfx->setCursor(14, 116); gfx->print("PCM5102A I2S DAC");
    String ip = WiFi.isConnected() ? WiFi.localIP().toString() : (playerApEnabled ? String("192.168.4.1") : String("offline"));
    gfx->setCursor(14, 136); gfx->print(utf8FitWidth(String("IP: ") + ip, 144));
    gfx->setCursor(14, 156); gfx->print("Heap: "); gfx->print(ESP.getFreeHeap() / 1024); gfx->print("K  PSRAM: "); gfx->print(ESP.getFreePsram() / 1024); gfx->print("K");
    gfx->setTextColor(uiMuted());
    gfx->setCursor(14, 178); gfx->print("Tai nghe: "); gfx->print(headphoneDetected ? "có" : "không");
    gfx->setCursor(14, 198); gfx->print("BLE: "); gfx->print(bleEnabled ? (IosCompanion::isConnected() ? "đã kết nối" : "đang chờ") : "tắt");
    gfx->setCursor(14, 218); gfx->print("Bark: "); gfx->print(barkConfigured() ? "đã cấu hình" : "chưa có key");
    gfx->setCursor(14, 238); gfx->print("AP: "); gfx->print(playerApEnabled ? "bật" : "tắt");
    gfx->setTextColor(0x7BEF); gfx->setCursor(8, 296); gfx->print("LEFT: quay lại");
    return;
  }
  // SETTINGS_LYRICS: 16-row scrolling lyric style list.
  const String offsetText = (lyricOffsetMs > 0 ? String("+") : String("")) + String(lyricOffsetMs) + " ms";
  constexpr uint8_t lyricSettingCount = 16;
  const uint8_t visibleRows = 7;
  auto settingLabel = [](uint8_t i) -> const char * {
    static const char *labels[lyricSettingCount] = {
      "Lyrics", "Font", "Text size", "Alignment", "Text color", "Color mode", "2nd color",
      "Appear fx", "Disappear fx", "Motion", "Spacing", "Layout", "Max chars", "UPPERCASE", "Scroll", "Offset"};
    return i < lyricSettingCount ? labels[i] : "";
  };
  auto settingValue = [&](uint8_t i) -> String {
    static const char *fonts[] = {"CLASSIC", "LIGHT", "BOLD"};
    static const char *colors[] = {"WHITE", "YELLOW", "CYAN", "PINK", "GREEN", "ORANGE", "PURPLE", "RED"};
    static const char *modes[] = {"SINGLE", "RAINBOW", "ANIMATED"};
    static const char *color2s[] = {"OFF", "WHITE", "YELLOW", "CYAN", "PINK", "GREEN", "ORANGE", "PURPLE", "RED"};
    static const char *appears[] = {"FADE", "POP", "RISE", "DROP", "SLIDE"};
    static const char *disappears[] = {"FADE", "UP", "DOWN", "SHRINK"};
    static const char *motions[] = {"STILL", "WAVE", "BOUNCE", "FLOAT", "SWAY"};
    static const char *sizes[] = {"75%", "100%", "150%"};
    switch (i) {
      case 0: return lyricsEnabled ? "ON" : "OFF";
      case 1: return fonts[lyricFont % 3];
      case 2: return sizes[(lyricScale - 1) % 3];
      case 3: return lyricAlign ? "CENTER" : "LEFT";
      case 4: return colors[lyricColor % 8];
      case 5: return modes[lyricColorMode % 3];
      case 6: return color2s[lyricColor2 % 9];
      case 7: return appears[lyricAppear % 5];
      case 8: return disappears[lyricDisappear % 4];
      case 9: return motions[lyricMotion % 5];
      case 10: return String(lyricSpacing) + "%";
      case 11: return lyricLayout ? "CURRENT" : "5 LINES";
      case 12: return String(lyricMaxChars);
      case 13: return lyricUppercase ? "ON" : "OFF";
      case 14: return lyricScroll ? "ON" : "OFF";
      default: return offsetText;
    }
  };
  gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("KIỂU LYRIC");
  gfx->fillRoundRect(6, 36, 158, 216, 12, uiPanel());
  gfx->setTextColor(uiMuted()); gfx->setCursor(16, 52);
  gfx->print("LYRIC STYLE "); gfx->print(settingsSelected + 1); gfx->print("/"); gfx->print(lyricSettingCount);
  uint8_t firstLyricRow = settingsSelected >= visibleRows ? settingsSelected - (visibleRows - 1) : 0;
  if (firstLyricRow + visibleRows > lyricSettingCount) firstLyricRow = lyricSettingCount - visibleRows;
  for (uint8_t r = 0; r < visibleRows && firstLyricRow + r < lyricSettingCount; ++r) {
    uint8_t idx = firstLyricRow + r;
    int y = 60 + r * 26;
    if (idx == settingsSelected) gfx->fillRoundRect(11, y, 148, 24, 5, uiAccent());
    gfx->setTextColor(idx == settingsSelected ? WHITE : uiText()); gfx->setCursor(16, y + 17);
    const char *label = settingLabel(idx);
    gfx->print(label);
    int16_t labelEnd = 16 + textPixelWidth(label);
    String value = settingValue(idx);
    int16_t valueSpace = 156 - (labelEnd + 4);
    if (valueSpace < 8) valueSpace = 8;
    if (textPixelWidth(value) > valueSpace) value = utf8FitWidth(value, valueSpace);
    int16_t valueX = 156 - textPixelWidth(value);
    if (valueX < labelEnd + 4) valueX = labelEnd + 4;
    gfx->setTextColor(idx == settingsSelected ? WHITE : uiAccent()); gfx->setCursor(valueX, y + 17); gfx->print(value);
    if (r + 1 < visibleRows && idx + 1 < lyricSettingCount) gfx->drawFastHLine(16, y + 25, 136, uiMuted());
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 276); gfx->print("UP/DN L/R đổi giá trị");
  gfx->setCursor(8, 298); gfx->print("HOLD SEL: quay lại");
}

uint8_t drawWrappedText(const String &textIn, int16_t x, int16_t &y, int16_t maxWidth, int16_t lineHeight, uint8_t maxLines) {
  String text = textIn;
  text.replace("\r", "");
  uint8_t lines = 0;
  size_t start = 0;
  while (start <= text.length() && lines < maxLines) {
    int nl = text.indexOf('\n', start);
    String para = nl >= 0 ? text.substring(start, nl) : text.substring(start);
    start = nl >= 0 ? (size_t)nl + 1 : text.length() + 1;
    if (!para.length()) { y += lineHeight; ++lines; continue; }
    size_t total = utf8Count(para);
    size_t pos = 0;
    while (pos < total && lines < maxLines) {
      size_t remaining = total - pos;
      size_t lo = 1, hi = remaining;
      while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        if (textPixelWidth(utf8Window(para, pos, mid)) <= maxWidth) lo = mid; else hi = mid - 1;
      }
      String chunk = utf8Window(para, pos, lo);
      gfx->setCursor(x, y); gfx->print(chunk);
      y += lineHeight; ++lines; pos += lo;
    }
    if (nl < 0) break;
  }
  return lines;
}

String clockHHMMNow() {
  time_t now = time(nullptr);
  if (now <= 1700000000) return "--:--";
  struct tm ti; localtime_r(&now, &ti);
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", ti.tm_hour, ti.tm_min);
  return String(buf);
}

String bleLocked() {
  if (IosCompanion::isLinkReady()) return "BLE: đã kết nối";
  if (IosCompanion::isConnected()) return "BLE: đang bảo mật";
  return "BLE: đang chờ iPhone";
}

void drawWatchface() {
  gfx->fillScreen(uiBackground());
  gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  time_t now = time(nullptr);
  struct tm ti;
  bool hasTime = now > 1700000000 && localtime_r(&now, &ti);
  String clockText = clockHHMMNow();
  gfx->setTextSize(3); gfx->setTextColor(uiText());
  int16_t cw = textPixelWidth(clockText);
  gfx->setCursor((screenW - cw) / 2, 56); gfx->print(clockText);
  gfx->setTextSize(1);
  if (hasTime) {
    int wd = ti.tm_wday == 0 ? 7 : ti.tm_wday;
    char dateBuf[24];
    snprintf(dateBuf, sizeof(dateBuf), "T%d  %02d/%02d/%04d", wd, ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
    String dateText = dateBuf;
    gfx->setTextColor(uiAccent());
    gfx->setCursor((screenW - textPixelWidth(dateText)) / 2, 78); gfx->print(dateText);
  } else {
    String dateText = "Chưa đồng bộ giờ";
    gfx->setTextColor(uiMuted());
    gfx->setCursor((screenW - textPixelWidth(dateText)) / 2, 78); gfx->print(dateText);
  }
  String statusLine = WiFi.isConnected() ? "Wi-Fi" : "Offline";
  gfx->setTextColor(uiText());
  gfx->setCursor((screenW - textPixelWidth(statusLine)) / 2, 98); gfx->print(statusLine);
  String bleLine;
  if (!bleEnabled) bleLine = "BLE Companion: tắt";
  else if (IosCompanion::isConnected()) bleLine = bleLocked();
  else bleLine = "BLE: đang chờ iPhone";
  if (ancsEnabled) {
    uint8_t unread = IosCompanion::unreadCount();
    if (unread) bleLine += " • " + String(unread) + " mới";
  }
  bleLine = utf8FitWidth(bleLine, 160);
  gfx->setTextColor(bleEnabled && IosCompanion::isConnected() ? 0x07E0 : uiMuted());
  gfx->setCursor((screenW - textPixelWidth(bleLine)) / 2, 114); gfx->print(bleLine);

  gfx->fillRoundRect(8, 128, 154, 138, 12, uiPanel());
  gfx->drawRoundRect(8, 128, 154, 138, 12, uiMuted());
  gfx->setTextColor(isPlaying ? uiAccent() : uiMuted()); gfx->setCursor(16, 148);
  gfx->print(isPlaying ? (paused ? "TẠM DỪNG" : (IosCompanion::hasIncomingCall() ? "ĐANG GỌI ĐẾN" : "ĐANG PHÁT")) : "CHƯA PHÁT NHẠC");
  if (isPlaying) {
    String title = nowTitle; int slash = title.lastIndexOf('/'); if (slash >= 0) title = title.substring(slash + 1);
    int dot = title.lastIndexOf('.'); if (dot > 0) title = title.substring(0, dot);
    title = utf8FitWidth(title.length() ? title : String("Không rõ"), 138);
    gfx->setTextColor(uiText()); gfx->setCursor(14, 174); gfx->print(title);
    String artist = utf8FitWidth(nowArtist.length() ? nowArtist : String(ytMusicMode ? "YouTube Music" : (radioMode ? "Radio" : "Thư viện SD")), 138);
    gfx->setTextColor(uiMuted()); gfx->setCursor(14, 194); gfx->print(artist);
    gfx->setTextColor(uiAccent());
    if (showLyrics && lyricCount && lyricIndex < lyricCount) {
      String lyr = lyricDisplayText(lyrics[lyricIndex].text);
      if (!lyr.length()) lyr = "(nhạc không lời)";
      gfx->setCursor(14, 222); gfx->print(utf8FitWidth(lyr, 142));
    } else {
      String src = ytMusicMode ? "YouTube Music" : (radioMode ? "Radio" : "Thẻ SD");
      gfx->setCursor(14, 222); gfx->print(utf8FitWidth(src, 142));
    }
    drawPlaybackProgressBar(14, 242, 142, 4, uiAccent(), 0x4208);
    gfx->setTextColor(uiMuted()); gfx->setCursor(14, 260); gfx->print("RIGHT: mở Đang phát");
  } else {
    gfx->setTextColor(uiText()); gfx->setCursor(16, 180); gfx->print(utf8FitWidth("Chọn ứng dụng để phát nhạc", 138));
    gfx->setTextColor(uiMuted()); gfx->setCursor(16, 204); gfx->print("MUSIC • RADIO • YTMUSIC");
    gfx->setCursor(16, 224); gfx->print("Nhấn SELECT để mở Home");
    gfx->setCursor(16, 248); gfx->print("UP: Quick Shade");
  }
  gfx->setTextColor(uiMuted());
  gfx->setCursor(8, 284); gfx->print("UP:Shade  DOWN:Notif");
  gfx->setCursor(8, 304); gfx->print("SEL:Apps RIGHT:Player");
}

void drawQuickShade() {
  gfx->fillScreen(uiBackground()); gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("QUICK SHADE");
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 40); gfx->print("Điều khiển nhanh");
  static const char *labels[] = {"Độ sáng", "Tắt tiếng", "Giữ màn hình", "BLE Companion", "Tìm iPhone"};
  String values[5];
  values[0] = String(screenBrightness) + "%";
  values[1] = audio.getVolume() == 0 ? "BẬT" : "TẮT";
  values[2] = caffeine ? "BẬT" : "TẮT";
  values[3] = bleEnabled ? (IosCompanion::isConnected() ? "BẬT • kết nối" : "BẬT • chờ") : "TẮT";
  values[4] = findMode == 1 ? "BARK" : (findMode == 2 ? "BLE" : (barkEnabled && barkConfigured() ? "AUTO/BARK" : "AUTO/BLE"));
  for (uint8_t i = 0; i < 5; ++i) {
    int y = 52 + i * 39;
    bool sel = i == quickShadeSelected;
    gfx->fillRoundRect(8, y, 154, 35, 8, sel ? uiAccent() : uiPanel());
    gfx->setTextColor(sel ? WHITE : uiText()); gfx->setCursor(14, y + 22);
    gfx->print(utf8FitWidth(labels[i], 88));
    String val = utf8FitWidth(values[i], 62);
    gfx->setTextColor(sel ? WHITE : uiAccent()); gfx->setCursor(156 - textPixelWidth(val), y + 22); gfx->print(val);
  }
  gfx->setTextColor(uiMuted());
  gfx->setCursor(8, 270); gfx->print("UP/DN chọn  SEL đổi/chạy");
  gfx->setCursor(8, 296); gfx->print("LEFT: quay lại");
}

String notificationTimeText(const IosCompanion::Notification &note) {
  time_t ts = note.date > 1700000000 ? (time_t)note.date : (time_t)0;
  if (ts) {
    struct tm ti;
    if (localtime_r(&ts, &ti)) {
      char buf[8]; snprintf(buf, sizeof(buf), "%02d:%02d", ti.tm_hour, ti.tm_min);
      return String(buf);
    }
  }
  return "";
}

void drawNotifications() {
  gfx->fillScreen(uiBackground()); gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("THÔNG BÁO");
  uint8_t count = IosCompanion::notificationCount();
  if (count && notificationsSelected >= count) notificationsSelected = count - 1;
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 40);
  gfx->print(String(count) + " thông báo  •  " + String(IosCompanion::unreadCount()) + " chưa đọc");
  if (!count) {
    gfx->fillRoundRect(8, 62, 154, 150, 12, uiPanel());
    gfx->setTextColor(uiText()); gfx->setCursor(18, 98); gfx->print("Chưa có thông báo");
    gfx->setTextColor(uiMuted());
    gfx->setCursor(18, 130); gfx->print("Bật BLE + ANCS rồi chia sẻ");
    gfx->setCursor(18, 150); gfx->print("thông báo trên iPhone.");
    gfx->setCursor(18, 178); gfx->print("Cuộc gọi đến sẽ có nút");
    gfx->setCursor(18, 196); gfx->print("Nghe / Từ chối.");
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 296); gfx->print("LEFT: quay lại");
    return;
  }
  if (notificationDetail) {
    IosCompanion::Notification note;
    if (!IosCompanion::getNotification(notificationsSelected, note)) { notificationDetail = false; dirty = true; return; }
    String app = note.app.length() ? note.app : String("iPhone");
    String cat = IosCompanion::categoryLabel(note.category);
    String timeText = notificationTimeText(note);
    gfx->fillRoundRect(6, 48, 158, 244, 10, uiPanel());
    gfx->setTextColor(uiAccent()); gfx->setCursor(14, 68); gfx->print(utf8FitWidth(app, 92));
    if (timeText.length()) { gfx->setTextColor(uiMuted()); gfx->setCursor(156 - textPixelWidth(timeText), 68); gfx->print(timeText); }
    gfx->setTextColor(uiMuted()); gfx->setCursor(14, 86); gfx->print(utf8FitWidth(cat, 140));
    gfx->drawFastHLine(14, 94, 142, uiMuted());
    int16_t y = 116;
    gfx->setTextColor(uiText());
    if (note.title.length()) {
      y = 116;
      drawWrappedText(note.title, 14, y, 142, 17, 3);
      y += 6;
    }
    gfx->setTextColor(uiMuted());
    String body = note.message.length() ? note.message : String("(không có nội dung)");
    drawWrappedText(body, 14, y, 142, 16, 6);
    if (note.activeCall) {
      gfx->setTextColor(0x07E0); gfx->setCursor(14, 262); gfx->print("LEFT: Từ chối  RIGHT: Nghe");
    }
    gfx->setTextColor(uiMuted());
    gfx->setCursor(8, 290); gfx->print("SEL: thu gọn");
    gfx->setCursor(8, 310); gfx->print("LEFT: quay lại");
    return;
  }
  // Compact list: show 5 rows around selection.
  const uint8_t visible = 5;
  uint8_t first = notificationsSelected >= visible ? notificationsSelected - (visible - 1) : 0;
  if (first + visible > count) first = count > visible ? count - visible : 0;
  for (uint8_t r = 0; r < visible && first + r < count; ++r) {
    uint8_t idx = first + r;
    IosCompanion::Notification note;
    if (!IosCompanion::getNotification(idx, note)) continue;
    int y = 50 + r * 46;
    bool sel = idx == notificationsSelected;
    gfx->fillRoundRect(6, y, 158, 42, 8, sel ? uiAccent() : uiPanel());
    String app = note.app.length() ? note.app : String("iPhone");
    if (note.unread) gfx->fillCircle(15, y + 11, 3, sel ? WHITE : 0xF800);
    gfx->setTextColor(sel ? WHITE : uiAccent()); gfx->setCursor(23, y + 15);
    gfx->print(utf8FitWidth(app + " • " + IosCompanion::categoryLabel(note.category), 126));
    gfx->setTextColor(sel ? WHITE : uiText()); gfx->setCursor(12, y + 29);
    String title = note.title.length() ? note.title : (note.message.length() ? note.message : String("(thông báo)"));
    gfx->print(utf8FitWidth(title, 144));
    gfx->setTextColor(sel ? WHITE : uiMuted()); gfx->setCursor(12, y + 40);
    if (note.title.length() && note.message.length()) gfx->print(utf8FitWidth(note.message, 144));
    else gfx->print(" ");
  }
  gfx->setTextColor(uiMuted());
  gfx->setCursor(8, 288); gfx->print("UP/DN chọn  SEL chi tiết");
  gfx->setCursor(8, 308); gfx->print("LEFT: quay lại");
}

void drawKeyboard() {
  gfx->fillScreen(BLACK); gfx->setTextSize(1); gfx->setTextColor(0x07FF);
  // Leave the top status bar clear: keep the title below drawStatusBar().
  gfx->setCursor(6, 24); gfx->print("WI-FI SETUP");
  gfx->setTextColor(0x7BEF);
  gfx->setCursor(6, 42); gfx->print("SSID:");
  gfx->setCursor(6, 58); gfx->print("PASS:");
  gfx->setTextColor(keyboardField == 0 ? WHITE : 0x7BEF);
  gfx->setCursor(50, 42);
  String shownSsid = keyboardField == 0 ? keyboardText : wifiSsid;
  size_t ssidChars = utf8Count(shownSsid);
  gfx->print(utf8Window(shownSsid, ssidChars > 13 ? ssidChars - 13 : 0, 13));
  if (keyboardField == 0) gfx->print("_");
  gfx->setTextColor(keyboardField == 1 ? WHITE : 0x7BEF);
  gfx->setCursor(50, 58);
  if (keyboardField == 1) {
    size_t passChars = utf8Count(keyboardText);
    String tail = utf8Window(keyboardText, passChars > 13 ? passChars - 13 : 0, 13);
    // Show the actual tail while typing; it may reveal characters briefly but
    // makes long Wi-Fi passwords possible to edit on the tiny screen.
    gfx->print(tail);
    gfx->print("_");
  } else {
    size_t chars = utf8Count(wifiPassword);
    if (chars > 13) chars = 13;
    for (size_t i = 0; i < chars; ++i) gfx->print('*');
  }
  for (int r = 0; r < 7; ++r) {
    int y = 82 + r * 24;
    if (r == 6) {
      const char *tokens[] = {"DEL", "SPACE", "NEXT", "GO"};
      uint8_t selectedToken = 0;
      for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (keyCol == keyboardCmdStarts[t]) selectedToken = t;
      int x = 6;
      for (uint8_t t = 0; t < 4; ++t) {
        bool active = r == keyRow && t == selectedToken;
        if (active) {
          // Explicit background fill: U8g2 fonts on Arduino_GFX may ignore the
          // background colour passed to setTextColor(), risking black-on-black.
          gfx->fillRect(x - 1, y - 13, strlen(tokens[t]) * 8 + 2, 16, 0xFFE0);
          gfx->setTextColor(BLACK);
        } else gfx->setTextColor(r == keyRow ? 0xFFE0 : 0x7BEF, BLACK);
        gfx->setCursor(x, y); gfx->print(tokens[t]);
        x += strlen(tokens[t]) * 8 + 8;
      }
      gfx->setTextColor(0xFFE0, BLACK);
    } else {
      gfx->setCursor(6, y);
      gfx->setTextColor(r == keyRow ? 0xFFE0 : 0x7BEF);
      String row = keyboardRows[r];
      if (r == keyRow) {
        row = row.substring(0, keyCol) + "[" + row.substring(keyCol, keyCol + 1) + "]" + row.substring(keyCol + 1);
      }
      gfx->print(row);
    }
  }
  gfx->setTextColor(WHITE); gfx->setCursor(6, 262); gfx->print(keyboardField ? "Editing password" : "Editing SSID");
  gfx->setCursor(6, 286); gfx->print("Arrows move SEL type");
}

void keyboardKey() {
  String row = keyboardRows[keyRow];
  const size_t textLimit = keyboardField == 0 ? 32 : 63; // SSID 32 bytes, WPA2 passphrase 63 chars
  if (keyRow == 6) {
    uint8_t token = 0;
    for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (keyCol == keyboardCmdStarts[t]) token = t;
    if (token == 0) {
      if (keyboardText.length()) {
        // Remove one whole UTF-8 character (typing is ASCII, loaded values may not be).
        size_t cut = keyboardText.length() - 1;
        while (cut > 0 && ((uint8_t)keyboardText[cut] & 0xC0) == 0x80) --cut;
        keyboardText.remove(cut);
      }
    } else if (token == 1) {
      if (keyboardText.length() < textLimit) keyboardText += ' ';
    } else if (token == 2) {
      if (keyboardField == 0) {
        wifiSsid = keyboardText;
        if (wifiSsid.length() > 32) wifiSsid = utf8TruncateBytes(wifiSsid, 32);
        keyboardText = utf8TruncateBytes(wifiPassword, 63);
        keyboardField = 1;
      } else {
        wifiPassword = utf8TruncateBytes(keyboardText, 63);
        keyboardText = wifiSsid;
        keyboardField = 0;
      }
    } else {
      if (keyboardField) wifiPassword = utf8TruncateBytes(keyboardText, 63);
      else { wifiSsid = keyboardText; if (wifiSsid.length() > 32) wifiSsid = utf8TruncateBytes(wifiSsid, 32); }
      if (wifiSsid.length()) saveWifiAndConnect();
      else showUiNotice("SSID required");
    }
    return;
  }
  if (keyCol >= row.length()) keyCol = row.length() - 1;
  if (keyboardText.length() < textLimit) keyboardText += row[keyCol];
}

String urlEncode(const String &value) {
  String out; const char hex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < value.length(); ++i) {
    uint8_t c = value[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += char(c);
    else if (c == ' ') out += '+';
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}
String urlEncodePathSegment(const String &value) {
  String out; const char hex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < value.length(); ++i) {
    uint8_t c = value[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') out += char(c);
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}
String urlEncodePathKeepSlashes(const String &path) {
  String out;
  int start = 0;
  while (start <= (int)path.length()) {
    int slash = path.indexOf('/', start);
    if (slash < 0) slash = path.length();
    if (slash > start) out += urlEncodePathSegment(path.substring(start, slash));
    if (slash < (int)path.length()) out += '/';
    start = slash + 1;
  }
  return out;
}
String htmlEscape(String value) {
  value.replace("&", "&amp;"); value.replace("<", "&lt;"); value.replace(">", "&gt;");
  value.replace("\"", "&quot;"); value.replace("'", "&#39;"); return value;
}
String simpleResultPage(const String &heading, const String &message) {
  return htmlPageStart() + "<h2>" + htmlEscape(heading) + "</h2><p>" + htmlEscape(message) +
         "</p><a href='/'>Back</a></body></html>";
}
// Validate one UTF-8 character starting at byte index i. Invalid/isolated
// continuation bytes count as one byte so all helpers agree on offsets.
size_t utf8CharBytes(const String &value, size_t i) {
  if (i >= value.length()) return 0;
  uint8_t c = (uint8_t)value[i];
  size_t remaining = value.length() - i;
  if (c < 0x80) return 1;
  size_t need = 0;
  if (c >= 0xC2 && c <= 0xDF) need = 2;
  else if (c >= 0xE0 && c <= 0xEF) need = 3;
  else if (c >= 0xF0 && c <= 0xF4) need = 4;
  else return 1;
  if (remaining < need) return 1;
  for (size_t k = 1; k < need; ++k) {
    if (((uint8_t)value[i + k] & 0xC0) != 0x80) return 1;
  }
  if (need == 3) {
    if (c == 0xE0 && (uint8_t)value[i + 1] < 0xA0) return 1;
    if (c == 0xED && (uint8_t)value[i + 1] >= 0xA0) return 1;
  } else if (need == 4) {
    if (c == 0xF0 && (uint8_t)value[i + 1] < 0x90) return 1;
    if (c == 0xF4 && (uint8_t)value[i + 1] >= 0x90) return 1;
  }
  return need;
}
String utf8Prefix(const String &value, size_t codepoints) {
  size_t i = 0, count = 0;
  while (i < value.length() && count < codepoints) {
    size_t bytes = utf8CharBytes(value, i);
    if (!bytes) break;
    i += bytes; ++count;
  }
  return value.substring(0, i);
}
size_t utf8Count(const String &value) {
  size_t count = 0;
  for (size_t i = 0; i < value.length(); ++count) {
    size_t bytes = utf8CharBytes(value, i);
    if (!bytes) break;
    i += bytes;
  }
  return count;
}
String utf8Window(const String &value, size_t offset, size_t count) {
  if (!count) return "";
  size_t total = utf8Count(value);
  if (!total) return "";
  offset %= total;
  size_t i = 0, cp = 0, begin = 0, end = value.length();
  while (i < value.length()) {
    if (cp == offset) begin = i;
    if (cp == offset + count) { end = i; break; }
    size_t step = utf8CharBytes(value, i);
    if (!step) break;
    i += step; ++cp;
  }
  return value.substring(begin, end);
}
String utf8TruncateBytes(const String &value, size_t maxBytes) {
  if (value.length() <= maxBytes) return value;
  size_t i = 0;
  while (i < value.length()) {
    size_t step = utf8CharBytes(value, i);
    if (!step || i + step > maxBytes) break;
    i += step;
  }
  return value.substring(0, i);
}
bool argEnabled(const String &value) {
  if (!value.length()) return true; // legacy "?lyrics" style presence flag
  return !(value == "0" || value.equalsIgnoreCase("false") || value.equalsIgnoreCase("off"));
}
int16_t textPixelWidth(const String &text) {
  if (!text.length()) return 0;
  int16_t x1 = 0, y1 = 0; uint16_t w = 0, h = 0;
  gfx->getTextBounds(text.c_str(), 0, 0, &x1, &y1, &w, &h);
  return (int16_t)w;
}
size_t utf8FitCount(const String &value, int16_t maxWidth) {
  size_t total = utf8Count(value);
  if (maxWidth <= 0 || !total) return 0;
  if (textPixelWidth(value) <= maxWidth) return total;
  size_t lo = 0, hi = total;
  while (lo < hi) {
    size_t mid = (lo + hi + 1) / 2;
    if (textPixelWidth(utf8Prefix(value, mid)) <= maxWidth) lo = mid; else hi = mid - 1;
  }
  return lo;
}
String utf8FitWidth(const String &value, int16_t maxWidth) {
  if (maxWidth <= 0 || !value.length()) return "";
  return utf8Prefix(value, utf8FitCount(value, maxWidth));
}
// Pixel-width marquee: measures the actual visible window (not just a prefix)
// so variable-width glyphs and Vietnamese diacritics cannot overflow the edge.
String marqueeWindowPixels(const String &text, size_t phase, int16_t maxWidth) {
  if (maxWidth <= 0 || !text.length()) return "";
  if (textPixelWidth(text) <= maxWidth) return text;
  size_t total = utf8Count(text);
  if (!total) return "";
  int16_t spaceWidth = textPixelWidth(" ");
  if (spaceWidth <= 0) spaceWidth = 8;
  size_t gapChars = size_t(maxWidth / spaceWidth) + 2;
  String gap;
  gap.reserve(gapChars);
  for (size_t i = 0; i < gapChars; ++i) gap += ' ';
  String padded = text + gap + text;
  size_t cycle = total + gapChars;
  size_t start = phase % cycle;
  size_t maxAvail = utf8Count(padded);
  if (start >= maxAvail) start = 0;
  maxAvail -= start;
  size_t lo = 1, hi = maxAvail;
  while (lo < hi) {
    size_t mid = (lo + hi + 1) / 2;
    if (textPixelWidth(utf8Window(padded, start, mid)) <= maxWidth) lo = mid; else hi = mid - 1;
  }
  return utf8Window(padded, start, lo);
}

constexpr int httpErrGeneric = -1;
constexpr int httpErrTooLarge = -2;
constexpr int httpErrTimeout = -3;
constexpr int httpErrWrite = -4;
constexpr int httpErrRedirect = -5;
constexpr int httpErrBlocked = -6;
constexpr int httpErrCanceled = -7;

using HttpWriteFn = bool (*)(void *ctx, const uint8_t *data, size_t len);
struct HttpGetMeta {
  String contentType;
  int contentLength = -1;
  bool chunked = false;
  bool icy = false;
};
using HttpPrecheckFn = bool (*)(void *ctx, const HttpGetMeta &meta);
std::atomic<bool> httpCancelRequested{false};

struct HttpStringSink {
  String *out = nullptr;
  bool write(const uint8_t *data, size_t len) {
    if (!out) return false;
    size_t before = out->length();
    out->concat(reinterpret_cast<const char *>(data), len);
    return out->length() - before == len;
  }
};
bool httpStringWrite(void *ctx, const uint8_t *data, size_t len) {
  return static_cast<HttpStringSink *>(ctx)->write(data, len);
}

// Resolve an absolute, root-relative or path-relative redirect Location.
String resolveRedirectUrl(const String &base, const String &location) {
  String loc = location; loc.trim();
  if (!loc.length()) return "";
  if (loc.startsWith("http://") || loc.startsWith("https://")) return loc;
  int protoEnd = base.indexOf("://");
  if (protoEnd < 0) return "";
  String scheme = base.substring(0, protoEnd);
  if (loc.startsWith("//")) return scheme + ":" + loc;
  int hostStart = protoEnd + 3;
  int hostEnd = base.indexOf('/', hostStart);
  String origin = hostEnd < 0 ? base : base.substring(0, hostEnd);
  String combined;
  if (loc.startsWith("/")) {
    combined = origin + loc;
  } else if (loc.startsWith("?")) {
    // Query-only Location: keep the current path, replace only the query.
    String baseNoQuery = base;
    int q = baseNoQuery.indexOf('?'); if (q >= 0) baseNoQuery = baseNoQuery.substring(0, q);
    int hash = baseNoQuery.indexOf('#'); if (hash >= 0) baseNoQuery = baseNoQuery.substring(0, hash);
    combined = baseNoQuery + loc;
  } else {
    String baseNoQuery = base;
    int q = baseNoQuery.indexOf('?'); if (q >= 0) baseNoQuery = baseNoQuery.substring(0, q);
    int hash = baseNoQuery.indexOf('#'); if (hash >= 0) baseNoQuery = baseNoQuery.substring(0, hash);
    int slash = baseNoQuery.lastIndexOf('/');
    String dir = slash >= hostStart ? baseNoQuery.substring(0, slash + 1) : origin + "/";
    combined = dir + loc;
  }
  String outQuery;
  int q = combined.indexOf('?');
  if (q >= 0) { outQuery = combined.substring(q); combined = combined.substring(0, q); }
  int hs = combined.indexOf("://");
  if (hs < 0) return combined + outQuery;
  hs += 3;
  int pathStart = combined.indexOf('/', hs);
  if (pathStart < 0) return combined + outQuery;
  String prefix = combined.substring(0, pathStart);
  String path = combined.substring(pathStart);
  String result;
  int i = 0;
  while (i < path.length()) {
    if (path[i] != '/') { result += path[i++]; continue; }
    int segStart = i + 1;
    int segEnd = path.indexOf('/', segStart);
    if (segEnd < 0) segEnd = path.length();
    String seg = path.substring(segStart, segEnd);
    if (seg == ".") {
      i = segEnd;
      if (i == path.length()) result += '/';
    } else if (seg == "..") {
      int cut = result.lastIndexOf('/');
      if (cut >= 0) result = result.substring(0, cut);
      i = segEnd;
      if (i == path.length() && !result.endsWith("/")) result += '/';
    } else {
      result += '/';
      result += seg;
      i = segEnd;
    }
  }
  if (!result.startsWith("/")) result = "/" + result;
  return prefix + result + outQuery;
}

bool httpReadByte(NetworkClient *stream, uint8_t &out, uint32_t startedAt,
                  uint32_t ioTimeoutMs, uint32_t totalTimeoutMs, uint32_t &lastData) {
  for (;;) {
    if (httpCancelRequested.load()) return false;
    if (millis() - startedAt > totalTimeoutMs) return false;
    int avail = stream->available();
    if (avail > 0) {
      int c = stream->read();
      if (c < 0) return false;
      out = (uint8_t)c;
      lastData = millis();
      return true;
    }
    if (!stream->connected()) return false;
    if (millis() - lastData > ioTimeoutMs) return false;
    delay(1);
  }
}

bool httpReadSome(NetworkClient *stream, uint8_t *dst, size_t want, size_t &got,
                  uint32_t startedAt, uint32_t ioTimeoutMs, uint32_t totalTimeoutMs,
                  uint32_t &lastData) {
  got = 0;
  while (got < want) {
    if (httpCancelRequested.load()) return false;
    if (millis() - startedAt > totalTimeoutMs) return false;
    size_t avail = stream->available();
    if (avail) {
      size_t chunk = avail > want - got ? want - got : avail;
      int n = stream->readBytes(dst + got, chunk);
      if (n <= 0) return false;
      got += (size_t)n;
      lastData = millis();
      continue;
    }
    if (!stream->connected()) return false;
    if (millis() - lastData > ioTimeoutMs) return false;
    delay(1);
  }
  return true;
}

int httpReadBody(NetworkClient *stream, int contentLength, bool chunked, uint32_t maxBytes,
                 uint32_t startedAt, uint32_t ioTimeoutMs, uint32_t totalTimeoutMs,
                 HttpWriteFn sink, void *ctx, uint32_t &totalOut) {
  totalOut = 0;
  if (!stream) return httpErrGeneric;
  if (!chunked && contentLength > 0 && (uint32_t)contentLength > maxBytes) return httpErrTooLarge;
  struct HttpReadBuf { uint8_t *p; HttpReadBuf() : p((uint8_t *)malloc(4096)) {} ~HttpReadBuf() { if (p) free(p); } };
  HttpReadBuf readBuf; uint8_t *buf = readBuf.p;
  if (!buf) return httpErrGeneric;
  uint32_t lastData = millis();
  if (chunked) {
    for (;;) {
      String line;
      for (;;) {
        uint8_t b = 0;
        if (!httpReadByte(stream, b, startedAt, ioTimeoutMs, totalTimeoutMs, lastData))
          return httpCancelRequested.load() ? httpErrCanceled : httpErrTimeout;
        if (b == '\n') break;
        if (b != '\r' && line.length() < 64) line += char(b);
      }
      line.trim();
      int semi = line.indexOf(';');
      if (semi >= 0) line = line.substring(0, semi);
      line.trim();
      if (!line.length()) return httpErrGeneric;
      for (size_t i = 0; i < line.length(); ++i) {
        if (!isxdigit((unsigned char)line[i])) return httpErrGeneric;
      }
      char *endPtr = nullptr;
      unsigned long chunkLen = strtoul(line.c_str(), &endPtr, 16);
      if (endPtr == line.c_str() || *endPtr != '\0') return httpErrGeneric;
      if (chunkLen == 0) return 0;
      if ((uint32_t)chunkLen > maxBytes || totalOut > maxBytes - (uint32_t)chunkLen) return httpErrTooLarge;
      uint32_t left = (uint32_t)chunkLen;
      while (left > 0) {
        size_t want = left > 4096 ? 4096 : left;
        size_t got = 0;
        if (!httpReadSome(stream, buf, want, got, startedAt, ioTimeoutMs, totalTimeoutMs, lastData))
          return httpCancelRequested.load() ? httpErrCanceled : httpErrTimeout;
        if (!sink || !sink(ctx, buf, got)) return httpErrWrite;
        totalOut += (uint32_t)got;
        left -= (uint32_t)got;
      }
      uint8_t cr = 0, lf = 0;
      if (!httpReadByte(stream, cr, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) return httpErrTimeout;
      if (!httpReadByte(stream, lf, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) return httpErrTimeout;
      if (cr != '\r' || lf != '\n') return httpErrGeneric;
      if (millis() - startedAt > totalTimeoutMs) return httpErrTimeout;
    }
  }
  if (contentLength > 0) {
    uint32_t remaining = (uint32_t)contentLength;
    while (remaining > 0) {
      size_t want = remaining > 4096 ? 4096 : remaining;
      size_t got = 0;
      if (!httpReadSome(stream, buf, want, got, startedAt, ioTimeoutMs, totalTimeoutMs, lastData))
        return httpErrTimeout;
      if (totalOut + (uint32_t)got > maxBytes) return httpErrTooLarge;
      if (!sink || !sink(ctx, buf, got)) return httpErrWrite;
      totalOut += (uint32_t)got;
      remaining -= (uint32_t)got;
    }
    return 0;
  }
  if (contentLength == 0) return 0;
  // Close-delimited body (no Content-Length, not chunked).
  for (;;) {
    if (httpCancelRequested.load()) return httpErrCanceled;
    if (millis() - startedAt > totalTimeoutMs) return httpErrTimeout;
    size_t avail = stream->available();
    if (avail) {
      size_t want = avail > 4096 ? 4096 : avail;
      int n = stream->readBytes(buf, want);
      if (n <= 0) return httpErrGeneric;
      if (totalOut + (uint32_t)n > maxBytes) return httpErrTooLarge;
      if (!sink || !sink(ctx, buf, (size_t)n)) return httpErrWrite;
      totalOut += (uint32_t)n;
      lastData = millis();
      continue;
    }
    if (!stream->connected()) return 0;
    if (millis() - lastData > ioTimeoutMs) return httpErrTimeout;
    delay(1);
  }
}

// Shared GET helper: manual redirects across http:// and https://, chunked decoding,
// bounded bytes/time and a sink callback (String or SD file).
int httpGet(const String &url, HttpWriteFn sink, void *ctx, uint32_t maxBytes,
            uint32_t connectTimeoutMs, uint32_t ioTimeoutMs, uint32_t totalTimeoutMs,
            String *redirectOut = nullptr, HttpGetMeta *metaOut = nullptr,
            HttpPrecheckFn precheck = nullptr, void *precheckCtx = nullptr) {
  String current = url;
  uint32_t startedAt = millis();
  for (uint8_t hop = 0; hop <= 5; ++hop) {
    bool isHttps = current.startsWith("https://");
    if (!isHttps && !current.startsWith("http://")) return httpErrGeneric;
    WiFiClient plainClient;
    WiFiClientSecure secureClient;
    HTTPClient http;
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setConnectTimeout(connectTimeoutMs);
    http.setTimeout(ioTimeoutMs);
    bool begun;
    if (isHttps) {
      secureClient.setInsecure();
      begun = http.begin(secureClient, current);
    } else {
      begun = http.begin(plainClient, current);
    }
    if (!begun) return httpErrGeneric;
    const char *collected[] = {"Location", "Transfer-Encoding", "Content-Type", "icy-name", "icy-br", "icy-metaint"};
    http.collectHeaders(collected, 6);
    http.addHeader("User-Agent", String("CBI-MusicPlayer/") + firmwareVersion);
    int code = http.GET();
    if (code <= 0) { http.end(); return httpErrGeneric; }
    if (code >= 300 && code < 400 && code != 304) {
      String loc = http.header("Location");
      if (!loc.length()) loc = http.getLocation();
      loc.trim();
      http.end();
      if (!loc.length()) return code;
      String next = resolveRedirectUrl(current, loc);
      if (!next.length()) return httpErrRedirect;
      if (redirectOut) { *redirectOut = next; return code; }
      if (hop >= 5) return httpErrRedirect;
      current = next;
      continue;
    }
    if (redirectOut) { http.end(); return code; }
    if (code != HTTP_CODE_OK) { http.end(); return code; }
    if (millis() - startedAt > totalTimeoutMs) { http.end(); return httpErrTimeout; }
    String transferEncoding = http.header("Transfer-Encoding");
    transferEncoding.toLowerCase();
    bool chunked = transferEncoding.indexOf("chunked") >= 0;
    int contentLength = http.getSize();
    if (chunked) contentLength = -1;
    HttpGetMeta meta;
    meta.contentType = http.header("Content-Type");
    meta.contentLength = contentLength;
    meta.chunked = chunked;
    String icyHeader = http.header("icy-name"); icyHeader += http.header("icy-br"); icyHeader += http.header("icy-metaint");
    String ctLower = meta.contentType; ctLower.toLowerCase();
    meta.icy = icyHeader.length() > 0 || ctLower.indexOf("icy") >= 0;
    if (metaOut) *metaOut = meta;
    if (precheck && !precheck(precheckCtx, meta)) { http.end(); return httpErrBlocked; }
    NetworkClient *stream = http.getStreamPtr();
    uint32_t total = 0;
    int result = httpReadBody(stream, contentLength, chunked, maxBytes, startedAt,
                              ioTimeoutMs, totalTimeoutMs, sink, ctx, total);
    http.end();
    if (result != 0) return result;
    return code;
  }
  return httpErrRedirect;
}

String secureGet(const String &url, uint32_t maxBytes = 65536) {
  if (!WiFi.isConnected() || !url.length()) return "";
  String body;
  body.reserve(maxBytes < 8192 ? maxBytes : 8192);
  HttpStringSink sink; sink.out = &body;
  int code = httpGet(url, httpStringWrite, &sink, maxBytes, 5000, 8000, 20000);
  if (code != HTTP_CODE_OK) return "";
  return body;
}

String ytmNormalizeUrl(String u) {
  u.trim();
  while (u.length() && u.endsWith("/")) u.remove(u.length() - 1);
  if (!(u.startsWith("http://") || u.startsWith("https://")) || u.length() < 9 || u.length() > 180) return "";
  return u;
}

bool ytmLooksIpv4Host(const String &host) {
  int dots = 0, digits = 0, part = 0;
  for (size_t i = 0; i < host.length(); ++i) {
    char c = host[i];
    if (c >= '0' && c <= '9') {
      part = part * 10 + (c - '0');
      if (++digits > 3 || part > 255) return false;
    } else if (c == '.') {
      if (!digits || dots >= 3) return false;
      ++dots; digits = 0; part = 0;
    } else return false;
  }
  return dots == 3 && digits > 0;
}

// Accepts a bare IP/host, IP:port, or full Cloudflare/LAN URL. Adds http://
// (and :8765 for LAN/local hosts) or https:// for public domain links.
String ytmNormalizeServerInput(String v) {
  v.trim();
  if (!v.length()) return "";
  String lowerIn = v; lowerIn.toLowerCase();
  bool hasScheme = lowerIn.startsWith("http://") || lowerIn.startsWith("https://");
  if (!hasScheme) {
    int slash = v.indexOf('/');
    int colon = v.indexOf(':');
    int end = v.length();
    if (slash >= 0 && slash < end) end = slash;
    if (colon >= 0 && colon < end) end = colon;
    String host = v.substring(0, end);
    if (!host.length()) return "";
    String hostLower = host; hostLower.toLowerCase();
    bool localHost = ytmLooksIpv4Host(host) || hostLower == "localhost" ||
                     hostLower.endsWith(".local") || hostLower.indexOf('.') < 0;
    v = String(localHost ? "http://" : "https://") + v;
  } else {
    int pe = v.indexOf("://");
    String schemeLower = v.substring(0, pe); schemeLower.toLowerCase();
    v = schemeLower + "://" + v.substring(pe + 3);
  }
  int protoEnd = v.indexOf("://");
  if (protoEnd < 0) return "";
  String scheme = v.substring(0, protoEnd); scheme.toLowerCase();
  if (scheme != "http" && scheme != "https") return "";
  String rest = v.substring(protoEnd + 3);
  if (!rest.length()) return "";
  int slash = rest.indexOf('/');
  String authority = slash >= 0 ? rest.substring(0, slash) : rest;
  String tail = slash >= 0 ? rest.substring(slash) : String("");
  if (!authority.length()) return "";
  int colon = authority.lastIndexOf(':');
  bool hasPort = false;
  String hostOnly = authority;
  if (colon >= 0) {
    String portStr = authority.substring(colon + 1);
    if (!portStr.length()) return "";
    for (size_t i = 0; i < portStr.length(); ++i) if (!isdigit((unsigned char)portStr[i])) return "";
    long port = portStr.toInt();
    if (port < 1 || port > 65535) return "";
    hasPort = true;
    hostOnly = authority.substring(0, colon);
  }
  if (!hostOnly.length()) return "";
  String hostLower = hostOnly; hostLower.toLowerCase();
  bool localHost = ytmLooksIpv4Host(hostOnly) || hostLower == "localhost" ||
                   hostLower.endsWith(".local") || hostLower.indexOf('.') < 0;
  if (scheme == "http" && hostLower.endsWith("trycloudflare.com")) scheme = "https";
  if (scheme == "http" && !hasPort && localHost) authority = hostOnly + ":8765";
  String out = scheme + "://" + authority + tail;
  while (out.endsWith("/") && out.length() > scheme.length() + 3) out.remove(out.length() - 1);
  if (out.length() > 180) return "";
  return ytmNormalizeUrl(out);
}

String ytmHttpGetString(const String &url, uint32_t maxBytes, uint32_t connectMs,
                        uint32_t ioMs, uint32_t totalMs, int &codeOut) {
  codeOut = 0;
  if (!WiFi.isConnected() || !url.length()) return "";
  String body;
  body.reserve(maxBytes < 8192 ? maxBytes : 8192);
  HttpStringSink sink; sink.out = &body;
  codeOut = httpGet(url, httpStringWrite, &sink, maxBytes, connectMs, ioMs, totalMs);
  if (codeOut != HTTP_CODE_OK) return "";
  return body;
}

void requestYtmCover(const String &urlIn) {
  String url = ytmNormalizeUrl(urlIn);
  ++ytmCoverTokenSeq;
  ytmCoverLatestToken.store(ytmCoverTokenSeq);
  ytmCoverJpeg = "";
  currentCoverUrl = url;
  if (ytmCoverRequestQueue) {
    YtmCoverRequest *stale = nullptr;
    while (xQueueReceive(ytmCoverRequestQueue, &stale, 0) == pdTRUE) delete stale;
  }
  if (ytmCoverResultQueue) {
    YtmCoverResult *stale = nullptr;
    while (xQueueReceive(ytmCoverResultQueue, &stale, 0) == pdTRUE) delete stale;
  }
  if (!url.length() || !WiFi.isConnected() || !ytmCoverRequestQueue) return;
  YtmCoverRequest *req = new YtmCoverRequest();
  if (!req) return;
  req->token = ytmCoverTokenSeq; req->url = url;
  if (xQueueSend(ytmCoverRequestQueue, &req, 0) != pdTRUE) delete req;
}

void ytmCoverWorkerTask(void *parameter) {
  (void)parameter;
  for (;;) {
    YtmCoverRequest *req = nullptr;
    if (xQueueReceive(ytmCoverRequestQueue, &req, portMAX_DELAY) != pdTRUE || !req) continue;
    if (ytmCoverLatestToken.load() == req->token) {
      int code = 0;
      String data = ytmHttpGetString(req->url, 65536, 5000, 8000, 15000, code);
      bool isJpeg = data.length() >= 3 && (uint8_t)data[0] == 0xFF &&
                    (uint8_t)data[1] == 0xD8 && (uint8_t)data[2] == 0xFF;
      if (isJpeg && ytmCoverLatestToken.load() == req->token) {
        YtmCoverResult *res = new YtmCoverResult();
        if (res) {
          res->token = req->token; res->ok = true; res->data = data;
          if (xQueueSend(ytmCoverResultQueue, &res, 0) != pdTRUE) delete res;
        }
      }
    }
    delete req;
  }
}

void processYtmCoverResults() {
  if (!ytmCoverResultQueue) return;
  YtmCoverResult *res = nullptr;
  while (xQueueReceive(ytmCoverResultQueue, &res, 0) == pdTRUE && res) {
    if (res->ok && res->token == ytmCoverLatestToken.load() && res->data.length() >= 3) {
      ytmCoverJpeg = res->data;
      ++coverVersion;
      dirty = true;
    }
    delete res;
  }
}

String ytmDiscoverLocalServer() {
  if (!WiFi.isConnected()) return "";
  WiFiUDP udp;
  if (!udp.begin(8766)) return "";
  IPAddress ip = WiFi.localIP(), mask = WiFi.subnetMask(), bcast;
  for (int i = 0; i < 4; ++i) bcast[i] = (ip[i] & mask[i]) | (~mask[i] & 0xFF);
  const uint8_t req[] = {'Y', 'T', 'M', 'U', 'S', 'R', 'V', '?'};
  auto sendProbe = [&](IPAddress target) {
    if (udp.beginPacket(target, 8766)) { udp.write(req, sizeof(req)); udp.endPacket(); }
  };
  sendProbe(IPAddress(255, 255, 255, 255));
  if (bcast != IPAddress(255, 255, 255, 255)) sendProbe(bcast);
  String found;
  uint32_t started = millis();
  while (millis() - started < 700) {
    int sz = udp.parsePacket();
    if (sz > 0) {
      char buf[48]; int n = udp.read(buf, sizeof(buf) - 1);
      if (n < 0) n = 0;
      buf[n] = 0;
      String reply(buf); reply.trim();
      if (reply.startsWith("YTMUSRV ") || reply.startsWith("YTSRV ")) {
        int sp = reply.indexOf(' ');
        int port = sp >= 0 ? reply.substring(sp + 1).toInt() : 8765;
        if (port <= 0 || port > 65535) port = 8765;
        IPAddress rip = udp.remoteIP();
        if (rip[0] || rip[1] || rip[2] || rip[3]) {
          found = "http://" + rip.toString() + ":" + String(port);
          break;
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(15));
  }
  udp.stop();
  return found;
}

YtmPage *ytmFindPage(uint16_t page, bool touch = true) {
  for (uint8_t i = 0; i < ytmPageCacheSlots; ++i) {
    if (ytmPages[i].valid && ytmPages[i].page == page) {
      if (touch) ytmPages[i].lastUsed = millis();
      return &ytmPages[i];
    }
  }
  return nullptr;
}

void ytmClearPages() {
  for (uint8_t i = 0; i < ytmPageCacheSlots; ++i) {
    ytmPages[i].valid = false;
    ytmPages[i].page = 0;
    ytmPages[i].count = 0;
    ytmPages[i].hasMore = false;
    ytmPages[i].lastUsed = 0;
    for (uint8_t j = 0; j < ytmPageSize; ++j) ytmPages[i].tracks[j] = YtmTrack();
  }
  ytmTrackCount = 0;
  ytmTrackSelected = 0;
  ytmCurrentPage = 0;
}

void ytmRefreshLoadedCount() {
  uint8_t total = 0;
  for (uint8_t i = 0; i < ytmPageCacheSlots; ++i) {
    if (ytmPages[i].valid) total += ytmPages[i].count;
  }
  if (total > maxYtmTracks) total = maxYtmTracks;
  ytmTrackCount = total;
}

YtmPage *ytmAllocPage(uint16_t page) {
  YtmPage *existing = ytmFindPage(page, true);
  if (existing) return existing;
  int slot = -1;
  for (uint8_t i = 0; i < ytmPageCacheSlots; ++i) {
    if (!ytmPages[i].valid) { slot = (int)i; break; }
  }
  if (slot < 0) {
    // Keep the 3 pages closest to the page currently being loaded; evict the
    // farthest page so memory never grows beyond 3 pages (30 tracks).
    uint32_t farthest = 0;
    slot = 0;
    for (uint8_t i = 0; i < ytmPageCacheSlots; ++i) {
      uint32_t dist = ytmPages[i].page > page ? (uint32_t)(ytmPages[i].page - page)
                                               : (uint32_t)(page - ytmPages[i].page);
      uint32_t score = dist * 100000UL + ytmPages[i].lastUsed;
      if (i == 0 || score > farthest) { farthest = score; slot = (int)i; }
    }
  }
  YtmPage &p = ytmPages[slot];
  p.valid = false; p.page = 0; p.count = 0; p.hasMore = false; p.lastUsed = 0;
  for (uint8_t j = 0; j < ytmPageSize; ++j) p.tracks[j] = YtmTrack();
  return &p;
}

YtmPage *ytmStorePage(uint16_t page, const YtmTrack *src, uint8_t count, bool hasMore) {
  YtmPage *p = ytmAllocPage(page);
  if (!p) return nullptr;
  if (count > ytmPageSize) count = ytmPageSize;
  p->valid = true;
  p->page = page;
  p->count = count;
  p->hasMore = hasMore;
  p->lastUsed = millis();
  for (uint8_t i = 0; i < ytmPageSize; ++i) {
    if (i < count) p->tracks[i] = src[i]; else p->tracks[i] = YtmTrack();
  }
  ytmRefreshLoadedCount();
  return p;
}

bool ytmGetTrackByGlobal(uint16_t idx, YtmTrack &out) {
  uint16_t page = idx / ytmPageSize;
  uint8_t off = (uint8_t)(idx % ytmPageSize);
  YtmPage *p = ytmFindPage(page, false);
  if (!p || off >= p->count) return false;
  out = p->tracks[off];
  return true;
}

uint8_t ytmCollectIndices(uint16_t *out, uint8_t maxOut) {
  uint16_t pageNums[ytmPageCacheSlots];
  uint8_t pc = 0;
  for (uint8_t i = 0; i < ytmPageCacheSlots; ++i) {
    if (ytmPages[i].valid) pageNums[pc++] = ytmPages[i].page;
  }
  for (uint8_t i = 1; i < pc; ++i) {
    uint16_t v = pageNums[i]; int j = (int)i - 1;
    while (j >= 0 && pageNums[j] > v) { pageNums[j + 1] = pageNums[j]; --j; }
    pageNums[j + 1] = v;
  }
  uint8_t n = 0;
  for (uint8_t pi = 0; pi < pc; ++pi) {
    YtmPage *p = ytmFindPage(pageNums[pi], false);
    if (!p) continue;
    for (uint8_t j = 0; j < p->count && n < maxOut; ++j) {
      out[n++] = (uint16_t)(p->page * ytmPageSize + j);
    }
  }
  return n;
}

void ytmRequestPage(uint16_t page, bool goingUp) {
  if (ytmPageLoading || page > 6500) return;
  YtmPage *cached = ytmFindPage(page, false);
  if (cached) {
    if (goingUp && cached->count) ytmTrackSelected = (uint16_t)(page * ytmPageSize + cached->count - 1);
    dirty = true;
    return;
  }
  if (!WiFi.isConnected()) { showUiNotice("Wi-Fi not connected"); return; }
  if (!ytmRequestQueue) return;
  ytmPageLoading = true;
  ytmPageLoadingUp = goingUp;
  ++ytmRequestSeq;
  ytmRequestToken = ytmRequestSeq;
  ytmLatestToken.store(ytmRequestToken);
  YtmRequest *stale = nullptr;
  while (xQueueReceive(ytmRequestQueue, &stale, 0) == pdTRUE) delete stale;
  YtmRequest *req = new YtmRequest();
  if (!req) { ytmPageLoading = false; showUiNotice("Out of memory"); return; }
  req->type = ytmLastReqType; req->token = ytmRequestToken; req->limit = ytmTftLimit;
  req->page = page; req->meta = true; req->query = ytmLastReqQuery;
  req->configuredUrl = ytmServerUrl; req->activeBase = ytmActiveBase; req->publicUrl = ytmPublicUrl;
  if (xQueueSend(ytmRequestQueue, &req, 0) != pdTRUE) {
    delete req; ytmPageLoading = false; showUiNotice("Search worker is busy");
  }
  dirty = true;
}

void ytmProcessApiRequest(YtmRequest *req, YtmResult *res) {
  res->token = req->token;
  res->page = req->page;
  const uint8_t maxCandidates = 6;
  String candidates[maxCandidates];
  uint8_t candCount = 0;
  auto addCandidate = [&](String u) {
    u = ytmNormalizeUrl(u);
    if (!u.length()) return;
    for (uint8_t i = 0; i < candCount; ++i) if (candidates[i] == u) return;
    if (candCount < maxCandidates) candidates[candCount++] = u;
  };
  String configured = ytmNormalizeUrl(req->configuredUrl);
  if (configured.length() && configured != String(defaultYtmServerUrl)) addCandidate(configured);
  addCandidate(ytmDiscoverLocalServer());
  addCandidate(req->activeBase);
  addCandidate(configured);
  addCandidate(req->publicUrl);
  addCandidate(String(defaultYtmServerUrl));

  String lastError = "Cannot connect to YTMusicServer.";
  for (uint8_t ci = 0; ci < candCount; ++ci) {
    if (ytmLatestToken.load() != req->token) {
      res->ok = false; res->error = "Canceled."; return;
    }
    String base = candidates[ci];
    int statusCode = 0;
    String statusBody = ytmHttpGetString(base + "/api/status", 4096, 4000, 4000, 7000, statusCode);
    if (!statusBody.length()) {
      lastError = statusCode > 0 ? ("Server HTTP " + String(statusCode)) : "Cannot connect to server.";
      continue;
    }
    JsonDocument statusDoc;
    if (deserializeJson(statusDoc, statusBody) || !statusDoc.is<JsonObject>() || !(statusDoc["ok"] | false)) {
      lastError = "Invalid server status.";
      continue;
    }
    String localUrl = ytmNormalizeUrl(String(statusDoc["localUrl"] | ""));
    String publicUrl = ytmNormalizeUrl(String(statusDoc["publicUrl"] | ""));
    if (publicUrl.length()) res->publicUrl = publicUrl;
    res->activeBase = base;
    if (ytmLatestToken.load() != req->token) {
      res->ok = false; res->error = "Canceled."; return;
    }

    uint8_t lim = req->limit ? req->limit : ytmTftLimit;
    if (lim > ytmPageSize) lim = ytmPageSize;
    String pageArgs = "&limit=" + String(lim) + "&page=" + String(req->page) + "&meta=1";
    String path;
    if (req->type == YTM_REQ_SEARCH) {
      String q = req->query; q.trim();
      if (!q.length()) { res->ok = false; res->error = "Empty search."; return; }
      path = "/api/search?q=" + urlEncode(q) + pageArgs;
    } else {
      String tab = req->query; tab.trim(); tab.toLowerCase();
      if (!tab.length()) tab = "trending";
      path = "/api/feed?tab=" + urlEncode(tab) + pageArgs;
    }
    int apiCode = 0;
    String body = ytmHttpGetString(base + path, 65536, 6000, 10000, 30000, apiCode);
    if (!body.length()) {
      lastError = apiCode > 0 ? ("YTMusicServer HTTP " + String(apiCode)) : "Server did not respond.";
      continue;
    }
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, body);
    if (err) {
      lastError = "Invalid server response.";
      continue;
    }
    JsonArray arr;
    bool hasMeta = false;
    if (doc.is<JsonObject>()) {
      arr = doc["items"].as<JsonArray>();
      res->page = (uint16_t)(doc["page"] | req->page);
      res->hasMore = doc["hasMore"] | false;
      hasMeta = true;
    } else if (doc.is<JsonArray>()) {
      arr = doc.as<JsonArray>();
      res->page = req->page;
      res->hasMore = false;
    }
    if (!hasMeta && arr.isNull()) { lastError = "Invalid server response."; continue; }
    uint8_t n = 0;
    for (JsonObject obj : arr) {
      if (n >= ytmPageSize) break;
      String id = obj["id"] | "";
      id.trim();
      if (!id.length() || id.length() > 24) continue;
      YtmTrack &t = res->tracks[n];
      t.id = id;
      t.title = utf8TruncateBytes(String(obj["title"] | ""), 150);
      t.artist = utf8TruncateBytes(String(obj["artist"] | ""), 100);
      t.album = utf8TruncateBytes(String(obj["album"] | ""), 100);
      t.dur = (uint32_t)(obj["dur"] | 0);
      ++n;
    }
    if (!hasMeta) res->hasMore = n >= lim;
    res->trackCount = n;
    res->ok = true;
    res->error = "";
    return;
  }
  res->ok = false;
  res->error = lastError;
}

void ytmWorkerTask(void *parameter) {
  (void)parameter;
  for (;;) {
    YtmRequest *req = nullptr;
    if (xQueueReceive(ytmRequestQueue, &req, portMAX_DELAY) != pdTRUE || !req) continue;
    YtmResult *res = new YtmResult();
    if (res) {
      ytmProcessApiRequest(req, res);
      if (ytmLatestToken.load() != req->token ||
          xQueueSend(ytmResultQueue, &res, 0) != pdTRUE) delete res;
    }
    delete req;
  }
}

void ytmPersistState() {
  prefs.begin("cbi-player", false);
  prefs.putString("ytmActive", ytmActiveBase);
  prefs.putString("ytmPublic", ytmPublicUrl);
  prefs.end();
}

String ytmResolveProxyBase(const String &overrideRaw) {
  String ov = ytmNormalizeServerInput(overrideRaw);
  if (ov.length()) return ov;
  String cfg = ytmNormalizeUrl(ytmServerUrl);
  if (cfg.length()) return cfg;
  String act = ytmNormalizeUrl(ytmActiveBase);
  if (act.length()) return act;
  String pub = ytmNormalizeUrl(ytmPublicUrl);
  if (pub.length()) return pub;
  return ytmNormalizeUrl(String(defaultYtmServerUrl));
}

void sendJsonError(int code, const String &error, const String &message);

void ytmSendProxyError(int httpCode, const String &base, int upstreamCode) {
  if (httpCode == 503) {
    sendJsonError(503, "wifi_offline", "ESP32 chưa kết nối Wi-Fi có Internet/LAN.");
    return;
  }
  String msg;
  if (upstreamCode > 0) msg = "YTMusicServer HTTP " + String(upstreamCode) + " (" + base + ")";
  else if (upstreamCode == httpErrTimeout) msg = "YTMusicServer phản hồi quá lâu (timeout) (" + base + "). Thử lại.";
  else msg = "Không kết nối được YTMusicServer (" + base + "). Kiểm tra Wi-Fi ESP32, IP/Cloudflare và server.";
  sendJsonError(502, "ytm_unreachable", msg);
}

void apiYtmStatusProxy() {
  if (!WiFi.isConnected()) { ytmSendProxyError(503, "", 0); return; }
  String base = ytmResolveProxyBase(server.hasArg("server") ? server.arg("server") : String(""));
  if (!base.length()) { sendJsonError(400, "invalid_server", "Chưa cấu hình máy chủ YTMusicServer."); return; }
  int code = 0;
  String body = ytmHttpGetString(base + "/api/status", 4096, 3500, 3500, 6000, code);
  if (!body.length()) { ytmSendProxyError(502, base, code); return; }
  JsonDocument doc;
  if (deserializeJson(doc, body) || !doc.is<JsonObject>() || !(doc["ok"] | false)) {
    sendJsonError(502, "ytm_invalid", "Phản hồi trạng thái không hợp lệ từ YTMusicServer.");
    return;
  }
  String pub = ytmNormalizeUrl(String(doc["publicUrl"] | ""));
  bool changed = false;
  if (base != ytmActiveBase) { ytmActiveBase = base; changed = true; }
  if (pub.length() && pub != ytmPublicUrl) { ytmPublicUrl = pub; changed = true; }
  if (changed) ytmPersistState();
  doc["activeBase"] = base;
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json; charset=utf-8", out);
}

void apiYtmFeedOrSearchProxy(bool isSearch) {
  if (!WiFi.isConnected()) { ytmSendProxyError(503, "", 0); return; }
  String base = ytmResolveProxyBase(server.hasArg("server") ? server.arg("server") : String(""));
  if (!base.length()) { sendJsonError(400, "invalid_server", "Chưa cấu hình máy chủ YTMusicServer."); return; }
  int lim = server.hasArg("limit") ? server.arg("limit").toInt() : 20;
  if (lim < 1) lim = 20;
  if (lim > 20) lim = 20;
  int pg = server.hasArg("page") ? server.arg("page").toInt() : 0;
  if (pg < 0) pg = 0;
  String tab = server.hasArg("tab") ? server.arg("tab") : String("");
  tab.trim();
  String path;
  if (isSearch) {
    String q = server.hasArg("q") ? server.arg("q") : String("");
    q.trim();
    if (!q.length()) { sendJsonError(400, "missing_query", "Nhập từ khóa tìm kiếm."); return; }
    path = "/api/search?q=" + urlEncode(q);
    if (tab.length()) path += "&tab=" + urlEncode(tab);
  } else {
    if (!tab.length()) tab = "trending";
    path = "/api/feed?tab=" + urlEncode(tab);
  }
  path += "&limit=" + String(lim) + "&page=" + String(pg) + "&meta=1";
  int code = 0;
  String body = ytmHttpGetString(base + path, 65536, 5000, 10000, 20000, code);
  if (!body.length()) { ytmSendProxyError(502, base, code); return; }
  if (base != ytmActiveBase) {
    ytmActiveBase = base;
    ytmPersistState();
  }
  server.send(200, "application/json; charset=utf-8", body);
}

void ytmStartRequest(uint8_t type, const String &query) {
  ytmLastReqType = type; ytmLastReqQuery = query;
  ytmResultOk = false;
  ytmPageLoading = false;
  ytmAutoNextAfterLoad = false;
  ytmClearPages();
  ++ytmRequestSeq;
  ytmRequestToken = ytmRequestSeq;
  ytmLatestToken.store(ytmRequestToken);
  if (ytmRequestQueue) {
    YtmRequest *stale = nullptr;
    while (xQueueReceive(ytmRequestQueue, &stale, 0) == pdTRUE) delete stale;
  }
  ytmStatusMsg = "Connecting to YTMusicServer...";
  if (!WiFi.isConnected()) {
    ytmStatusMsg = "Wi-Fi not connected.";
    ytmTrackCount = 0; ytmTrackSelected = 0;
    ytmScreen = YTM_SCREEN_RESULTS; dirty = true; return;
  }
  YtmRequest *req = new YtmRequest();
  if (!req) {
    ytmStatusMsg = "Out of memory."; ytmScreen = YTM_SCREEN_RESULTS; dirty = true; return;
  }
  req->type = type; req->token = ytmRequestToken; req->limit = ytmTftLimit;
  req->page = 0; req->meta = true;
  req->query = query; req->configuredUrl = ytmServerUrl;
  req->activeBase = ytmActiveBase; req->publicUrl = ytmPublicUrl;
  if (!ytmRequestQueue || xQueueSend(ytmRequestQueue, &req, 0) != pdTRUE) {
    delete req;
    ytmStatusMsg = "Search worker is busy."; ytmScreen = YTM_SCREEN_RESULTS; dirty = true; return;
  }
  ytmScreen = YTM_SCREEN_LOADING;
  dirty = true;
}

void ytmOpenView() {
  ytmView = true; watchfaceView = false; homeView = false; quickShadeView = false; notificationsView = false;
  settingsView = false; radioMenuView = false;
  nowPlayingView = false; showLyrics = false;
  ytmQuery = ""; ytmQueryInput = "";
  ytmTrackCount = 0; ytmTrackSelected = 0;
  ytmResultOk = false; ytmStatusMsg = "";
  ytmScreen = YTM_SCREEN_LOADING;
  ytmStartRequest(YTM_REQ_FEED, "trending");
}

void ytmOpenKeyboard() {
  ytmScreen = YTM_SCREEN_KEYBOARD;
  ytmQueryInput = ytmQuery;
  ytmKeyRow = 0; ytmKeyCol = 0;
  dirty = true;
}

void ytmCancelRequest() {
  ++ytmRequestToken;
  ytmLatestToken.store(ytmRequestToken);
  ytmPageLoading = false;
  if (ytmRequestQueue) {
    YtmRequest *stale = nullptr;
    while (xQueueReceive(ytmRequestQueue, &stale, 0) == pdTRUE) delete stale;
  }
  if (ytmResultQueue) {
    YtmResult *stale = nullptr;
    while (xQueueReceive(ytmResultQueue, &stale, 0) == pdTRUE) delete stale;
  }
}

void ytmOpenServerKeyboard() {
  ytmServerInput = ytmServerUrl;
  ytmServerInput.trim();
  ytmScreen = YTM_SCREEN_SERVER_KEYBOARD;
  ytmKeyRow = 0; ytmKeyCol = 0;
  dirty = true;
}

void ytmKeyboardKey() {
  String row = keyboardRows[ytmKeyRow];
  if (ytmKeyRow == 6) {
    uint8_t token = 0;
    for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (ytmKeyCol == keyboardCmdStarts[t]) token = t;
    if (token == 0) {
      if (ytmQueryInput.length()) {
        size_t cut = ytmQueryInput.length() - 1;
        while (cut > 0 && ((uint8_t)ytmQueryInput[cut] & 0xC0) == 0x80) --cut;
        ytmQueryInput.remove(cut);
      }
    } else if (token == 1) {
      if (ytmQueryInput.length() < 80) ytmQueryInput += ' ';
    } else if (token == 2) {
      ytmKeyCol = keyboardCmdStarts[3];
    } else {
      String q = ytmQueryInput; q.trim();
      if (!q.length()) { showUiNotice("Enter a search query"); return; }
      if (!WiFi.isConnected()) { showUiNotice("Wi-Fi not connected"); return; }
      ytmQuery = q;
      ytmStartRequest(YTM_REQ_SEARCH, ytmQuery);
    }
    return;
  }
  if (ytmKeyCol >= row.length()) ytmKeyCol = row.length() - 1;
  if (ytmQueryInput.length() < 80) ytmQueryInput += row[ytmKeyCol];
}

void ytmServerKeyboardKey() {
  String row = keyboardRows[ytmKeyRow];
  if (ytmKeyRow == 6) {
    uint8_t token = 0;
    for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (ytmKeyCol == keyboardCmdStarts[t]) token = t;
    if (token == 0) {
      if (ytmServerInput.length()) {
        size_t cut = ytmServerInput.length() - 1;
        while (cut > 0 && ((uint8_t)ytmServerInput[cut] & 0xC0) == 0x80) --cut;
        ytmServerInput.remove(cut);
      }
    } else if (token == 1) {
      ytmServerInput = "";
    } else if (token == 2) {
      if (ytmServerInput.length() < 150) ytmServerInput += '.';
    } else {
      String normalized = ytmNormalizeServerInput(ytmServerInput);
      if (!normalized.length()) { showUiNotice("Invalid IP or link"); return; }
      ytmServerUrl = normalized;
      prefs.begin("cbi-player", false); prefs.putString("ytmServer", ytmServerUrl); prefs.end();
      ytmQuery = ""; ytmQueryInput = "";
      ytmTrackCount = 0; ytmTrackSelected = 0; ytmResultOk = false; ytmStatusMsg = "";
      ytmScreen = YTM_SCREEN_LOADING;
      ytmStartRequest(YTM_REQ_FEED, "trending");
      showUiNotice("Saved, connecting...");
    }
    return;
  }
  if (ytmKeyCol >= row.length()) ytmKeyCol = row.length() - 1;
  if (ytmServerInput.length() < 150) ytmServerInput += row[ytmKeyCol];
}

void processYtmResults() {
  if (!ytmResultQueue) return;
  YtmResult *res = nullptr;
  while (xQueueReceive(ytmResultQueue, &res, 0) == pdTRUE && res) {
    if (res->token != ytmRequestToken) { delete res; continue; }
    bool wasPageLoad = ytmPageLoading;
    bool shouldAutoNext = !ytmView && ytmAutoNextAfterLoad;
    if (!ytmView && !shouldAutoNext) { delete res; continue; }
    bool changed = false;
    if (res->activeBase.length() && res->activeBase != ytmActiveBase) {
      ytmActiveBase = res->activeBase; changed = true;
    }
    if (res->publicUrl.length()) {
      if (res->publicUrl != ytmPublicUrl) { ytmPublicUrl = res->publicUrl; changed = true; }
    } else if (ytmPublicUrl.length()) {
      ytmPublicUrl = ""; changed = true;
    }
    if (changed) ytmPersistState();

    if (res->ok) {
      if (!wasPageLoad && ytmView) {
        ytmTrackSelected = 0;
      }
      YtmPage *stored = ytmStorePage(res->page, res->tracks, res->trackCount, res->hasMore);
      if (res->trackCount == 0 && res->page > 0 && !res->hasMore) {
        // Empty tail page: remember that the previous page is the last one.
        YtmPage *prev = ytmFindPage((uint16_t)(res->page - 1), false);
        if (prev) prev->hasMore = false;
      }
      if (wasPageLoad) {
        ytmPageLoading = false;
        if (ytmView && ytmPageLoadingUp) {
          if (stored && stored->count) {
            ytmTrackSelected = (uint16_t)(res->page * ytmPageSize + stored->count - 1);
          } else {
            ytmPageLoadingUp = false;
          }
        }
      } else {
        ytmResultOk = true;
        ytmStatusMsg = ytmLastReqType == YTM_REQ_SEARCH ? ("Search: " + ytmLastReqQuery) : "Trending";
        if (ytmView) ytmScreen = YTM_SCREEN_RESULTS;
      }
      if (shouldAutoNext) {
        ytmAutoNextAfterLoad = false;
        if (!hasPendingPlayback()) {
          uint16_t nextIdx = (uint16_t)(ytmPlayingIndex + 1);
          YtmTrack nextTrack;
          if (ytmGetTrackByGlobal(nextIdx, nextTrack)) {
            String base = ytmNormalizeUrl(ytmActiveBase.length() ? ytmActiveBase : ytmServerUrl);
            playYtmTrack(nextTrack, nextIdx, base, false);
          } else {
            stopTrack();
          }
        }
      }
    } else {
      if (wasPageLoad) {
        ytmPageLoading = false;
        ytmAutoNextAfterLoad = false;
        if (ytmView) showUiNotice("Load page failed");
        else if (shouldAutoNext) stopTrack();
      } else if (ytmView) {
        ytmClearPages();
        ytmResultOk = false;
        ytmStatusMsg = res->error.length() ? res->error : "Cannot connect to YTMusicServer.";
        ytmScreen = YTM_SCREEN_RESULTS;
      }
    }
    dirty = true;
    delete res;
  }
}

void ytmPlaySelected() {
  if (!ytmTrackCount) return;
  if (!WiFi.isConnected()) { showUiNotice("Wi-Fi not connected"); return; }
  String base = ytmNormalizeUrl(ytmActiveBase.length() ? ytmActiveBase : ytmServerUrl);
  if (!base.length()) { showUiNotice("Server not connected"); return; }
  YtmTrack t;
  if (!ytmGetTrackByGlobal(ytmTrackSelected, t)) { showUiNotice("Track not loaded"); return; }
  clearPendingPlayback();
  playYtmTrack(t, ytmTrackSelected, base, false);
}

void playYtmTrack(const YtmTrack &t, uint16_t globalIndex, const String &baseIn, bool replay, uint32_t startSec) {
  String base = ytmNormalizeUrl(baseIn);
  if (!base.length()) { showUiNotice("Server not connected"); return; }
  if (t.dur > 2 && startSec + 2 >= t.dur) startSec = 0;
  String streamUrl = base + "/stream/" + t.id + ".mp3?t=" + String(startSec);
  String saveUrl = base + "/download/" + t.id + ".mp3";
  String lyricUrl = base + "/lyrics/" + t.id + ".lrc";
  ytmView = false; watchfaceView = false; homeView = false; quickShadeView = false; notificationsView = false;
  settingsView = false; radioMenuView = false;
  playRadio(streamUrl, t.title, saveUrl);
  if (!isPlaying) {
    if (!replay) ytmView = true;
    showUiNotice("Could not play track");
    dirty = true;
    return;
  }
  currentLyricUrl = lyricUrl;
  nowArtist = t.artist;
  ytMusicMode = true;
  ytmPlayingFromList = true;
  ytmPlayingIndex = globalIndex;
  ytmPlayingBase = base;
  ytmPlayingTrack = t;
  ytmTrackSelected = globalIndex;
  ytmPageLoading = false;
  ytmAutoNextAfterLoad = false;
  ytmPlaybackStartSec = startSec;
  ytmMonLastSec = startSec;
  ytmMonLastAt = millis();
  if (!replay) ytmPlayRetries = 0;
  requestYtmCover(base + "/cover/" + t.id + ".jpg?size=256");
  if (lyricsEnabled) requestStreamLyrics(nowTitle, nowArtist, lyricUrl);
  dirty = true;
}

void ytmAdvanceFromCurrent() {
  ytmPlayRetries = 0;
  uint16_t nextIdx = (uint16_t)(ytmPlayingIndex + 1);
  YtmTrack nextTrack;
  if (ytmGetTrackByGlobal(nextIdx, nextTrack)) {
    String base = ytmNormalizeUrl(ytmActiveBase.length() ? ytmActiveBase : ytmPlayingBase);
    playYtmTrack(nextTrack, nextIdx, base, false);
    return;
  }
  uint16_t page = ytmPlayingIndex / ytmPageSize;
  YtmPage *p = ytmFindPage(page, false);
  if (p && p->hasMore) {
    ytmAutoNextAfterLoad = true;
    ytmRequestPage((uint16_t)(page + 1), false);
    if (!ytmPageLoading) ytmAutoNextAfterLoad = false;
    return;
  }
  stopTrack();
  dirty = true;
}

void ytmHandleTrackEnded() {
  if (!ytmPlayingFromList || !ytMusicMode) { stopTrack(); dirty = true; return; }
  uint32_t dur = ytmPlayingTrack.dur;
  uint32_t pos = audio.getAudioCurrentTime();
  uint32_t wall = totalPausedMs < millis() - trackStartedAt
                  ? (millis() - trackStartedAt - totalPausedMs) / 1000 : 0;
  uint32_t attempt = pos > 0 ? pos : wall;
  uint32_t played = ytmPlaybackStartSec + attempt;
  bool premature = dur > 25 && played + 15 < dur;
  if (premature && ytmPlayRetries < 4) {
    // Stream stopped around the middle: resume from the last played position.
    ++ytmPlayRetries;
    uint32_t resumeSec = played > 3 ? played - 2 : 0;
    YtmTrack t = ytmPlayingTrack;
    uint16_t idx = ytmPlayingIndex;
    String base = ytmPlayingBase;
    playYtmTrack(t, idx, base, true, resumeSec);
    return;
  }
  ytmAdvanceFromCurrent();
}

void monitorYtmPlayback(uint32_t nowMs) {
  if (hasPendingPlayback()) { ytmMonLastAt = nowMs; return; }
  if (!isPlaying || !radioMode || !ytMusicMode || !ytmPlayingFromList || ytmPlayingTrack.dur == 0) {
    ytmMonLastSec = 0; ytmMonLastAt = nowMs; return;
  }
  if (paused) { ytmMonLastAt = nowMs; return; }
  uint32_t dur = ytmPlayingTrack.dur;
  uint32_t cur = ytmPlaybackStartSec + audio.getAudioCurrentTime();
  if (ytmMonLastSec > 5 && cur + 5 < ytmMonLastSec && dur > 25 &&
      ytmPlayRetries < 4) {
    // The audio library reconnected to the original URL and restarted at t=0.
    // Re-issue the stream at the last known position instead of replaying from 0.
    ++ytmPlayRetries;
    uint32_t resumeSec = ytmMonLastSec > 3 ? ytmMonLastSec - 1 : 0;
    YtmTrack t = ytmPlayingTrack;
    uint16_t idx = ytmPlayingIndex;
    String base = ytmPlayingBase;
    playYtmTrack(t, idx, base, true, resumeSec);
    return;
  }
  if (cur > ytmMonLastSec) {
    ytmMonLastSec = cur;
    ytmMonLastAt = nowMs;
    return;
  }
  uint32_t stalledMs = nowMs - ytmMonLastAt;
  bool started = ytmMonLastSec > ytmPlaybackStartSec;
  // Live /stream responses are close-delimited (no Content-Length), so the
  // audio library never raises evt_eof for them. At the end of the track it
  // goes silent and reconnects after 10 s, replaying from the start. Detect
  // the natural end here and advance to the next queue item instead.
  if (started && ytmMonLastSec + 6 >= dur && stalledMs >= 4000UL) {
    ytmAdvanceFromCurrent();
    return;
  }
  if (ytmPlayRetries < 4 &&
      ((started && stalledMs >= 6000UL) || (!started && stalledMs >= 30000UL))) {
    // Stalled stream (connection silently dropped): resume from the last
    // position before Audio::streamDetection() reconnects at t=0.
    ++ytmPlayRetries;
    uint32_t resumeSec = ytmMonLastSec > 3 ? ytmMonLastSec - 1 : ytmPlaybackStartSec;
    YtmTrack t = ytmPlayingTrack;
    uint16_t idx = ytmPlayingIndex;
    String base = ytmPlayingBase;
    playYtmTrack(t, idx, base, true, resumeSec);
  }
}

String lookupLyricsOnline(const String &titleIn, const String &artistIn, uint32_t token) {
  if (!WiFi.isConnected() || !titleIn.length() || lyricLatestToken.load() != token) return "";
  String artist = artistIn, title = titleIn;
  String url = "https://lrclib.net/api/get?track_name=" + urlEncode(title);
  if (artist.length()) url += "&artist_name=" + urlEncode(artist);
  String body = secureGet(url, 32768); JsonDocument doc; String lrc;
  if (lyricLatestToken.load() != token) return "";
  if (body.length() && !deserializeJson(doc, body) && doc.is<JsonObject>()) lrc = doc["syncedLyrics"] | "";
  if (!lrc.length()) {
    if (lyricLatestToken.load() != token) return "";
    body = secureGet("https://lrclib.net/api/search?track_name=" + urlEncode(title) + (artist.length() ? "&artist_name=" + urlEncode(artist) : ""), 32768);
    if (lyricLatestToken.load() != token) return "";
    JsonDocument search;
    if (body.length() && !deserializeJson(search, body) && search.is<JsonArray>()) {
      for (JsonObject item : search.as<JsonArray>()) { lrc = item["syncedLyrics"] | ""; if (lrc.length()) break; }
      if (lyricLatestToken.load() != token) return "";
    }
  }
  return lrc;
}

struct LyricRequest { uint32_t token = 0; bool stream = false; String track, title, artist, lyricUrl; };
struct LyricResult { uint32_t token = 0; bool ok = false; bool stream = false; String track, title, artist, lrc; };
QueueHandle_t lyricRequestQueue = nullptr;
QueueHandle_t lyricResultQueue = nullptr;
struct PendingLyricWrite { String track; String content; bool found = false; };
constexpr uint8_t maxPendingLyricWrites = 6;
PendingLyricWrite pendingLyricWrites[maxPendingLyricWrites];
uint8_t pendingLyricWriteCount = 0;

void invalidateLyricRequests() {
  ++lyricTokenSeq;
  lyricLatestToken.store(lyricTokenSeq);
  if (lyricRequestQueue) {
    LyricRequest *stale = nullptr;
    while (xQueueReceive(lyricRequestQueue, &stale, 0) == pdTRUE) delete stale;
  }
  if (lyricResultQueue) {
    LyricResult *stale = nullptr;
    while (xQueueReceive(lyricResultQueue, &stale, 0) == pdTRUE) delete stale;
  }
}

void lyricWorkerTask(void *parameter) {
  (void)parameter;
  for (;;) {
    LyricRequest *req = nullptr;
    if (xQueueReceive(lyricRequestQueue, &req, portMAX_DELAY) != pdTRUE || !req) continue;
    uint32_t token = req->token;
    if (lyricLatestToken.load() != token) { delete req; continue; }
    String lrc;
    if (req->lyricUrl.length()) {
      int lrcCode = 0;
      lrc = ytmHttpGetString(req->lyricUrl, 65536, 5000, 8000, 20000, lrcCode);
    }
    if (lyricLatestToken.load() != token) { delete req; continue; }
    if (!lrc.length()) lrc = lookupLyricsOnline(req->title, req->artist, token);
    if (lyricLatestToken.load() != token) { delete req; continue; }
    LyricResult *res = new LyricResult();
    if (res) {
      res->token = token;
      res->ok = lrc.length() > 0;
      res->stream = req->stream;
      res->track = req->track;
      res->title = req->title;
      res->artist = req->artist;
      res->lrc = lrc;
      if (xQueueSend(lyricResultQueue, &res, 0) != pdTRUE) delete res;
    }
    delete req;
  }
}

String lyricFilePath(const String &track) {
  String path = sdPath(track); int ext = path.lastIndexOf('.');
  if (ext >= 0) path = path.substring(0, ext);
  return path + ".lrc";
}

String findCoverFilePath(const String &track) {
  if (!sdReady) return "";
  String base = sdPath(track);
  int dot = base.lastIndexOf('.');
  if (dot >= 0) base = base.substring(0, dot);
  sdLock();
  String result;
  String jpg = base + ".jpg";
  String jpeg = base + ".jpeg";
  if (sdReady && SD.exists(jpg)) result = jpg;
  else if (sdReady && SD.exists(jpeg)) result = jpeg;
  sdUnlock();
  return result;
}

void writeLyricCache(const String &track, const String &lrc, bool found) {
  if (!sdReady || downloadBusy || !track.length()) return;
  sdLock();
  if (!sdReady) { sdUnlock(); return; }
  String path = lyricFilePath(track);
  if (found) {
    if (SD.exists(path)) SD.remove(path);
    File f = SD.open(path, FILE_WRITE);
    if (f) { f.print(lrc); f.close(); }
    String miss = path + ".miss";
    if (SD.exists(miss)) SD.remove(miss);
  } else {
    File miss = SD.open(path + ".miss", FILE_WRITE);
    if (miss) miss.close();
  }
  sdUnlock();
}

void queueLyricCacheWrite(const String &track, const String &content, bool found) {
  if (!track.length()) return;
  for (uint8_t i = 0; i < pendingLyricWriteCount; ++i) {
    if (pendingLyricWrites[i].track == track) {
      // Two lookups can race (filename-based then ID3-based): a late miss must
      // never overwrite a lyric that was already found for the same track.
      if (pendingLyricWrites[i].found && !found) return;
      pendingLyricWrites[i].content = content;
      pendingLyricWrites[i].found = found;
      return;
    }
  }
  if (pendingLyricWriteCount >= maxPendingLyricWrites) {
    // Bounded queue: write the oldest pending entry when full so rapid track
    // switching cannot grow RAM without limit or lose every earlier lyric.
    writeLyricCache(pendingLyricWrites[0].track, pendingLyricWrites[0].content, pendingLyricWrites[0].found);
    for (uint8_t i = 1; i < pendingLyricWriteCount; ++i) pendingLyricWrites[i - 1] = pendingLyricWrites[i];
    --pendingLyricWriteCount;
  }
  pendingLyricWrites[pendingLyricWriteCount].track = track;
  pendingLyricWrites[pendingLyricWriteCount].content = content;
  pendingLyricWrites[pendingLyricWriteCount].found = found;
  ++pendingLyricWriteCount;
}

void flushPendingLyricWrites() {
  if (!pendingLyricWriteCount) return;
  // Defer SD writes while local playback is active (or a download owns the card)
  // so audio reads are not interrupted. Radio mode has no local SD playback.
  if (isPlaying && !radioMode) return;
  if (downloadBusy) return;
  for (uint8_t i = 0; i < pendingLyricWriteCount; ++i) {
    writeLyricCache(pendingLyricWrites[i].track, pendingLyricWrites[i].content, pendingLyricWrites[i].found);
    pendingLyricWrites[i].track = "";
    pendingLyricWrites[i].content = "";
    pendingLyricWrites[i].found = false;
  }
  pendingLyricWriteCount = 0;
}

bool enqueueTrackLyricLookup(const String &track, const String &title, const String &artist) {
  if (!lyricsEnabled || !sdReady || downloadBusy || !WiFi.isConnected() || !lyricRequestQueue) return false;
  String cleanTitle = title; cleanTitle.trim();
  String cleanArtist = artist; cleanArtist.trim();
  if (!cleanTitle.length()) return false;
  String trackPath = sdPath(track);
  String lrcPath = lyricFilePath(trackPath);
  sdLock();
  bool cached = sdReady && (SD.exists(lrcPath) || SD.exists(lrcPath + ".miss"));
  sdUnlock();
  if (cached) return false;
  invalidateLyricRequests();
  LyricRequest *req = new LyricRequest();
  if (!req) return false;
  req->token = lyricLatestToken.load();
  req->stream = false; req->track = trackPath; req->title = cleanTitle; req->artist = cleanArtist;
  if (xQueueSend(lyricRequestQueue, &req, 0) != pdTRUE) { delete req; return false; }
  return true;
}

void processPendingLocalLyricLookup(uint32_t nowMs) {
  if (!localLyricLookupPending || (int32_t)(nowMs - localLyricWaitUntil) < 0) return;
  localLyricLookupPending = false;
  if (!isPlaying || radioMode || !lyricsEnabled || lyricCount || !sdReady || downloadBusy ||
      localLyricMissExists || localLyricSendCount >= 2 || !currentTrackPath.length()) return;
  String trackPath = sdPath(currentTrackPath);
  if (trackPath != localLyricTrackPath || !WiFi.isConnected()) return;
  String sendTitle = nowTitle; sendTitle.trim();
  String sendArtist = nowArtist; sendArtist.trim();
  if (!sendTitle.length()) return;
  if (localLyricSendCount > 0 && sendTitle == localLyricSentTitle && sendArtist == localLyricSentArtist) return;
  if (enqueueTrackLyricLookup(trackPath, sendTitle, sendArtist)) {
    localLyricSentTitle = sendTitle;
    localLyricSentArtist = sendArtist;
    ++localLyricSendCount;
  }
}

void requestStreamLyrics(const String &title, const String &artist, const String &lyricUrl) {
  if (!lyricRequestQueue) return;
  invalidateLyricRequests();
  if (!lyricsEnabled || !WiFi.isConnected() || !title.length()) return;
  LyricRequest *req = new LyricRequest();
  if (!req) return;
  req->token = lyricLatestToken.load();
  req->stream = true; req->title = title; req->artist = artist;
  req->lyricUrl = lyricUrl;
  if (xQueueSend(lyricRequestQueue, &req, 0) != pdTRUE) delete req;
}

void processLyricResults() {
  if (!lyricResultQueue) return;
  LyricResult *res = nullptr;
  while (xQueueReceive(lyricResultQueue, &res, 0) == pdTRUE && res) {
    if (res->token != lyricLatestToken.load()) { delete res; continue; }
    if (res->stream) {
      if (radioMode && lyricsEnabled && nowTitle == res->title && nowArtist == res->artist && res->ok) {
        currentLrcRaw = res->lrc;
        parseLyrics(res->lrc); lyricIndex = 0; dirty = true;
      }
    } else {
      bool isCurrent = isPlaying && !radioMode && currentTrackPath.length() &&
                       sdPath(currentTrackPath) == res->track;
      if (res->ok && isCurrent) { parseLyrics(res->lrc); lyricIndex = 0; dirty = true; }
      queueLyricCacheWrite(res->track, res->ok ? res->lrc : String(""), res->ok);
    }
    delete res;
  }
  flushPendingLyricWrites();
}

void audioInfo(Audio::msg_t message) {
  if (message.e == Audio::evt_streamtitle && message.msg) {
    portENTER_CRITICAL(&metadataMux);
    strncpy(streamTitleBuffer, message.msg, sizeof(streamTitleBuffer) - 1);
    streamTitleBuffer[sizeof(streamTitleBuffer) - 1] = '\0'; metadataPending = true;
    portEXIT_CRITICAL(&metadataMux);
  } else if (message.e == Audio::evt_id3data && message.msg) {
    portENTER_CRITICAL(&metadataMux);
    if (strncmp(message.msg, "Title: ", 7) == 0) {
      strncpy(id3TitleBuffer, message.msg + 7, sizeof(id3TitleBuffer) - 1);
      id3TitleBuffer[sizeof(id3TitleBuffer) - 1] = '\0'; id3TitlePending = true;
    } else if (strncmp(message.msg, "Artist: ", 8) == 0) {
      strncpy(id3ArtistBuffer, message.msg + 8, sizeof(id3ArtistBuffer) - 1);
      id3ArtistBuffer[sizeof(id3ArtistBuffer) - 1] = '\0'; id3ArtistPending = true;
    }
    portEXIT_CRITICAL(&metadataMux);
  } else if (message.e == Audio::evt_eof) {
    portENTER_CRITICAL(&metadataMux);
    audioEnded = true;
    portEXIT_CRITICAL(&metadataMux);
  }
}
String htmlPageStart() {
  return "<!doctype html><html lang='vi'><head><meta charset='utf-8'><meta name='viewport' content='width=device-width'></head><body>";
}
String sanitizeFatNamePart(String name) {
  String out;
  out.reserve(name.length());
  for (size_t i = 0; i < name.length(); ++i) {
    uint8_t c = (uint8_t)name[i];
    if (c < 0x20 || c == 0x7F) { out += ' '; continue; }
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
      out += '-';
      continue;
    }
    out += char(c);
  }
  out.trim();
  while (out.length() && out[0] == '.') out.remove(0, 1);
  while (out.length() && (out[out.length() - 1] == ' ' || out[out.length() - 1] == '.')) out.remove(out.length() - 1);
  return out;
}
String archiveLocalFileName(const String &creator, const String &title, const String &id, const String &ext) {
  String base = sanitizeFatNamePart(creator.length() ? creator + " - " + title : title);
  if (!base.length() || base[0] == '.') base = sanitizeFatNamePart(id);
  if (!base.length() || base[0] == '.') base = "archive-audio";
  size_t maxBaseBytes = ext.length() < 100 ? 100 - ext.length() : 1;
  base = utf8TruncateBytes(base, maxBaseBytes);
  while (base.length() && (base[base.length() - 1] == ' ' || base[base.length() - 1] == '.')) base.remove(base.length() - 1);
  if (!base.length()) {
    base = sanitizeFatNamePart(id);
    if (!base.length() || base[0] == '.') base = "archive-audio";
    base = utf8TruncateBytes(base, maxBaseBytes);
    while (base.length() && (base[base.length() - 1] == ' ' || base[base.length() - 1] == '.')) base.remove(base.length() - 1);
    if (!base.length()) base = "archive-audio";
  }
  return base + ext;
}
String archiveCatalogPage(const String &query) {
  if (!WiFi.isConnected()) return htmlPageStart() + "<h2>Device is offline</h2><p>Configure Wi-Fi with the on-screen keyboard, then search again.</p><a href='/'>Back</a></body></html>";
  String url = "https://archive.org/advancedsearch.php?q=" + urlEncode(query + " AND mediatype:audio") +
      "&fl[]=identifier&fl[]=title&fl[]=creator&rows=4&output=json";
  String body = secureGet(url, 32768); JsonDocument doc;
  bool parseErr = !body.length() || deserializeJson(doc, body);
  body = "";
  if (parseErr) return htmlPageStart() + "<h2>Search failed</h2><a href='/'>Back</a></body></html>";
  String page = htmlPageStart() + "<h2>Internet Archive results</h2><form action='/catalog'><input name='q' value='" + htmlEscape(query) + "'><button>Search / reload results</button></form><a href='/'>Back</a><form method='POST' action='/reload'><button>Reload SD library</button></form>";
  uint8_t shown = 0;
  uint32_t startedAt = millis();
  for (JsonObject result : doc["response"]["docs"].as<JsonArray>()) {
    if (millis() - startedAt > 20000) break; // bound background search time
    String id = result["identifier"] | ""; if (!id.length()) continue;
    String metaBody = secureGet("https://archive.org/metadata/" + urlEncodePathSegment(id), 131072); JsonDocument meta;
    bool metaErr = !metaBody.length() || deserializeJson(meta, metaBody);
    metaBody = "";
    if (metaErr) continue;
    String license = meta["metadata"]["licenseurl"] | ""; license.toLowerCase();
    if (license.indexOf("creativecommons.org/licenses/") < 0 && license.indexOf("publicdomain") < 0) continue;
    String audioName;
    for (JsonObject file : meta["files"].as<JsonArray>()) {
      String name = file["name"] | ""; String lower = name; lower.toLowerCase();
      if (lower.endsWith(".mp3") || lower.endsWith(".wav")) { audioName = name; break; }
    }
    if (!audioName.length()) continue;
    String title = result["title"] | id, creator = result["creator"] | "";
    String audioUrl = "https://archive.org/download/" + urlEncodePathSegment(id) + "/" + urlEncodePathKeepSlashes(audioName);
    String audioLower = audioName; audioLower.toLowerCase();
    String localName = archiveLocalFileName(creator, title, id, audioLower.endsWith(".wav") ? ".wav" : ".mp3");
    String coverUrl = "https://archive.org/services/img/" + urlEncodePathSegment(id);
    page += "<article><h3>" + htmlEscape(title) + "</h3><p>" + htmlEscape(creator) + "</p><img width='80' src='" + htmlEscape(coverUrl) + "'><form method='POST' action='/download'><input type='hidden' name='url' value='" + htmlEscape(audioUrl) + "'><input type='hidden' name='cover' value='" + htmlEscape(coverUrl) + "'><input type='hidden' name='name' value='" + htmlEscape(localName) + "'><button>Download song and cover to SD</button></form></article><hr>";
    ++shown;
  }
  if (!shown) page += "<p>No downloadable CC/public-domain MP3/WAV found. Try another search.</p>";
  return page + "</body></html>";
}
String radioCatalogPage(const String &query) {
  if (!WiFi.isConnected()) return htmlPageStart() + "<h2>Device is offline</h2><a href='/'>Back</a></body></html>";
  String url = "https://all.api.radio-browser.info/json/stations/search?name=" + urlEncode(query) +
      "&limit=10&hidebroken=true&order=clickcount&reverse=true";
  String body = secureGet(url, 32768); JsonDocument doc;
  if (!body.length() || deserializeJson(doc, body) || !doc.is<JsonArray>()) return htmlPageStart() + "<h2>Radio search failed</h2><a href='/'>Back</a></body></html>";
  String page = htmlPageStart() + "<h2>Radio Browser stations</h2><form action='/radio'><input name='q' value='" + htmlEscape(query) + "'><button>Search / reload</button></form><a href='/'>Back</a><hr>";
  uint8_t shown = 0;
  for (JsonObject station : doc.as<JsonArray>()) {
    String name = station["name"] | "", stream = station["url_resolved"] | "";
    String codec = station["codec"] | ""; codec.toLowerCase();
    if (!stream.length()) stream = station["url"] | "";
    String streamLower = stream; streamLower.toLowerCase();
    bool isPlaylist = streamLower.indexOf(".m3u8") >= 0 || streamLower.indexOf(".m3u") >= 0 || streamLower.indexOf(".pls") >= 0;
    if (codec != "mp3" && codec != "aac" && codec != "aac+" && !isPlaylist) continue;
    if (!name.length() || (!stream.startsWith("http://") && !stream.startsWith("https://"))) continue;
    page += "<article><b>" + htmlEscape(name) + "</b><br>" + htmlEscape(String(station["country"] | "")) +
      " · " + htmlEscape(String(station["codec"] | "")) + " " + String(station["bitrate"] | 0) +
      " kbps<form method='POST' action='/radio/play'><input type='hidden' name='url' value='" + htmlEscape(stream) +
      "'><input type='hidden' name='name' value='" + htmlEscape(name) + "'><input type='hidden' name='uuid' value='" +
      htmlEscape(String(station["stationuuid"] | "")) + "'><button>Play live</button></form></article><hr>";
    ++shown;
  }
  if (!shown) page += "<p>No matching stations found. Try a different search or add a custom stream URL.</p>";
  return page + "</body></html>";
}
String audiusCatalogPage(const String &query) {
  if (!WiFi.isConnected()) return htmlPageStart() + "<h2>Device is offline</h2><a href='/'>Back</a></body></html>";
  String endpoint = "https://api.audius.co/v1/tracks/search?query=" + urlEncode(query) + "&limit=10&sort_method=relevant";
  String body = secureGet(endpoint, 65536); JsonDocument doc;
  if (!body.length() || deserializeJson(doc, body)) return htmlPageStart() + "<h2>Audius search failed</h2><a href='/'>Back</a></body></html>";
  String page = htmlPageStart() + "<h2>Audius tracks</h2><form action='/audius'><input name='q' value='" + htmlEscape(query) + "'><button>Search / reload</button></form><a href='/'>Back</a><hr>";
  uint8_t shown = 0;
  for (JsonObject track : doc["data"].as<JsonArray>()) {
    if (!(track["is_streamable"] | false)) continue;
    String id;
    JsonVariant idVar = track["track_id"];
    if (!idVar.isNull()) id = idVar.as<String>();
    if (!id.length() || id == "null") {
      JsonVariant altVar = track["id"];
      if (!altVar.isNull()) id = altVar.as<String>();
    }
    if (!id.length() || id == "null") continue;
    String title = track["title"] | "";
    String artist = track["user"]["name"] | "Audius artist";
    page += "<article><b>" + htmlEscape(title) + "</b><br>" + htmlEscape(artist) + "<br>" +
      htmlEscape(String(track["license"] | "License not listed")) + "<form method='POST' action='/audius/play'><input type='hidden' name='id' value='" +
      htmlEscape(id) + "'><input type='hidden' name='title' value='" + htmlEscape(title) + "'><input type='hidden' name='artist' value='" +
      htmlEscape(artist) + "'><button>Stream</button></form></article><hr>";
    ++shown;
  }
  if (!shown) page += "<p>No streamable Audius tracks found. Try another search.</p>";
  return page + "</body></html>";
}
String resolveAudiusStream(const String &trackId) {
  if (!WiFi.isConnected() || !trackId.length()) return "";
  String current = "https://api.audius.co/v1/tracks/" + urlEncode(trackId) + "/stream";
  for (uint8_t hop = 0; hop < 3; ++hop) {
    String location;
    int code = httpGet(current, nullptr, nullptr, 0, 5000, 8000, 15000, &location);
    if (code >= 300 && code < 400) {
      if (!location.length()) return "";
      current = location;
      if (current.indexOf("api.audius.co/v1/tracks/") < 0) return current;
    } else {
      return code == HTTP_CODE_OK ? current : String("");
    }
  }
  return current.indexOf("api.audius.co/v1/tracks/") < 0 ? current : String("");
}

struct RadioPreset { const char *id; const char *name; const char *url; };
const RadioPreset radioPresets[] = {
  {"groovesalad", "SomaFM Groove Salad", "https://ice5.somafm.com/groovesalad-128-mp3"},
  {"secretagent", "SomaFM Secret Agent", "https://ice5.somafm.com/secretagent-128-mp3"},
  {"paradise", "Radio Paradise", "http://stream-tx1.radioparadise.com/mp3-128"},
  {"smoothlounge", "SmoothLounge", "http://smoothjazz.cdnstream1.com/2586_128.mp3"},
  {"seventies", "SomaFM Left Coast 70s", "https://ice1.somafm.com/seventies-320-mp3"},
};
constexpr uint8_t radioPresetCount = sizeof(radioPresets) / sizeof(radioPresets[0]);

bool isAudioFileName(String lowerName) {
  lowerName.toLowerCase();
  return lowerName.endsWith(".mp3") || lowerName.endsWith(".wav") || lowerName.endsWith(".flac") ||
         lowerName.endsWith(".m4a") || lowerName.endsWith(".ogg");
}
bool isAllowedUploadName(const String &name) {
  String lower = name; lower.toLowerCase();
  return isAudioFileName(lower) || lower.endsWith(".lrc") || lower.endsWith(".jpg") || lower.endsWith(".jpeg");
}
bool validFatFilename(const String &name) {
  if (!name.length() || name.length() > 100) return false;
  if (name == "." || name == "..") return false;
  if (name[0] == '.' || name[name.length() - 1] == ' ' || name[name.length() - 1] == '.') return false;
  for (size_t i = 0; i < name.length(); ++i) {
    uint8_t c = (uint8_t)name[i];
    if (c < 0x20 || c == 0x7F || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// SD card manager: safe path handling, synchronized SD access, storage info,
// directory listing/pagination, file operations, saved-music library and
// background "Save to SD" download job support.
// ---------------------------------------------------------------------------
SemaphoreHandle_t sdMutex = nullptr;
SemaphoreHandle_t saveMutex = nullptr;
void sdLock() { if (sdMutex) xSemaphoreTake(sdMutex, portMAX_DELAY); }
void sdUnlock() { if (sdMutex) xSemaphoreGive(sdMutex); }
void saveLock() { if (saveMutex) xSemaphoreTake(saveMutex, portMAX_DELAY); }
void saveUnlock() { if (saveMutex) xSemaphoreGive(saveMutex); }

bool isSystemSdName(const String &name) {
  String l = name; l.toLowerCase();
  if (!l.length() || l[0] == '.') return true;
  if (l == "system volume information") return true;
  return l == "wifi.txt" || l == "wifi.json" || l == "config.json" ||
         l == "settings.json" || l == "cbi-config.json" || l == "cbi-player.json";
}
bool isTempSdName(const String &name) {
  String l = name; l.toLowerCase();
  return l.endsWith(".part") || l.endsWith(".tmp");
}
bool isProtectedSdPath(const String &path) {
  if (path == "/" || !path.length()) return true;
  int start = 1;
  while (start < (int)path.length()) {
    int slash = path.indexOf('/', start);
    if (slash < 0) slash = path.length();
    String seg = path.substring(start, slash);
    if (seg == ".." || seg == "." || seg.length() == 0 || isSystemSdName(seg)) return true;
    start = slash + 1;
  }
  return false;
}
bool sdNormalizePath(const String &raw, String &out, bool allowRoot = false) {
  out = "";
  if (!raw.length() || raw.length() > 240) return false;
  for (size_t i = 0; i < raw.length(); ++i) {
    uint8_t c = (uint8_t)raw[i];
    if (c == 0 || c == '\\') return false;
  }
  String p = raw;
  if (p[0] != '/') p = "/" + p;
  while (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
  if (p == "/") {
    if (!allowRoot) return false;
    out = "/";
    return true;
  }
  int start = 1;
  while (start <= (int)p.length()) {
    int slash = p.indexOf('/', start);
    if (slash < 0) slash = p.length();
    String seg = p.substring(start, slash);
    if (!seg.length() || seg == "." || seg == "..") return false;
    if (!validFatFilename(seg) || isSystemSdName(seg)) return false;
    out += "/";
    out += seg;
    start = slash + 1;
  }
  return out.length() > 1;
}
String sdBaseName(const String &path) {
  int slash = path.lastIndexOf('/');
  return slash >= 0 ? path.substring(slash + 1) : path;
}
String sdDirName(const String &path) {
  int slash = path.lastIndexOf('/');
  return slash <= 0 ? String("/") : path.substring(0, slash);
}
String sdJoin(const String &folder, const String &name) {
  return folder == "/" ? String("/") + name : folder + "/" + name;
}
String sdExtLower(const String &name) {
  int dot = name.lastIndexOf('.');
  if (dot < 0) return "";
  String ext = name.substring(dot); ext.toLowerCase();
  return ext;
}
String sdEntryName(File &f) {
  String p = f.path();
  if (!p.length()) p = f.name();
  p = sdPath(p);
  return sdBaseName(p);
}
String sdLrcPathFor(const String &path) {
  int dot = path.lastIndexOf('.');
  String base = dot >= 0 ? path.substring(0, dot) : path;
  return base + ".lrc";
}
bool sdStartsWithPathCI(const String &path, const String &base) {
  // True when path equals base or is inside base (case-insensitive for FAT32).
  if (path.length() < base.length()) return false;
  if (!path.substring(0, base.length()).equalsIgnoreCase(base)) return false;
  return path.length() == base.length() || path[base.length()] == '/';
}
bool sdFindEntryCI(const String &folder, const String &name, String *actualOut = nullptr) {
  File dir = SD.open(folder);
  if (!dir) return false;
  bool found = false; String actual;
  while (true) {
    File f = dir.openNextFile();
    if (!f) break;
    String nm = sdEntryName(f);
    bool eq = nm.equalsIgnoreCase(name);
    f.close();
    if (eq) { found = true; actual = nm; break; }
  }
  dir.close();
  if (found && actualOut) *actualOut = actual;
  return found;
}
bool sdIsDirectory(const String &path) {
  File f = SD.open(path);
  if (!f) return false;
  bool d = f.isDirectory();
  f.close();
  return d;
}
String sdUniqueName(const String &folder, const String &name, bool alsoCheckLrc = false) {
  auto conflict = [&](const String &cand) {
    if (sdFindEntryCI(folder, cand, nullptr)) return true;
    if (alsoCheckLrc) {
      String lrc = sdLrcPathFor(cand);
      String lrcName = sdBaseName(lrc);
      if (sdFindEntryCI(folder, lrcName, nullptr)) return true;
    }
    return false;
  };
  if (!conflict(name)) return name;
  int dot = name.lastIndexOf('.');
  String base = dot > 0 ? name.substring(0, dot) : name;
  String ext = dot > 0 ? name.substring(dot) : "";
  for (int i = 1; i < 1000; ++i) {
    String suffix = "_" + String(i);
    int maxBase = 100 - (int)ext.length() - (int)suffix.length();
    if (maxBase < 1) maxBase = 1;
    String b = utf8TruncateBytes(base, (size_t)maxBase);
    String cand = b + suffix + ext;
    if (!conflict(cand)) return cand;
  }
  return "";
}
uint64_t sdFreeBytes() {
  if (!sdReady) return 0;
  uint64_t total = SD.totalBytes(), used = SD.usedBytes();
  return total > used ? total - used : 0;
}
void sdDeleteTempLocked(const String &path) {
  if (path.length() && SD.exists(path)) SD.remove(path);
}
bool sdRenameRaw(const String &oldPath, const String &newPath) {
  if (oldPath == newPath) return true;
  if (SD.rename(oldPath, newPath)) return true;
  if (oldPath.equalsIgnoreCase(newPath)) {
    // FAT32 may refuse a pure case-change rename; use a same-folder temp name.
    String tmp = sdJoin(sdDirName(oldPath), "cbi_rntmp.tmp");
    if (SD.exists(tmp)) SD.remove(tmp);
    if (SD.rename(oldPath, tmp)) {
      if (SD.rename(tmp, newPath)) return true;
      SD.rename(tmp, oldPath);
    }
  }
  return false;
}

struct SdStats { uint32_t folders = 0, audio = 0, lrc = 0, temp = 0; };
struct SdSavedEntry { String path, name, folder; uint64_t size = 0; bool hasLrc = false; };
struct SdFolderEntry { String path, name; uint8_t depth = 0; };

constexpr uint16_t sdIndexMaxVisited = 2000;
constexpr uint8_t sdIndexMaxDepth = 7;
constexpr uint8_t sdIndexMaxSavedDepth = 6;
constexpr uint8_t sdIndexMaxTrackDepth = 3;
constexpr uint16_t sdIndexMaxSaved = 300;
constexpr uint16_t sdIndexMaxFolders = 219;
constexpr uint16_t sdIndexMaxTempPaths = 400;
constexpr uint16_t sdIndexMaxPending = 512;
constexpr uint32_t sdIndexSliceUs = 3000UL;

// One incremental SD index feeds the library (tracks[]), storage stats,
// "Saved" list, folder picker and temp-file cleanup. It runs in short slices
// from loop() and never holds sdLock() across a yield or a long scan.
struct SdIndexCache {
  bool valid = false;
  bool truncated = false;
  uint32_t updatedAt = 0;
  uint64_t total = 0, used = 0, free = 0;
  SdStats stats;
  std::vector<SdSavedEntry> saved;
  std::vector<SdFolderEntry> folders;
  std::vector<String> tempPaths;
};
SdIndexCache sdIndexCache;
std::atomic<bool> sdIndexDirty{true};
std::atomic<uint32_t> sdIndexGen{0};
uint32_t sdIndexLastFailAt = 0;

struct SdIndexFrame { String path; uint8_t depth = 0; };
struct SdIndexScanState {
  bool active = false;
  bool manual = false;
  uint32_t gen = 0;
  uint16_t visited = 0;
  bool truncated = false;
  SdStats stats;
  uint64_t total = 0, used = 0, free = 0;
  File dir;
  bool dirOpen = false;
  String curPath;
  uint8_t curDepth = 0;
  std::vector<SdIndexFrame> pending;
  std::vector<String> tracksFound;
  std::vector<SdSavedEntry> savedFound;
  std::vector<SdFolderEntry> foldersFound;
  std::vector<String> tempFound;
  std::vector<SdSavedEntry> dirAudios;
  std::vector<String> dirLrcBases;
};
SdIndexScanState sdIndexScan;

void invalidateSdStorageCache(bool clearValues = false) {
  sdIndexGen.fetch_add(1, std::memory_order_acq_rel);
  sdIndexDirty.store(true, std::memory_order_release);
  if (clearValues) {
    sdIndexCache.valid = false;
    sdIndexCache.truncated = false;
    sdIndexCache.updatedAt = 0;
    sdIndexCache.total = sdIndexCache.used = sdIndexCache.free = 0;
    sdIndexCache.stats = SdStats{};
    sdIndexCache.saved.clear();
    sdIndexCache.folders.clear();
    sdIndexCache.tempPaths.clear();
  }
}

void sdIndexCloseDirLocked() {
  if (sdIndexScan.dirOpen) {
    if (sdIndexScan.dir) sdIndexScan.dir.close();
    sdIndexScan.dirOpen = false;
  }
}

void sdIndexFinalizeDirLocked() {
  if (!sdIndexScan.dirAudios.empty()) {
    for (auto &a : sdIndexScan.dirAudios) {
      String base = a.path;
      int dot = base.lastIndexOf('.');
      if (dot >= 0) base = base.substring(0, dot);
      base.toLowerCase();
      for (auto &b : sdIndexScan.dirLrcBases) {
        if (b == base) { a.hasLrc = true; break; }
      }
      if (sdIndexScan.savedFound.size() < sdIndexMaxSaved)
        sdIndexScan.savedFound.push_back(a);
    }
  }
  sdIndexScan.dirAudios.clear();
  sdIndexScan.dirLrcBases.clear();
}

void sdIndexClearScanLocked() {
  sdIndexCloseDirLocked();
  sdIndexScan.active = false;
  sdIndexScan.manual = false;
  sdIndexScan.gen = 0;
  sdIndexScan.visited = 0;
  sdIndexScan.truncated = false;
  sdIndexScan.stats = SdStats{};
  sdIndexScan.total = sdIndexScan.used = sdIndexScan.free = 0;
  sdIndexScan.curPath = "";
  sdIndexScan.curDepth = 0;
  sdIndexScan.pending.clear();
  sdIndexScan.tracksFound.clear();
  sdIndexScan.savedFound.clear();
  sdIndexScan.foldersFound.clear();
  sdIndexScan.tempFound.clear();
  sdIndexScan.dirAudios.clear();
  sdIndexScan.dirLrcBases.clear();
}

bool sdIndexStartLocked(bool manual) {
  sdIndexClearScanLocked();
  if (!sdReady) return false;
  sdIndexScan.active = true;
  sdIndexScan.manual = manual;
  sdIndexScan.gen = sdIndexGen.load(std::memory_order_acquire);
  sdIndexScan.total = SD.totalBytes();
  sdIndexScan.used = SD.usedBytes();
  sdIndexScan.free = sdIndexScan.total > sdIndexScan.used ? sdIndexScan.total - sdIndexScan.used : 0;
  if (sdIndexScan.pending.capacity() < 64) sdIndexScan.pending.reserve(64);
  if (sdIndexScan.tracksFound.capacity() < maxTracks) sdIndexScan.tracksFound.reserve(maxTracks);
  if (sdIndexScan.savedFound.capacity() < sdIndexMaxSaved) sdIndexScan.savedFound.reserve(sdIndexMaxSaved);
  if (sdIndexScan.foldersFound.capacity() < sdIndexMaxFolders) sdIndexScan.foldersFound.reserve(sdIndexMaxFolders);
  if (sdIndexScan.tempFound.capacity() < sdIndexMaxTempPaths) sdIndexScan.tempFound.reserve(sdIndexMaxTempPaths);
  if (sdIndexScan.dirAudios.capacity() < 32) sdIndexScan.dirAudios.reserve(32);
  if (sdIndexScan.dirLrcBases.capacity() < 32) sdIndexScan.dirLrcBases.reserve(32);
  sdIndexScan.pending.push_back({String("/"), 0});
  return true;
}

void processSdIndexScan() {
  if (!sdIndexScan.active) return;
  if (!sdReady) {
    sdLock();
    const bool wasManual = sdIndexScan.manual;
    sdIndexClearScanLocked();
    sdUnlock();
    sdIndexLastFailAt = millis();
    sdIndexDirty.store(true, std::memory_order_release);
    if (wasManual) pendingLibraryRescan.store(true, std::memory_order_release);
    return;
  }
  if (downloadBusy.load(std::memory_order_acquire)) {
    sdLock();
    const bool wasManual = sdIndexScan.manual;
    sdIndexClearScanLocked();
    sdUnlock();
    sdIndexDirty.store(true, std::memory_order_release);
    if (wasManual) pendingLibraryRescan.store(true, std::memory_order_release);
    return;
  }
  bool complete = false, failed = false, outdated = false, commitOk = false;
  uint32_t scanGen = 0;
  sdLock();
  if (!sdReady) failed = true;
  else if (sdIndexScan.gen != sdIndexGen.load(std::memory_order_acquire)) outdated = true;
  else {
    scanGen = sdIndexScan.gen;
    const uint32_t deadlineUs = micros() + sdIndexSliceUs;
    do {
      if (!sdIndexScan.dirOpen) {
        if (sdIndexScan.pending.empty()) { complete = true; break; }
        SdIndexFrame frame = sdIndexScan.pending.back();
        sdIndexScan.pending.pop_back();
        if (frame.depth > sdIndexMaxDepth) { sdIndexScan.truncated = true; continue; }
        sdIndexScan.dir = SD.open(frame.path);
        if (!sdIndexScan.dir) {
          if (frame.path == "/") { failed = true; break; }
          continue;
        }
        if (!sdIndexScan.dir.isDirectory()) {
          sdIndexScan.dir.close();
          if (frame.path == "/") { failed = true; break; }
          continue;
        }
        sdIndexScan.curPath = frame.path;
        sdIndexScan.curDepth = frame.depth;
        sdIndexScan.dirOpen = true;
        sdIndexScan.dirAudios.clear();
        sdIndexScan.dirLrcBases.clear();
      }
      if (sdIndexScan.visited >= sdIndexMaxVisited) {
        sdIndexScan.truncated = true;
        complete = true;
        break;
      }
      File f = sdIndexScan.dir.openNextFile();
      if (!f) {
        sdIndexScan.dir.close();
        sdIndexScan.dirOpen = false;
        sdIndexFinalizeDirLocked();
        continue;
      }
      ++sdIndexScan.visited;
      String nm = sdEntryName(f);
      bool isDir = f.isDirectory();
      uint64_t fsize = isDir ? 0 : (uint64_t)f.size();
      f.close();
      String l = nm; l.toLowerCase();
      bool skip = !nm.length() || nm[0] == '.' || isSystemSdName(nm) || l.endsWith(".miss");
      if (skip) continue;
      if (isDir) {
        uint8_t childDepth = (uint8_t)(sdIndexScan.curDepth + 1);
        if (childDepth > sdIndexMaxDepth) { sdIndexScan.truncated = true; continue; }
        ++sdIndexScan.stats.folders;
        String full = sdJoin(sdIndexScan.curPath, nm);
        if (sdIndexScan.foldersFound.size() < sdIndexMaxFolders)
          sdIndexScan.foldersFound.push_back({full, nm, childDepth});
        else
          sdIndexScan.truncated = true;
        if (sdIndexScan.pending.size() < sdIndexMaxPending)
          sdIndexScan.pending.push_back({full, childDepth});
        else
          sdIndexScan.truncated = true;
      } else {
        String full = sdJoin(sdIndexScan.curPath, nm);
        if (isAudioFileName(l)) {
          ++sdIndexScan.stats.audio;
          if (sdIndexScan.curDepth <= sdIndexMaxSavedDepth &&
              sdIndexScan.savedFound.size() + sdIndexScan.dirAudios.size() < sdIndexMaxSaved) {
            SdSavedEntry a;
            a.path = full; a.name = nm; a.folder = sdIndexScan.curPath;
            a.size = fsize; a.hasLrc = false;
            sdIndexScan.dirAudios.push_back(a);
          }
          if (sdIndexScan.curDepth <= sdIndexMaxTrackDepth && sdIndexScan.tracksFound.size() < maxTracks)
            sdIndexScan.tracksFound.push_back(full);
        } else if (l.endsWith(".lrc")) {
          ++sdIndexScan.stats.lrc;
          if (sdIndexScan.dirLrcBases.size() < 500) {
            String base = full.substring(0, full.length() - 4);
            base.toLowerCase();
            sdIndexScan.dirLrcBases.push_back(base);
          }
        } else if (l.endsWith(".part") || l.endsWith(".tmp")) {
          ++sdIndexScan.stats.temp;
          if (sdIndexScan.tempFound.size() < sdIndexMaxTempPaths)
            sdIndexScan.tempFound.push_back(full);
        }
      }
    } while ((int32_t)(micros() - deadlineUs) < 0);
    if (complete) {
      if (sdIndexScan.dirOpen) {
        sdIndexScan.dir.close();
        sdIndexScan.dirOpen = false;
      }
      sdIndexFinalizeDirLocked();
    }
  }
  if (failed || outdated) {
    sdIndexCloseDirLocked();
    const bool wasManual = sdIndexScan.manual;
    sdIndexClearScanLocked();
    if (failed) {
      sdIndexLastFailAt = millis();
      sdIndexDirty.store(true, std::memory_order_release);
    }
    if (outdated) sdIndexDirty.store(true, std::memory_order_release);
    if (wasManual && (failed || outdated)) pendingLibraryRescan.store(true, std::memory_order_release);
  } else if (complete) {
    std::sort(sdIndexScan.tracksFound.begin(), sdIndexScan.tracksFound.end(), [](const String &a, const String &b) {
      return a.compareTo(b) < 0;
    });
    std::sort(sdIndexScan.savedFound.begin(), sdIndexScan.savedFound.end(), [](const SdSavedEntry &a, const SdSavedEntry &b) {
      int c = strcasecmp(a.folder.c_str(), b.folder.c_str());
      if (c == 0) c = strcasecmp(a.name.c_str(), b.name.c_str());
      return c < 0;
    });
    std::sort(sdIndexScan.foldersFound.begin(), sdIndexScan.foldersFound.end(), [](const SdFolderEntry &a, const SdFolderEntry &b) {
      int c = strcasecmp(a.path.c_str(), b.path.c_str());
      return c < 0;
    });
    size_t n = sdIndexScan.tracksFound.size();
    if (n > maxTracks) n = maxTracks;
    for (size_t i = 0; i < n; ++i) tracks[i] = sdIndexScan.tracksFound[i];
    for (size_t i = n; i < (size_t)trackCount; ++i) tracks[i] = "";
    trackCount = (uint8_t)n;
    if (!trackCount) { selected = 0; currentTrackIndex = 0; }
    else {
      if (selected >= trackCount) selected = (uint8_t)(trackCount - 1);
      if (currentTrackIndex >= trackCount) currentTrackIndex = (uint8_t)(trackCount - 1);
    }
    ++libraryVersion;
    dirty = true;

    sdIndexCache.valid = true;
    sdIndexCache.truncated = sdIndexScan.truncated;
    sdIndexCache.updatedAt = millis();
    sdIndexCache.total = sdIndexScan.total;
    sdIndexCache.used = sdIndexScan.used;
    sdIndexCache.free = sdIndexScan.free;
    sdIndexCache.stats = sdIndexScan.stats;
    sdIndexCache.saved = sdIndexScan.savedFound;
    sdIndexCache.folders = sdIndexScan.foldersFound;
    sdIndexCache.tempPaths = sdIndexScan.tempFound;
    sdIndexClearScanLocked();

    sdIndexDirty.store(false, std::memory_order_release);
    if (sdIndexGen.load(std::memory_order_acquire) != scanGen)
      sdIndexDirty.store(true, std::memory_order_release);
  }
  sdUnlock();
}

enum SdKind : uint8_t { SDK_OTHER = 0, SDK_DIR = 1, SDK_AUDIO = 2, SDK_LRC = 3, SDK_TEXT = 4 };
const char *sdKindName(uint8_t kind) {
  switch (kind) {
    case SDK_DIR: return "dir";
    case SDK_AUDIO: return "audio";
    case SDK_LRC: return "lrc";
    case SDK_TEXT: return "text";
    default: return "other";
  }
}
struct SdListEntry {
  String name, fullPath;
  uint64_t size = 0;
  uint32_t mtime = 0;
  uint8_t kind = SDK_OTHER;
  bool temp = false, hasLrc = false, protectedFlag = false;
  uint32_t count = 0;
};

void sendJsonDoc(int code, const JsonDocument &doc) {
  String body; serializeJson(doc, body);
  server.send(code, "application/json", body);
}
void sendJsonError(int code, const String &error, const String &message) {
  JsonDocument doc; doc["ok"] = false; doc["error"] = error; doc["message"] = message;
  sendJsonDoc(code, doc);
}
String sdMountStatusText() {
  if (sdReady) return "mounted";
  if (sdUserUnmounted) return "unmounted";
  return "error";
}

void apiSdStorage() {
  JsonDocument doc;
  doc["ok"] = true;
  doc["mounted"] = sdReady;
  doc["status"] = sdMountStatusText();
  doc["busy"] = downloadBusy.load();
  const bool scanning = sdReady && (sdIndexScan.active || sdIndexDirty.load());
  const SdIndexCache &snap = sdIndexCache;
  doc["scanning"] = scanning;
  doc["libraryScanning"] = scanning;
  doc["valid"] = snap.valid;
  doc["truncated"] = snap.truncated;
  doc["total"] = snap.total; doc["used"] = snap.used; doc["free"] = snap.free;
  doc["usedPercent"] = snap.total ? (uint32_t)(snap.used * 100ULL / snap.total) : 0;
  doc["folders"] = snap.stats.folders; doc["audioFiles"] = snap.stats.audio;
  doc["lrcFiles"] = snap.stats.lrc; doc["tempFiles"] = snap.stats.temp;
  sendJsonDoc(200, doc);
}

void apiSdList() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD hoặc thẻ đang bị ngắt."); return; }
  String rawPath = server.hasArg("path") ? server.arg("path") : String("/");
  String path;
  if (!sdNormalizePath(rawPath, path, true)) { sendJsonError(400, "bad_path", "Đường dẫn không hợp lệ."); return; }
  String filter = server.hasArg("filter") ? server.arg("filter") : String("all");
  filter.toLowerCase();
  String sort = server.hasArg("sort") ? server.arg("sort") : String("name");
  sort.toLowerCase();
  String order = server.hasArg("order") ? server.arg("order") : String("asc");
  order.toLowerCase();
  String q = server.hasArg("q") ? server.arg("q") : String(""); q.trim(); q.toLowerCase();
  int offset = 0, limit = 48;
  if (server.hasArg("offset")) parseNonNegIntArg(server.arg("offset"), offset);
  if (server.hasArg("limit")) parseNonNegIntArg(server.arg("limit"), limit);
  if (limit < 1) limit = 1;
  if (limit > 50) limit = 50;
  std::vector<SdListEntry> items;
  bool notFound = false, notDir = false;
  sdLock();
  File dir = SD.open(path);
  if (!dir) notFound = true;
  else if (!dir.isDirectory()) notDir = true;
  if (!notFound && !notDir) {
    while (true) {
      File f = dir.openNextFile();
      if (!f) break;
      String nm = sdEntryName(f);
      String l = nm; l.toLowerCase();
      if (!nm.length() || nm[0] == '.' || isSystemSdName(nm) || l.endsWith(".miss")) { f.close(); continue; }
      bool isDir = f.isDirectory();
      SdListEntry e;
      e.name = nm; e.fullPath = sdJoin(path, nm);
      e.size = isDir ? 0 : (uint64_t)f.size();
      e.mtime = (uint32_t)f.getLastWrite();
      e.temp = !isDir && isTempSdName(nm);
      e.protectedFlag = isSystemSdName(nm);
      if (isDir) e.kind = SDK_DIR;
      else if (e.temp) { e.kind = SDK_OTHER; }
      else if (isAudioFileName(l)) e.kind = SDK_AUDIO;
      else if (l.endsWith(".lrc")) e.kind = SDK_LRC;
      else if (l.endsWith(".txt")) e.kind = SDK_TEXT;
      else e.kind = SDK_OTHER;
      f.close();
      bool match = true;
      if (filter == "audio") match = e.kind == SDK_AUDIO;
      else if (filter == "lrc") match = e.kind == SDK_LRC;
      else if (filter == "dir") match = e.kind == SDK_DIR;
      else if (filter == "temp") match = e.temp;
      else if (filter == "other") match = e.kind == SDK_OTHER && !e.temp;
      if (match && q.length()) {
        String nl = nm; nl.toLowerCase();
        match = nl.indexOf(q) >= 0;
      }
      if (match) items.push_back(e);
    }
    dir.close();
    std::sort(items.begin(), items.end(), [&](const SdListEntry &a, const SdListEntry &b) {
      int cmp = 0;
      if (sort == "size") {
        cmp = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0);
        if (cmp == 0) cmp = strcasecmp(a.name.c_str(), b.name.c_str());
      } else if (sort == "type") {
        cmp = (int)a.kind - (int)b.kind;
        if (cmp == 0) cmp = strcasecmp(a.name.c_str(), b.name.c_str());
      } else if (sort == "newest") {
        cmp = a.mtime < b.mtime ? -1 : (a.mtime > b.mtime ? 1 : 0);
        if (cmp == 0) cmp = strcasecmp(a.name.c_str(), b.name.c_str());
      } else {
        cmp = strcasecmp(a.name.c_str(), b.name.c_str());
        if (cmp == 0) cmp = a.name.compareTo(b.name);
      }
      return order == "desc" ? cmp > 0 : cmp < 0;
    });
  }
  uint32_t total = 0;
  std::vector<SdListEntry> page;
  if (!notFound && !notDir) {
    total = (uint32_t)items.size();
    if (offset > (int)total) offset = (int)total;
    int end = offset + limit;
    if (end > (int)total) end = (int)total;
    for (int i = offset; i < end; ++i) page.push_back(items[i]);
    // Expensive details (lrc lookup, folder child count) only for the returned page,
    // capped with a time budget so HTTP responses never stall or drop the client.
    const uint32_t detailDeadlineMs = millis() + 180UL;
    uint16_t detailYield = 0;
    for (auto &e : page) {
      if ((int32_t)(millis() - detailDeadlineMs) >= 0) break;
      if ((++detailYield & 0x07) == 0) yield();
      if (e.kind == SDK_AUDIO) e.hasLrc = SD.exists(sdLrcPathFor(e.fullPath));
      else if (e.kind == SDK_DIR) {
        File d = SD.open(e.fullPath);
        if (d) {
          uint16_t childYield = 0;
          while (e.count < 60 && (int32_t)(millis() - detailDeadlineMs) < 0) {
            File c = d.openNextFile();
            if (!c) break;
            if ((++childYield & 0x1F) == 0) yield();
            String nm = sdEntryName(c);
            String nl = nm; nl.toLowerCase();
            bool ok = nm.length() && nm[0] != '.' && !isSystemSdName(nm) && !nl.endsWith(".miss");
            c.close();
            if (ok) ++e.count;
          }
          d.close();
        }
      }
    }
  }
  sdUnlock();
  if (notFound) { sendJsonError(404, "not_found", "Không tìm thấy thư mục."); return; }
  if (notDir) { sendJsonError(400, "not_dir", "Đường dẫn không phải thư mục."); return; }
  JsonDocument doc;
  doc["ok"] = true; doc["path"] = path; doc["parent"] = path == "/" ? String("/") : sdDirName(path);
  doc["filter"] = filter; doc["sort"] = sort; doc["order"] = order; doc["q"] = q;
  doc["total"] = total; doc["offset"] = offset; doc["limit"] = limit;
  doc["hasMore"] = (offset + (int)page.size()) < (int)total;
  JsonArray arr = doc["entries"].to<JsonArray>();
  for (auto &e : page) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = e.name; o["path"] = e.fullPath; o["kind"] = sdKindName(e.kind);
    o["isDir"] = e.kind == SDK_DIR; o["size"] = e.size; o["mtime"] = e.mtime;
    o["temp"] = e.temp; o["hasLrc"] = e.hasLrc; o["protected"] = e.protectedFlag;
    o["count"] = e.count; o["ext"] = sdExtLower(e.name);
  }
  sendJsonDoc(200, doc);
}

void apiSdFolders() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  std::vector<String> excludes;
  if (server.hasArg("exclude") && server.arg("exclude").length()) {
    String rawEx = server.arg("exclude");
    int pos = 0;
    while (pos < (int)rawEx.length()) {
      int sc = rawEx.indexOf(';', pos);
      if (sc < 0) sc = rawEx.length();
      String seg = rawEx.substring(pos, sc); seg.trim();
      if (seg.length()) {
        String np;
        if (sdNormalizePath(seg, np, false)) excludes.push_back(np);
      }
      pos = sc + 1;
    }
  }
  const bool scanning = sdIndexScan.active || sdIndexDirty.load();
  const bool valid = sdIndexCache.valid;
  std::vector<SdFolderEntry> out;
  out.push_back({"/", "Thẻ SD", 0});
  if (valid) {
    for (const auto &f : sdIndexCache.folders) {
      if (out.size() >= 220) break;
      bool excluded = false;
      for (const auto &ex : excludes) if (ex.length() && sdStartsWithPathCI(f.path, ex)) { excluded = true; break; }
      if (!excluded) out.push_back(f);
    }
  }
  JsonDocument doc; doc["ok"] = true;
  doc["scanning"] = scanning; doc["valid"] = valid;
  JsonArray arr = doc["folders"].to<JsonArray>();
  for (auto &f : out) {
    JsonObject o = arr.add<JsonObject>();
    o["path"] = f.path; o["name"] = f.name; o["depth"] = f.depth;
  }
  sendJsonDoc(200, doc);
}

// ---- Saved music library (Part 2) ----
void apiSavedList() {
  JsonDocument doc;
  doc["ok"] = true; doc["mounted"] = sdReady; doc["status"] = sdMountStatusText();
  String q = server.hasArg("q") ? server.arg("q") : String(""); q.trim(); q.toLowerCase();
  String folderFilter = server.hasArg("folder") ? server.arg("folder") : String("");
  const bool scanning = sdReady && (sdIndexScan.active || sdIndexDirty.load());
  const bool valid = sdIndexCache.valid;
  doc["scanning"] = scanning; doc["valid"] = valid; doc["truncated"] = sdIndexCache.truncated;
  std::vector<String> folders;
  JsonArray arr = doc["items"].to<JsonArray>();
  uint32_t total = 0;
  if (sdReady && valid) {
    for (const auto &e : sdIndexCache.saved) {
      bool known = false;
      for (const auto &f : folders) if (f == e.folder) { known = true; break; }
      if (!known) folders.push_back(e.folder);
      if (folderFilter.length() && e.folder != folderFilter) continue;
      if (q.length()) { String nl = e.name; nl.toLowerCase(); if (nl.indexOf(q) < 0) continue; }
      JsonObject o = arr.add<JsonObject>();
      o["path"] = e.path; o["name"] = e.name; o["folder"] = e.folder; o["size"] = e.size;
      o["hasLrc"] = e.hasLrc;
      o["playing"] = (isPlaying && !radioMode && currentTrackPath.length() && currentTrackPath == e.path);
      ++total;
    }
  }
  std::sort(folders.begin(), folders.end(), [](const String &a, const String &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
  JsonArray fArr = doc["folders"].to<JsonArray>();
  for (auto &f : folders) fArr.add(f);
  doc["total"] = total;
  sendJsonDoc(200, doc);
}

// ---- Safe recursive copy/delete helpers (caller holds sdLock) ----
bool sdCopyFileRaw(const String &src, const String &dst) {
  if (SD.exists(dst)) return false;
  uint8_t *buf = (uint8_t *)malloc(4096);
  if (!buf) return false;
  File in = SD.open(src, FILE_READ);
  if (!in) { free(buf); return false; }
  String temp = dst + ".part";
  if (SD.exists(temp)) SD.remove(temp);
  File out = SD.open(temp, FILE_WRITE);
  if (!out) { in.close(); free(buf); return false; }
  bool ok = true; uint32_t copied = 0;
  for (;;) {
    size_t n = in.read(buf, 4096);
    if (n == 0) break;
    if (out.write(buf, n) != n) { ok = false; break; }
    copied += (uint32_t)n;
    if ((copied & 0xFFFF) < 4096) vTaskDelay(1);
  }
  in.close(); out.close(); free(buf);
  if (!ok) { if (SD.exists(temp)) SD.remove(temp); return false; }
  if (!SD.rename(temp, dst)) { if (SD.exists(temp)) SD.remove(temp); return false; }
  return true;
}
bool sdDeleteRecursiveLocked(const String &path, uint8_t depth) {
  if (depth > 8) return false;
  if (!SD.exists(path)) return false;
  if (!sdIsDirectory(path)) return SD.remove(path);
  File dir = SD.open(path);
  if (!dir) return false;
  std::vector<String> children;
  while (children.size() < 2000) {
    File f = dir.openNextFile();
    if (!f) break;
    String nm = sdEntryName(f);
    f.close();
    if (nm.length() && nm != "." && nm != "..") children.push_back(nm);
  }
  dir.close();
  bool ok = true;
  for (auto &nm : children) {
    String child = sdJoin(path, nm);
    if (!sdDeleteRecursiveLocked(child, depth + 1)) ok = false;
  }
  if (ok) ok = SD.rmdir(path);
  return ok;
}
bool sdCopyTreeLocked(const String &src, const String &dst, uint8_t depth) {
  if (depth > 8) return false;
  if (!sdIsDirectory(src)) return sdCopyFileRaw(src, dst);
  if (!SD.mkdir(dst.c_str())) return false;
  File dir = SD.open(src);
  if (!dir) return false;
  std::vector<String> children;
  while (children.size() < 2000) {
    File f = dir.openNextFile();
    if (!f) break;
    String nm = sdEntryName(f);
    String l = nm; l.toLowerCase();
    bool skip = !nm.length() || nm[0] == '.' || isSystemSdName(nm) || l.endsWith(".miss");
    f.close();
    if (!skip) children.push_back(nm);
  }
  dir.close();
  for (auto &nm : children) {
    String s = sdJoin(src, nm), d = sdJoin(dst, nm);
    bool ok = sdCopyTreeLocked(s, d, depth + 1);
    if (!ok) { sdDeleteRecursiveLocked(dst, 0); return false; }
  }
  return true;
}
bool sdPathSizeLocked(const String &path, uint64_t &total, uint8_t depth, uint16_t &visited) {
  if (depth > 8 || visited > 4000) return false;
  if (!sdIsDirectory(path)) {
    File f = SD.open(path, FILE_READ);
    if (!f) return false;
    total += (uint64_t)f.size(); f.close(); ++visited;
    return true;
  }
  File dir = SD.open(path);
  if (!dir) return false;
  std::vector<String> subdirs;
  while (visited <= 4000) {
    File f = dir.openNextFile();
    if (!f) break;
    ++visited;
    String nm = sdEntryName(f); bool isDir = f.isDirectory(); f.close();
    String l = nm; l.toLowerCase();
    bool skip = !nm.length() || nm[0] == '.' || isSystemSdName(nm) || l.endsWith(".miss");
    if (skip) continue;
    if (isDir) subdirs.push_back(sdJoin(path, nm));
    else {
      File child = SD.open(sdJoin(path, nm), FILE_READ);
      if (child) { total += (uint64_t)child.size(); child.close(); }
    }
  }
  dir.close();
  for (auto &p : subdirs)
    if (!sdPathSizeLocked(p, total, (uint8_t)(depth + 1), visited)) return false;
  return true;
}

// Returns newline separated paths from a POST argument, validated by caller.
std::vector<String> splitSdPathsArg(const String &raw) {
  std::vector<String> out;
  int start = 0;
  while (start < (int)raw.length()) {
    int nl = raw.indexOf('\n', start);
    if (nl < 0) nl = raw.length();
    String p = raw.substring(start, nl); p.trim();
    if (p.length()) out.push_back(p);
    start = nl + 1;
  }
  return out;
}
void stopLocalPlaybackForSdOp() {
  if (isPlaying && !radioMode) stopTrack();
}

void apiSdMkdir() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
  String raw;
  if (server.hasArg("path")) raw = server.arg("path");
  else {
    String parent, name = server.arg("name");
    if (!server.hasArg("parent") || !server.hasArg("name") ||
        !sdNormalizePath(server.arg("parent"), parent, true) || !validFatFilename(name) || isSystemSdName(name)) {
      sendJsonError(400, "bad_name", "Tên thư mục không hợp lệ."); return;
    }
    raw = sdJoin(parent, name);
  }
  String path;
  if (!sdNormalizePath(raw, path, false)) { sendJsonError(400, "bad_path", "Tên/đường dẫn thư mục không hợp lệ."); return; }
  stopLocalPlaybackForSdOp();
  sdLock();
  bool parentMissing = false, conflict = false, ok = false;
  String parent = sdDirName(path), name = sdBaseName(path);
  if (!sdIsDirectory(parent)) parentMissing = true;
  else if (sdFindEntryCI(parent, name, nullptr)) conflict = true;
  else ok = SD.mkdir(path.c_str());
  sdUnlock();
  if (parentMissing) { sendJsonError(404, "no_parent", "Thư mục cha không tồn tại."); return; }
  if (conflict) { sendJsonError(409, "exists", "Đã có tệp/thư mục cùng tên."); return; }
  if (!ok) { sendJsonError(500, "mkdir_failed", "Không tạo được thư mục."); return; }
  invalidateSdStorageCache();
  JsonDocument doc; doc["ok"] = true; doc["path"] = path;
  sendJsonDoc(200, doc);
}

void apiSdRename() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
  String path, newName = server.arg("name"); newName.trim();
  if (!sdNormalizePath(server.arg("path"), path, false)) { sendJsonError(400, "bad_path", "Đường dẫn không hợp lệ."); return; }
  if (isProtectedSdPath(path)) { sendJsonError(403, "protected", "Không thể đổi tên tệp/thư mục hệ thống."); return; }
  if (!validFatFilename(newName) || isSystemSdName(newName) || isTempSdName(newName)) {
    sendJsonError(400, "bad_name", "Tên mới không hợp lệ."); return;
  }
  String parent = sdDirName(path);
  String oldName = sdBaseName(path);
  bool isDir = false;
  stopLocalPlaybackForSdOp();
  sdLock();
  String actualOld;
  if (!sdFindEntryCI(parent, oldName, &actualOld)) { sdUnlock(); sendJsonError(404, "not_found", "Không tìm thấy tệp/thư mục."); return; }
  String oldPath = sdJoin(parent, actualOld);
  isDir = sdIsDirectory(oldPath);
  if (!isDir) {
    String oldExt = sdExtLower(actualOld);
    String newLower = newName; newLower.toLowerCase();
    if (oldExt.length() && !newLower.endsWith(oldExt)) {
      sdUnlock(); sendJsonError(400, "keep_ext", "Phải giữ nguyên phần mở rộng tệp."); return;
    }
  }
  bool hasLrcSibling = false; String lrcActual;
  if (!isDir && isAudioFileName(oldName)) {
    String lrcName = sdBaseName(sdLrcPathFor(oldPath));
    hasLrcSibling = sdFindEntryCI(parent, lrcName, &lrcActual);
  }
  bool renameLrc = hasLrcSibling && (!server.hasArg("renameLrc") || argEnabled(server.arg("renameLrc")));
  String newPath = sdJoin(parent, newName);
  String conflictActual;
  if (sdFindEntryCI(parent, newName, &conflictActual) && conflictActual != actualOld) {
    sdUnlock(); sendJsonError(409, "exists", "Đã có tệp/thư mục cùng tên."); return;
  }
  if (sdFindEntryCI(parent, newName, &conflictActual) && conflictActual == actualOld && newName != actualOld) {
    // Pure case change: still handled by sdRenameRaw; no extra conflict.
  }
  bool ok = sdRenameRaw(oldPath, newPath);
  bool lrcOk = true;
  if (ok && renameLrc) {
    String newLrcName = sdBaseName(sdLrcPathFor(newPath));
    lrcOk = sdRenameRaw(sdJoin(parent, lrcActual), sdJoin(parent, newLrcName));
    if (!lrcOk) sdRenameRaw(newPath, oldPath);
  }
  sdUnlock();
  if (!ok) { sendJsonError(500, "rename_failed", "Không đổi tên được (tên có thể không hợp lệ trên FAT32)."); return; }
  if (!lrcOk) { sendJsonError(500, "lrc_rename_failed", "Đã hoàn tác: không đổi tên được file .lrc đi kèm."); return; }
  invalidateSdStorageCache();
  pendingLibraryRescan = true;
  JsonDocument doc; doc["ok"] = true; doc["path"] = newPath;
  doc["renamedLrc"] = renameLrc && lrcOk;
  sendJsonDoc(200, doc);
}

void apiSdMoveOrCopy(bool isCopy) {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
  std::vector<String> rawPaths = splitSdPathsArg(server.arg("paths"));
  String dest;
  if (!rawPaths.size()) { sendJsonError(400, "no_paths", "Chưa chọn tệp/thư mục."); return; }
  if (!sdNormalizePath(server.arg("dest"), dest, true)) { sendJsonError(400, "bad_dest", "Thư mục đích không hợp lệ."); return; }
  std::vector<String> srcPaths;
  for (auto &rp : rawPaths) {
    String p;
    if (!sdNormalizePath(rp, p, false)) { sendJsonError(400, "bad_path", "Đường dẫn không hợp lệ."); return; }
    if (isProtectedSdPath(p)) { sendJsonError(403, "protected", "Không thể thao tác tệp/thư mục hệ thống."); return; }
    srcPaths.push_back(p);
  }
  stopLocalPlaybackForSdOp();
  sdLock();
  if (!sdIsDirectory(dest)) { sdUnlock(); sendJsonError(404, "no_dest", "Thư mục đích không tồn tại."); return; }
  struct Op { String src, srcActual, dst, dstActual; };
  std::vector<Op> ops;
  String errorCode, errorMsg; int errorStatus = 0;
  for (auto &p : srcPaths) {
    String parent = sdDirName(p), name = sdBaseName(p), actual;
    if (!sdFindEntryCI(parent, name, &actual)) { errorStatus = 404; errorCode = "not_found"; errorMsg = "Không tìm thấy: " + name; break; }
    String src = sdJoin(parent, actual);
    bool isDir = sdIsDirectory(src);
    if (isDir && sdStartsWithPathCI(dest, src)) { errorStatus = 400; errorCode = "into_self"; errorMsg = "Không thể sao chép/di chuyển thư mục vào thư mục con của chính nó."; break; }
    if (sdDirName(src).equalsIgnoreCase(dest) && !isCopy) { errorStatus = 400; errorCode = "same_folder"; errorMsg = "Mục đã ở trong thư mục này: " + actual; break; }
    String existing;
    if (sdFindEntryCI(dest, actual, &existing)) { errorStatus = 409; errorCode = "exists"; errorMsg = "Đã có mục cùng tên trong thư mục đích: " + actual; break; }
    Op op; op.src = src; op.srcActual = actual; op.dst = sdJoin(dest, actual);
    if (sdIsDirectory(op.dst)) { errorStatus = 409; errorCode = "exists"; errorMsg = "Đã có thư mục cùng tên trong thư mục đích."; break; }
    ops.push_back(op);
  }
  if (errorStatus) { sdUnlock(); sendJsonError(errorStatus, errorCode, errorMsg); return; }
  if (isCopy) {
    uint64_t total = 0; uint16_t visited = 0;
    for (auto &op : ops) {
      if (!sdPathSizeLocked(op.src, total, 0, visited)) { sdUnlock(); sendJsonError(500, "size_failed", "Không đọc được dung lượng nguồn."); return; }
    }
    uint64_t free = sdFreeBytes();
    if (total + 65536ULL > free) {
      sdUnlock();
      JsonDocument doc; doc["ok"] = false; doc["error"] = "card_full";
      doc["message"] = "Thẻ SD không đủ dung lượng trống."; doc["required"] = total; doc["free"] = free;
      sendJsonDoc(507, doc); return;
    }
  }
  std::vector<Op> done;
  bool failed = false; String failedName;
  for (auto &op : ops) {
    bool ok = isCopy ? sdCopyTreeLocked(op.src, op.dst, 0) : sdRenameRaw(op.src, op.dst);
    if (!ok) { failed = true; failedName = op.srcActual; break; }
    done.push_back(op);
  }
  if (failed) {
    // Roll back this request so a partial batch is not left behind.
    for (auto it = done.rbegin(); it != done.rend(); ++it) {
      if (isCopy) sdDeleteRecursiveLocked(it->dst, 0); else sdRenameRaw(it->dst, it->src);
    }
    if (isCopy) {
      for (auto &op : ops) if (op.dst != "") { /* destination of failed copy cleaned by helper */ }
    }
  }
  sdUnlock();
  if (failed) { sendJsonError(500, isCopy ? "copy_failed" : "move_failed", "Thao tác thất bại: " + failedName); return; }
  invalidateSdStorageCache();
  pendingLibraryRescan = true;
  JsonDocument doc; doc["ok"] = true; doc["count"] = (int)done.size();
  sendJsonDoc(200, doc);
}

void apiSdDelete() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
  std::vector<String> rawPaths = splitSdPathsArg(server.arg("paths"));
  if (!rawPaths.size()) { sendJsonError(400, "no_paths", "Chưa chọn tệp/thư mục."); return; }
  bool deleteLrc = server.hasArg("deleteLrc") && argEnabled(server.arg("deleteLrc"));
  std::vector<String> paths;
  for (auto &rp : rawPaths) {
    String p;
    if (!sdNormalizePath(rp, p, false)) { sendJsonError(400, "bad_path", "Đường dẫn không hợp lệ."); return; }
    if (isProtectedSdPath(p)) { sendJsonError(403, "protected", "Không thể xóa tệp/thư mục hệ thống."); return; }
    paths.push_back(p);
  }
  stopLocalPlaybackForSdOp();
  sdLock();
  int deleted = 0; bool anyLibraryChange = false;
  JsonDocument doc; doc["ok"] = true;
  JsonArray errors = doc["errors"].to<JsonArray>();
  for (auto &p : paths) {
    String parent = sdDirName(p), name = sdBaseName(p), actual;
    if (!sdFindEntryCI(parent, name, &actual)) {
      JsonObject e = errors.add<JsonObject>(); e["path"] = p; e["error"] = "not_found"; continue;
    }
    String full = sdJoin(parent, actual);
    bool isDir = sdIsDirectory(full);
    String lower = actual; lower.toLowerCase();
    bool libFile = isDir || isAudioFileName(lower) || lower.endsWith(".lrc");
    bool ok = sdDeleteRecursiveLocked(full, 0);
    if (!ok) { JsonObject e = errors.add<JsonObject>(); e["path"] = p; e["error"] = "delete_failed"; continue; }
    if (!isDir && isAudioFileName(lower) && deleteLrc) {
      String lrc = sdLrcPathFor(full), lrcActual;
      String lrcName = sdBaseName(lrc);
      if (sdFindEntryCI(sdDirName(lrc), lrcName, &lrcActual)) SD.remove(sdJoin(sdDirName(lrc), lrcActual));
      String miss = lrc + ".miss";
      if (SD.exists(miss)) SD.remove(miss);
      if (SD.exists(miss)) SD.remove(miss);
    }
    if (!isDir && lower.endsWith(".lrc")) {
      String miss = full + ".miss";
      if (SD.exists(miss)) SD.remove(miss);
    }
    ++deleted;
    if (libFile) anyLibraryChange = true;
  }
  sdUnlock();
  if (deleted > 0) invalidateSdStorageCache();
  if (deleted > 0 && anyLibraryChange) pendingLibraryRescan = true;
  doc["deleted"] = deleted;
  doc["ok"] = deleted > 0 || errors.size() == 0;
  sendJsonDoc(deleted > 0 ? 200 : 404, doc);
}

void apiSdCleanTemp() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, không thể dọn tệp tạm."); return; }
  if (!sdIndexCache.valid || sdIndexDirty.load() || sdIndexScan.active) {
    invalidateSdStorageCache();
    JsonDocument doc; doc["ok"] = true; doc["pending"] = true; doc["scanning"] = true;
    doc["deleted"] = 0; doc["freed"] = 0;
    doc["message"] = "Đang quét thẻ SD, vui lòng thử lại sau ít giây.";
    sendJsonDoc(202, doc); return;
  }
  stopLocalPlaybackForSdOp();
  std::vector<String> temps = sdIndexCache.tempPaths;
  int deleted = 0; uint64_t freed = 0;
  sdLock();
  for (auto &p : temps) {
    if (sdReady && SD.exists(p) && !sdIsDirectory(p)) {
      File f = SD.open(p, FILE_READ);
      size_t sz = f ? f.size() : 0;
      if (f) f.close();
      if (SD.remove(p)) { ++deleted; freed += sz; }
    }
  }
  sdUnlock();
  if (deleted > 0) invalidateSdStorageCache();
  JsonDocument doc; doc["ok"] = true; doc["deleted"] = deleted; doc["freed"] = freed;
  sendJsonDoc(200, doc);
}

void apiSdPreview() {
  if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
  String path;
  if (!sdNormalizePath(server.arg("path"), path, false) || isProtectedSdPath(path)) {
    sendJsonError(400, "bad_path", "Đường dẫn không hợp lệ."); return;
  }
  String lower = path; lower.toLowerCase();
  if (!lower.endsWith(".lrc") && !lower.endsWith(".txt")) {
    sendJsonError(400, "bad_type", "Chỉ xem trước được tệp .lrc hoặc .txt."); return;
  }
  sdLock();
  String parent = sdDirName(path), name = sdBaseName(path), actual;
  if (!sdFindEntryCI(parent, name, &actual)) { sdUnlock(); sendJsonError(404, "not_found", "Không tìm thấy tệp."); return; }
  String full = sdJoin(parent, actual);
  if (sdIsDirectory(full)) { sdUnlock(); sendJsonError(400, "is_dir", "Đây là thư mục."); return; }
  File f = SD.open(full, FILE_READ);
  if (!f) { sdUnlock(); sendJsonError(500, "open_failed", "Không mở được tệp."); return; }
  size_t size = f.size();
  if (size >= 65536) { f.close(); sdUnlock(); sendJsonError(413, "too_big", "Tệp quá lớn để xem trước (tối đa 64 KB)."); return; }
  String text; text.reserve(size + 1);
  char buf[256];
  while (f.available()) {
    size_t n = f.readBytes(buf, sizeof(buf));
    if (!n) break;
    text.concat(buf, n);
  }
  f.close(); sdUnlock();
  // Drop raw control/NUL bytes so JSON.parse() on the web side never breaks.
  String safeText; safeText.reserve(text.length());
  for (size_t i = 0; i < text.length(); ++i) {
    uint8_t c = (uint8_t)text[i];
    if (c == '\t' || c == '\n' || c == '\r' || (c >= 0x20 && c <= 0x7E)) safeText += char(c);
    else if (c >= 0x80) safeText += char(c); // keep UTF-8 bytes (e.g. Vietnamese)
    else safeText += ' ';
  }
  JsonDocument doc; doc["ok"] = true; doc["path"] = full; doc["name"] = actual;
  doc["size"] = (uint32_t)size; doc["ext"] = sdExtLower(actual); doc["text"] = safeText;
  sendJsonDoc(200, doc);
}

void apiSdDownloadFile() {
  if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD."); return; }
  if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống lên SD, thử lại sau."); return; }
  String path;
  if (!sdNormalizePath(server.arg("path"), path, false) || isProtectedSdPath(path)) {
    server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ."); return;
  }
  stopLocalPlaybackForSdOp();
  sdLock();
  String parent = sdDirName(path), name = sdBaseName(path), actual;
  if (!sdFindEntryCI(parent, name, &actual)) { sdUnlock(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy tệp."); return; }
  String full = sdJoin(parent, actual);
  if (sdIsDirectory(full)) { sdUnlock(); server.send(400, "text/plain; charset=utf-8", "Không thể tải thư mục."); return; }
  File f = SD.open(full, FILE_READ);
  if (!f) { sdUnlock(); server.send(500, "text/plain; charset=utf-8", "Không mở được tệp."); return; }
  size_t size = f.size();
  uint8_t *buf = (uint8_t *)malloc(4096);
  if (!buf) { f.close(); sdUnlock(); server.send(500, "text/plain; charset=utf-8", "Hết bộ nhớ."); return; }
  String ext = sdExtLower(actual);
  String dlName = actual;
  String safeName;
  for (size_t i = 0; i < dlName.length(); ++i) {
    uint8_t c = (uint8_t)dlName[i];
    if ((c >= 0x20 && c <= 0x7E) && c != '"' && c != '\\' && c != '/') safeName += char(c);
    else safeName += '_';
  }
  safeName.trim();
  if (!safeName.length() || safeName[0] == '.') safeName = String("sd-file") + ext;
  server.setContentLength(size);
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + safeName + "\"");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/octet-stream", "");
  size_t remaining = size;
  while (remaining > 0 && server.client().connected()) {
    size_t want = remaining > 4096 ? 4096 : remaining;
    size_t got = f.read(buf, want);
    if (!got) break;
    server.sendContent((const char *)buf, got);
    remaining -= got;
    vTaskDelay(1);
  }
  f.close(); free(buf); sdUnlock();
}

// ---- SD manager upload handler support ----
constexpr uint8_t maxSdUploadResults = 8;
struct SdUploadResult { String name, path; uint64_t size = 0; bool ok = false; String error; };
SdUploadResult sdUploadResults[maxSdUploadResults];
uint8_t sdUploadResultCount = 0;
bool sdUploadRequestActive = false;
File sdUploadFile;
String sdUploadTemp, sdUploadFinal, sdUploadErr, sdUploadFolder, sdUploadName;
uint64_t sdUploadBytes = 0;
uint64_t sdUploadFreeBefore = 0;
bool sdUploadFailed = true, sdUploadActive = false;

// ---- Save-to-SD (Part 1) background job helpers ----
enum SavePhase : uint8_t { SAVE_IDLE = 0, SAVE_QUEUED, SAVE_RUNNING, SAVE_DONE, SAVE_ERROR, SAVE_CANCELED };
enum SaveErrCode : uint8_t { SAVE_E_OK = 0, SAVE_E_UNSUPPORTED, SAVE_E_LIVE, SAVE_E_FULL, SAVE_E_TOO_LARGE };
struct SaveJobState {
  uint8_t phase = SAVE_IDLE;
  String message, name, folder, finalName, url;
  uint32_t bytes = 0, total = 0;
  bool lyricSaved = false, coverSaved = false;
};
SaveJobState saveJob;
struct SaveRequestData { String folder, filename, lyricText, lyricUrl, coverUrl; bool withLyric = false, withCover = false, overwrite = false; };
SaveRequestData saveRequest;
std::atomic<uint32_t> saveProgressBytes{0}, saveProgressTotal{0};
std::atomic<bool> saveJobActive{false};
std::atomic<bool> saveCancelPending{false};
constexpr uint32_t saveMaxBytes = 25UL * 1024 * 1024;

void saveJobReset(const String &url, const String &folder, const String &name) {
  saveLock();
  saveJob.phase = SAVE_QUEUED; saveJob.message = ""; saveJob.name = name;
  saveJob.folder = folder; saveJob.finalName = ""; saveJob.url = url;
  saveJob.bytes = 0; saveJob.total = 0; saveJob.lyricSaved = false; saveJob.coverSaved = false;
  saveUnlock();
  saveProgressBytes.store(0); saveProgressTotal.store(0);
}
void saveJobFinish(uint8_t phase, const String &message, const String &finalName = "", bool lyricSaved = false, bool coverSaved = false) {
  saveLock();
  saveJob.phase = phase;
  if (message.length()) saveJob.message = message;
  if (finalName.length()) saveJob.finalName = finalName;
  if (phase == SAVE_DONE) { saveJob.lyricSaved = lyricSaved; saveJob.coverSaved = coverSaved; }
  saveUnlock();
}

String saveUrlProblem(const String &url) {
  if (!url.length()) return "no_source";
  if (!url.startsWith("http://") && !url.startsWith("https://")) return "bad_scheme";
  String path = url;
  int q = path.indexOf('?'); if (q >= 0) path = path.substring(0, q);
  int h = path.indexOf('#'); if (h >= 0) path = path.substring(0, h);
  String l = path; l.toLowerCase();
  if (l.endsWith(".m3u8") || l.endsWith(".m3u") || l.endsWith(".pls") || l.indexOf(".m3u8") >= 0) return "hls_playlist";
  return "";
}
String saveExtFromContentType(const String &ctIn) {
  String ct = ctIn; ct.toLowerCase();
  int semi = ct.indexOf(';'); if (semi >= 0) ct = ct.substring(0, semi);
  ct.trim();
  if (ct == "audio/mpeg" || ct == "audio/mp3" || ct == "audio/x-mp3") return ".mp3";
  if (ct == "audio/mp4" || ct == "audio/x-m4a" || ct == "audio/m4a" || ct == "video/mp4" || ct == "application/mp4") return ".m4a";
  if (ct == "audio/wav" || ct == "audio/x-wav" || ct == "audio/wave" || ct == "audio/vnd.wave") return ".wav";
  if (ct == "audio/flac" || ct == "audio/x-flac") return ".flac";
  if (ct == "audio/ogg" || ct == "application/ogg" || ct == "video/ogg") return ".ogg";
  return "";
}
struct SavePrecheckCtx { uint8_t code = SAVE_E_OK; uint64_t freeLimit = 0; };
uint8_t evaluateSaveMeta(const HttpGetMeta &m, uint64_t freeLimit) {
  String ct = m.contentType; ct.toLowerCase();
  int semi = ct.indexOf(';'); if (semi >= 0) ct = ct.substring(0, semi);
  ct.trim();
  bool badType = m.icy || ct.indexOf("mpegurl") >= 0 || ct.indexOf("text/html") >= 0 ||
                 ct.indexOf("text/plain") >= 0 || ct.indexOf("application/json") >= 0;
  if (badType) return SAVE_E_UNSUPPORTED;
  if (ct.length() && !ct.startsWith("audio/") && ct.indexOf("octet-stream") < 0 &&
      ct != "application/ogg" && ct != "application/mp4" && ct != "video/mp4" && ct != "video/ogg") {
    return SAVE_E_UNSUPPORTED;
  }
  if (m.chunked || m.contentLength <= 0) return SAVE_E_LIVE;
  if (m.contentLength > (int)saveMaxBytes) return SAVE_E_TOO_LARGE;
  if (m.contentLength > 0 && freeLimit > 0 && (uint64_t)m.contentLength > freeLimit) return SAVE_E_FULL;
  return SAVE_E_OK;
}
bool savePrecheckCb(void *ctx, const HttpGetMeta &m) {
  SavePrecheckCtx *c = (SavePrecheckCtx *)ctx;
  c->code = evaluateSaveMeta(m, c->freeLimit);
  if (c->code) return false;
  if (m.contentLength > 0) saveProgressTotal.store((uint32_t)m.contentLength);
  return true;
}
String saveUrlExt(const String &url) {
  String path = url;
  int q = path.indexOf('?'); if (q >= 0) path = path.substring(0, q);
  int h = path.indexOf('#'); if (h >= 0) path = path.substring(0, h);
  String base = sdBaseName(path);
  String ext = sdExtLower(base);
  String lower = ext; lower.toLowerCase();
  if (isAudioFileName("x" + lower)) return lower;
  return "";
}
String saveReasonMessage(const String &reason) {
  if (reason == "no_source") return "Chưa có nguồn phát để lưu.";
  if (reason == "already_on_sd") return "Bài này đã có trên thẻ SD.";
  if (reason == "bad_scheme") return "Chỉ hỗ trợ liên kết http:// hoặc https://.";
  if (reason == "hls_playlist") return "Luồng HLS/danh sách phát (.m3u8/.m3u/.pls) không lưu trực tiếp được.";
  if (reason == "live") return "Không lưu được luồng trực tiếp/không rõ dung lượng.";
  if (reason == "unsupported") return "Định dạng/nội dung không hỗ trợ lưu trực tiếp (HLS, trang web hoặc không phải audio).";
  if (reason == "too_large") return "Tệp quá lớn (tối đa 25 MB).";
  if (reason == "card_full") return "Thẻ SD không đủ dung lượng trống.";
  if (reason == "network") return "Không kết nối được tới liên kết nguồn.";
  if (reason == "http_error") return "Máy chủ nguồn trả lỗi.";
  return "";
}
uint8_t evaluateSourceMetaFull(const HttpGetMeta &m, uint64_t freeLimit, String &extOut) {
  uint8_t e = evaluateSaveMeta(m, freeLimit);
  if (e == SAVE_E_LIVE) return e;
  String ext = saveExtFromContentType(m.contentType);
  if (!ext.length()) ext = extOut; // fallback URL extension provided by caller
  if (e == SAVE_E_OK) {
    if (!ext.length()) return SAVE_E_UNSUPPORTED;
    extOut = ext;
  }
  return e;
}
bool probeBlockCb(void *ctx, const HttpGetMeta &m) {
  (void)ctx; (void)m; return false;
}
struct SaveSinkCtx {
  String tempPath;
  File file;
  bool opened = false, failed = false, canceled = false, full = false, openFailed = false;
  uint32_t bytes = 0;
  uint64_t freeLimit = 0;
  bool openWrite() {
    sdLock();
    if (SD.exists(tempPath)) SD.remove(tempPath);
    file = SD.open(tempPath, FILE_WRITE);
    bool ok = (bool)file;
    if (!ok) openFailed = true;
    sdUnlock();
    return ok;
  }
  bool write(const uint8_t *data, size_t len) {
    if (httpCancelRequested.load()) { canceled = true; return false; }
    if (!len) return true;
    if ((uint64_t)bytes + len > freeLimit) { full = true; return false; }
    if (!opened) {
      opened = true;
      if (!openWrite()) { failed = true; return false; }
    }
    if (!file) { failed = true; return false; }
    sdLock();
    size_t n = file.write(data, len);
    sdUnlock();
    if (n != len) { failed = true; return false; }
    bytes += (uint32_t)len;
    saveProgressBytes.store(bytes);
    return true;
  }
  void closeFile() {
    sdLock();
    if (file) file.close();
    sdUnlock();
  }
};
bool saveSinkWriteCb(void *ctx, const uint8_t *data, size_t len) {
  return ((SaveSinkCtx *)ctx)->write(data, len);
}
void saveCleanupTemp(const String &tempPath) {
  sdLock();
  if (tempPath.length() && SD.exists(tempPath)) SD.remove(tempPath);
  sdUnlock();
}
String saveFailureMessage(uint8_t precheckCode, bool full, bool failed) {
  if (precheckCode == SAVE_E_UNSUPPORTED) return "Định dạng/liên kết không hỗ trợ lưu trực tiếp (HLS, trang web hoặc nội dung không phải audio).";
  if (precheckCode == SAVE_E_LIVE) return "Không lưu được luồng trực tiếp/không rõ dung lượng.";
  if (precheckCode == SAVE_E_FULL) return "Thẻ SD không đủ dung lượng trống.";
  if (precheckCode == SAVE_E_TOO_LARGE) return "Tệp quá lớn (tối đa 25 MB).";
  if (full) return "Thẻ SD đã đầy trong khi đang lưu.";
  if (failed) return "Lỗi ghi thẻ SD.";
  return "";
}

void runSaveDownloadJob(const String &url, const String &folder, const String &finalName,
                        const SaveRequestData &req, String &outResult, String &outError, int &outStatus) {
  outResult = ""; outError = ""; outStatus = 200;
  saveProgressBytes.store(0); saveProgressTotal.store(0);
  saveLock();
  bool saveWasCanceled = saveCancelPending.exchange(false);
  saveUnlock();
  if (saveWasCanceled) {
    saveJobActive.store(false);
    saveJobFinish(SAVE_CANCELED, "Đã hủy lưu.");
    outError = "Đã hủy lưu"; outStatus = 499; return;
  }
  saveLock();
  saveJob.phase = SAVE_RUNNING; saveJob.message = "Đang lưu...";
  saveJob.folder = folder; saveJob.finalName = ""; saveJob.name = finalName; saveJob.url = url;
  saveUnlock();
  saveJobActive.store(true);
  if (!sdReady) {
    saveJobActive.store(false);
    saveJobFinish(SAVE_ERROR, "Chưa gắn thẻ SD."); outError = "SD card is not mounted"; outStatus = 503; return;
  }
  String urlProblem = saveUrlProblem(url);
  if (urlProblem.length()) {
    saveJobActive.store(false);
    String msg = urlProblem == "hls_playlist" ? String("Luồng HLS/danh sách phát không hỗ trợ lưu trực tiếp.") : String("Liên kết nguồn không hợp lệ (chỉ hỗ trợ http/https).");
    saveJobFinish(SAVE_ERROR, msg); outError = msg; outStatus = 400; return;
  }
  uint64_t freeBytes = 0;
  sdLock();
  if (sdReady) freeBytes = sdFreeBytes();
  sdUnlock();
  if (freeBytes <= 131072ULL) {
    saveJobActive.store(false);
    saveJobFinish(SAVE_ERROR, "Thẻ SD đã đầy hoặc không đủ dung lượng trống.");
    outError = "SD card full"; outStatus = 507; return;
  }
  uint64_t freeLimit = freeBytes - 65536ULL;
  SaveSinkCtx sink; sink.tempPath = sdJoin(folder, finalName) + ".part"; sink.freeLimit = freeLimit;
  SavePrecheckCtx pre; pre.freeLimit = freeLimit;
  String finalPath = sdJoin(folder, finalName);
  // Make sure a stale temp file cannot survive a previous interrupted job.
  saveCleanupTemp(sink.tempPath);
  int code = httpGet(url, saveSinkWriteCb, &sink, saveMaxBytes, 10000, 90000, 180000,
                     nullptr, nullptr, savePrecheckCb, &pre);
  sink.closeFile();
  bool canceled = httpCancelRequested.load() || sink.canceled;
  bool ok = (code == HTTP_CODE_OK) && !sink.failed && !sink.full && !canceled && sink.bytes > 0;
  if (canceled) {
    saveCleanupTemp(sink.tempPath);
    httpCancelRequested.store(false);
    saveJobActive.store(false);
    saveJobFinish(SAVE_CANCELED, "Đã hủy lưu.");
    outError = "Đã hủy lưu"; outStatus = 499; return;
  }
  if (!ok) {
    saveCleanupTemp(sink.tempPath);
    httpCancelRequested.store(false);
    saveJobActive.store(false);
    String msg;
    if (code == httpErrBlocked) msg = saveFailureMessage(pre.code, false, false);
    else if (sink.full) msg = saveFailureMessage(SAVE_E_OK, true, false);
    else if (sink.bytes == 0 && code == HTTP_CODE_OK) msg = "Nguồn rỗng hoặc không có dữ liệu.";
    else if (code == httpErrTooLarge) msg = "Tệp quá lớn (tối đa 25 MB).";
    else if (code == httpErrWrite) msg = saveFailureMessage(pre.code, false, true);
    else if (code == httpErrTimeout || code == httpErrGeneric || code == httpErrCanceled) msg = "Mất kết nối mạng khi đang tải.";
    else if (code >= 300) msg = "Máy chủ trả lỗi HTTP " + String(code) + ".";
    else msg = "Tải thất bại.";
    saveJobFinish(SAVE_ERROR, msg);
    outError = msg; outStatus = code >= 400 ? 502 : 502; return;
  }
  // Download complete: rename temp -> final under SD lock, then fetch/write optional .lrc.
  bool renameOk = false, existingDir = false;
  sdLock();
  if (!sdReady) { renameOk = false; }
  else if (SD.exists(finalPath) && sdIsDirectory(finalPath)) { existingDir = true; }
  else {
    if (req.overwrite && SD.exists(finalPath)) SD.remove(finalPath);
    renameOk = SD.rename(sink.tempPath, finalPath);
    if (!renameOk) { if (SD.exists(finalPath) && !req.overwrite) { /* target appeared; keep existing */ } if (SD.exists(sink.tempPath)) SD.remove(sink.tempPath); }
  }
  if (renameOk) pendingLibraryRescan = true;
  sdUnlock();
  if (!renameOk) {
    saveCleanupTemp(sink.tempPath);
    saveJobActive.store(false);
    httpCancelRequested.store(false);
    String msg = existingDir ? "Trùng tên thư mục ở đích đến." : "Không đổi tên được tệp tạm trên SD.";
    saveJobFinish(SAVE_ERROR, msg); outError = msg; outStatus = 500; return;
  }
  bool lyricSaved = false;
  bool wantLyric = req.withLyric && (req.lyricText.length() || req.lyricUrl.length());
  if (wantLyric) {
    String lrc = req.lyricText;
    if (!lrc.length() && req.lyricUrl.length()) lrc = secureGet(req.lyricUrl, 16384);
    if (lrc.length()) {
      sdLock();
      if (sdReady) {
        String lrcPath = sdLrcPathFor(finalPath);
        String lrcTemp = lrcPath + ".part";
        if (SD.exists(lrcTemp)) SD.remove(lrcTemp);
        File lf = SD.open(lrcTemp, FILE_WRITE);
        if (lf) {
          size_t total = 0;
          const uint8_t *p = (const uint8_t *)lrc.c_str();
          size_t len = lrc.length();
          bool lfOk = true;
          while (total < len) {
            size_t chunk = len - total > 4096 ? 4096 : len - total;
            if (lf.write(p + total, chunk) != chunk) { lfOk = false; break; }
            total += chunk;
          }
          lf.close();
          if (lfOk) {
            if (SD.exists(lrcPath)) SD.remove(lrcPath);
            lyricSaved = SD.rename(lrcTemp, lrcPath);
          }
          if (!lyricSaved && SD.exists(lrcTemp)) SD.remove(lrcTemp);
        }
      }
      sdUnlock();
    }
  }
  bool coverSaved = false;
  bool wantCover = req.withCover && req.coverUrl.length();
  if (wantCover) {
    String coverPath = finalPath;
    int cdot = coverPath.lastIndexOf('.');
    if (cdot > 0) coverPath = coverPath.substring(0, cdot);
    coverPath += ".jpg";
    if (downloadToSd(req.coverUrl, coverPath, 2UL * 1024 * 1024, 30000) > 0) {
      coverSaved = true;
      String altCover = coverPath.substring(0, coverPath.length() - 4) + ".jpeg";
      sdLock();
      if (sdReady && SD.exists(altCover)) SD.remove(altCover);
      sdUnlock();
      ++coverVersion;
    }
  }
  saveJobActive.store(false);
  httpCancelRequested.store(false);
  String msg = "Đã lưu vào SD";
  if (wantLyric && !lyricSaved) msg += " (chưa lưu được .lrc)";
  if (wantCover && !coverSaved) msg += " (chưa lưu được ảnh bìa)";
  saveJobFinish(SAVE_DONE, msg, finalName, lyricSaved, coverSaved);
  outResult = "Saved to SD: " + finalName;
  outStatus = 200;
}

String probeSourceUrlJob(const String &url) {
  JsonDocument doc; doc["ok"] = true; doc["url"] = url;
  String problem = saveUrlProblem(url);
  if (problem.length()) {
    doc["supported"] = false; doc["reason"] = problem; doc["message"] = saveReasonMessage(problem);
    String out; serializeJson(doc, out); return out;
  }
  String urlExt = saveUrlExt(url);
  HttpGetMeta meta; int dummySink = 0;
  // The source server may need to transcode a track before sending headers
  // (YouTube -> MP3). Allow up to 90s for that first response instead of 6s.
  int code = httpGet(url, nullptr, nullptr, 64, 10000, 90000, 100000, nullptr, &meta, probeBlockCb, nullptr);
  uint64_t freeBytes = 0;
  if (sdReady) { sdLock(); if (sdReady) freeBytes = sdFreeBytes(); sdUnlock(); }
  uint64_t limit = freeBytes > 65536 ? freeBytes - 65536 : 0;
  if (code == httpErrBlocked) {
    String ext = urlExt;
    uint8_t e = evaluateSourceMetaFull(meta, limit, ext);
    doc["contentType"] = meta.contentType; doc["contentLength"] = meta.contentLength;
    doc["chunked"] = meta.chunked; doc["ext"] = ext;
    if (e != SAVE_E_OK) {
      doc["supported"] = false;
      const char *reason = e == SAVE_E_FULL ? "card_full" : e == SAVE_E_TOO_LARGE ? "too_large" :
                           e == SAVE_E_LIVE ? "live" : "unsupported";
      doc["reason"] = reason;
      String msg = saveFailureMessage(e, false, false);
      if (!msg.length()) msg = saveReasonMessage(reason);
      doc["message"] = msg;
    } else {
      doc["supported"] = true; doc["reason"] = ""; doc["message"] = "";
    }
  } else if (code > 0) {
    doc["supported"] = false; doc["reason"] = "http_error";
    doc["message"] = "Máy chủ nguồn trả lỗi HTTP " + String(code) + ".";
  } else {
    doc["supported"] = false; doc["reason"] = "network";
    doc["message"] = "Không kết nối được tới liên kết nguồn.";
  }
  String out; serializeJson(doc, out); return out;
}


struct HttpFileSink {
  String path;
  File file;
  bool opened = false;
  bool failed = false;
  uint32_t bytes = 0;
  bool write(const uint8_t *data, size_t len) {
    if (!opened) {
      opened = true;
      sdLock();
      if (SD.exists(path)) SD.remove(path);
      file = SD.open(path, FILE_WRITE);
      sdUnlock();
      if (!file) { failed = true; return false; }
    }
    if (!file) { failed = true; return false; }
    if (!len) return true;
    sdLock();
    size_t n = file.write(data, len);
    sdUnlock();
    if (n != len) { failed = true; return false; }
    bytes += (uint32_t)len;
    return true;
  }
};
bool httpFileWrite(void *ctx, const uint8_t *data, size_t len) {
  return static_cast<HttpFileSink *>(ctx)->write(data, len);
}

int downloadToSd(const String &url, const String &path, uint32_t maxBytes, uint32_t timeoutMs) {
  if (!sdReady) return -1;
  String target = sdPath(path);
  String temp = target + ".part";
  sdLock();
  if (SD.exists(temp)) SD.remove(temp);
  sdUnlock();
  invalidateSdStorageCache();
  HttpFileSink sink; sink.path = temp;
  int code = httpGet(url, httpFileWrite, &sink, maxBytes, 6000, 15000, timeoutMs);
  sdLock();
  if (sink.file) sink.file.close();
  sdUnlock();
  bool ok = (code == HTTP_CODE_OK) && !sink.failed && sink.bytes > 0;
  if (!ok) {
    sdLock();
    if (SD.exists(temp)) SD.remove(temp);
    sdUnlock();
    invalidateSdStorageCache();
    if (code == httpErrTooLarge) return -3;
    return sink.failed ? -1 : -2;
  }
  String targetLower = target; targetLower.toLowerCase();
  if (targetLower.endsWith(".jpg") || targetLower.endsWith(".jpeg")) {
    sdLock();
    File check = SD.open(temp, FILE_READ);
    uint8_t magic[3] = {0, 0, 0};
    bool isJpeg = check && check.read(magic, 3) == 3 && magic[0] == 0xFF && magic[1] == 0xD8 && magic[2] == 0xFF;
    if (check) check.close();
    if (!isJpeg) {
      if (SD.exists(temp)) SD.remove(temp);
      sdUnlock();
      invalidateSdStorageCache();
      return -4;
    }
    sdUnlock();
  }
  sdLock();
  if (SD.exists(target)) SD.remove(target);
  bool renamed = SD.rename(temp, target);
  if (!renamed && SD.exists(temp)) SD.remove(temp);
  sdUnlock();
  invalidateSdStorageCache();
  if (!renamed) return -1;
  return (int)sink.bytes;
}

// ---------------------------------------------------------------------------
// Background network worker: searches, stream resolution and SD downloads
// run off loop() so browsing does not stutter radio playback or buttons.
// ---------------------------------------------------------------------------
enum WebJobType : uint8_t {
  JOB_NONE = 0, JOB_ARCHIVE, JOB_RADIO_SEARCH, JOB_AUDIUS_SEARCH,
  JOB_DOWNLOAD, JOB_AUDIUS_PLAY, JOB_RADIO_PLAY, JOB_SAVE, JOB_SAVE_PROBE, JOB_BARK
};
enum WebJobState : uint8_t { JOB_EMPTY = 0, JOB_QUEUED, JOB_RUNNING, JOB_DONE, JOB_FAILED };
constexpr uint8_t maxWebJobs = 4;
struct WebJob {
  uint8_t type = JOB_NONE;
  uint8_t state = JOB_EMPTY;
  String arg1, arg2, arg3;
  String result, error;
  int status = 200;
  uint32_t startedAt = 0, finishedAt = 0;
};
WebJob webJobs[maxWebJobs];
SemaphoreHandle_t webJobMutex = nullptr;
QueueHandle_t webJobQueue = nullptr;
bool networkWorkerReady = false;

struct PendingRadioPlay {
  String url, name, saveUrl, artistOverride, lyricTitle, lyricArtist, lyricUrl, coverUrl;
  bool requestLyrics = false;
  bool ytm = false;
};
QueueHandle_t playbackQueue = nullptr;
constexpr uint32_t playbackSettleMs = 220;
std::atomic<uint32_t> playbackQueuedAt{0};

void lockWebJobs() { if (webJobMutex) xSemaphoreTake(webJobMutex, portMAX_DELAY); }
void unlockWebJobs() { if (webJobMutex) xSemaphoreGive(webJobMutex); }

bool isSearchJobType(uint8_t type) {
  return type == JOB_ARCHIVE || type == JOB_RADIO_SEARCH || type == JOB_AUDIUS_SEARCH;
}

int startWebJob(uint8_t type, const String &arg1, const String &arg2, const String &arg3, int &statusOut) {
  statusOut = 500;
  if (!networkWorkerReady || !webJobMutex || !webJobQueue) { statusOut = 503; return 0; }
  lockWebJobs();
  int slot = -1;
  for (uint8_t i = 0; i < maxWebJobs; ++i) {
    if (webJobs[i].state == JOB_EMPTY) { slot = i; break; }
  }
  if (slot < 0) {
    uint32_t oldest = 0xFFFFFFFFUL;
    for (uint8_t i = 0; i < maxWebJobs; ++i) {
      if ((webJobs[i].state == JOB_DONE || webJobs[i].state == JOB_FAILED) && webJobs[i].finishedAt < oldest) {
        oldest = webJobs[i].finishedAt;
        slot = i;
      }
    }
  }
  if (slot < 0) { unlockWebJobs(); statusOut = 429; return 0; }
  WebJob &job = webJobs[slot];
  job.type = type; job.state = JOB_QUEUED;
  job.arg1 = arg1; job.arg2 = arg2; job.arg3 = arg3;
  job.result = ""; job.error = ""; job.status = 200;
  job.startedAt = millis(); job.finishedAt = 0;
  unlockWebJobs();
  uint8_t slotByte = (uint8_t)slot;
  if (xQueueSend(webJobQueue, &slotByte, 0) != pdTRUE) {
    lockWebJobs();
    webJobs[slot].state = JOB_EMPTY;
    unlockWebJobs();
    statusOut = 503;
    return 0;
  }
  statusOut = 202;
  return slot + 1;
}

struct WebJobSnapshot { uint8_t type = JOB_NONE; uint8_t state = JOB_EMPTY; String result, error; int status = 200; };
bool getWebJob(int id, WebJobSnapshot &out) {
  if (!webJobMutex || id < 1 || id > maxWebJobs) return false;
  lockWebJobs();
  WebJob &job = webJobs[id - 1];
  if (job.state == JOB_EMPTY) { unlockWebJobs(); return false; }
  out.type = job.type; out.state = job.state;
  out.result = job.result; out.error = job.error; out.status = job.status;
  unlockWebJobs();
  return true;
}

void clearPendingPlayback() {
  if (!playbackQueue) return;
  PendingRadioPlay *stale = nullptr;
  while (xQueueReceive(playbackQueue, &stale, 0) == pdTRUE) delete stale;
}

bool hasPendingPlayback() {
  return playbackQueue && uxQueueMessagesWaiting(playbackQueue) > 0;
}

bool queuePendingRadioPlay(const String &url, const String &name, const String &artistOverride,
                           const String &lyricTitle, const String &lyricArtist, bool requestLyrics,
                           const String &saveUrl = "", const String &lyricUrl = "",
                           const String &coverUrl = "", bool ytm = false) {
  if (!playbackQueue || !url.length()) return false;
  PendingRadioPlay *cmd = new PendingRadioPlay();
  if (!cmd) return false;
  cmd->url = url; cmd->name = name; cmd->saveUrl = saveUrl;
  cmd->artistOverride = artistOverride;
  cmd->lyricTitle = lyricTitle; cmd->lyricArtist = lyricArtist;
  cmd->lyricUrl = lyricUrl; cmd->coverUrl = coverUrl;
  cmd->requestLyrics = requestLyrics; cmd->ytm = ytm;
  // Latest request wins: rapid track switching must not build a backlog of
  // stale playRadio()/stopSong()/connecttohost() calls in the main loop.
  clearPendingPlayback();
  if (xQueueSend(playbackQueue, &cmd, 0) != pdTRUE) { delete cmd; return false; }
  playbackQueuedAt.store(millis());
  return true;
}

void processPendingPlayback() {
  if (!playbackQueue) return;
  // Wait briefly after the newest command so a burst of clicks/taps collapses
  // into one playRadio() call instead of a chain of blocking stop/connect calls.
  if ((uint32_t)(millis() - playbackQueuedAt.load()) < playbackSettleMs) return;
  PendingRadioPlay *latest = nullptr;
  PendingRadioPlay *item = nullptr;
  while (xQueueReceive(playbackQueue, &item, 0) == pdTRUE && item) {
    delete latest;
    latest = item;
  }
  if (!latest) return;
  if (WiFi.isConnected() && latest->url.length()) {
    String name = latest->name;
    playRadio(latest->url, name, latest->saveUrl);
    if (isPlaying) {
      if (latest->artistOverride.length()) nowArtist = latest->artistOverride;
      if (latest->lyricUrl.length()) currentLyricUrl = latest->lyricUrl;
      if (latest->ytm) ytMusicMode = true;
      requestYtmCover(latest->coverUrl);
      if (latest->requestLyrics && lyricsEnabled) {
        String lyricTitle = latest->lyricTitle.length() ? latest->lyricTitle : nowTitle;
        String lyricArtist = latest->lyricArtist.length() ? latest->lyricArtist : nowArtist;
        requestStreamLyrics(lyricTitle, lyricArtist, latest->lyricUrl);
      }
      dirty = true;
    }
  }
  delete latest;
}

void executeWebJob(uint8_t slot) {
  uint8_t type;
  String a1, a2, a3;
  lockWebJobs();
  WebJob &jobRef = webJobs[slot];
  type = jobRef.type; a1 = jobRef.arg1; a2 = jobRef.arg2; a3 = jobRef.arg3;
  jobRef.state = JOB_RUNNING; jobRef.startedAt = millis();
  unlockWebJobs();

  String result, error;
  int status = 200;
  uint8_t finalState = JOB_DONE;
  const bool isDownload = (type == JOB_DOWNLOAD || type == JOB_SAVE);

  if (!WiFi.isConnected()) {
    finalState = JOB_FAILED; error = "Wi-Fi is not connected"; status = 503;
    if (type == JOB_SAVE) saveJobFinish(SAVE_ERROR, "Wi-Fi chưa kết nối.");
  } else if (type == JOB_ARCHIVE) {
    result = archiveCatalogPage(a1);
  } else if (type == JOB_RADIO_SEARCH) {
    result = radioCatalogPage(a1);
  } else if (type == JOB_AUDIUS_SEARCH) {
    result = audiusCatalogPage(a1);
  } else if (type == JOB_DOWNLOAD) {
    String name = a2;
    String lower = name; lower.toLowerCase();
    if (!sdReady || !validFatFilename(name) || !isAudioFileName(lower) || !a1.startsWith("https://")) {
      finalState = JOB_FAILED; error = "Invalid download request"; status = 400;
    } else {
      const uint32_t maxDownloadBytes = 25UL * 1024 * 1024;
      int written = downloadToSd(a1, "/" + name, maxDownloadBytes, 120000);
      if (written <= 0) {
        finalState = JOB_FAILED;
        if (written == -3) { error = "File too large (max 25 MB)"; status = 413; }
        else { error = "Download failed"; status = 502; }
      } else {
        bool coverFailed = false;
        if (a3.startsWith("https://")) {
          String coverPath = "/" + name;
          int dot = coverPath.lastIndexOf('.');
          if (dot >= 0) coverPath = coverPath.substring(0, dot);
          coverPath += ".jpg";
          if (downloadToSd(a3, coverPath, 2UL * 1024 * 1024, 30000) <= 0) coverFailed = true;
          else {
            int cdot = coverPath.lastIndexOf('.');
            if (cdot >= 0) {
              String altCover = coverPath.substring(0, cdot) + ".jpeg";
              sdLock();
              if (sdReady && SD.exists(altCover)) SD.remove(altCover);
              sdUnlock();
            }
            ++coverVersion;
          }
        }
        pendingLibraryRescan = true;
        result = "Saved to SD: " + name;
        if (coverFailed) result += " (cover failed)";
      }
    }
  } else if (type == JOB_AUDIUS_PLAY) {
    String stream = resolveAudiusStream(a1);
    if (!stream.startsWith("http://") && !stream.startsWith("https://")) {
      finalState = JOB_FAILED; error = "Audius could not resolve this track stream"; status = 502;
    } else {
      String displayTitle = a2.length() ? a2 : String("Audius track");
      String displayArtist = a3.length() ? a3 : String("Audius");
      if (!queuePendingRadioPlay(stream, displayTitle, displayArtist, displayTitle, displayArtist, lyricsEnabled)) {
        finalState = JOB_FAILED; error = "Playback queue is busy"; status = 503;
      } else {
        result = "Playing " + displayTitle;
      }
    }
  } else if (type == JOB_SAVE) {
    SaveRequestData req;
    saveLock(); req = saveRequest; saveUnlock();
    int saveStatus = 200;
    runSaveDownloadJob(a1, a2, a3, req, result, error, saveStatus);
    status = saveStatus;
    finalState = result.length() ? JOB_DONE : JOB_FAILED;
  } else if (type == JOB_SAVE_PROBE) {
    result = probeSourceUrlJob(a1);
    if (!result.length()) { finalState = JOB_FAILED; error = "Probe failed"; status = 500; }
  } else if (type == JOB_RADIO_PLAY) {
    String url = a1, name = a2, uuid = a3;
    if (uuid.length()) {
      String click = secureGet("https://all.api.radio-browser.info/json/url/" + urlEncode(uuid), 4096);
      JsonDocument station;
      if (click.length() && !deserializeJson(station, click)) {
        String resolved = station["url"] | "";
        if (resolved.length()) url = resolved;
      }
    }
    if (!url.startsWith("http://") && !url.startsWith("https://")) {
      finalState = JOB_FAILED; error = "Bad stream URL"; status = 400;
    } else {
      String displayName = name.length() ? name : String("Radio stream");
      if (!queuePendingRadioPlay(url, displayName, "", "", "", false)) {
        finalState = JOB_FAILED; error = "Playback queue is busy"; status = 503;
      } else {
        result = "Playing " + displayName;
      }
    }
  } else if (type == JOB_BARK) {
    if (!a1.startsWith("http://") && !a1.startsWith("https://")) {
      finalState = JOB_FAILED; error = "Invalid Bark request"; status = 400;
    } else {
      int httpCode = 0;
      String response;
      bool sent = BarkClient::sendCritical(a1, httpCode, response);
      if (sent) {
        result = "Bark sent";
        status = httpCode > 0 ? httpCode : 200;
      } else {
        finalState = JOB_FAILED;
        error = "Bark request failed";
        status = httpCode >= 400 ? httpCode : 502;
      }
    }
  } else {
    finalState = JOB_FAILED; error = "Unknown job"; status = 400;
  }

  if (isDownload) downloadBusy = false;
  if (type == JOB_SAVE) invalidateSdStorageCache();
  lockWebJobs();
  WebJob &job = webJobs[slot];
  job.state = finalState;
  job.result = result;
  job.error = error;
  job.status = status;
  job.finishedAt = millis();
  // The Bark job URL contains the private device key; drop it immediately.
  if (type == JOB_BARK) job.arg1 = String();
  unlockWebJobs();
}

bool barkConfigured() {
  return barkServer.length() > 0 && barkKey.length() > 0;
}

void applyCompanionSettings() {
  IosCompanion::setAncsEnabled(ancsEnabled);
  IosCompanion::setAmsEnabled(amsEnabled);
  IosCompanion::setMediaBoost(bleBoost);
}

bool setBleEnabled(bool enabled, bool persist = true) {
  if (enabled) {
    applyCompanionSettings();
    if (!IosCompanion::start(true)) return false;
  } else {
    IosCompanion::stopPermanent();
  }
  bleEnabled = enabled;
  if (persist) {
    prefs.begin("cbi-player", false);
    prefs.putBool("bleEn", bleEnabled);
    prefs.end();
  }
  dirty = true;
  return true;
}

bool enqueueBarkCritical(const String &title, const String &body) {
  if (!barkConfigured()) return false;
  String url = BarkClient::buildCriticalUrl(barkServer, barkKey, title, body);
  if (!url.length()) return false;
  int startStatus = 0;
  int id = startWebJob(JOB_BARK, url, "", "", startStatus);
  if (!id) {
    barkLastOk = false;
    barkLastHttp = startStatus;
    barkLastAt = millis();
    return false;
  }
  barkJobId = id;
  barkBusy = true;
  barkLastOk = false;
  barkLastHttp = 0;
  return true;
}

void updateBarkJob() {
  if (!barkBusy || barkJobId <= 0) return;
  WebJobSnapshot snap;
  if (!getWebJob(barkJobId, snap)) {
    barkBusy = false; barkLastOk = false; barkLastAt = millis();
    return;
  }
  if (snap.state == JOB_DONE) {
    barkBusy = false; barkLastOk = true; barkLastAt = millis();
    barkLastHttp = snap.status > 0 ? snap.status : 200;
  } else if (snap.state == JOB_FAILED) {
    barkBusy = false; barkLastOk = false; barkLastAt = millis();
    barkLastHttp = snap.status;
  }
}

// Returns true when the request was accepted by Bark queue or BLE stack.
// findMode: 0 Auto (Bark when configured+online, else BLE), 1 Bark only, 2 BLE only.
bool triggerFindIphone(String *errorOut = nullptr, int *codeOut = nullptr) {
  auto fail = [&](int code, const char *msg) {
    if (errorOut) *errorOut = msg;
    if (codeOut) *codeOut = code;
    return false;
  };
  bool barkUsable = barkEnabled && barkConfigured() && WiFi.isConnected();
  bool wantBark = false, wantBle = false;
  if (findMode == 1) wantBark = true;
  else if (findMode == 2) wantBle = true;
  else if (barkUsable) wantBark = true;
  else wantBle = true;

  if (wantBark) {
    if (!barkEnabled) return fail(409, "Bark Critical Alert chưa bật");
    if (!barkConfigured()) return fail(409, "Chưa cấu hình Bark server/key");
    if (!WiFi.isConnected()) return fail(503, "Wi-Fi chưa kết nối");
    if (!enqueueBarkCritical("Tìm iPhone", "Gọi từ máy nghe nhạc ESP32-S3"))
      return fail(503, "Không xếp hàng được yêu cầu Bark");
    if (!displayAsleep) showUiNotice("Đã gửi Bark Critical Alert", 2600);
    dirty = true;
    return true;
  }
  if (wantBle) {
    applyCompanionSettings();
    if (bleEnabled) {
      if (!IosCompanion::isInitialized() && !IosCompanion::start(true))
        return fail(500, "Không khởi động được BLE");
    } else {
      // BLE disabled: start an 18 s on-demand window and release RAM afterwards.
      if (!IosCompanion::startOnDemand(18000))
        return fail(500, "Không bật được BLE tạm thời");
    }
    if (!IosCompanion::requestFindIphone())
      return fail(500, "Không gửi được lệnh tìm iPhone");
    if (!displayAsleep) {
      if (IosCompanion::isLinkReady()) showUiNotice("Đã gửi tín hiệu tìm iPhone", 2600);
      else showUiNotice(bleEnabled ? "Chờ iPhone kết nối BLE" : "BLE tạm bật 18 giây - chờ iPhone", 3200);
    }
    dirty = true;
    return true;
  }
  return fail(400, "Chế độ tìm iPhone không hợp lệ");
}

void networkWorkerTask(void *parameter) {
  (void)parameter;
  for (;;) {
    uint8_t slot = 0;
    if (xQueueReceive(webJobQueue, &slot, portMAX_DELAY) != pdTRUE) continue;
    if (slot >= maxWebJobs) continue;
    executeWebJob(slot);
  }
}

String webJobWaitPage(int jobId, const String &message) {
  return htmlPageStart() + "<meta http-equiv='refresh' content='1;url=/job?id=" + String(jobId) + "'><h2>" +
         htmlEscape(message) + "</h2><p>Working in the background, this page refreshes automatically...</p><a href='/'>Back</a></body></html>";
}

void startWifiPortal() {
  prefs.begin("cbi-player", true);
  String savedSsid = prefs.getString("ssid", ""), savedPass = prefs.getString("pass", "");
  bool apDisabled = prefs.getBool("apDisabled", false) && savedSsid.length();
  savedWifiCount = prefs.getUChar("wifiCount", 0); if (savedWifiCount > 8) savedWifiCount = 8;
  for (uint8_t i = 0; i < savedWifiCount; ++i) {
    String ssidKey = "w" + String(i), passKey = "p" + String(i);
    savedWifiSsids[i] = prefs.getString(ssidKey.c_str(), "");
    savedWifiPasswords[i] = prefs.getString(passKey.c_str(), "");
    if (!savedWifiSsids[i].length()) { savedWifiCount = i; break; }
  }
  if (!savedWifiCount && savedSsid.length()) {
    savedWifiCount = 1; savedWifiSsids[0] = savedSsid; savedWifiPasswords[0] = savedPass;
    prefs.end(); prefs.begin("cbi-player", false);
    prefs.putUChar("wifiCount", 1); prefs.putString("w0", savedSsid); prefs.putString("p0", savedPass);
  }
  lyricsEnabled = prefs.getBool("lyrics", true); lyricOffsetMs = prefs.getInt("offset", 0);
  lyricScale = prefs.getUChar("scale", 2);
  if (lyricScale < 1 || lyricScale > 3) lyricScale = 2;
  lyricAlign = prefs.getUChar("lyralign", 0) ? 1 : 0;
  lyricColor = prefs.getUChar("lyrcolor", 0) % 8;
  lyricLayout = prefs.getUChar("lyrlayout", 0) ? 1 : 0;
  lyricScroll = prefs.getBool("lyrscroll", true);
  lyricFont = prefs.getUChar("lyrfont", 0) % 3;
  lyricColorMode = prefs.getUChar("lyrcolormode", 0) % 3;
  lyricColor2 = prefs.getUChar("lyrcolor2", 0) % 9;
  lyricAppear = prefs.getUChar("lyrappear", 0) % 5;
  lyricDisappear = prefs.getUChar("lyrdisappear", 0) % 4;
  lyricMotion = prefs.getUChar("lyrmotion", 0) % 5;
  lyricSpacing = constrain((int)prefs.getUChar("lyrspacing", 100), 80, 140);
  lyricMaxChars = constrain((int)prefs.getUChar("lyrmaxchars", 60), 20, 100);
  lyricUppercase = prefs.getBool("lyrupper", false);
  themeMode = prefs.getUChar("theme", 0) % 3;
  screenBrightness = constrain(prefs.getUChar("brightness", 80), 5, 100);
  showAlbumArt = prefs.getBool("cover", true);
  uint8_t savedVolume = prefs.getUChar("volume", 8);
  rememberedVolume = constrain(prefs.getUChar("volmem", 8), 1, (int)maxSafeVolume);
  ytmServerUrl = prefs.getString("ytmServer", defaultYtmServerUrl);
  ytmServerUrl.trim();
  while (ytmServerUrl.length() && ytmServerUrl.endsWith("/")) ytmServerUrl.remove(ytmServerUrl.length() - 1);
  if (!(ytmServerUrl.startsWith("http://") || ytmServerUrl.startsWith("https://")) || ytmServerUrl.length() > 180) ytmServerUrl = defaultYtmServerUrl;
  ytmActiveBase = ytmNormalizeUrl(prefs.getString("ytmActive", ""));
  ytmPublicUrl = ytmNormalizeUrl(prefs.getString("ytmPublic", ""));
  // New sleep/wake, BLE companion and Find My preferences.
  caffeine = false; // intentionally never persisted; always false after reboot
  uint16_t savedTimeout = prefs.getUShort("scrTimeout", 60);
  screenTimeout = isValidScreenTimeout((long)savedTimeout) ? savedTimeout : 60;
  lyricAwake = prefs.getBool("lyricAwake", false);
  bleEnabled = prefs.getBool("bleEn", false);
  ancsEnabled = prefs.getBool("ancsEn", true);
  amsEnabled = prefs.getBool("amsEn", false);
  bleBoost = prefs.getBool("bleBoost", false);
  findBeep = prefs.getBool("findBeep", true);
  findMode = prefs.getUChar("findMode", 0) % 3;
  barkEnabled = prefs.getBool("barkEn", false);
  String savedBarkSrv = prefs.getString("barkSrv", BarkClient::defaultServer);
  barkServer = BarkClient::normalizeServer(savedBarkSrv);
  if (!barkServer.length()) barkServer = BarkClient::defaultServer;
  barkKey = prefs.getString("barkKey", "");
  barkKey.trim();
  if (barkKey.length() > 128) barkKey.remove(128);
  prefs.end();
  setVolumeLevel(savedVolume, false);
  playerApEnabled = !apDisabled;
  if (playerApEnabled) { WiFi.mode(WIFI_AP_STA); WiFi.softAP(apSsid, apPassword); }
  else WiFi.mode(WIFI_STA);
  configTzTime("ICT-7", "pool.ntp.org", "time.google.com");
  if (savedSsid.length()) {
    wifiSsid = savedSsid; wifiPassword = savedPass;
    WiFi.begin(savedSsid.c_str(), savedPass.c_str());
    wifiConnecting = true; wifiConnectStartedAt = millis(); wifiConnectedAt = 0;
  }
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", ADMIN_PAGE_HTML); });
  server.on("/api/state", HTTP_GET, [] {
    JsonDocument state;
    bool connected = WiFi.status() == WL_CONNECTED;
    state["wifiConnected"] = connected;
    state["ssid"] = connected ? WiFi.SSID() : "";
    state["rssi"] = connected ? WiFi.RSSI() : -127;
    state["ap"] = playerApEnabled; state["apName"] = apSsid;
    state["ip"] = WiFi.isConnected() ? WiFi.localIP().toString() : (playerApEnabled ? String("192.168.4.1") : String("offline"));
    state["time"] = "--:--";
    time_t now = time(nullptr);
    if (now > 1700000000) { struct tm localTimeInfo; localtime_r(&now, &localTimeInfo); char clockText[6]; snprintf(clockText, sizeof(clockText), "%02d:%02d", localTimeInfo.tm_hour, localTimeInfo.tm_min); state["time"] = clockText; }
    state["title"] = nowTitle; state["artist"] = nowArtist;
    state["playing"] = isPlaying; state["paused"] = paused; state["radio"] = radioMode; state["ytm"] = ytMusicMode;
    state["volume"] = audio.getVolume(); state["volumeMax"] = maxSafeVolume;
    state["muted"] = audio.getVolume() == 0;
    PlaybackProgressInfo prog = getPlaybackProgress();
    state["position"] = prog.position;
    state["duration"] = prog.duration;
    state["progress"] = prog.duration ? ((double)prog.position / (double)prog.duration) : 0.0;
    state["sd"] = sdReady; state["lyrics"] = lyricsEnabled; state["offset"] = lyricOffsetMs;
    state["scale"] = lyricScale; state["align"] = lyricAlign; state["lyrColor"] = lyricColor;
    state["layout"] = lyricLayout; state["scroll"] = lyricScroll; state["theme"] = themeMode; state["cover"] = showAlbumArt;
    state["lyrFont"] = lyricFont; state["lyrColorMode"] = lyricColorMode; state["lyrColor2"] = lyricColor2;
    state["lyrAppear"] = lyricAppear; state["lyrDisappear"] = lyricDisappear; state["lyrMotion"] = lyricMotion;
    state["lyrSpacing"] = lyricSpacing; state["lyrMaxChars"] = lyricMaxChars; state["lyrUpper"] = lyricUppercase;
    state["brightness"] = screenBrightness;
    state["trackCount"] = trackCount; state["trackIndex"] = currentTrackIndex; state["libraryVersion"] = libraryVersion; state["coverVersion"] = coverVersion.load();
    state["trackPath"] = currentTrackPath; state["sourceUrl"] = currentSourceUrl;
    state["heapFree"] = ESP.getFreeHeap(); state["heapTotal"] = ESP.getHeapSize();
    state["heapMinFree"] = ESP.getMinFreeHeap(); state["heapMaxAlloc"] = ESP.getMaxAllocHeap();
    state["psramFree"] = ESP.getFreePsram(); state["psramTotal"] = ESP.getPsramSize();
    state["psramMinFree"] = ESP.getMinFreePsram();
    state["ytmServer"] = ytmServerUrl;
    state["ytmActive"] = ytmActiveBase;
    state["ytmPublic"] = ytmPublicUrl;
    state["downloading"] = downloadBusy.load();
    state["bleEnabled"] = bleEnabled;
    state["bleConnected"] = IosCompanion::isConnected();
    state["bleLinkReady"] = IosCompanion::isLinkReady();
    state["bleAdvertising"] = IosCompanion::isAdvertising();
    state["bleOnDemand"] = IosCompanion::isOnDemandActive();
    state["ancsEnabled"] = ancsEnabled;
    state["amsEnabled"] = amsEnabled;
    state["bleAncsReady"] = IosCompanion::isAncsReady();
    state["bleAmsReady"] = IosCompanion::isAmsReady();
    state["findMode"] = findMode;
    state["bleMediaBoost"] = bleBoost;
    state["findBeep"] = findBeep;
    state["barkEnabled"] = barkEnabled;
    state["barkConfigured"] = barkConfigured();
    state["barkServer"] = barkServer;
    state["barkBusy"] = barkBusy;
    state["barkLastOk"] = barkLastOk;
    state["barkLastHttp"] = barkLastHttp;
    state["caffeine"] = caffeine;
    state["screenTimeout"] = screenTimeout;
    state["lyricAwake"] = lyricAwake;
    state["displayAsleep"] = displayAsleep;
    state["notificationCount"] = IosCompanion::notificationCount();
    state["unreadCount"] = IosCompanion::unreadCount();
    state["incomingCall"] = IosCompanion::hasIncomingCall();
    if (IosCompanion::hasIncomingCall()) {
      IosCompanion::Notification callNote;
      if (IosCompanion::getNotificationByUid(IosCompanion::incomingCallUid(), callNote)) {
        state["incomingCaller"] = callNote.title.length() ? callNote.title : (callNote.app.length() ? callNote.app : String("iPhone"));
      }
    }
    JsonArray notificationArray = state["notifications"].to<JsonArray>();
    for (uint8_t i = 0; i < IosCompanion::notificationCount(); ++i) {
      IosCompanion::Notification note;
      if (!IosCompanion::getNotification(i, note)) continue;
      JsonObject item = notificationArray.add<JsonObject>();
      item["uid"] = note.uid;
      item["app"] = note.app;
      item["title"] = note.title;
      item["message"] = note.message;
      item["category"] = note.category;
      item["categoryLabel"] = IosCompanion::categoryLabel(note.category);
      item["unread"] = note.unread;
      item["activeCall"] = note.activeCall;
      item["date"] = note.date;
      item["receivedAt"] = note.receivedAt;
    }
    JsonArray savedArray = state["saved"].to<JsonArray>();
    for (uint8_t i = 0; i < savedWifiCount; ++i) {
      JsonObject item = savedArray.add<JsonObject>(); item["index"] = i; item["ssid"] = savedWifiSsids[i];
      item["current"] = WiFi.status() == WL_CONNECTED && WiFi.SSID() == savedWifiSsids[i];
    }
    String body; serializeJson(state, body); server.send(200, "application/json", body);
  });
  server.on("/api/ytm/status", HTTP_GET, [] { apiYtmStatusProxy(); });
  server.on("/api/ytm/feed", HTTP_GET, [] { apiYtmFeedOrSearchProxy(false); });
  server.on("/api/ytm/search", HTTP_GET, [] { apiYtmFeedOrSearchProxy(true); });
  server.on("/api/tracks", HTTP_GET, [] {
    JsonDocument doc;
    doc["libraryVersion"] = libraryVersion;
    doc["trackCount"] = trackCount;
    JsonArray trackArray = doc["tracks"].to<JsonArray>();
    for (uint8_t i = 0; i < trackCount; ++i) {
      String name = tracks[i]; int slash = name.lastIndexOf('/'); if (slash >= 0) name = name.substring(slash + 1);
      int dot = name.lastIndexOf('.'); if (dot > 0) name = name.substring(0, dot);
      JsonObject item = trackArray.add<JsonObject>(); item["index"] = i; item["name"] = name;
    }
    String body; serializeJson(doc, body); server.send(200, "application/json", body);
  });
  server.on("/api/scan", HTTP_GET, [] {
    // Shared scan manager: the on-device screen and the web page consume the
    // same result cache and only pollWifiScan() ever calls WiFi.scanDelete().
    apiScanWaiting = true;
    apiScanReady = false;
    startSharedWifiScan();
    server.send(200, "application/json", "{\"started\":true}");
  });
  server.on("/api/scan_results", HTTP_GET, [] {
    if (wifiScanActive || apiScanWaiting) { server.send(202, "application/json", "{\"pending\":true}"); return; }
    JsonDocument found; JsonArray list = found.to<JsonArray>();
    for (uint8_t i = 0; i < wifiNetworkCount; ++i) {
      JsonObject item = list.add<JsonObject>();
      item["ssid"] = wifiNetworks[i];
      item["rssi"] = wifiNetworkRssi[i];
      item["open"] = wifiNetworkOpen[i];
    }
    apiScanReady = false;
    String body; serializeJson(found, body); server.send(200, "application/json", body);
  });
  server.on("/api/control", HTTP_POST, [] {
    String action = server.arg("action");
    auto requireBoolArg = [&](bool &out) -> bool {
      if (!server.hasArg("value")) { sendJsonError(400, "missing_value", "Thiếu giá trị."); return false; }
      String raw = server.arg("value");
      if (!parseBoolStrict(raw, out)) { sendJsonError(400, "invalid_value", "Giá trị phải là 0/1."); return false; }
      return true;
    };
    auto persistBool = [&](const char *key, bool value) {
      prefs.begin("cbi-player", false); prefs.putBool(key, value); prefs.end();
    };
    if (action == "play") {
      if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
      int index = -1;
      if (!server.hasArg("index") || !parseNonNegIntArg(server.arg("index"), index)) {
        sendJsonError(400, "invalid_index", "Chỉ số bài không hợp lệ."); return;
      }
      if (!sdReady || index < 0 || index >= trackCount) { sendJsonError(400, "invalid_track", "Bài hát không hợp lệ."); return; }
      playTrack(index);
    } else if (action == "toggle") togglePause();
    else if (action == "stop") { clearPendingPlayback(); stopTrack(); }
    else if (action == "next" || action == "previous") {
      if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
      if (radioMode) { sendJsonError(409, "not_available", "Không dùng được khi phát radio."); return; }
      if (!trackCount) { sendJsonError(400, "no_tracks", "Chưa có bài hát trên thẻ SD."); return; }
      uint8_t idx = 0;
      bool ok = action == "next" ? nextTrackIndexSafe(idx) : prevTrackIndexSafe(idx);
      if (ok) playTrack(idx);
    }
    else if (action == "volume") {
      long numeric = 0;
      if (!server.hasArg("value") || !parseIntArg(server.arg("value"), numeric)) {
        sendJsonError(400, "invalid_value", "Âm lượng không hợp lệ."); return;
      }
      setVolumeLevel((int)constrain(numeric, (long)0, (long)maxSafeVolume), true);
    }
    else if (action == "mute") { if (audio.getVolume()) { rememberedVolume = audio.getVolume(); setVolumeLevel(0, true); } else setVolumeLevel(rememberedVolume ? rememberedVolume : 8, true); }
    else if (action == "theme" || action == "brightness" || action == "cover" ||
             action == "lyrics" || action == "offset" || action == "scale" ||
             action == "align" || action == "lyrcolor" || action == "layout" ||
             action == "scroll" || action == "lyrfont" || action == "lyrcolormode" ||
             action == "lyrcolor2" || action == "lyrappear" || action == "lyrdisappear" ||
             action == "lyrmotion" || action == "lyrspacing" || action == "lyrmaxchars" ||
             action == "lyrupper") {
      if (!server.hasArg("value")) { sendJsonError(400, "missing_value", "Thiếu giá trị."); return; }
      String value = server.arg("value");
      bool numericAction = action == "theme" || action == "brightness" || action == "offset" ||
                           action == "scale" || action == "lyrcolor" || action == "lyrfont" ||
                           action == "lyrcolormode" || action == "lyrcolor2" || action == "lyrappear" ||
                           action == "lyrdisappear" || action == "lyrmotion" || action == "lyrspacing" ||
                           action == "lyrmaxchars";
      long numeric = 0;
      if (numericAction && !parseIntArg(value, numeric)) {
        sendJsonError(400, "invalid_value", "Giá trị không hợp lệ."); return;
      }
      if (action == "theme") { themeMode = constrain((int)numeric, 0, 2); prefs.begin("cbi-player", false); prefs.putUChar("theme", themeMode); prefs.end(); }
      else if (action == "brightness") { setScreenBrightness(constrain((int)numeric, 5, 100)); prefs.begin("cbi-player", false); prefs.putUChar("brightness", screenBrightness); prefs.end(); }
      else if (action == "cover") { showAlbumArt = argEnabled(value); prefs.begin("cbi-player", false); prefs.putBool("cover", showAlbumArt); prefs.end(); }
      else if (action == "lyrics") { lyricsEnabled = argEnabled(value); if (!lyricsEnabled) showLyrics = false; prefs.begin("cbi-player", false); prefs.putBool("lyrics", lyricsEnabled); prefs.end(); }
      else if (action == "offset") { lyricOffsetMs = constrain((int32_t)constrain(numeric, -60000L, 60000L), -60000, 60000); prefs.begin("cbi-player", false); prefs.putInt("offset", lyricOffsetMs); prefs.end(); }
      else if (action == "scale") { lyricScale = constrain((int)numeric, 1, 3); prefs.begin("cbi-player", false); prefs.putUChar("scale", lyricScale); prefs.end(); }
      else if (action == "align") { lyricAlign = argEnabled(value) ? 1 : 0; prefs.begin("cbi-player", false); prefs.putUChar("lyralign", lyricAlign); prefs.end(); }
      else if (action == "lyrcolor") { lyricColor = constrain((int)numeric, 0, 7); prefs.begin("cbi-player", false); prefs.putUChar("lyrcolor", lyricColor); prefs.end(); }
      else if (action == "layout") { lyricLayout = argEnabled(value) ? 1 : 0; prefs.begin("cbi-player", false); prefs.putUChar("lyrlayout", lyricLayout); prefs.end(); }
      else if (action == "scroll") { lyricScroll = argEnabled(value); prefs.begin("cbi-player", false); prefs.putBool("lyrscroll", lyricScroll); prefs.end(); }
      else if (action == "lyrfont") { lyricFont = constrain((int)numeric, 0, 2); prefs.begin("cbi-player", false); prefs.putUChar("lyrfont", lyricFont); prefs.end(); }
      else if (action == "lyrcolormode") { lyricColorMode = constrain((int)numeric, 0, 2); prefs.begin("cbi-player", false); prefs.putUChar("lyrcolormode", lyricColorMode); prefs.end(); }
      else if (action == "lyrcolor2") { lyricColor2 = constrain((int)numeric, 0, 8); prefs.begin("cbi-player", false); prefs.putUChar("lyrcolor2", lyricColor2); prefs.end(); }
      else if (action == "lyrappear") { lyricAppear = constrain((int)numeric, 0, 4); prefs.begin("cbi-player", false); prefs.putUChar("lyrappear", lyricAppear); prefs.end(); }
      else if (action == "lyrdisappear") { lyricDisappear = constrain((int)numeric, 0, 3); prefs.begin("cbi-player", false); prefs.putUChar("lyrdisappear", lyricDisappear); prefs.end(); }
      else if (action == "lyrmotion") { lyricMotion = constrain((int)numeric, 0, 4); prefs.begin("cbi-player", false); prefs.putUChar("lyrmotion", lyricMotion); prefs.end(); }
      else if (action == "lyrspacing") { lyricSpacing = constrain((int)numeric, 80, 140); prefs.begin("cbi-player", false); prefs.putUChar("lyrspacing", lyricSpacing); prefs.end(); }
      else if (action == "lyrmaxchars") { lyricMaxChars = constrain((int)numeric, 20, 100); prefs.begin("cbi-player", false); prefs.putUChar("lyrmaxchars", lyricMaxChars); prefs.end(); }
      else if (action == "lyrupper") { lyricUppercase = argEnabled(value); prefs.begin("cbi-player", false); prefs.putBool("lyrupper", lyricUppercase); prefs.end(); }
      lyricShownIndex = lyricPrevIndex = 0xFFFF;
    }
    else if (action == "rescan") {
      if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
      if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
      if (isPlaying && !radioMode) stopTrack();
      pendingLibraryRescan = true;
    }
    else if (action == "ap_on") enablePlayerHotspot();
    else if (action == "ap_off") queueNetAction(3);
    else if (action == "saved_wifi") {
      int index = -1;
      if (!server.hasArg("index") || !parseNonNegIntArg(server.arg("index"), index) || index >= savedWifiCount) {
        sendJsonError(400, "invalid_network", "Mạng đã lưu không hợp lệ."); return;
      }
      queueNetAction(2, savedWifiSsids[index]);
    }
    else if (action == "saved_wifi_delete") {
      int index = -1;
      if (!server.hasArg("index") || !parseNonNegIntArg(server.arg("index"), index) || index >= savedWifiCount) {
        sendJsonError(400, "invalid_network", "Mạng đã lưu không hợp lệ."); return;
      }
      deleteSavedWifi(index);
    }
    else if (action == "wifi") {
      String reqSsid = server.arg("ssid");
      String reqPassword = server.arg("password");
      if (!reqSsid.length()) { sendJsonError(400, "missing_ssid", "Cần nhập tên Wi-Fi (SSID)."); return; }
      if (reqSsid.length() > 32 || reqPassword.length() > 63) {
        sendJsonError(400, "invalid_wifi", "SSID tối đa 32 byte, mật khẩu tối đa 63 byte."); return;
      }
      queueNetAction(1, reqSsid, reqPassword);
    }
    else if (action == "ytm_server") {
      String value = ytmNormalizeServerInput(server.arg("value"));
      if (!value.length()) {
        sendJsonError(400, "invalid_server", "Địa chỉ máy chủ không hợp lệ."); return;
      }
      ytmServerUrl = value;
      prefs.begin("cbi-player", false); prefs.putString("ytmServer", ytmServerUrl); prefs.end();
    }
    else if (action == "url") {
      String url = server.arg("url"), name = server.arg("name");
      String artist = server.arg("artist");
      String saveUrl = server.arg("saveUrl");
      String lyricUrl = server.arg("lyricUrl");
      String coverUrl = server.arg("coverUrl");
      artist.trim();
      if (!url.startsWith("http://") && !url.startsWith("https://")) { sendJsonError(400, "invalid_url", "URL stream không hợp lệ."); return; }
      if (!WiFi.isConnected()) { sendJsonError(503, "wifi_offline", "Wi-Fi chưa kết nối."); return; }
      if (!(saveUrl.startsWith("http://") || saveUrl.startsWith("https://"))) saveUrl = "";
      if (!(lyricUrl.startsWith("http://") || lyricUrl.startsWith("https://"))) lyricUrl = "";
      if (!(coverUrl.startsWith("http://") || coverUrl.startsWith("https://")) || coverUrl.length() > 256) coverUrl = "";
      String displayName = name.length() ? name : String("YouTube Music");
      // Queue the latest track and answer immediately. Running playRadio()
      // inline made rapid track changes pile up blocking connect/readHeader
      // calls that starved /api/state and looked like a lost connection.
      if (!queuePendingRadioPlay(url, displayName, artist, displayName, artist,
                                 lyricsEnabled, saveUrl, lyricUrl, coverUrl, true)) {
        sendJsonError(503, "playback_busy", "Hàng đợi phát đang bận, thử lại."); return;
      }
      dirty = true;
    }
    // ---- iPhone companion controls ----
    else if (action == "ble") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      if (!setBleEnabled(enabled)) {
        sendJsonError(500, "ble_start_failed", "Không khởi động được BLE Companion."); return;
      }
      if (!enabled) { closeNotificationPopup(); IosCompanion::dismissCall(); callOverlayDismissedUid = 0; }
    }
    else if (action == "ble_reset_pair") {
      bool ok = IosCompanion::resetPairing();
      if (!ok) { sendJsonError(500, "ble_reset_failed", "Không xóa được ghép nối BLE."); return; }
      closeNotificationPopup();
      callOverlayDismissedUid = 0;
      notificationsSelected = 0; notificationDetail = false;
    }
    else if (action == "ancs") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      ancsEnabled = enabled;
      IosCompanion::setAncsEnabled(enabled);
      persistBool("ancsEn", enabled);
      if (!enabled) { closeNotificationPopup(); IosCompanion::dismissCall(); callOverlayDismissedUid = 0; }
    }
    else if (action == "ams") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      amsEnabled = enabled;
      IosCompanion::setAmsEnabled(enabled);
      persistBool("amsEn", enabled);
    }
    else if (action == "find_mode") {
      long mode = -1;
      if (!server.hasArg("value") || !parseIntArg(server.arg("value"), mode) || mode < 0 || mode > 2) {
        sendJsonError(400, "invalid_find_mode", "Chế độ tìm iPhone phải là 0 (Auto), 1 (Bark) hoặc 2 (BLE)."); return;
      }
      findMode = (uint8_t)mode;
      prefs.begin("cbi-player", false); prefs.putUChar("findMode", findMode); prefs.end();
    }
    else if (action == "bark") {
      bool hasValue = server.hasArg("value");
      bool hasServer = server.hasArg("server");
      bool hasKey = server.hasArg("key");
      if (!hasValue && !hasServer && !hasKey) {
        sendJsonError(400, "missing_value", "Cần value, server hoặc key cho Bark."); return;
      }
      // Validate every supplied field before persisting anything so an invalid
      // server/key can never leave half-applied Bark settings behind.
      bool newEnabled = barkEnabled;
      String newServer = barkServer;
      String newKey = barkKey;
      if (hasValue && !parseBoolStrict(server.arg("value"), newEnabled)) {
        sendJsonError(400, "invalid_value", "Giá trị bật/tắt Bark phải là 0/1."); return;
      }
      if (hasServer) {
        newServer = BarkClient::normalizeServer(server.arg("server"));
        if (!newServer.length()) {
          sendJsonError(400, "invalid_bark_server", "Máy chủ Bark không hợp lệ."); return;
        }
      }
      if (hasKey) {
        newKey = server.arg("key");
        newKey.trim();
        if (newKey.length() > 128) {
          sendJsonError(400, "invalid_bark_key", "Bark key tối đa 128 ký tự."); return;
        }
        for (size_t i = 0; i < newKey.length(); ++i) {
          uint8_t c = (uint8_t)newKey[i];
          if (c <= 0x20 || c == 0x7F) {
            sendJsonError(400, "invalid_bark_key", "Bark key không được chứa khoảng trắng/ký tự điều khiển."); return;
          }
        }
      }
      if (hasValue) { barkEnabled = newEnabled; persistBool("barkEn", barkEnabled); }
      if (hasServer) {
        barkServer = newServer;
        prefs.begin("cbi-player", false); prefs.putString("barkSrv", barkServer); prefs.end();
      }
      if (hasKey) {
        barkKey = newKey;
        prefs.begin("cbi-player", false); prefs.putString("barkKey", barkKey); prefs.end();
      }
    }
    else if (action == "ble_media_boost") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      bleBoost = enabled;
      IosCompanion::setMediaBoost(enabled);
      persistBool("bleBoost", enabled);
    }
    else if (action == "find_beep") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      findBeep = enabled;
      persistBool("findBeep", enabled);
    }
    else if (action == "caffeine") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      caffeine = enabled;
      if (enabled) {
        if (displayAsleep) wakeDisplay(false);
        lastScreenInput = millis();
      }
    }
    else if (action == "screen_timeout") {
      if (!server.hasArg("value")) { sendJsonError(400, "missing_value", "Thiếu giá trị hẹn giờ tắt màn hình."); return; }
      String raw = server.arg("value");
      if (!allDigits(raw) || raw.length() > 6) {
        sendJsonError(400, "invalid_screen_timeout", "Hẹn giờ phải là số nguyên không âm thuộc {0,30,60,120,300}."); return;
      }
      long seconds = raw.toInt();
      if (!isValidScreenTimeout(seconds)) {
        sendJsonError(400, "invalid_screen_timeout", "Hẹn giờ phải thuộc {0,30,60,120,300}."); return;
      }
      screenTimeout = (uint16_t)seconds;
      prefs.begin("cbi-player", false); prefs.putUShort("scrTimeout", screenTimeout); prefs.end();
      lastScreenInput = millis();
    }
    else if (action == "lyric_awake") {
      bool enabled = false;
      if (!requireBoolArg(enabled)) return;
      lyricAwake = enabled;
      persistBool("lyricAwake", enabled);
    }
    else if (action == "find_iphone") {
      String err; int code = 0;
      if (!triggerFindIphone(&err, &code)) {
        sendJsonError(code > 0 ? code : 503, "find_iphone_failed", err.length() ? err : String("Không gửi được tín hiệu tìm iPhone.")); return;
      }
    }
    else if (action == "find") {
      if (findAlarmActive) stopFindAlarm();
      startFindAlarm();
    }
    else { sendJsonError(400, "unknown_action", "Hành động không được hỗ trợ."); return; }
    dirty = true; server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/cover", HTTP_GET, [] {
    if (downloadBusy) { server.send(503, "text/plain", "Download in progress"); return; }
    if (!sdReady || radioMode || !trackCount) { server.send(404, "text/plain", "No cover"); return; }
    uint8_t coverIndex = (isPlaying && !radioMode && currentTrackPath.length()) ? currentTrackIndex : selected;
    if (coverIndex >= trackCount) coverIndex = 0;
    String coverTrack = (isPlaying && !radioMode && currentTrackPath.length()) ? currentTrackPath : tracks[coverIndex];
    String path = findCoverFilePath(coverTrack);
    if (!path.length()) { server.send(404, "text/plain", "No cover"); return; }
    sdLock();
    File cover = sdReady ? SD.open(path, FILE_READ) : File();
    if (!cover) { sdUnlock(); server.send(404, "text/plain", "No cover"); return; }
    server.streamFile(cover, "image/jpeg"); cover.close();
    sdUnlock();
  });
  server.on("/wifi-qr", HTTP_GET, [] {
    String payload = "WIFI:T:WPA;S:" + String(apSsid) + ";P:" + String(apPassword) + ";;";
    if (qrcode_initText(&wifiQr, wifiQrBuffer, 3, ECC_LOW, payload.c_str()) != 0) { server.send(500, "text/plain", "QR generation failed"); return; }
    int quiet = 4, side = wifiQr.size + quiet * 2;
    String svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " + String(side) + " " + String(side) + "' shape-rendering='crispEdges'><rect width='100%' height='100%' fill='white'/>";
    for (uint8_t y = 0; y < wifiQr.size; ++y) for (uint8_t x = 0; x < wifiQr.size; ++x)
      if (qrcode_getModule(&wifiQr, x, y)) svg += "<rect x='" + String(x + quiet) + "' y='" + String(y + quiet) + "' width='1' height='1'/>";
    svg += "</svg>"; server.send(200, "image/svg+xml", svg);
  });
  server.on("/presets", HTTP_GET, [] {
    String page = htmlPageStart() + "<h2>Quick radio stations</h2><form method='POST' action='/preset'>";
    for (uint8_t i = 0; i < radioPresetCount; ++i)
      page += "<button name='id' value='" + String(radioPresets[i].id) + "'>" + htmlEscape(String(radioPresets[i].name)) + "</button>";
    page += "</form><h3>Paste a direct stream URL</h3><form method='POST' action='/radio/custom'><input name='name' placeholder='Station name' required><input name='url' type='url' placeholder='http(s)://...mp3 or .m3u8' required><button>Play stream</button></form><a href='/'>Back</a></body></html>";
    server.send(200, "text/html; charset=utf-8", page);
  });
  server.on("/radio/custom", HTTP_POST, [] {
    if (!WiFi.isConnected()) { server.send(503, "text/plain", "Wi-Fi is not connected"); return; }
    String url = server.arg("url"), name = server.arg("name");
    if (!url.startsWith("http://") && !url.startsWith("https://")) { server.send(400, "text/plain", "Invalid stream URL"); return; }
    if (!name.length()) name = "Radio stream";
    playRadio(url, name); server.sendHeader("Location", "/"); server.send(303);
  });
  server.on("/preset", HTTP_POST, [] {
    if (!WiFi.isConnected()) { server.send(503, "text/plain", "Wi-Fi is not connected"); return; }
    String id = server.arg("id");
    const RadioPreset *picked = nullptr;
    for (uint8_t i = 0; i < radioPresetCount; ++i) if (id == radioPresets[i].id) picked = &radioPresets[i];
    if (!picked) { server.send(400, "text/plain", "Unknown preset"); return; }
    playRadio(picked->url, picked->name); server.sendHeader("Location", "/"); server.send(303);
  });
  server.on("/catalog", HTTP_GET, [] {
    int status = 500;
    int jobId = startWebJob(JOB_ARCHIVE, server.arg("q"), "", "", status);
    if (!jobId) { server.send(status, "text/plain", status == 429 ? "Too many jobs, try again shortly" : "Network worker unavailable"); return; }
    server.send(200, "text/html; charset=utf-8", webJobWaitPage(jobId, "Searching Internet Archive..."));
  });
  server.on("/radio", HTTP_GET, [] {
    int status = 500;
    int jobId = startWebJob(JOB_RADIO_SEARCH, server.arg("q"), "", "", status);
    if (!jobId) { server.send(status, "text/plain", status == 429 ? "Too many jobs, try again shortly" : "Network worker unavailable"); return; }
    server.send(200, "text/html; charset=utf-8", webJobWaitPage(jobId, "Searching Radio Browser..."));
  });
  server.on("/audius", HTTP_GET, [] {
    int status = 500;
    int jobId = startWebJob(JOB_AUDIUS_SEARCH, server.arg("q"), "", "", status);
    if (!jobId) { server.send(status, "text/plain", status == 429 ? "Too many jobs, try again shortly" : "Network worker unavailable"); return; }
    server.send(200, "text/html; charset=utf-8", webJobWaitPage(jobId, "Searching Audius..."));
  });
  server.on("/audius/play", HTTP_POST, [] {
    if (!WiFi.isConnected()) { server.send(503, "text/plain", "Wi-Fi is not connected"); return; }
    String id = server.arg("id"), title = server.arg("title"), artist = server.arg("artist");
    if (!id.length()) { server.send(400, "text/plain", "Missing Audius track id"); return; }
    int status = 500;
    int jobId = startWebJob(JOB_AUDIUS_PLAY, id, title, artist, status);
    if (!jobId) { server.send(status, "text/plain", status == 429 ? "Too many jobs, try again shortly" : "Network worker unavailable"); return; }
    server.sendHeader("Location", "/job?id=" + String(jobId)); server.send(303);
  });
  server.on("/radio/play", HTTP_POST, [] {
    if (!WiFi.isConnected()) { server.send(503, "text/plain", "Wi-Fi is not connected"); return; }
    String url = server.arg("url"), name = server.arg("name"), uuid = server.arg("uuid");
    if (!url.length() && !uuid.length()) { server.send(400, "text/plain", "Missing stream URL"); return; }
    int status = 500;
    int jobId = startWebJob(JOB_RADIO_PLAY, url, name, uuid, status);
    if (!jobId) { server.send(status, "text/plain", status == 429 ? "Too many jobs, try again shortly" : "Network worker unavailable"); return; }
    server.sendHeader("Location", "/job?id=" + String(jobId)); server.send(303);
  });
  server.on("/job", HTTP_GET, [] {
    int id = -1;
    if (!server.hasArg("id") || !parseNonNegIntArg(server.arg("id"), id)) {
      server.send(400, "text/html; charset=utf-8", htmlPageStart() + "<h2>Invalid job id</h2><a href='/'>Back</a></body></html>"); return;
    }
    WebJobSnapshot job;
    if (!getWebJob(id, job)) { server.send(404, "text/html; charset=utf-8", htmlPageStart() + "<h2>Job not found</h2><a href='/'>Back</a></body></html>"); return; }
    if (job.state == JOB_QUEUED || job.state == JOB_RUNNING) {
      String message = job.state == JOB_QUEUED ? String("Waiting to start...") : String("Working in the background...");
      server.send(200, "text/html; charset=utf-8", webJobWaitPage(id, message));
      return;
    }
    if (job.state == JOB_DONE) {
      if (isSearchJobType(job.type)) { server.send(200, "text/html; charset=utf-8", job.result); return; }
      server.send(200, "text/html; charset=utf-8", htmlPageStart() + "<h2>Done</h2><p>" + htmlEscape(job.result) + "</p><a href='/'>Back</a></body></html>");
      return;
    }
    int status = job.status >= 400 ? job.status : 502;
    server.send(status, "text/html; charset=utf-8", htmlPageStart() + "<h2>Failed</h2><p>" + htmlEscape(job.error.length() ? job.error : String("Request failed")) + "</p><a href='/'>Back</a></body></html>");
  });
  server.on("/api/job", HTTP_GET, [] {
    int id = -1;
    if (!server.hasArg("id") || !parseNonNegIntArg(server.arg("id"), id)) {
      server.send(400, "application/json", "{\"state\":\"error\",\"message\":\"Invalid job id\"}"); return;
    }
    WebJobSnapshot job;
    if (id < 1 || !getWebJob(id, job)) { server.send(404, "application/json", "{\"state\":\"error\",\"message\":\"Job not found\"}"); return; }
    JsonDocument reply;
    const char *state = job.state == JOB_DONE ? "done" : job.state == JOB_FAILED ? "error" : job.state == JOB_RUNNING ? "running" : "queued";
    reply["state"] = state;
    reply["type"] = (int)job.type;
    if (job.state == JOB_FAILED) reply["message"] = job.error.length() ? job.error : String("Request failed");
    else if (job.state == JOB_DONE) reply["message"] = isSearchJobType(job.type) ? String("Done") : job.result;
    else reply["message"] = state;
    String body; serializeJson(reply, body); server.send(200, "application/json", body);
  });
  server.on("/api/download", HTTP_POST, [] {
    String url = server.arg("url"), name = server.arg("name"), cover = server.arg("cover");
    String lower = name; lower.toLowerCase();
    if (!sdReady || !WiFi.isConnected() || !url.startsWith("https://") ||
        !validFatFilename(name) || !isAudioFileName(lower)) {
      server.send(400, "text/plain", "Need SD, connected Wi-Fi, HTTPS audio URL and a valid filename (.mp3/.wav/.flac/.m4a/.ogg)."); return;
    }
    if (downloadBusy) { server.send(409, "text/plain", "Another download is already running"); return; }
    downloadBusy = true;
    if (isPlaying && !radioMode) stopTrack();
    int status = 500;
    int jobId = startWebJob(JOB_DOWNLOAD, url, name, cover, status);
    if (!jobId) { downloadBusy = false; server.send(status, "text/plain", "Could not start download"); return; }
    JsonDocument reply; reply["id"] = jobId; reply["state"] = "queued";
    String body; serializeJson(reply, body);
    server.send(202, "application/json", body);
  });
  server.on("/reload", HTTP_POST, [] {
    if (downloadBusy) { server.send(409, "text/plain", "Download in progress"); return; }
    if (!sdReady) { server.send(503, "text/plain", "SD card is not available"); return; }
    if (isPlaying && !radioMode) stopTrack();
    pendingLibraryRescan = true; dirty = true;
    server.sendHeader("Location", "/"); server.send(303);
  });
  server.on("/settings", HTTP_GET, [] {
    prefs.begin("cbi-player", false);
    if (server.hasArg("lyrics")) {
      lyricsEnabled = argEnabled(server.arg("lyrics"));
      if (!lyricsEnabled) showLyrics = false;
      prefs.putBool("lyrics", lyricsEnabled);
    }
    if (server.hasArg("offset")) {
      long numeric = 0;
      if (parseIntArg(server.arg("offset"), numeric)) {
        lyricOffsetMs = constrain(numeric, -60000L, 60000L);
        prefs.putInt("offset", lyricOffsetMs);
      }
    }
    prefs.end(); dirty = true;
    server.sendHeader("Location", "/"); server.send(303);
  });
  server.on("/upload", HTTP_POST,
    [] {
      invalidateSdStorageCache();
      sdLock();
      if (uploadFile) uploadFile.close();
      bool sawFile = uploadSawFile;
      size_t receivedBytes = uploadBytes;
      uploadSawFile = false; uploadBytes = 0;
      if (uploadRejected) {
        uploadRejected = false; uploadFailed = false; sdUnlock();
        server.send(409, "text/html; charset=utf-8", simpleResultPage("Upload rejected", "A download is in progress.")); return;
      }
      if (!sdReady) { uploadFailed = false; sdUnlock(); server.send(503, "text/html; charset=utf-8", simpleResultPage("Upload failed", "SD card is not available.")); return; }
      if (!sawFile) { uploadFailed = false; sdUnlock(); server.send(400, "text/html; charset=utf-8", simpleResultPage("Upload failed", "No file received.")); return; }
      if (uploadFailed || receivedBytes == 0) {
        uploadFailed = false;
        if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadTempPath = "";
        sdUnlock();
        server.send(400, "text/html; charset=utf-8", simpleResultPage("Upload failed",
          receivedBytes == 0 ? "The file is empty." : "Filename invalid or extension not allowed."));
        return;
      }
      String finalPath;
      if (uploadTempPath.length()) {
        finalPath = uploadTempPath.substring(0, uploadTempPath.length() - 5);
        if (SD.exists(finalPath)) SD.remove(finalPath);
        if (!SD.rename(uploadTempPath, finalPath)) {
          if (SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
          uploadTempPath = "";
          sdUnlock();
          server.send(500, "text/html; charset=utf-8", simpleResultPage("Upload failed", "Could not save the uploaded file."));
          return;
        }
        String finalLower = finalPath; finalLower.toLowerCase();
        if (finalLower.endsWith(".lrc")) {
          String missPath = finalPath + ".miss";
          if (SD.exists(missPath)) SD.remove(missPath);
        }
        if (finalLower.endsWith(".jpg") || finalLower.endsWith(".jpeg")) {
          int dot = finalPath.lastIndexOf('.');
          if (dot >= 0) {
            String altPath = finalPath.substring(0, dot) + (finalLower.endsWith(".jpg") ? ".jpeg" : ".jpg");
            if (SD.exists(altPath)) SD.remove(altPath);
          }
          ++coverVersion;
        }
        if (isAudioFileName(finalLower)) pendingLibraryRescan = true;
        uploadTempPath = "";
      }
      sdUnlock();
      dirty = true;
      server.send(200, "text/html; charset=utf-8", simpleResultPage("Upload complete", finalPath.length() ? finalPath : String("Saved to SD.")));
    },
    [] {
      if (!sdReady) return;
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        uploadSawFile = true;
        uploadBytes = 0;
        uploadRejected = false;
        if (downloadBusy) { uploadRejected = true; uploadFailed = true; uploadTempPath = ""; return; }
        if (isPlaying && !radioMode) stopTrack();
        sdLock();
        if (uploadFile) uploadFile.close();
        uploadFailed = false;
        uploadTempPath = "";
        String name = up.filename; name.replace("\\", "/");
        int slash = name.lastIndexOf('/'); if (slash >= 0) name = name.substring(slash + 1);
        if (!validFatFilename(name) || !isAllowedUploadName(name)) { uploadFailed = true; sdUnlock(); return; }
        uploadTempPath = "/" + name + ".part";
        if (SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadFile = SD.open(uploadTempPath, FILE_WRITE);
        if (!uploadFile) { uploadFailed = true; uploadTempPath = ""; }
        sdUnlock();
      } else if (up.status == UPLOAD_FILE_WRITE) {
        if (uploadFailed) return;
        sdLock();
        if (!uploadFile || uploadFile.write(up.buf, up.currentSize) != up.currentSize) {
          uploadFailed = true;
          if (uploadFile) uploadFile.close();
          if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
          uploadTempPath = "";
        } else uploadBytes += up.currentSize;
        sdUnlock();
      } else if (up.status == UPLOAD_FILE_END) {
        sdLock();
        if (uploadFile) uploadFile.close();
        sdUnlock();
      } else if (up.status == UPLOAD_FILE_ABORTED) {
        uploadFailed = true;
        sdLock();
        if (uploadFile) uploadFile.close();
        if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        sdUnlock();
        uploadTempPath = "";
      }
    });
  server.on("/download", HTTP_POST, [] {
    String url = server.arg("url"), name = server.arg("name"), cover = server.arg("cover");
    String lower = name; lower.toLowerCase();
    if (!sdReady || !WiFi.isConnected() || !url.startsWith("https://") ||
        !validFatFilename(name) || !isAudioFileName(lower)) {
      server.send(400, "text/plain", "Need SD, connected Wi-Fi, HTTPS audio URL and a valid filename (.mp3/.wav/.flac/.m4a/.ogg)."); return;
    }
    if (downloadBusy) { server.send(409, "text/plain", "Another download is already running"); return; }
    downloadBusy = true;
    if (isPlaying && !radioMode) stopTrack();
    int status = 500;
    int jobId = startWebJob(JOB_DOWNLOAD, url, name, cover, status);
    if (!jobId) { downloadBusy = false; server.send(status, "text/plain", "Could not start download"); return; }
    server.sendHeader("Location", "/job?id=" + String(jobId)); server.send(303);
  });
  // ---- Save to SD (Now Playing) ----
  server.on("/api/save/options", HTTP_GET, [] {
    JsonDocument doc; doc["ok"] = true;
    bool localPlaying = !radioMode && currentTrackPath.length() > 0;
    String url = radioMode ? (currentSaveUrl.length() ? currentSaveUrl : currentSourceUrl) : String("");
    String lyricUrl = (radioMode && currentLyricUrl.length()) ? currentLyricUrl : String("");
    String reason = localPlaying ? String("already_on_sd") : (url.length() ? saveUrlProblem(url) : String("no_source"));
    bool hasLyrics = false;
    if (radioMode) hasLyrics = currentLrcRaw.length() > 0 || lyricUrl.length() > 0;
    else if (localPlaying) { sdLock(); if (sdReady) hasLyrics = SD.exists(lyricFilePath(currentTrackPath)); sdUnlock(); }
    String fileName;
    if (localPlaying) fileName = sdBaseName(currentTrackPath);
    else {
      String t = nowTitle; t.trim();
      String a = nowArtist; a.trim();
      String base;
      if (a.length() && a != "Radio" && t.length()) base = a + " - " + t; else base = t;
      base = sanitizeFatNamePart(base);
      if (!base.length() || base[0] == '.') base = "audio";
      String ext = saveUrlExt(url); if (!ext.length()) ext = ".mp3";
      size_t maxBase = 100 > ext.length() ? (size_t)(100 - ext.length()) : 1;
      base = utf8TruncateBytes(base, maxBase);
      while (base.length() && (base[base.length() - 1] == ' ' || base[base.length() - 1] == '.')) base.remove(base.length() - 1);
      if (!base.length()) base = "audio";
      fileName = base + ext;
    }
    doc["title"] = nowTitle; doc["artist"] = nowArtist; doc["url"] = url;
    doc["local"] = localPlaying; doc["alreadyOnSd"] = localPlaying;
    doc["hasLyrics"] = hasLyrics; doc["suggestedName"] = fileName;
    doc["lyricUrl"] = hasLyrics ? lyricUrl : String("");
    String coverUrl = (radioMode && currentCoverUrl.length()) ? currentCoverUrl : String("");
    doc["coverUrl"] = coverUrl;
    doc["reason"] = reason; doc["message"] = saveReasonMessage(reason);
    doc["radio"] = radioMode; doc["playing"] = isPlaying;
    JsonArray recent = doc["recent"].to<JsonArray>();
    for (uint8_t i = 0; i < recentSourceCount && i < maxRecentSources; ++i) {
      JsonObject o = recent.add<JsonObject>();
      o["url"] = recentSources[i].url; o["name"] = recentSources[i].name;
    }
    sendJsonDoc(200, doc);
  });
  server.on("/api/save/probe", HTTP_POST, [] {
    String url = server.arg("url"); url.trim();
    JsonDocument d; d["ok"] = true;
    String problem = saveUrlProblem(url);
    if (problem.length()) {
      d["supported"] = false; d["pending"] = false; d["reason"] = problem; d["message"] = saveReasonMessage(problem);
      sendJsonDoc(200, d); return;
    }
    if (!WiFi.isConnected()) {
      d["supported"] = false; d["pending"] = false; d["reason"] = "network"; d["message"] = "Wi-Fi chưa kết nối.";
      sendJsonDoc(200, d); return;
    }
    int status = 500;
    int jobId = startWebJob(JOB_SAVE_PROBE, url, "", "", status);
    if (!jobId) { sendJsonError(status, "busy", "Không bắt đầu được kiểm tra nguồn."); return; }
    d["pending"] = true; d["id"] = jobId;
    sendJsonDoc(202, d);
  });
  server.on("/api/save/probe_result", HTTP_GET, [] {
    int id = -1;
    if (!server.hasArg("id") || !parseNonNegIntArg(server.arg("id"), id)) { sendJsonError(400, "bad_id", "Thiếu mã kiểm tra nguồn."); return; }
    WebJobSnapshot job;
    if (id < 1 || !getWebJob(id, job) || job.type != JOB_SAVE_PROBE) { sendJsonError(404, "not_found", "Không tìm thấy kết quả kiểm tra."); return; }
    if (job.state == JOB_QUEUED || job.state == JOB_RUNNING) {
      JsonDocument d; d["ok"] = true; d["pending"] = true; sendJsonDoc(202, d); return;
    }
    if (job.state == JOB_DONE && job.result.length()) { server.send(200, "application/json", job.result); return; }
    JsonDocument d; d["ok"] = true; d["supported"] = false; d["reason"] = "network";
    d["message"] = job.error.length() ? job.error : String("Không kiểm tra được nguồn.");
    sendJsonDoc(200, d);
  });
  server.on("/api/save/check", HTTP_POST, [] {
    String filename = server.arg("filename"); filename.trim();
    String folderRaw = server.hasArg("folder") ? server.arg("folder") : String("/");
    String folder;
    String lowerName = filename; lowerName.toLowerCase();
    if (!sdNormalizePath(folderRaw, folder, true)) { sendJsonError(400, "bad_folder", "Thư mục đích không hợp lệ."); return; }
    if (!validFatFilename(filename) || isSystemSdName(filename) || isTempSdName(filename) || !isAudioFileName(lowerName)) {
      sendJsonError(400, "bad_name", "Tên tệp không hợp lệ hoặc không phải định dạng nhạc hỗ trợ (.mp3/.wav/.flac/.m4a/.ogg)."); return;
    }
    bool withLyric = server.hasArg("withLyric") && argEnabled(server.arg("withLyric"));
    bool mounted = false, folderOk = false, audioExists = false, lrcExists = false; String actual, suggested;
    sdLock();
    mounted = sdReady;
    if (mounted) {
      folderOk = sdIsDirectory(folder);
      if (folderOk) {
        audioExists = sdFindEntryCI(folder, filename, &actual);
        String lrcName = sdBaseName(sdLrcPathFor(filename));
        lrcExists = sdFindEntryCI(folder, lrcName, nullptr);
        suggested = sdUniqueName(folder, filename, withLyric);
      }
    }
    sdUnlock();
    JsonDocument d; d["ok"] = mounted && folderOk; d["mounted"] = mounted; d["folderOk"] = folderOk;
    d["folder"] = folder; d["filename"] = filename;
    d["exists"] = audioExists || (withLyric && lrcExists);
    d["audioExists"] = audioExists; d["lrcExists"] = lrcExists; d["actual"] = actual;
    d["suggested"] = suggested;
    if (!mounted) { d["error"] = "sd_unmounted"; d["message"] = "Chưa gắn thẻ SD."; }
    else if (!folderOk) { d["error"] = "no_folder"; d["message"] = "Thư mục đích không tồn tại."; }
    sendJsonDoc(200, d);
  });
  server.on("/api/save/start", HTTP_POST, [] {
    String url = server.arg("url"); url.trim();
    String folderRaw = server.hasArg("folder") ? server.arg("folder") : String("/");
    String filename = server.arg("filename"); filename.trim();
    String dupe = server.hasArg("dupe") ? server.arg("dupe") : String(""); dupe.toLowerCase();
    bool withLyricArg = server.hasArg("withLyric") && argEnabled(server.arg("withLyric"));
    String lyricUrlArg = server.arg("lyricUrl"); lyricUrlArg.trim();
    if (!(lyricUrlArg.startsWith("http://") || lyricUrlArg.startsWith("https://")) || lyricUrlArg.length() > 256) lyricUrlArg = "";
    bool withCoverArg = server.hasArg("withCover") && argEnabled(server.arg("withCover"));
    String coverUrlArg = server.arg("coverUrl"); coverUrlArg.trim();
    if (!(coverUrlArg.startsWith("http://") || coverUrlArg.startsWith("https://")) || coverUrlArg.length() > 256) coverUrlArg = "";
    String folder, lowerName = filename; lowerName.toLowerCase();
    if (!sdNormalizePath(folderRaw, folder, true)) { sendJsonError(400, "bad_folder", "Thư mục đích không hợp lệ."); return; }
    if (!validFatFilename(filename) || isSystemSdName(filename) || isTempSdName(filename) || !isAudioFileName(lowerName)) {
      sendJsonError(400, "bad_name", "Tên tệp không hợp lệ hoặc không phải định dạng nhạc hỗ trợ."); return;
    }
    String urlProblem = saveUrlProblem(url);
    if (urlProblem.length()) { sendJsonError(400, urlProblem, saveReasonMessage(urlProblem)); return; }
    if (!WiFi.isConnected()) { sendJsonError(503, "wifi", "Wi-Fi chưa kết nối."); return; }
    if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
    if (downloadBusy) { sendJsonError(409, "busy", "Đang có tác vụ tải xuống khác."); return; }
    if (dupe != "" && dupe != "rename" && dupe != "overwrite") { sendJsonError(400, "bad_dupe", "Tùy chọn trùng tên không hợp lệ."); return; }
    String finalName = filename, actual, suggested;
    bool conflict = false, isDirTarget = false, lrcExists = false, folderOk = false;
    uint64_t freeBytes = 0;
    sdLock();
    if (sdReady) {
      folderOk = sdIsDirectory(folder);
      if (folderOk) {
        bool audioExists = sdFindEntryCI(folder, filename, &actual);
        if (audioExists) isDirTarget = sdIsDirectory(sdJoin(folder, actual));
        String lrcName = sdBaseName(sdLrcPathFor(filename));
        lrcExists = withLyricArg && sdFindEntryCI(folder, lrcName, nullptr);
        conflict = audioExists || lrcExists;
        suggested = sdUniqueName(folder, filename, withLyricArg);
        if (conflict) {
          if (dupe == "rename") {
            if (!suggested.length()) { sdUnlock(); sendJsonError(500, "name_failed", "Không tạo được tên thay thế."); return; }
            finalName = suggested;
          } else if (dupe == "overwrite") {
            if (audioExists && isDirTarget) { sdUnlock(); sendJsonError(409, "is_dir", "Trùng tên thư mục, không thể ghi đè."); return; }
            finalName = filename;
          }
        }
        freeBytes = sdFreeBytes();
      }
    }
    sdUnlock();
    if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
    if (!folderOk) { sendJsonError(404, "no_folder", "Thư mục đích không tồn tại."); return; }
    if (conflict && dupe == "") {
      JsonDocument d; d["ok"] = false; d["error"] = "duplicate"; d["exists"] = true;
      d["suggested"] = suggested; d["actual"] = actual; d["lrcExists"] = lrcExists;
      d["isDir"] = isDirTarget; d["message"] = "Đã có tệp trên SD.";
      sendJsonDoc(409, d); return;
    }
    if (freeBytes <= 131072ULL) { sendJsonError(507, "card_full", "Thẻ SD không đủ dung lượng trống."); return; }
    bool currentRadioSource = radioMode && (url == currentSourceUrl || (currentSaveUrl.length() && url == currentSaveUrl));
    String lyricSnapshot = (withLyricArg && currentRadioSource && currentLrcRaw.length()) ? currentLrcRaw : "";
    saveLock();
    saveRequest.folder = folder; saveRequest.filename = finalName;
    saveRequest.lyricText = lyricSnapshot;
    saveRequest.lyricUrl = withLyricArg ? lyricUrlArg : String("");
    saveRequest.withLyric = withLyricArg && (lyricSnapshot.length() > 0 || lyricUrlArg.length() > 0);
    saveRequest.coverUrl = withCoverArg ? coverUrlArg : String("");
    saveRequest.withCover = withCoverArg && coverUrlArg.length() > 0;
    saveRequest.overwrite = dupe == "overwrite";
    saveUnlock();
    stopLocalPlaybackForSdOp();
    httpCancelRequested.store(false);
    saveCancelPending.store(false);
    downloadBusy.store(true);
    saveJobReset(url, folder, finalName);
    int status = 500;
    int jobId = startWebJob(JOB_SAVE, url, folder, finalName, status);
    if (!jobId) {
      downloadBusy.store(false);
      saveJobFinish(SAVE_ERROR, "Không bắt đầu được tác vụ tải.");
      sendJsonError(status, "busy", "Không bắt đầu được tác vụ tải."); return;
    }
    JsonDocument d; d["ok"] = true; d["id"] = jobId; d["state"] = "queued";
    d["filename"] = finalName; d["folder"] = folder;
    sendJsonDoc(202, d);
  });
  server.on("/api/save/status", HTTP_GET, [] {
    JsonDocument doc; doc["ok"] = true;
    uint8_t phase = SAVE_IDLE;
    saveLock();
    phase = saveJob.phase;
    doc["name"] = saveJob.name; doc["folder"] = saveJob.folder;
    doc["finalName"] = saveJob.finalName; doc["message"] = saveJob.message;
    doc["url"] = saveJob.url; doc["lyricSaved"] = saveJob.lyricSaved; doc["coverSaved"] = saveJob.coverSaved;
    saveUnlock();
    switch (phase) {
      case SAVE_QUEUED: doc["state"] = "queued"; break;
      case SAVE_RUNNING: doc["state"] = "running"; break;
      case SAVE_DONE: doc["state"] = "done"; break;
      case SAVE_ERROR: doc["state"] = "error"; break;
      case SAVE_CANCELED: doc["state"] = "canceled"; break;
      default: doc["state"] = "idle"; break;
    }
    uint32_t bytes = saveProgressBytes.load(), total = saveProgressTotal.load();
    doc["bytes"] = bytes; doc["total"] = total;
    doc["percent"] = total > 0 ? (bytes >= total ? 100 : (uint32_t)((uint64_t)bytes * 100ULL / total)) : 0;
    doc["mounted"] = sdReady; doc["busy"] = downloadBusy.load();
    sendJsonDoc(200, doc);
  });
  server.on("/api/save/cancel", HTTP_POST, [] {
    uint8_t phase = SAVE_IDLE;
    saveLock(); phase = saveJob.phase; saveUnlock();
    if (phase == SAVE_QUEUED) saveCancelPending.store(true);
    else if (phase == SAVE_RUNNING) httpCancelRequested.store(true);
    JsonDocument d; d["ok"] = true; d["state"] = phase == SAVE_QUEUED ? "queued" : phase == SAVE_RUNNING ? "running" : "idle";
    sendJsonDoc(200, d);
  });

  // ---- SD manager (Part 2 + Part 3) ----
  server.on("/api/sd/storage", HTTP_GET, [] { apiSdStorage(); });
  server.on("/api/sd/list", HTTP_GET, [] { apiSdList(); });
  server.on("/api/sd/folders", HTTP_GET, [] { apiSdFolders(); });
  server.on("/api/saved", HTTP_GET, [] { apiSavedList(); });
  server.on("/api/sd/mkdir", HTTP_POST, [] { apiSdMkdir(); });
  server.on("/api/sd/rename", HTTP_POST, [] { apiSdRename(); });
  server.on("/api/sd/move", HTTP_POST, [] { apiSdMoveOrCopy(false); });
  server.on("/api/sd/copy", HTTP_POST, [] { apiSdMoveOrCopy(true); });
  server.on("/api/sd/delete", HTTP_POST, [] { apiSdDelete(); });
  server.on("/api/sd/clean_temp", HTTP_POST, [] { apiSdCleanTemp(); });
  server.on("/api/sd/preview", HTTP_GET, [] { apiSdPreview(); });
  server.on("/api/sd/download", HTTP_GET, [] { apiSdDownloadFile(); });
  server.on("/api/sd/play", HTTP_POST, [] {
    if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
    if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
    String path;
    if (!sdNormalizePath(server.arg("path"), path, false) || isProtectedSdPath(path)) {
      sendJsonError(400, "bad_path", "Đường dẫn không hợp lệ."); return;
    }
    String parent = sdDirName(path), name = sdBaseName(path), actual;
    bool exists = false, isDir = false;
    sdLock();
    if (sdReady) {
      exists = sdFindEntryCI(parent, name, &actual);
      if (exists) isDir = sdIsDirectory(sdJoin(parent, actual));
    }
    sdUnlock();
    if (!exists) { sendJsonError(404, "not_found", "Không tìm thấy tệp."); return; }
    String full = sdJoin(parent, actual), lower = actual; lower.toLowerCase();
    if (isDir) { sendJsonError(400, "is_dir", "Đây là thư mục."); return; }
    if (!isAudioFileName(lower)) { sendJsonError(400, "not_audio", "Tệp không phải định dạng nhạc được hỗ trợ."); return; }
    if (!playSdFile(full)) { sendJsonError(502, "play_failed", "Không phát được tệp này."); return; }
    JsonDocument d; d["ok"] = true; d["path"] = full; sendJsonDoc(200, d);
  });
  server.on("/api/sd/unmount", HTTP_POST, [] {
    if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, không thể ngắt thẻ."); return; }
    stopLocalPlaybackForSdOp();
    sdLock();
    sdIndexClearScanLocked();
    if (sdReady) SD.end();
    sdReady = false; sdUserUnmounted = true; sdMountError = false;
    trackCount = 0; selected = 0; currentTrackIndex = 0; currentTrackPath = "";
    pendingLyricWriteCount = 0; pendingLibraryRescan = false;
    ++libraryVersion;
    sdUnlock();
    invalidateSdStorageCache(true);
    JsonDocument d; d["ok"] = true; d["mounted"] = false; d["status"] = "unmounted";
    d["message"] = "Đã ngắt thẻ an toàn."; sendJsonDoc(200, d);
  });
  server.on("/api/sd/remount", HTTP_POST, [] {
    if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, không thể gắn lại thẻ."); return; }
    stopLocalPlaybackForSdOp();
    sdLock();
    sdIndexClearScanLocked();
    if (sdReady) SD.end();
    delay(20);
    sdSpi.begin(Pins::sdSck, Pins::sdMiso, Pins::sdMosi, Pins::sdCs);
    sdReady = SD.begin(Pins::sdCs, sdSpi, 10000000, "/sd", 10);
    if (sdReady) { sdUserUnmounted = false; sdMountError = false; }
    else {
      sdUserUnmounted = false; sdMountError = true;
      trackCount = 0; selected = 0; currentTrackIndex = 0; currentTrackPath = "";
      ++libraryVersion;
    }
    sdUnlock();
    invalidateSdStorageCache(true);
    if (sdReady) pendingLibraryRescan = true;
    JsonDocument d; d["ok"] = sdReady; d["mounted"] = sdReady; d["status"] = sdMountStatusText();
    d["message"] = sdReady ? "Đã gắn lại thẻ SD." : "Không gắn được thẻ SD.";
    sendJsonDoc(200, d);
  });
  server.on("/api/sd/rescan", HTTP_POST, [] {
    if (downloadBusy) { sendJsonError(409, "busy", "Đang tải xuống, thử lại sau."); return; }
    if (!sdReady) { sendJsonError(503, "sd_unmounted", "Chưa gắn thẻ SD."); return; }
    stopLocalPlaybackForSdOp();
    pendingLibraryRescan = true;
    JsonDocument d; d["ok"] = true; d["queued"] = true; sendJsonDoc(202, d);
  });
  server.on("/api/sd/upload", HTTP_POST,
    [] {
      invalidateSdStorageCache();
      if (sdUploadActive) {
        sdLock();
        if (sdUploadFile) sdUploadFile.close();
        if (sdUploadTemp.length() && SD.exists(sdUploadTemp)) SD.remove(sdUploadTemp);
        sdUnlock();
        if (sdUploadResultCount < maxSdUploadResults) {
          SdUploadResult &r = sdUploadResults[sdUploadResultCount++];
          r.name = sdUploadName; r.ok = false; r.error = "Tải lên bị gián đoạn."; r.size = 0; r.path = "";
        }
        sdUploadActive = false;
      }
      JsonDocument doc;
      JsonArray saved = doc["saved"].to<JsonArray>();
      JsonArray errors = doc["errors"].to<JsonArray>();
      bool anySaved = false, libChanged = false, coverChanged = false;
      for (uint8_t i = 0; i < sdUploadResultCount; ++i) {
        SdUploadResult &r = sdUploadResults[i];
        if (r.ok) {
          anySaved = true;
          JsonObject o = saved.add<JsonObject>();
          o["name"] = r.name; o["path"] = r.path; o["size"] = r.size;
          String lower = r.path; lower.toLowerCase();
          if (isAudioFileName(lower) || lower.endsWith(".lrc")) libChanged = true;
          if (lower.endsWith(".jpg") || lower.endsWith(".jpeg")) coverChanged = true;
        } else {
          JsonObject o = errors.add<JsonObject>();
          o["name"] = r.name; o["error"] = r.error;
        }
      }
      doc["ok"] = anySaved && errors.size() == 0;
      doc["savedCount"] = (int)saved.size(); doc["errorCount"] = (int)errors.size();
      if (anySaved) invalidateSdStorageCache();
      if (libChanged) pendingLibraryRescan = true;
      if (coverChanged) ++coverVersion;
      sdUploadResultCount = 0; sdUploadRequestActive = false;
      sendJsonDoc(anySaved ? 200 : (errors.size() ? 400 : 200), doc);
    },
    [] {
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        if (!sdUploadRequestActive) { sdUploadRequestActive = true; sdUploadResultCount = 0; }
        sdUploadActive = false; sdUploadFailed = true; sdUploadErr = "";
        sdUploadTemp = ""; sdUploadFinal = ""; sdUploadName = "";
        String clean = up.filename; clean.replace("\\", "/"); clean = sdBaseName(clean);
        sdUploadName = clean;
        auto recordErr = [&](const String &err) {
          if (sdUploadResultCount < maxSdUploadResults) {
            SdUploadResult &r = sdUploadResults[sdUploadResultCount++];
            r.name = sdUploadName.length() ? sdUploadName : String("file");
            r.ok = false; r.error = err; r.size = 0; r.path = "";
          }
        };
        String folder;
        bool argsOk = server.hasArg("folder") && sdNormalizePath(server.arg("folder"), folder, true) &&
                      validFatFilename(clean) && !isSystemSdName(clean) && !isTempSdName(clean);
        String lowerClean = clean; lowerClean.toLowerCase();
        if (!argsOk || lowerClean.endsWith(".miss")) { recordErr("Tên tệp hoặc thư mục không hợp lệ."); return; }
        if (downloadBusy) { recordErr("Đang tải xuống, thử lại sau."); return; }
        stopLocalPlaybackForSdOp();
        bool folderOk = false; uint64_t freeB = 0;
        sdLock();
        if (sdReady) {
          folderOk = sdIsDirectory(folder);
          if (folderOk) { freeB = sdFreeBytes(); sdUploadFinal = sdUniqueName(folder, clean, false); }
        }
        if (!folderOk) { bool mounted = sdReady; sdUnlock(); recordErr(mounted ? "Thư mục đích không tồn tại." : "Chưa gắn thẻ SD."); return; }
        if (freeB <= 131072ULL || !sdUploadFinal.length()) { sdUnlock(); recordErr(!sdUploadFinal.length() ? "Không tạo được tên tệp." : "Thẻ SD đã đầy."); return; }
        sdUploadFolder = folder;
        sdUploadTemp = sdJoin(folder, sdUploadFinal) + ".part";
        if (SD.exists(sdUploadTemp)) SD.remove(sdUploadTemp);
        sdUploadFile = SD.open(sdUploadTemp, FILE_WRITE);
        if (!sdUploadFile) { sdUnlock(); recordErr("Không mở được tệp tạm trên SD."); return; }
        sdUploadBytes = 0; sdUploadFreeBefore = freeB; sdUploadFailed = false; sdUploadActive = true;
        downloadBusy.store(true);
        sdUnlock();
      } else if (up.status == UPLOAD_FILE_WRITE) {
        if (!sdUploadActive || sdUploadFailed) return;
        size_t n = up.currentSize;
        if (sdUploadBytes + (uint64_t)n + 65536ULL > sdUploadFreeBefore) {
          sdUploadFailed = true; sdUploadErr = "Thẻ SD đã đầy.";
          sdLock();
          if (sdUploadFile) sdUploadFile.close();
          if (sdUploadTemp.length() && SD.exists(sdUploadTemp)) SD.remove(sdUploadTemp);
          sdUnlock();
          return;
        }
        sdLock();
        size_t w = sdUploadFile ? sdUploadFile.write(up.buf, n) : 0;
        sdUnlock();
        if (w != n) {
          sdUploadFailed = true; sdUploadErr = "Lỗi ghi thẻ SD.";
          sdLock();
          if (sdUploadFile) sdUploadFile.close();
          if (sdUploadTemp.length() && SD.exists(sdUploadTemp)) SD.remove(sdUploadTemp);
          sdUnlock();
          return;
        }
        sdUploadBytes += (uint64_t)n;
      } else if (up.status == UPLOAD_FILE_END) {
        if (!sdUploadActive) return;
        if (!sdUploadFailed && sdUploadBytes == 0) { sdUploadFailed = true; sdUploadErr = "Tệp rỗng."; }
        bool finalOk = false;
        String finalPath = sdJoin(sdUploadFolder, sdUploadFinal);
        sdLock();
        if (sdUploadFile) sdUploadFile.close();
        if (!sdUploadFailed) {
          if (SD.exists(finalPath)) { sdUploadFailed = true; sdUploadErr = "Đã có tệp cùng tên."; }
          else if (SD.rename(sdUploadTemp, finalPath)) finalOk = true;
          else { sdUploadFailed = true; sdUploadErr = "Không lưu được tệp lên SD."; }
        }
        if (!finalOk && sdUploadTemp.length() && SD.exists(sdUploadTemp)) SD.remove(sdUploadTemp);
        sdUnlock();
        if (sdUploadResultCount < maxSdUploadResults) {
          SdUploadResult &r = sdUploadResults[sdUploadResultCount++];
          r.name = sdUploadFinal.length() ? sdUploadFinal : sdUploadName;
          r.ok = finalOk; r.error = finalOk ? "" : (sdUploadErr.length() ? sdUploadErr : String("Tải lên thất bại."));
          r.size = sdUploadBytes;
          r.path = (finalOk && sdUploadFinal.length()) ? sdJoin(sdUploadFolder, sdUploadFinal) : "";
        }
        sdUploadActive = false; sdUploadFailed = true; sdUploadTemp = "";
        downloadBusy.store(false);
      } else if (up.status == UPLOAD_FILE_ABORTED) {
        if (sdUploadActive) {
          sdLock();
          if (sdUploadFile) sdUploadFile.close();
          if (sdUploadTemp.length() && SD.exists(sdUploadTemp)) SD.remove(sdUploadTemp);
          sdUnlock();
        }
        sdUploadActive = false; sdUploadFailed = true; sdUploadTemp = "";
        downloadBusy.store(false);
        sdUploadRequestActive = false; sdUploadResultCount = 0;
      }
    });

  server.begin();
  if (MDNS.begin("music")) MDNS.addService("http", "tcp", 80);
}

void playTrack(uint8_t index) {
  if (downloadBusy) { showUiNotice("Download in progress"); return; }
  if (!sdReady || trackCount == 0) return;
  bool keepLyrics = showLyrics && nowPlayingView && lyricsEnabled;
  clearPendingPlayback();
  stopTrack();
  watchfaceView = homeView = quickShadeView = notificationsView = settingsView = radioMenuView = false;
  selected = index % trackCount;
  currentTrackIndex = selected;
  lastScreenInput = lastLyricInput = millis();
  resetLyricAnimation();
  String trackPath = sdPath(tracks[selected]);
  currentTrackPath = trackPath;
  currentLrcRaw = "";
  String lyricFile = lyricFilePath(trackPath);
  sdLock();
  bool hasLocalLyric = sdReady && SD.exists(lyricFile);
  bool hasLyricMiss = !hasLocalLyric && sdReady && SD.exists(lyricFile + ".miss");
  sdUnlock();
  if (hasLocalLyric) loadLyrics(trackPath);
  else lyricCount = lyricIndex = 0;
  trackStartedAt = millis(); totalPausedMs = 0;
  String base = trackPath; int slash = base.lastIndexOf('/'); if (slash >= 0) base = base.substring(slash + 1);
  int dot = base.lastIndexOf('.'); if (dot >= 0) base = base.substring(0, dot);
  int sep = base.indexOf(" - "); nowArtist = sep > 0 ? base.substring(0, sep) : "";
  nowTitle = sep > 0 ? base.substring(sep + 3) : base;
  portENTER_CRITICAL(&metadataMux);
  id3TitlePending = id3ArtistPending = false; id3TitleBuffer[0] = id3ArtistBuffer[0] = '\0';
  portEXIT_CRITICAL(&metadataMux);
  isPlaying = audio.connecttoFS(SD, trackPath.c_str());
  paused = false; nowPlayingView = isPlaying; showLyrics = keepLyrics && isPlaying;
  if (!isPlaying) {
    // Do not leave the failed track's title/artist on screen or in the web UI.
    nowTitle = ""; nowArtist = "";
    currentTrackPath = "";
    lyricCount = lyricIndex = 0; showLyrics = false;
    resetLocalLyricLookup();
    portENTER_CRITICAL(&metadataMux); audioEnded = false; portEXIT_CRITICAL(&metadataMux);
  } else {
    localLyricTrackPath = trackPath;
    localLyricMissExists = hasLyricMiss;
    if (!hasLocalLyric && !hasLyricMiss && lyricsEnabled) {
      localLyricLookupPending = true;
      localLyricWaitUntil = millis() + 450;
    }
  }
  dirty = true;
}

bool playSdFile(const String &pathIn) {
  if (downloadBusy || !sdReady) return false;
  String trackPath = sdPath(pathIn);
  int foundIndex = -1;
  for (uint8_t i = 0; i < trackCount; ++i) {
    if (sdPath(tracks[i]) == trackPath) { foundIndex = i; break; }
  }
  bool keepLyrics = showLyrics && nowPlayingView && lyricsEnabled;
  clearPendingPlayback();
  stopTrack();
  watchfaceView = homeView = quickShadeView = notificationsView = settingsView = radioMenuView = false;
  lastScreenInput = lastLyricInput = millis();
  resetLyricAnimation();
  if (foundIndex >= 0) { selected = (uint8_t)foundIndex; currentTrackIndex = (uint8_t)foundIndex; }
  else { selected = 0; currentTrackIndex = 255; } // -1: not in tracks[], so the "Đang phát" label is not wrongly pinned to track #1
  currentTrackPath = trackPath;
  String lyricFile = lyricFilePath(trackPath);
  sdLock();
  bool hasLocalLyric = sdReady && SD.exists(lyricFile);
  bool hasLyricMiss = !hasLocalLyric && sdReady && SD.exists(lyricFile + ".miss");
  sdUnlock();
  if (hasLocalLyric) loadLyrics(trackPath);
  else lyricCount = lyricIndex = 0;
  trackStartedAt = millis(); totalPausedMs = 0;
  String base = sdBaseName(trackPath);
  int dot = base.lastIndexOf('.'); if (dot >= 0) base = base.substring(0, dot);
  int sep = base.indexOf(" - ");
  nowArtist = sep > 0 ? base.substring(0, sep) : "";
  nowTitle = sep > 0 ? base.substring(sep + 3) : base;
  portENTER_CRITICAL(&metadataMux);
  id3TitlePending = id3ArtistPending = false; id3TitleBuffer[0] = id3ArtistBuffer[0] = '\0';
  portEXIT_CRITICAL(&metadataMux);
  isPlaying = audio.connecttoFS(SD, trackPath.c_str());
  paused = false; nowPlayingView = isPlaying; showLyrics = keepLyrics && isPlaying;
  if (!isPlaying) {
    nowTitle = ""; nowArtist = ""; currentTrackPath = "";
    lyricCount = lyricIndex = 0; showLyrics = false;
    resetLocalLyricLookup();
    portENTER_CRITICAL(&metadataMux); audioEnded = false; portEXIT_CRITICAL(&metadataMux);
  } else {
    localLyricTrackPath = trackPath;
    localLyricMissExists = hasLyricMiss;
    if (!hasLocalLyric && !hasLyricMiss && lyricsEnabled) {
      localLyricLookupPending = true;
      localLyricWaitUntil = millis() + 450;
    }
  }
  dirty = true;
  return isPlaying;
}

void playRadio(const String &url, const String &name, const String &saveUrl) {
  if (!WiFi.isConnected()) return;
  clearPendingPlayback();
  stopTrack();
  ytMusicMode = false;
  watchfaceView = homeView = quickShadeView = notificationsView = settingsView = radioMenuView = false;
  lastScreenInput = lastLyricInput = millis();
  resetLyricAnimation();
  rememberRecentSource(saveUrl.length() ? saveUrl : url, name);
  radioMode = true; nowTitle = name.length() ? name : String("Radio stream"); nowArtist = "Radio";
  currentSourceUrl = url; currentSaveUrl = saveUrl; currentLyricUrl = ""; currentLrcRaw = "";
  lyricCount = lyricIndex = 0; showLyrics = false;
  portENTER_CRITICAL(&metadataMux);
  metadataPending = false; audioEnded = false;
  portEXIT_CRITICAL(&metadataMux);
  trackStartedAt = millis(); totalPausedMs = 0;
  isPlaying = audio.connecttohost(url.c_str()); paused = false; nowPlayingView = isPlaying; dirty = true;
  if (!isPlaying) {
    // Failed stream: do not stay in radio mode with a stale station name.
    radioMode = false; nowTitle = ""; nowArtist = "";
    currentSourceUrl = ""; currentSaveUrl = ""; currentLyricUrl = ""; currentLrcRaw = "";
    lyricCount = lyricIndex = 0; showLyrics = false;
    portENTER_CRITICAL(&metadataMux); metadataPending = false; audioEnded = false; portEXIT_CRITICAL(&metadataMux);
  }
}

void processStreamMetadata() {
  char titleCopy[sizeof(streamTitleBuffer)];
  portENTER_CRITICAL(&metadataMux);
  bool pending = metadataPending;
  if (pending) { strncpy(titleCopy, streamTitleBuffer, sizeof(titleCopy) - 1); titleCopy[sizeof(titleCopy) - 1] = '\0'; metadataPending = false; }
  portEXIT_CRITICAL(&metadataMux);
  if (!pending) return;
  String raw = String(titleCopy); raw.trim(); if (!raw.length()) return;
  int first = raw.indexOf(" - ");
  // ICY StreamTitle is conventionally "Artist - Title".
  String newArtist = first > 0 ? raw.substring(0, first) : "";
  String newTitle = first > 0 ? raw.substring(first + 3) : raw;
  int next = newTitle.indexOf(" - "); if (next > 0) newTitle = newTitle.substring(0, next);
  if (newTitle == nowTitle && newArtist == nowArtist) return;
  bool keepLyrics = showLyrics && nowPlayingView && lyricsEnabled;
  nowTitle = newTitle; nowArtist = newArtist;
  currentLrcRaw = "";
  lyricCount = lyricIndex = 0; showLyrics = keepLyrics;
  totalPausedMs = 0;
  trackStartedAt = millis();
  if (paused) pausedAt = trackStartedAt;
  dirty = true;
  if (lyricsEnabled) requestStreamLyrics(nowTitle, nowArtist);
  dirty = true;
}
void processLocalMetadata() {
  char title[sizeof(id3TitleBuffer)] = {0}, artist[sizeof(id3ArtistBuffer)] = {0};
  bool gotTitle, gotArtist;
  portENTER_CRITICAL(&metadataMux);
  gotTitle = id3TitlePending; gotArtist = id3ArtistPending;
  if (gotTitle) { strncpy(title, id3TitleBuffer, sizeof(title) - 1); id3TitlePending = false; }
  if (gotArtist) { strncpy(artist, id3ArtistBuffer, sizeof(artist) - 1); id3ArtistPending = false; }
  portEXIT_CRITICAL(&metadataMux);
  if (radioMode) return;
  if (gotTitle) nowTitle = String(title);
  if (gotArtist) nowArtist = String(artist);
  if (gotTitle || gotArtist) {
    dirty = true;
    if (isPlaying && !radioMode && lyricsEnabled && !lyricCount && nowTitle.length() &&
        sdReady && !downloadBusy && !localLyricMissExists && currentTrackPath.length()) {
      String trackPath = sdPath(currentTrackPath);
      if (localLyricTrackPath != trackPath) {
        resetLocalLyricLookup();
        localLyricTrackPath = trackPath;
      }
      if (gotTitle) localLyricGotId3Title = true;
      if (gotArtist) localLyricGotId3Artist = true;
      if (localLyricSendCount < 2) {
        String candTitle = nowTitle; candTitle.trim();
        String candArtist = nowArtist; candArtist.trim();
        bool changed = (localLyricSendCount == 0) ||
                       (candTitle != localLyricSentTitle || candArtist != localLyricSentArtist);
        if (changed) {
          localLyricLookupPending = true;
          // Wait briefly if only one ID3 field arrived so Title + Artist coalesce into one request.
          localLyricWaitUntil = (localLyricGotId3Title && localLyricGotId3Artist) ? millis() : (millis() + 250);
        }
      }
    }
  }
}

void drawNowPlayingTitle() {
  gfx->fillRect(0, 160, 170, 39, uiBackground());
  gfx->setFont(u8g2_font_unifont_t_vietnamese1);
  gfx->setTextSize(1); gfx->setTextColor(uiText()); gfx->setCursor(8, 177);
  String title = nowTitle;
  int slash = title.lastIndexOf('/'); if (slash >= 0) title = title.substring(slash + 1);
  int dot = title.lastIndexOf('.'); if (dot > 0) title = title.substring(0, dot);
  const int16_t maxTitleWidth = screenW - 16;
  titleOverflow = textPixelWidth(title) > maxTitleWidth;
  if (titleOverflow) gfx->print(marqueeWindowPixels(title, millis() / 300, maxTitleWidth));
  else gfx->print(utf8FitWidth(title, maxTitleWidth));
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 195);
  String sub = nowArtist.length() ? nowArtist : (ytMusicMode ? "YouTube Music" : (radioMode ? "Radio stream" : "Local library"));
  gfx->print(utf8FitWidth(sub, screenW - 16));
}

void drawPlaybackProgressBar(int16_t x, int16_t y, int16_t w, int16_t h,
                             uint16_t fillColor, uint16_t trackColor) {
  gfx->fillRoundRect(x, y, w, h, 2, trackColor);
  if (!isPlaying || w <= 0) return;
  uint32_t filled = 0;
  bool known = false;
  if (!radioMode) {
    uint32_t size = audio.getFileSize(), pos = audio.getAudioFilePosition();
    if (size) {
      filled = (uint32_t)((uint64_t)pos * (uint32_t)w / size);
      known = true;
    }
  }
  if (!known) {
    PlaybackProgressInfo p = getPlaybackProgress();
    if (p.available && p.duration) {
      filled = (uint32_t)((uint64_t)p.position * (uint32_t)w / p.duration);
      known = true;
    }
  }
  if (!known) return;
  if (filled > (uint32_t)w) filled = (uint32_t)w;
  if (filled) gfx->fillRoundRect(x, y, (int16_t)filled, h, 2, fillColor);
}

void drawNowPlayingProgress() {
  drawPlaybackProgressBar(10, 281, 150, 3, 0x6F8A, uiPanel());
}

void drawRadioMenu() {
  gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("RADIO PRESETS");
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 40); gfx->print(WiFi.isConnected() ? "Wi-Fi ready" : "Wi-Fi not connected");
  for (uint8_t i = 0; i < radioPresetCount; ++i) {
    int y = 54 + i * 38;
    bool active = i == radioSelected;
    gfx->fillRoundRect(8, y, 154, 32, 8, active ? uiAccent() : uiPanel());
    gfx->setTextColor(active ? WHITE : uiText());
    gfx->setCursor(14, y + 21);
    gfx->print(utf8FitWidth(String(radioPresets[i].name), 140));
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 270); gfx->print("UP/DN  SEL: play");
  gfx->setCursor(8, 294); gfx->print("LEFT: back");
}

void drawYtmSearch() {
  gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 30); gfx->print("YTMUSIC SEARCH");
  if (ytmScreen == YTM_SCREEN_LOADING) {
    String sub = ytmLastReqType == YTM_REQ_SEARCH && ytmLastReqQuery.length()
      ? ("Search: " + ytmLastReqQuery) : String("Connecting / feed");
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 46); gfx->print(utf8FitWidth(sub, 154));
    gfx->fillRoundRect(8, 68, 154, 160, 12, uiPanel());
    gfx->setTextColor(uiAccent()); gfx->setCursor(22, 100); gfx->print("YTMusicServer");
    gfx->setTextColor(uiText()); gfx->setCursor(22, 124); gfx->print("Connecting...");
    int phase = (millis() / 250) % 4;
    const char *spinner[] = {"|", "/", "-", "\\"};
    gfx->setTextSize(2); gfx->setTextColor(uiAccent()); gfx->setCursor(74, 148); gfx->print(spinner[phase]);
    gfx->setTextSize(1); gfx->setTextColor(uiMuted()); gfx->setCursor(22, 178); gfx->print("Local IP");
    gfx->setCursor(22, 194); gfx->print("or Cloudflare");
    gfx->setCursor(22, 210); gfx->print("auto reconnect");
    gfx->setCursor(8, 252); gfx->print("Connecting...");
    gfx->setCursor(8, 274); gfx->print("LEFT: cancel / home");
    gfx->setCursor(8, 296); gfx->print("HOLD: server setup");
    return;
  }
  String head;
  if (ytmResultOk) head = ytmLastReqType == YTM_REQ_SEARCH ? ("Search: " + ytmLastReqQuery) : String("Trending now");
  else head = ytmStatusMsg.length() ? ytmStatusMsg : String("Not connected");
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 46); gfx->print(utf8FitWidth(head, 154));
  String srv = ytmActiveBase.length() ? ytmActiveBase : String("No server");
  if (srv.startsWith("https://")) srv = "CF: " + srv.substring(8);
  else if (srv.startsWith("http://")) srv = srv.substring(7);
  gfx->setCursor(8, 60); gfx->print(utf8FitWidth(srv, 154));
  gfx->drawFastHLine(8, 67, 154, uiMuted());
  if (!ytmTrackCount) {
    gfx->fillRoundRect(8, 80, 154, 116, 10, uiPanel());
    String msg = ytmResultOk ? String("No tracks found for this search.") : (ytmStatusMsg.length() ? ytmStatusMsg : String("Cannot connect to YTMusicServer."));
    int y = 102;
    while (msg.length() && y <= 150) {
      String line = msg.substring(0, 18);
      msg.remove(0, 18);
      gfx->setTextColor(uiText()); gfx->setCursor(14, y); gfx->print(utf8FitWidth(line, 142));
      y += 16;
    }
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 252); gfx->print("SEL: retry");
    gfx->setCursor(8, 274); gfx->print("RIGHT: new search");
    gfx->setCursor(8, 296); gfx->print("HOLD srv  LEFT home");
    return;
  }
  const uint8_t visible = 5;
  uint16_t loadedIdx[maxYtmTracks];
  uint8_t loadedN = ytmCollectIndices(loadedIdx, maxYtmTracks);
  uint8_t pos = 0;
  if (loadedN) {
    bool found = false;
    for (uint8_t i = 0; i < loadedN; ++i) if (loadedIdx[i] == ytmTrackSelected) { pos = i; found = true; break; }
    if (!found) pos = 0;
  }
  uint8_t firstPos = pos >= visible ? pos - (visible - 1) : 0;
  for (uint8_t row = 0; row < visible && firstPos + row < loadedN; ++row) {
    uint16_t idx = loadedIdx[firstPos + row];
    YtmTrack tr;
    if (!ytmGetTrackByGlobal(idx, tr)) continue;
    int y = 86 + row * 28;
    bool active = idx == ytmTrackSelected;
    if (active) gfx->fillRoundRect(5, y - 13, 160, 27, 6, uiAccent());
    uint16_t titleColor = active ? (themeMode == 1 ? WHITE : BLACK) : uiText();
    uint16_t artistColor = active ? (themeMode == 1 ? WHITE : BLACK) : uiMuted();
    gfx->setTextColor(titleColor); gfx->setCursor(9, y);
    String title = String(idx + 1) + ". " + tr.title;
    gfx->print(utf8FitWidth(title, 152));
    gfx->setTextColor(artistColor); gfx->setCursor(17, y + 12);
    String sub = tr.artist.length() ? tr.artist : String("Unknown artist");
    gfx->print(utf8FitWidth(sub, 144));
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 254); gfx->print(ytmPageLoading ? "Loading page..." : "UP/DN  SEL: play");
  gfx->setCursor(8, 274); gfx->print("RIGHT: new search");
  gfx->setCursor(8, 296); gfx->print("HOLD srv  LEFT home");
}

void drawYtmKeypad(const String &value, const char *title, const char *placeholder, bool serverMode) {
  gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(6, 24); gfx->print(title);
  gfx->fillRoundRect(6, 32, 158, 26, 6, uiPanel());
  gfx->drawRoundRect(6, 32, 158, 26, 6, uiAccent());
  if (value.length()) {
    String shown = value;
    size_t chars = utf8Count(shown);
    if (chars > 17) shown = utf8Window(shown, chars - 17, 17);
    gfx->setTextColor(uiText()); gfx->setCursor(11, 49);
    gfx->print(shown); gfx->setTextColor(uiAccent()); gfx->print("_");
  } else {
    gfx->setTextColor(uiMuted()); gfx->setCursor(11, 49); gfx->print(placeholder);
  }
  const uint16_t selText = themeMode == 1 ? WHITE : BLACK;
  const char *tokensServer[] = {"DEL", "CLEAR", "DOT", "GO"};
  const char *tokensQuery[] = {"DEL", "SPACE", "NEXT", "GO"};
  const char **tokens = serverMode ? tokensServer : tokensQuery;
  for (int r = 0; r < 7; ++r) {
    int y = 68 + r * 24;
    if (r == 6) {
      uint8_t selectedToken = 0;
      for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (ytmKeyCol == keyboardCmdStarts[t]) selectedToken = t;
      int x = 6;
      for (uint8_t t = 0; t < 4; ++t) {
        bool active = r == ytmKeyRow && t == selectedToken;
        int w = strlen(tokens[t]) * 8;
        if (active) {
          gfx->fillRoundRect(x - 2, y - 13, w + 4, 17, 4, uiAccent());
          gfx->setTextColor(selText);
        } else {
          gfx->setTextColor(r == ytmKeyRow ? uiAccent() : uiMuted());
        }
        gfx->setCursor(x, y); gfx->print(tokens[t]);
        x += w + 8;
      }
    } else {
      gfx->setCursor(6, y);
      gfx->setTextColor(r == ytmKeyRow ? uiAccent() : uiText());
      String row = keyboardRows[r];
      if (r == ytmKeyRow) {
        row = row.substring(0, ytmKeyCol) + "[" + row.substring(ytmKeyCol, ytmKeyCol + 1) + "]" + row.substring(ytmKeyCol + 1);
      }
      gfx->print(row);
    }
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(6, 262); gfx->print("SEL type  HOLD back");
  gfx->setCursor(6, 286); gfx->print(serverMode ? "GO: save & connect" : "GO: run search");
}

void drawYtmKeyboard() {
  drawYtmKeypad(ytmQueryInput, "SEARCH YTMUSIC", "Search...", false);
}

void drawYtmServerKeyboard() {
  drawYtmKeypad(ytmServerInput, "SERVER ADDRESS", "IP or CF link", true);
}

uint16_t lyricBlend565(uint16_t a, uint16_t b, uint8_t t) {
  if (t == 0) return a;
  if (t >= 255) return b;
  int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
  int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
  int r = ar + (br - ar) * (int)t / 255;
  int g = ag + (bg - ag) * (int)t / 255;
  int bl = ab + (bb - ab) * (int)t / 255;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

uint16_t lyricHsv565(uint16_t hue) {
  hue %= 360;
  float h = hue / 60.0f;
  int i = (int)h;
  float f = h - i;
  float q = 1.0f - f, p = 1.0f - h + i, t = 1.0f - (h - i);
  (void)p; (void)t;
  float r = 1, g = 1, b = 1;
  switch (i) {
    case 0: r = 1; g = f; b = 0; break;
    case 1: r = q; g = 1; b = 0; break;
    case 2: r = 0; g = 1; b = f; break;
    case 3: r = 0; g = q; b = 1; break;
    case 4: r = f; g = 0; b = 1; break;
    default: r = 1; g = 0; b = q; break;
  }
  uint8_t R = (uint8_t)(r * 255.0f), G = (uint8_t)(g * 255.0f), B = (uint8_t)(b * 255.0f);
  return (uint16_t)(((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3));
}

size_t lyricReadUtf8(const String &s, size_t i, uint32_t &cp) {
  size_t n = s.length();
  if (i >= n) { cp = 0; return 0; }
  uint8_t b0 = (uint8_t)s[i];
  if (b0 < 0x80) { cp = b0; return 1; }
  if ((b0 & 0xE0) == 0xC0 && i + 1 < n) {
    cp = ((uint32_t)(b0 & 0x1F) << 6) | ((uint8_t)s[i + 1] & 0x3F); return 2;
  }
  if ((b0 & 0xF0) == 0xE0 && i + 2 < n) {
    cp = ((uint32_t)(b0 & 0x0F) << 12) | (((uint8_t)s[i + 1] & 0x3F) << 6) | ((uint8_t)s[i + 2] & 0x3F); return 3;
  }
  if ((b0 & 0xF8) == 0xF0 && i + 3 < n) {
    cp = ((uint32_t)(b0 & 0x07) << 18) | (((uint8_t)s[i + 1] & 0x3F) << 12) |
         (((uint8_t)s[i + 2] & 0x3F) << 6) | ((uint8_t)s[i + 3] & 0x3F); return 4;
  }
  cp = b0; return 1;
}

void lyricAppendUtf8(String &out, uint32_t cp) {
  if (cp < 0x80) out += (char)cp;
  else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) {
    out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F));
  } else {
    out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F));
    out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F));
  }
}

String lyricToUpperVn(const String &in) {
  String out; out.reserve(in.length() + 4);
  size_t i = 0;
  while (i < in.length()) {
    uint32_t cp = 0; size_t step = lyricReadUtf8(in, i, cp);
    if (!step) break; i += step;
    if (cp >= 'a' && cp <= 'z') cp -= 32;
    else if (cp == 0x0111) cp = 0x0110; // đ -> Đ
    else if (cp == 0x0103) cp = 0x0102; // ă -> Ă
    else if (cp == 0x01A1) cp = 0x01A0; // ơ -> Ơ
    else if (cp == 0x01B0) cp = 0x01AF; // ư -> Ư
    else if (cp >= 0x00E0 && cp <= 0x00E5) cp -= 0x20;
    else if (cp >= 0x00E8 && cp <= 0x00EB) cp -= 0x20;
    else if (cp >= 0x00EC && cp <= 0x00EF) cp -= 0x20;
    else if (cp == 0x00F1) cp = 0x00D1;
    else if (cp >= 0x00F2 && cp <= 0x00F6) cp -= 0x20;
    else if (cp >= 0x00F9 && cp <= 0x00FC) cp -= 0x20;
    else if (cp == 0x00FD) cp = 0x00DD;
    // Vietnamese precomposed lowercase glyphs are odd codepoints paired with
    // their uppercase form one below (U+1EA0..U+1EF9).
    else if (cp >= 0x1EA1 && cp <= 0x1EF9 && (cp & 1)) cp -= 1;
    lyricAppendUtf8(out, cp);
  }
  return out;
}

String lyricDisplayText(const String &raw) {
  String t = lyricUppercase ? lyricToUpperVn(raw) : raw;
  if (lyricMaxChars && utf8Count(t) > lyricMaxChars) t = utf8Prefix(t, lyricMaxChars);
  return t;
}

uint16_t lyricPaletteColor(uint8_t idx) {
  static const uint16_t dark[] = {WHITE, 0xFFE0, 0x07FF, 0xF81F, 0x5F0A, 0xFD20, 0xC81F, 0xF800};
  static const uint16_t light[] = {0x2104, 0x8A80, 0x0353, 0xA81F, 0x2441, 0xB320, 0x781F, 0xA000};
  return themeMode == 1 ? light[idx % 8] : dark[idx % 8];
}

int8_t lyricLetterGap() {
  int gap = (int)lyricSpacing - 100;
  return (int8_t)(gap >= 0 ? gap / 20 : -((-gap) / 20));
}

int16_t lyricTextWidth(const String &text, int8_t letterGap) {
  int16_t w = textPixelWidth(text);
  if (letterGap > 0) {
    size_t n = utf8Count(text);
    if (n > 1) w += (int16_t)((n - 1) * (size_t)letterGap);
  }
  return w;
}

void drawLyricTextLine(const String &text, int16_t x, int16_t y, uint16_t c1, uint16_t c2,
                       bool gradient, int8_t letterGap, bool bold) {
  if (!text.length()) return;
  if (!gradient && letterGap == 0 && !bold) {
    gfx->setTextColor(c1); gfx->setCursor(x, y); gfx->print(text); return;
  }
  int16_t totalW = lyricTextWidth(text, letterGap);
  size_t n = utf8Count(text);
  size_t i = 0, ci = 0;
  int16_t cx = x;
  while (i < text.length()) {
    size_t step = utf8CharBytes(text, i); if (!step) break;
    String ch = text.substring(i, i + step); i += step;
    uint16_t c = c1;
    if (gradient && totalW > 0 && n > 1) {
      uint8_t t = (uint8_t)((uint32_t)constrain((int)(cx - x), 0, (int)totalW) * 255UL / (uint32_t)totalW);
      c = lyricBlend565(c1, c2, t);
    }
    gfx->setTextColor(c);
    gfx->setCursor(cx, y); gfx->print(ch);
    if (bold) { gfx->setCursor(cx + 1, y); gfx->print(ch); }
    cx += textPixelWidth(ch) + ((ci + 1 < n) ? letterGap : 0);
    ++ci;
  }
}

bool drawJpegCover(const String &jpgPath, const String &memData, const char *&coverMessage) {
  bool fromMem = memData.length() >= 3;
  if (!fromMem && !jpgPath.length()) return false;
  const uint8_t *buf = reinterpret_cast<const uint8_t *>(memData.c_str());
  uint32_t buflen = memData.length();
  uint16_t jw = 0, jh = 0;
  JRESULT sr = fromMem ? TJpgDec.getJpgSize(&jw, &jh, buf, buflen)
                       : TJpgDec.getFsJpgSize(&jw, &jh, jpgPath.c_str(), SD);
  if (sr != JDR_OK || !jw || !jh) { coverMessage = "NO COVER"; return false; }
  if (jw > 1040 || jh > 1040) { coverMessage = "COVER TOO BIG"; return false; }
  uint8_t scale = 1;
  while (((jw + scale - 1) / scale > 130 || (jh + scale - 1) / scale > 130) && scale < 8) scale <<= 1;
  int dw = (jw + scale - 1) / scale, dh = (jh + scale - 1) / scale;
  if (dw > 130 || dh > 130) { coverMessage = "COVER TOO BIG"; return false; }
  jpgOffsetX = 20 + (130 - dw) / 2;
  jpgOffsetY = 26 + (130 - dh) / 2;
  TJpgDec.setJpgScale(scale);
  JRESULT dr = fromMem ? TJpgDec.drawJpg(jpgOffsetX, jpgOffsetY, buf, buflen)
                       : TJpgDec.drawFsJpg(jpgOffsetX, jpgOffsetY, jpgPath.c_str(), SD);
  if (dr != JDR_OK) {
    gfx->fillRect(20, 26, 130, 130, uiPanel());
    coverMessage = "NO COVER";
    return false;
  }
  return true;
}

void drawScreenBase() {
  const uint16_t bg = uiBackground();
  gfx->setFont(u8g2_font_unifont_t_vietnamese1);
  if (wifiUi == WIFI_UI_MENU) { drawWifiMenu(); drawStatusBar(); dirty = false; return; }
  if (wifiUi == WIFI_UI_SAVED) { drawSavedWifi(); drawStatusBar(); dirty = false; return; }
  if (wifiUi == WIFI_UI_SCAN) { drawWifiScan(); drawStatusBar(); dirty = false; return; }
  if (wifiUi == WIFI_UI_QR) { drawWifiQr(); drawStatusBar(true); dirty = false; return; }
  if (wifiUi == WIFI_UI_KEYBOARD) { drawKeyboard(); drawStatusBar(); dirty = false; return; }
  if (ytmView) {
    if (ytmScreen == YTM_SCREEN_KEYBOARD) drawYtmKeyboard();
    else if (ytmScreen == YTM_SCREEN_SERVER_KEYBOARD) drawYtmServerKeyboard();
    else drawYtmSearch();
    drawStatusBar(); dirty = false; return;
  }
  if (watchfaceView) { drawWatchface(); drawStatusBar(); dirty = false; return; }
  if (quickShadeView) { drawQuickShade(); drawStatusBar(); dirty = false; return; }
  if (notificationsView) { drawNotifications(); drawStatusBar(); dirty = false; return; }
  if (showLyrics && lyricCount && nowPlayingView) {
    gfx->fillScreen(bg);
    int64_t elapsedMs = (int64_t)(millis() - trackStartedAt) - (int64_t)totalPausedMs
                      - (paused ? (int64_t)(millis() - pausedAt) : 0) + lyricOffsetMs;
    if (elapsedMs < 0) elapsedMs = 0;
    uint32_t elapsed = (uint32_t)elapsedMs;
    if (lyricCount) {
      if (elapsed < lyrics[0].ms) lyricIndex = 0;
      else {
        while (lyricIndex > 0 && lyrics[lyricIndex].ms > elapsed) --lyricIndex;
        while (lyricIndex + 1 < lyricCount && lyrics[lyricIndex + 1].ms <= elapsed) ++lyricIndex;
      }
    }
    const uint32_t nowMs = millis();
    if (lyricShownIndex != lyricIndex) {
      lyricPrevIndex = lyricShownIndex;
      lyricPrevAt = (lyricPrevIndex < lyricCount) ? nowMs : 0;
      lyricShownIndex = lyricIndex;
      lyricShownAt = nowMs;
    }
    gfx->setFont(lyricFont == 1 ? u8g2_font_unifont_t_vietnamese2 : u8g2_font_unifont_t_vietnamese1);
    const bool boldFont = lyricFont == 2;
    const int8_t letterGap = lyricLetterGap();
    gfx->setTextColor(uiAccent()); gfx->setTextSize(1); gfx->setCursor(8, 20); gfx->print("LYRICS");
    const int rows = lyricLayout ? 1 : (lyricScale >= 3 ? 3 : 5);
    int lineHeight = 16 * (int)lyricScale + 6 + ((int)lyricSpacing - 100) * (int)lyricScale / 20;
    if (lineHeight < 16 * (int)lyricScale + 2) lineHeight = 16 * (int)lyricScale + 2;
    int first = lyricLayout ? int(lyricIndex) : int(lyricIndex) - rows / 2;
    if (first < 0) first = 0;
    int top = 60 + (210 - rows * lineHeight) / 2;
    if (top < 56) top = 56;
    int16_t maxTextWidth = lyricAlign ? (screenW - 2) : (screenW - 12);
    if (letterGap > 0) maxTextWidth -= 2;
    const bool hasPrev = lyricPrevIndex < lyricCount && nowMs - lyricPrevAt < 320;
    const float prevP = hasPrev ? constrain((nowMs - lyricPrevAt) / 320.0f, 0.0f, 1.0f) : 1.0f;
    const float appearP = constrain((nowMs - lyricShownAt) / 300.0f, 0.0f, 1.0f);
    const float appearEase = 1.0f - (1.0f - appearP) * (1.0f - appearP);

    auto lyricColorsFor = [&](uint32_t pos, uint16_t &c1, uint16_t &c2, bool &gradient) {
      if (lyricColorMode == 0) {
        c1 = lyricPaletteColor(lyricColor);
        if (lyricColor2 > 0) { c2 = lyricPaletteColor((uint8_t)(lyricColor2 - 1)); gradient = c2 != c1; }
        else { c2 = c1; gradient = false; }
      } else if (lyricColorMode == 1) {
        c1 = lyricHsv565((uint16_t)((pos * 53 + 15) % 360));
        if (lyricColor2 > 0) { c2 = lyricPaletteColor((uint8_t)(lyricColor2 - 1)); gradient = true; }
        else { c2 = c1; gradient = false; }
      } else {
        uint16_t hue = (uint16_t)((nowMs / 14 + pos * 35) % 360);
        c1 = lyricHsv565(hue);
        c2 = lyricColor2 > 0 ? lyricPaletteColor((uint8_t)(lyricColor2 - 1)) : lyricHsv565((uint16_t)((hue + 70) % 360));
        gradient = true;
      }
    };

    auto drawLyricRow = [&](int pos, int rowY, bool active, bool prevGhost) {
      String text = lyricDisplayText(lyrics[pos].text);
      if (!text.length()) return;
      uint16_t c1 = uiMuted(), c2 = uiMuted();
      bool gradient = false;
      int textSize = lyricScale;
      int dx = 0, dy = 0;
      uint8_t alpha = 255;
      if (active || prevGhost) lyricColorsFor((uint32_t)pos, c1, c2, gradient);
      if (prevGhost) {
        alpha = (uint8_t)(255.0f * (1.0f - prevP));
        if (lyricDisappear == 1) dy -= (int)(prevP * 9.0f);
        else if (lyricDisappear == 2) dy += (int)(prevP * 9.0f);
        else if (lyricDisappear == 3 && prevP > 0.35f) textSize = max(1, textSize - 1);
      } else if (active) {
        if (lyricAppear == 1) dy += (int)((1.0f - appearEase) * 8.0f - sinf(appearP * 3.14159f) * 3.0f);
        else if (lyricAppear == 2) dy += (int)((1.0f - appearEase) * 9.0f);
        else if (lyricAppear == 3) dy -= (int)((1.0f - appearEase) * 9.0f);
        else if (lyricAppear == 4) dx += (int)((1.0f - appearEase) * 16.0f);
        float tsec = nowMs / 1000.0f;
        if (lyricMotion == 1) dy += (int)lroundf(sinf(tsec * 7.0f) * 1.5f);
        else if (lyricMotion == 2) dy -= (int)lroundf(fabsf(sinf(tsec * 10.0f)) * 3.0f);
        else if (lyricMotion == 3) { dy += (int)lroundf(sinf(tsec * 3.5f) * 2.0f); dx += (int)lroundf(cosf(tsec * 2.5f) * 2.0f); }
        else if (lyricMotion == 4) dx += (int)lroundf(sinf(tsec * 6.0f) * 4.0f);
        if (lyricAppear != 1) alpha = (uint8_t)(70.0f + 185.0f * appearEase);
      }
      if (alpha < 255) { c1 = lyricBlend565(bg, c1, alpha); c2 = lyricBlend565(bg, c2, alpha); }
      gfx->setTextSize(textSize);
      int16_t width = lyricTextWidth(text, letterGap);
      if (width > maxTextWidth) {
        if (active && lyricScroll) text = marqueeWindowPixels(text, nowMs / 300, maxTextWidth);
        else text = utf8FitWidth(text, maxTextWidth);
        width = lyricTextWidth(text, letterGap);
      }
      int x = (lyricAlign ? (screenW - width) / 2 : 6) + dx;
      if (x < 2) x = 2;
      int y = rowY + dy;
      drawLyricTextLine(text, x, y, c1, c2, gradient, letterGap, boldFont);
    };

    if (lyricLayout && hasPrev) {
      int centerY = 162 + (lyricScale - 1) * 8;
      drawLyricRow((int)lyricPrevIndex, centerY, false, true);
    }
    for (int i = 0; i < rows; ++i) {
      int lyricPos = first + i;
      if (lyricPos < 0 || lyricPos >= (int)lyricCount) continue;
      bool active = lyricPos == int(lyricIndex);
      bool prevGhost = !active && hasPrev && lyricPos == int(lyricPrevIndex);
      int y;
      if (lyricLayout) y = 162 + (lyricScale - 1) * 8;
      else y = top + i * lineHeight + 14 * lyricScale;
      drawLyricRow(lyricPos, y, active, prevGhost);
    }
    gfx->setFont(u8g2_font_unifont_t_vietnamese1);
    gfx->setTextSize(1); gfx->setTextColor(uiMuted()); gfx->setCursor(8, 300);
    gfx->print("UP/DN vol L/R track");
    drawStatusBar(); dirty = false; return;
  }
  if (radioMenuView) { drawRadioMenu(); drawStatusBar(); dirty = false; return; }
  if (homeView) { drawHome(); drawStatusBar(); dirty = false; return; }
  if (settingsView) { drawSettings(); drawStatusBar(); dirty = false; return; }
  if (nowPlayingView) {
    gfx->fillScreen(bg);
    const uint16_t lavender = themeMode == 1 ? 0x4208 : 0x8A86;
    const uint16_t blue = 0x6F8A;
    const int cx = 85, cy = 90;
    for (int i = 0; i < 32; ++i) {
      float angle = (float)i * 6.2831853f / 32.0f;
      int amplitude = 4 + ((i * 7 + i / 3) % 7);
      int x1 = cx + (int)(cosf(angle) * 58.0f);
      int y1 = cy + (int)(sinf(angle) * 58.0f);
      int x2 = cx + (int)(cosf(angle) * (58.0f + amplitude));
      int y2 = cy + (int)(sinf(angle) * (58.0f + amplitude));
      gfx->drawLine(x1, y1, x2, y2, (i % 3) ? blue : 0xA65F);
    }
    // Always clear the artwork box first so non-square covers cannot leave
    // parts of the background spectrum ring showing around their edges.
    gfx->fillRect(20, 26, 130, 130, uiPanel());
    bool hasCover = false;
    const char *coverMessage = showAlbumArt ? (ytMusicMode ? "YTMUSIC" : (radioMode ? "RADIO" : "NO COVER")) : "ART OFF";
    if (showAlbumArt && !downloadBusy) {
      if (ytMusicMode) {
        if (ytmCoverJpeg.length() >= 3) hasCover = drawJpegCover("", ytmCoverJpeg, coverMessage);
      } else if (!radioMode && trackCount) {
        uint8_t coverIndex = currentTrackIndex < trackCount ? currentTrackIndex : selected;
        if (coverIndex >= trackCount) coverIndex = 0;
        String coverTrack = currentTrackPath.length() ? currentTrackPath : tracks[coverIndex];
        String jpg = findCoverFilePath(coverTrack);
        if (jpg.length()) hasCover = drawJpegCover(jpg, "", coverMessage);
      }
    }
    if (!hasCover) {
      gfx->setTextColor(lavender);
      size_t msgLen = strlen(coverMessage);
      if (msgLen <= 8) {
        gfx->setTextSize(2);
        int16_t msgWidth = (int16_t)msgLen * 16;
        int16_t msgX = 20 + (130 - msgWidth) / 2;
        if (msgX < 20) msgX = 20;
        gfx->setCursor(msgX, 98);
      } else {
        gfx->setTextSize(1);
        int16_t msgWidth = (int16_t)msgLen * 8;
        int16_t msgX = 20 + (130 - msgWidth) / 2;
        if (msgX < 20) msgX = 20;
        gfx->setCursor(msgX, 94);
      }
      gfx->print(coverMessage);
    }
    drawNowPlayingTitle();
    uint16_t statusColor = paused ? (themeMode == 1 ? 0x9A60 : 0xFBE0) : isPlaying ? 0x6F8A : uiMuted();
    gfx->setTextSize(1);
    gfx->setTextColor(lavender); gfx->setCursor(8, 213);
    gfx->print(ytMusicMode ? "YTMUSIC" : (radioMode ? "RADIO" : "LOCAL"));
    gfx->fillCircle(160, 209, 3, statusColor);
    const char *statusLabel = paused ? "PAUSED" : isPlaying ? "PLAYING" : "STOPPED";
    int16_t statusX = 154 - textPixelWidth(statusLabel);
    if (statusX < 54) statusX = 54;
    gfx->setTextColor(statusColor); gfx->setCursor(statusX, 213);
    gfx->print(statusLabel);

    gfx->setTextColor(lavender); gfx->setCursor(37, 253); gfx->print("<<");
    gfx->fillCircle(85, 245, 16, paused ? blue : 0xA65F);
    gfx->setTextColor(WHITE); gfx->setCursor(paused ? 76 : 74, 250);
    gfx->print(paused ? ">" : "||");
    gfx->setTextColor(lavender); gfx->setCursor(123, 253); gfx->print(">>");
    drawNowPlayingProgress();
    gfx->setTextColor(lavender); gfx->setCursor(8, 306);
    gfx->print(radioMode ? "HOLD SEL: STOP" : "HOLD SEL: HOME");
  } else {
    gfx->fillScreen(bg);
    gfx->setTextColor(uiAccent()); gfx->setTextSize(1); gfx->setCursor(8, 32); gfx->print("MUSIC LIBRARY");
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 49); gfx->print("SD "); gfx->print(sdReady ? "ready" : "missing");
    gfx->drawFastHLine(8, 56, 154, uiMuted());
    if (!trackCount) {
      gfx->setTextColor(uiText()); gfx->setCursor(8, 86); gfx->print("No local tracks");
      gfx->setTextColor(uiMuted()); gfx->setCursor(8, 112); gfx->print("Open WiFi portal to");
      gfx->setCursor(8, 130); gfx->print("search or upload music.");
    } else {
      int first = selected > 5 ? selected - 5 : 0;
      for (int row = 0; row < 7 && first + row < trackCount; ++row) {
        uint8_t index = first + row; String name = tracks[index];
        int slash = name.lastIndexOf('/'); if (slash >= 0) name = name.substring(slash + 1);
        int dot = name.lastIndexOf('.'); if (dot > 0) name = name.substring(0, dot);
        gfx->setTextColor(index == selected ? uiAccent() : uiText()); gfx->setCursor(8, 80 + row * 23);
        gfx->print(index == selected ? "> " : "  "); gfx->print(utf8FitWidth(name, 144));
      }
    }
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 252); gfx->print("UP/DN: select track");
    gfx->setCursor(8, 272); gfx->print("SEL: play / open");
    gfx->setCursor(8, 296); gfx->print("HOLD: stop / home");
  }
  drawStatusBar(); dirty = false;
}

bool activeCallOverlay() {
  if (!IosCompanion::hasIncomingCall()) return false;
  uint32_t uid = IosCompanion::incomingCallUid();
  return uid != 0 && uid != callOverlayDismissedUid;
}

void closeNotificationPopup() {
  if (!notifPopupActive) return;
  notifPopupActive = false;
  notifPopupUid = 0;
  dirty = true;
}

void drawCallOverlay() {
  gfx->fillScreen(uiBackground());
  gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(0x07E0); gfx->setCursor(8, 24); gfx->print("CUỘC GỌI ĐẾN");
  uint32_t uid = IosCompanion::incomingCallUid();
  IosCompanion::Notification note;
  String caller = "iPhone", sub = "Điện thoại";
  if (IosCompanion::getNotificationByUid(uid, note)) {
    if (note.title.length()) caller = note.title;
    else if (note.app.length()) caller = note.app;
    if (note.app.length()) sub = note.app;
  }
  gfx->fillRoundRect(8, 42, 154, 140, 12, uiPanel());
  gfx->fillCircle(85, 84, 22, 0x05E0);
  gfx->setTextColor(0x0841); gfx->setCursor(79, 91); gfx->print("☎");
  gfx->setTextColor(uiText());
  int16_t y = 128;
  drawWrappedText(utf8FitWidth(caller, 140), 16, y, 140, 18, 2);
  gfx->setTextColor(uiMuted()); gfx->setCursor(16, 166); gfx->print(utf8FitWidth(sub, 136));
  // Positive / Negative ANCS controls with explicit physical key labels.
  gfx->fillRoundRect(8, 204, 74, 62, 10, 0xD800);
  gfx->setTextColor(WHITE); gfx->setCursor(26, 228); gfx->print("TỪ CHỐI");
  gfx->setCursor(30, 252); gfx->print("LEFT");
  gfx->fillRoundRect(88, 204, 74, 62, 10, 0x05E0);
  gfx->setTextColor(0x0841); gfx->setCursor(108, 228); gfx->print("NGHE");
  gfx->setCursor(112, 252); gfx->print("RIGHT");
  gfx->setTextColor(uiMuted());
  gfx->setCursor(8, 290); gfx->print("SEL/UP/DN: ẩn thông báo gọi");
  gfx->setCursor(8, 310); gfx->print("Cuộc gọi vẫn ở mục Thông báo");
}

void drawNotificationPopup() {
  IosCompanion::Notification note;
  if (!IosCompanion::getNotificationByUid(notifPopupUid, note)) return;
  uint16_t bg = uiBackground();
  gfx->fillScreen(bg);
  gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 26); gfx->print("THÔNG BÁO MỚI");
  String cat = IosCompanion::categoryLabel(note.category);
  if (note.activeCall) cat = "Cuộc gọi đến";
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 44); gfx->print(utf8FitWidth(cat, 100));
  String timeText = notificationTimeText(note);
  if (timeText.length()) gfx->setCursor(154 - textPixelWidth(timeText), 44); gfx->print(timeText);
  gfx->fillRoundRect(6, 56, 158, 216, 12, uiPanel());
  String app = note.app.length() ? note.app : String("iPhone");
  gfx->setTextColor(uiAccent()); gfx->setCursor(14, 78); gfx->print(utf8FitWidth(app, 142));
  gfx->drawFastHLine(14, 88, 142, uiMuted());
  int16_t y = 110;
  gfx->setTextColor(uiText());
  if (note.title.length()) {
    drawWrappedText(note.title, 14, y, 142, 18, 3);
    y += 4;
  }
  gfx->setTextColor(uiText());
  String body = note.message.length() ? note.message : String("(không có nội dung)");
  if (y < 252) drawWrappedText(body, 14, y, 142, 16, 7);
  gfx->setTextColor(uiMuted());
  gfx->setCursor(8, 296); gfx->print("Nhấn phím bất kỳ để đóng");
}

void drawFindAlarmOverlay() {
  uint16_t bg = findAlarmPhase ? 0xF800 : 0x3000;
  gfx->fillScreen(bg);
  gfx->setFont(u8g2_font_unifont_t_vietnamese1); gfx->setTextSize(1);
  gfx->setTextColor(findAlarmPhase ? 0x0841 : WHITE);
  gfx->setTextSize(2);
  String title = "TÌM ESP32";
  gfx->setCursor((screenW - textPixelWidth(title)) / 2, 110); gfx->print(title);
  gfx->setTextSize(1);
  String l2 = "Đèn nháy 100% • tìm máy";
  gfx->setCursor((screenW - textPixelWidth(l2)) / 2, 160); gfx->print(l2);
  String l3 = findBeepStarted ? "Đang phát tiếng bíp nhẹ" : "Cắm tai nghe để nghe bíp";
  gfx->setCursor((screenW - textPixelWidth(l3)) / 2, 184); gfx->print(utf8FitWidth(l3, 160));
  String l4 = "Nhấn phím để tắt";
  gfx->setCursor((screenW - textPixelWidth(l4)) / 2, 252); gfx->print(l4);
}

void drawTopOverlays() {
  // Find ESP32 alarm is the highest-priority overlay so its blinking screen
  // and stop key are never hidden by a notification or call card.
  if (findAlarmActive) drawFindAlarmOverlay();
  else if (activeCallOverlay()) drawCallOverlay();
  else if (notifPopupActive) drawNotificationPopup();
}

void drawScreen() {
  drawScreenBase();
  drawTopOverlays();
  dirty = false;
}

void drawUiNoticeOverlay() {
  if (!uiNotice.length() || (int32_t)(millis() - uiNoticeUntil) >= 0) return;
  gfx->setFont(u8g2_font_unifont_t_vietnamese1);
  gfx->setTextSize(1);
  String text = utf8FitWidth(uiNotice, 148);
  if (!text.length()) return;
  gfx->fillRoundRect(5, 20, 160, 22, 6, 0xFFE0);
  gfx->drawRoundRect(5, 20, 160, 22, 6, 0x2104);
  gfx->setTextColor(0x2104);
  gfx->setCursor((screenW - textPixelWidth(text)) / 2, 35);
  gfx->print(text);
}

void adjustLyricOffset(int32_t delta) {
  lyricOffsetMs = constrain(lyricOffsetMs + delta, -60000, 60000);
  prefs.begin("cbi-player", false); prefs.putInt("offset", lyricOffsetMs); prefs.end();
  dirty = true;
}

void showWatchface() {
  watchfaceView = true; homeView = false; quickShadeView = false; notificationsView = false;
  settingsView = false; radioMenuView = false; ytmView = false;
  nowPlayingView = false; showLyrics = false; notificationDetail = false;
}

void showHome() {
  watchfaceView = false; homeView = true; quickShadeView = false; notificationsView = false;
  settingsView = false; radioMenuView = false; ytmView = false;
  nowPlayingView = false; showLyrics = false; notificationDetail = false;
}

void setCaffeineUi(bool enabled) {
  caffeine = enabled;
  if (caffeine) lastScreenInput = millis();
  showUiNotice(caffeine ? "Giữ màn hình: BẬT" : "Giữ màn hình: TẮT", 1600);
  dirty = true;
}

void handleKey(Key k) {
  uint32_t now = millis();
  // A first physical key while asleep only wakes the display and is swallowed.
  if (displayAsleep) {
    wakeDisplay(true);
    dirty = true;
    return;
  }
  // Find ESP32 overlay is top priority: any key stops the alarm.
  if (findAlarmActive) {
    stopFindAlarm();
    showUiNotice("Đã tắt tìm ESP32", 1600);
    dirty = true; return;
  }
  // Incoming call overlay: LEFT = Negative (decline), RIGHT = Positive (accept).
  if (activeCallOverlay()) {
    uint32_t callUid = IosCompanion::incomingCallUid();
    if (k == LEFT) {
      bool ok = IosCompanion::answerCall(false);
      callOverlayDismissedUid = callUid;
      showUiNotice(ok ? "Đã từ chối cuộc gọi" : "Không gửi được lệnh từ chối", 1800);
    } else if (k == RIGHT) {
      bool ok = IosCompanion::answerCall(true);
      callOverlayDismissedUid = callUid;
      showUiNotice(ok ? "Đã trả lời cuộc gọi" : "Không gửi được lệnh nghe", 1800);
    } else {
      callOverlayDismissedUid = callUid;
    }
    lastScreenInput = now; lastLyricInput = now;
    dirty = true; return;
  }
  // Notification popup is an overlay: any key dismisses it and returns to the
  // underlying screen (Lyrics are preserved because their view state is untouched).
  if (notifPopupActive) {
    closeNotificationPopup();
    return;
  }
  lastScreenInput = now;
  lastLyricInput = now;

  if (wifiUi == WIFI_UI_MENU) {
    if (k == UP) wifiMenuSelected = (wifiMenuSelected + 4) % 5;
    else if (k == DOWN) wifiMenuSelected = (wifiMenuSelected + 1) % 5;
    else if (k == LEFT || k == MENU) wifiUi = WIFI_UI_OFF;
    else if (k == SELECT) {
      if (wifiMenuSelected == 0) { savedWifiSelected = 0; wifiUi = WIFI_UI_SAVED; }
      else if (wifiMenuSelected == 1) startWifiNetworkScan();
      else if (wifiMenuSelected == 2) beginManualWifiEntry();
      else if (wifiMenuSelected == 3) { if (!playerApEnabled) enablePlayerHotspot(); wifiUi = WIFI_UI_QR; }
      else enablePlayerHotspot();
    }
    dirty = true; return;
  }
  if (wifiUi == WIFI_UI_SAVED) {
    if (k == LEFT || k == MENU) wifiUi = WIFI_UI_MENU;
    else if (savedWifiCount && k == UP) savedWifiSelected = (savedWifiSelected + savedWifiCount - 1) % savedWifiCount;
    else if (savedWifiCount && k == DOWN) savedWifiSelected = (savedWifiSelected + 1) % savedWifiCount;
    else if (savedWifiCount && k == RIGHT) deleteSavedWifi(savedWifiSelected);
    else if (savedWifiCount && k == SELECT) connectSavedWifi(savedWifiSelected);
    dirty = true; return;
  }
  if (wifiUi == WIFI_UI_SCAN) {
    if (k == LEFT || k == MENU) {
      // Leave the shared scan running for the web page (or a later visit);
      // pollWifiScan() owns scanDelete() and will still publish its results.
      wifiScanInProgress = false;
      wifiUi = WIFI_UI_MENU;
    } else if (wifiScanInProgress) {
      // wait for asynchronous scan
    } else if (!wifiNetworkCount && k == SELECT) startWifiNetworkScan();
    else if (k == UP && wifiNetworkCount) wifiNetworkSelected = (wifiNetworkSelected + wifiNetworkCount - 1) % wifiNetworkCount;
    else if (k == DOWN && wifiNetworkCount) wifiNetworkSelected = (wifiNetworkSelected + 1) % wifiNetworkCount;
    else if (k == SELECT && wifiNetworkCount) {
      wifiSsid = wifiNetworks[wifiNetworkSelected]; wifiPassword = "";
      if (wifiNetworkOpen[wifiNetworkSelected]) saveWifiAndConnect();
      else { keyboardField = 1; keyboardText = ""; keyRow = keyCol = 0; wifiUi = WIFI_UI_KEYBOARD; }
    }
    dirty = true; return;
  }
  if (wifiUi == WIFI_UI_QR) {
    if (k == LEFT || k == SELECT || k == MENU) wifiUi = WIFI_UI_MENU;
    dirty = true; return;
  }
  if (wifiUi == WIFI_UI_KEYBOARD) {
    if (k == MENU) { wifiUi = WIFI_UI_MENU; dirty = true; return; }
    uint8_t previousRow = keyRow;
    if (k == UP) keyRow = (keyRow + 6) % 7;
    else if (k == DOWN) keyRow = (keyRow + 1) % 7;
    else if (k == LEFT || k == RIGHT) {
      if (keyRow == 6) {
        uint8_t token = 0;
        for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (keyCol == keyboardCmdStarts[t]) token = t;
        if (k == LEFT) token = (token + keyboardCmdCount - 1) % keyboardCmdCount;
        else token = (token + 1) % keyboardCmdCount;
        keyCol = keyboardCmdStarts[token];
      } else {
        size_t rowLen = strlen(keyboardRows[keyRow]);
        if (k == LEFT && keyCol) --keyCol;
        else if (k == RIGHT && keyCol + 1 < rowLen) ++keyCol;
      }
    } else if (k == SELECT) keyboardKey();
    if ((keyRow == 6) != (previousRow == 6)) keyCol = 0;
    if (keyRow == 6) {
      uint8_t token = 0;
      for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (keyCol == keyboardCmdStarts[t]) { token = t; break; }
      keyCol = keyboardCmdStarts[token];
    } else if (keyCol >= strlen(keyboardRows[keyRow])) {
      keyCol = strlen(keyboardRows[keyRow]) - 1;
    }
    dirty = true; return;
  }
  if (ytmView) {
    if (ytmScreen == YTM_SCREEN_LOADING) {
      if (k == LEFT) {
        ytmCancelRequest();
        ytmView = false; homeView = true; watchfaceView = false; ytmScreen = YTM_SCREEN_RESULTS;
        dirty = true;
      } else if (k == MENU) {
        ytmCancelRequest();
        ytmOpenServerKeyboard();
      }
      return;
    }
    if (ytmScreen == YTM_SCREEN_KEYBOARD || ytmScreen == YTM_SCREEN_SERVER_KEYBOARD) {
      if (k == MENU) { ytmScreen = YTM_SCREEN_RESULTS; dirty = true; return; }
      uint8_t previousRow = ytmKeyRow;
      if (k == UP) ytmKeyRow = (ytmKeyRow + 6) % 7;
      else if (k == DOWN) ytmKeyRow = (ytmKeyRow + 1) % 7;
      else if (k == LEFT || k == RIGHT) {
        if (ytmKeyRow == 6) {
          uint8_t token = 0;
          for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (ytmKeyCol == keyboardCmdStarts[t]) token = t;
          if (k == LEFT) token = (token + keyboardCmdCount - 1) % keyboardCmdCount;
          else token = (token + 1) % keyboardCmdCount;
          ytmKeyCol = keyboardCmdStarts[token];
        } else {
          size_t rowLen = strlen(keyboardRows[ytmKeyRow]);
          if (k == LEFT && ytmKeyCol) --ytmKeyCol;
          else if (k == RIGHT && ytmKeyCol + 1 < rowLen) ++ytmKeyCol;
        }
      } else if (k == SELECT) {
        if (ytmScreen == YTM_SCREEN_SERVER_KEYBOARD) ytmServerKeyboardKey(); else ytmKeyboardKey();
      }
      if ((ytmKeyRow == 6) != (previousRow == 6)) ytmKeyCol = 0;
      if (ytmKeyRow == 6) {
        uint8_t token = 0;
        for (uint8_t t = 0; t < keyboardCmdCount; ++t) if (ytmKeyCol == keyboardCmdStarts[t]) { token = t; break; }
        ytmKeyCol = keyboardCmdStarts[token];
      } else if (ytmKeyCol >= strlen(keyboardRows[ytmKeyRow])) {
        ytmKeyCol = strlen(keyboardRows[ytmKeyRow]) - 1;
      }
      dirty = true; return;
    }
    if (k == LEFT) { ytmView = false; homeView = true; watchfaceView = false; dirty = true; return; }
    if (k == MENU) { ytmOpenServerKeyboard(); return; }
    if (k == RIGHT) { ytmOpenKeyboard(); return; }
    if (k == UP && ytmTrackCount) {
      uint16_t loadedIdx[maxYtmTracks];
      uint8_t loadedN = ytmCollectIndices(loadedIdx, maxYtmTracks);
      int pos = -1;
      for (uint8_t i = 0; i < loadedN; ++i) if (loadedIdx[i] == ytmTrackSelected) { pos = (int)i; break; }
      if (pos > 0) {
        ytmTrackSelected = loadedIdx[pos - 1];
        dirty = true;
      } else {
        uint16_t page = ytmTrackSelected / ytmPageSize;
        if (page > 0 && !ytmPageLoading) ytmRequestPage((uint16_t)(page - 1), true);
      }
      return;
    }
    if (k == DOWN && ytmTrackCount) {
      uint16_t loadedIdx[maxYtmTracks];
      uint8_t loadedN = ytmCollectIndices(loadedIdx, maxYtmTracks);
      int pos = -1;
      for (uint8_t i = 0; i < loadedN; ++i) if (loadedIdx[i] == ytmTrackSelected) { pos = (int)i; break; }
      if (pos >= 0 && pos + 1 < loadedN) {
        ytmTrackSelected = loadedIdx[pos + 1];
        dirty = true;
      } else {
        uint16_t page = ytmTrackSelected / ytmPageSize;
        YtmPage *p = ytmFindPage(page, false);
        if (p && p->hasMore && !ytmPageLoading) ytmRequestPage((uint16_t)(page + 1), false);
      }
      return;
    }
    if (k == SELECT) {
      if (ytmTrackCount) ytmPlaySelected();
      else if (WiFi.isConnected()) ytmStartRequest(ytmLastReqType, ytmLastReqQuery);
      else showUiNotice("Wi-Fi not connected");
      return;
    }
    return;
  }
  if (watchfaceView) {
    if (k == SELECT) {
      homeSelected = 0;
      showHome();
    } else if (k == UP || k == MENU) {
      quickShadeView = true; watchfaceView = false; quickShadeSelected = 0;
    } else if (k == DOWN) {
      notificationsView = true; watchfaceView = false; notificationsSelected = 0; notificationDetail = false;
      IosCompanion::markAllRead();
    } else if (k == RIGHT) {
      if (isPlaying) {
        watchfaceView = false; nowPlayingView = true;
        resetLyricAnimation();
        lastLyricInput = now;
      } else {
        showUiNotice("Chưa phát nhạc", 1600);
      }
    }
    dirty = true; return;
  }
  if (quickShadeView) {
    if (k == UP) quickShadeSelected = (quickShadeSelected + 4) % 5;
    else if (k == DOWN) quickShadeSelected = (quickShadeSelected + 1) % 5;
    else if (k == LEFT || k == MENU) { quickShadeView = false; watchfaceView = true; dirty = true; return; }
    else if (k == SELECT) {
      if (quickShadeSelected == 0) {
        uint8_t next = screenBrightness >= 100 ? 20 : (uint8_t)(((screenBrightness / 20) + 1) * 20);
        if (next < 20) next = 20;
        if (next > 100) next = 100;
        setScreenBrightness(next);
        prefs.begin("cbi-player", false); prefs.putUChar("brightness", screenBrightness); prefs.end();
        showUiNotice(String("Độ sáng: ") + screenBrightness + "%", 1200);
      } else if (quickShadeSelected == 1) {
        if (audio.getVolume()) { rememberedVolume = audio.getVolume(); setVolumeLevel(0, true); showUiNotice("Đã tắt tiếng", 1200); }
        else { setVolumeLevel(rememberedVolume ? rememberedVolume : 8, true); showUiNotice("Đã bật tiếng", 1200); }
      } else if (quickShadeSelected == 2) {
        setCaffeineUi(!caffeine);
      } else if (quickShadeSelected == 3) {
        bool next = !bleEnabled;
        bool ok = setBleEnabled(next);
        showUiNotice(next ? (ok ? "BLE Companion: BẬT" : "Không bật được BLE") : "BLE Companion: TẮT", 1800);
      } else if (quickShadeSelected == 4) {
        String err; int code = 0;
        if (!triggerFindIphone(&err, &code)) showUiNotice(err, 2600);
      }
    }
    dirty = true; return;
  }
  if (notificationsView) {
    uint8_t count = IosCompanion::notificationCount();
    if (k == UP && count) notificationsSelected = (notificationsSelected + count - 1) % count;
    else if (k == DOWN && count) notificationsSelected = (notificationsSelected + 1) % count;
    else if (k == SELECT) { if (count) notificationDetail = !notificationDetail; }
    else if (k == LEFT || k == MENU) {
      notificationsView = false; notificationDetail = false; showWatchface();
    }
    dirty = true; return;
  }
  if (homeView) {
    if (k == UP) homeSelected = (homeSelected + 4) % 5;
    else if (k == DOWN) homeSelected = (homeSelected + 1) % 5;
    else if (k == LEFT || k == MENU) { showWatchface(); }
    else if (k == SELECT) {
      homeView = false;
      if (homeSelected == 0) {
        watchfaceView = false; quickShadeView = false; notificationsView = false;
        settingsView = false; radioMenuView = false; ytmView = false;
        nowPlayingView = false; showLyrics = false;
        if (isPlaying && !radioMode && currentTrackIndex < trackCount) selected = currentTrackIndex;
      } else if (homeSelected == 1) {
        watchfaceView = false; settingsView = false; nowPlayingView = false; radioMenuView = true; radioSelected = 0;
      } else if (homeSelected == 2) {
        ytmOpenView();
      } else if (homeSelected == 3) {
        watchfaceView = false; notificationsView = true; notificationsSelected = 0; notificationDetail = false;
        IosCompanion::markAllRead();
      } else {
        watchfaceView = false; settingsPage = SETTINGS_HOME; settingsSelected = 0; settingsView = true; radioMenuView = false; nowPlayingView = false;
      }
    }
    dirty = true; return;
  }
  if (radioMenuView) {
    if (k == UP) radioSelected = (radioSelected + radioPresetCount - 1) % radioPresetCount;
    else if (k == DOWN) radioSelected = (radioSelected + 1) % radioPresetCount;
    else if (k == LEFT || k == MENU) { radioMenuView = false; homeView = true; }
    else if (k == SELECT) {
      if (WiFi.isConnected()) {
        radioMenuView = false;
        playRadio(radioPresets[radioSelected].url, radioPresets[radioSelected].name);
      } else showUiNotice("Wi-Fi not connected");
    }
    dirty = true; return;
  }
  if (settingsView) {
    if (settingsPage == SETTINGS_HOME) {
      if (k == UP) settingsSelected = (settingsSelected + 5) % 6;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 6;
      else if (k == LEFT || k == MENU) { showHome(); }
      else if (k == SELECT) {
        if (settingsSelected == 0) { wifiMenuSelected = 0; wifiUi = WIFI_UI_MENU; }
        else if (settingsSelected == 1) { settingsPage = SETTINGS_BLE; settingsSelected = 0; }
        else if (settingsSelected == 2) { settingsPage = SETTINGS_FIND; settingsSelected = 0; }
        else if (settingsSelected == 3) { settingsPage = SETTINGS_DISPLAY; settingsSelected = 0; }
        else if (settingsSelected == 4) { settingsPage = SETTINGS_STORAGE; settingsSelected = 0; }
        else { settingsPage = SETTINGS_ABOUT; settingsSelected = 0; }
      }
      dirty = true; return;
    }
    if (settingsPage == SETTINGS_BLE) {
      if (k == UP) settingsSelected = (settingsSelected + 3) % 4;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 4;
      else if (k == LEFT || k == MENU) { settingsPage = SETTINGS_HOME; settingsSelected = 1; }
      else if (k == SELECT) {
        if (settingsSelected == 0) {
          bool ok = IosCompanion::resetPairing();
          callOverlayDismissedUid = 0; closeNotificationPopup();
          showUiNotice(ok ? "Đã xóa ghép nối BLE" : "Xóa ghép nối thất bại", 2200);
        } else if (settingsSelected == 1) {
          ancsEnabled = !ancsEnabled;
          if (!ancsEnabled) { closeNotificationPopup(); IosCompanion::dismissCall(); }
          IosCompanion::setAncsEnabled(ancsEnabled);
          prefs.begin("cbi-player", false); prefs.putBool("ancsEn", ancsEnabled); prefs.end();
          showUiNotice(ancsEnabled ? "ANCS: BẬT" : "ANCS: TẮT", 1600);
        } else if (settingsSelected == 2) {
          amsEnabled = !amsEnabled;
          IosCompanion::setAmsEnabled(amsEnabled);
          prefs.begin("cbi-player", false); prefs.putBool("amsEn", amsEnabled); prefs.end();
          showUiNotice(amsEnabled ? "AMS: BẬT" : "AMS: TẮT", 1600);
        } else {
          bleBoost = !bleBoost;
          IosCompanion::setMediaBoost(bleBoost);
          prefs.begin("cbi-player", false); prefs.putBool("bleBoost", bleBoost); prefs.end();
          showUiNotice(bleBoost ? "BLE media boost: BẬT" : "BLE media boost: TẮT", 1600);
        }
      }
      dirty = true; return;
    }
    if (settingsPage == SETTINGS_FIND) {
      if (k == UP) settingsSelected = (settingsSelected + 2) % 3;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 3;
      else if (k == LEFT || k == MENU) { settingsPage = SETTINGS_HOME; settingsSelected = 2; }
      else if (k == SELECT) {
        if (settingsSelected == 0) {
          findMode = (uint8_t)((findMode + 1) % 3);
          prefs.begin("cbi-player", false); prefs.putUChar("findMode", findMode); prefs.end();
          showUiNotice(String("Tìm iPhone: ") + findModeLabel(findMode), 1800);
        } else if (settingsSelected == 1) {
          barkEnabled = !barkEnabled;
          prefs.begin("cbi-player", false); prefs.putBool("barkEn", barkEnabled); prefs.end();
          showUiNotice(barkEnabled ? (barkConfigured() ? "Bark Critical: BẬT" : "Bark: chưa cấu hình trên Web") : "Bark Critical: TẮT", 2200);
        } else {
          findBeep = !findBeep;
          prefs.begin("cbi-player", false); prefs.putBool("findBeep", findBeep); prefs.end();
          showUiNotice(findBeep ? "Chuông tìm máy: BẬT" : "Chuông tìm máy: TẮT", 1600);
        }
      }
      dirty = true; return;
    }
    if (settingsPage == SETTINGS_DISPLAY) {
      if (k == UP) settingsSelected = (settingsSelected + 4) % 5;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 5;
      else if (k == LEFT || k == MENU) { settingsPage = SETTINGS_HOME; settingsSelected = 3; }
      else if (k == SELECT) {
        if (settingsSelected == 0) {
          themeMode = (themeMode + 1) % 3;
          prefs.begin("cbi-player", false); prefs.putUChar("theme", themeMode); prefs.end();
        } else if (settingsSelected == 1) {
          showAlbumArt = !showAlbumArt;
          prefs.begin("cbi-player", false); prefs.putBool("cover", showAlbumArt); prefs.end();
        } else if (settingsSelected == 2) {
          screenTimeout = nextScreenTimeout(screenTimeout);
          prefs.begin("cbi-player", false); prefs.putUShort("scrTimeout", screenTimeout); prefs.end();
          lastScreenInput = now;
          showUiNotice(String("Hẹn giờ tắt màn: ") + (screenTimeout == 0 ? String("TẮT") : String(screenTimeout) + "s"), 1800);
        } else if (settingsSelected == 3) {
          lyricAwake = !lyricAwake;
          prefs.begin("cbi-player", false); prefs.putBool("lyricAwake", lyricAwake); prefs.end();
          showUiNotice(lyricAwake ? "Lyric thức: BẬT" : "Lyric thức: TẮT", 1600);
        } else {
          settingsPage = SETTINGS_LYRICS; settingsSelected = 0;
        }
      }
      dirty = true; return;
    }
    if (settingsPage == SETTINGS_STORAGE) {
      if (k == SELECT) {
        if (downloadBusy) showUiNotice("Download in progress");
        else if (!sdReady) showUiNotice("SD card missing");
        else {
          if (isPlaying && !radioMode) stopTrack();
          pendingLibraryRescan = true; dirty = true; showUiNotice("Đang tải lại thư viện");
        }
      } else if (k == LEFT || k == MENU) { settingsPage = SETTINGS_HOME; settingsSelected = 4; }
      dirty = true; return;
    }
    if (settingsPage == SETTINGS_ABOUT) {
      if (k == LEFT || k == MENU || k == SELECT) { settingsPage = SETTINGS_HOME; settingsSelected = 5; }
      dirty = true; return;
    }
    if (settingsPage == SETTINGS_LYRICS) {
      constexpr uint8_t lyricSettingCount = 16;
      auto adjustLyricSetting = [&](uint8_t idx, int dir) {
        prefs.begin("cbi-player", false);
        switch (idx) {
          case 0: lyricsEnabled = !lyricsEnabled; if (!lyricsEnabled) showLyrics = false; prefs.putBool("lyrics", lyricsEnabled); break;
          case 1: lyricFont = (uint8_t)((lyricFont + dir + 3) % 3); prefs.putUChar("lyrfont", lyricFont); break;
          case 2: lyricScale = (uint8_t)((lyricScale - 1 + dir + 3) % 3 + 1); prefs.putUChar("scale", lyricScale); break;
          case 3: lyricAlign = lyricAlign ? 0 : 1; prefs.putUChar("lyralign", lyricAlign); break;
          case 4: lyricColor = (uint8_t)((lyricColor + dir + 8) % 8); prefs.putUChar("lyrcolor", lyricColor); break;
          case 5: lyricColorMode = (uint8_t)((lyricColorMode + dir + 3) % 3); prefs.putUChar("lyrcolormode", lyricColorMode); break;
          case 6: lyricColor2 = (uint8_t)((lyricColor2 + dir + 9) % 9); prefs.putUChar("lyrcolor2", lyricColor2); break;
          case 7: lyricAppear = (uint8_t)((lyricAppear + dir + 5) % 5); prefs.putUChar("lyrappear", lyricAppear); break;
          case 8: lyricDisappear = (uint8_t)((lyricDisappear + dir + 4) % 4); prefs.putUChar("lyrdisappear", lyricDisappear); break;
          case 9: lyricMotion = (uint8_t)((lyricMotion + dir + 5) % 5); prefs.putUChar("lyrmotion", lyricMotion); break;
          case 10: {
            int next = (int)lyricSpacing + (dir >= 0 ? 5 : -5);
            if (next > 140) next = 80; else if (next < 80) next = 140;
            lyricSpacing = (uint8_t)next; prefs.putUChar("lyrspacing", lyricSpacing); break;
          }
          case 11: lyricLayout = lyricLayout ? 0 : 1; prefs.putUChar("lyrlayout", lyricLayout); break;
          case 12: {
            int next = (int)lyricMaxChars + (dir >= 0 ? 10 : -10);
            if (next > 100) next = 20; else if (next < 20) next = 100;
            lyricMaxChars = (uint8_t)next; prefs.putUChar("lyrmaxchars", lyricMaxChars); break;
          }
          case 13: lyricUppercase = !lyricUppercase; prefs.putBool("lyrupper", lyricUppercase); break;
          case 14: lyricScroll = !lyricScroll; prefs.putBool("lyrscroll", lyricScroll); break;
          default: {
            int32_t next = constrain(lyricOffsetMs + (dir >= 0 ? 50 : -50), -60000L, 60000L);
            lyricOffsetMs = next; prefs.putInt("offset", lyricOffsetMs); break;
          }
        }
        prefs.end();
        lyricShownIndex = lyricPrevIndex = 0xFFFF;
        dirty = true;
      };
      if (k == UP) settingsSelected = (settingsSelected + lyricSettingCount - 1) % lyricSettingCount;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % lyricSettingCount;
      else if (k == MENU) { settingsPage = SETTINGS_DISPLAY; settingsSelected = 4; }
      else if (k == LEFT) adjustLyricSetting(settingsSelected, -1);
      else if (k == RIGHT || k == SELECT) adjustLyricSetting(settingsSelected, 1);
      dirty = true; return;
    }
    dirty = true; return;
  }
  if (k == MENU) {
    if (nowPlayingView) {
      if (radioMode) { clearPendingPlayback(); stopTrack(); showWatchface(); dirty = true; return; }
      showWatchface(); dirty = true; return;
    }
    if (!homeView && !settingsView && !radioMenuView && !watchfaceView && !quickShadeView && !notificationsView && !ytmView) {
      // Library: stop active playback and stay, or return Home with a notice.
      if (isPlaying) { clearPendingPlayback(); stopTrack(); showUiNotice("Đã dừng phát"); }
      else { showHome(); showUiNotice("Home"); }
      dirty = true; return;
    }
    dirty = true; return;
  }
  if (nowPlayingView) {
    if (k == UP) setVolumeLevel(audio.getVolume() + 1, true);
    else if (k == DOWN) setVolumeLevel(audio.getVolume() > 0 ? audio.getVolume() - 1 : 0, true);
    else if (k == SELECT) togglePause();
    else if (k == LEFT && !radioMode && trackCount) { uint8_t idx = 0; if (prevTrackIndexSafe(idx)) playTrack(idx); }
    else if (k == RIGHT && !radioMode && trackCount) { uint8_t idx = 0; if (nextTrackIndexSafe(idx)) playTrack(idx); }
    dirty = true; return;
  }
  // Library: LEFT returns Home.
  if (k == LEFT) { showHome(); dirty = true; return; }
  if (!trackCount) return;
  switch (k) {
    case UP: selected = (selected + trackCount - 1) % trackCount; dirty = true; break;
    case DOWN: selected = (selected + 1) % trackCount; dirty = true; break;
    case RIGHT: selected = (selected + 1) % trackCount; dirty = true; break;
    case SELECT:
      if (isPlaying && !radioMode && selected == currentTrackIndex) {
        nowPlayingView = true; showLyrics = false; resetLyricAnimation(); lastLyricInput = now; dirty = true;
      } else playTrack(selected);
      dirty = true; break;
    case MENU: break;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(Pins::ampCtrl, OUTPUT);
  digitalWrite(Pins::ampCtrl, LOW); // TPA6132A2 shutdown/mute during boot when CTRL is wired.
  pinMode(Pins::ampDetect, INPUT_PULLUP);
  for (auto &b : buttons) pinMode(b.pin, INPUT_PULLUP);
  gfx->begin(); gfx->fillScreen(BLACK);
  gfx->setUTF8Print(true);
  gfx->setFont(u8g2_font_unifont_t_vietnamese1);
  ledcAttach(Pins::tftBl, 5000, 8);
  setScreenBrightness(screenBrightness);
  sampleHeadphoneDetect();
  lastHeadphoneSample = millis();
  gfx->setTextSize(1);
  gfx->fillScreen(0x1082);
  gfx->fillRoundRect(17, 55, 136, 136, 22, 0x2104);
  gfx->drawRoundRect(17, 55, 136, 136, 22, 0x07FF);
  gfx->fillCircle(85, 112, 35, 0x07FF);
  gfx->fillTriangle(77, 94, 77, 130, 103, 112, WHITE);
  const char *splashLines[] = {"music DIY by khaidz", "MUSIC PLAYER", "Starting up..."};
  const int16_t splashY[] = {221, 245, 282};
  const uint16_t splashColors[] = {WHITE, 0x07FF, 0x7BEF};
  for (uint8_t i = 0; i < 3; ++i) {
    String line = utf8FitWidth(splashLines[i], 166);
    int16_t x = (screenW - textPixelWidth(line)) / 2;
    if (x < 2) x = 2;
    gfx->setTextColor(splashColors[i]);
    gfx->setCursor(x, splashY[i]);
    gfx->print(line);
  }
  gfx->drawRoundRect(25, 296, 120, 8, 4, 0x7BEF);
  gfx->fillRoundRect(27, 298, 68, 4, 2, 0x07FF);
  delay(1000);
  sdMutex = xSemaphoreCreateMutex();
  saveMutex = xSemaphoreCreateMutex();
  sdSpi.begin(Pins::sdSck, Pins::sdMiso, Pins::sdMosi, Pins::sdCs);
  // Start conservative (10 MHz); raise only after confirming wiring/card stability.
  sdReady = SD.begin(Pins::sdCs, sdSpi, 10000000, "/sd", 10);
  sdUserUnmounted = false;
  sdMountError = !sdReady;
  if (sdReady) pendingLibraryRescan = true;
  Audio::audio_info_callback = audioInfo;
  audio.setPinout(Pins::i2sBclk, Pins::i2sLrclk, Pins::i2sData);
  audio.setConnectionTimeout(8000, 12000);
  setVolumeLevel(8, false);
  startWifiPortal();
  setScreenBrightness(screenBrightness);
  digitalWrite(Pins::ampCtrl, HIGH);
  TJpgDec.setSwapBytes(false);
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(tftJpgOutput);
  keyEventQueue = xQueueCreate(16, sizeof(Key));
  lyricRequestQueue = xQueueCreate(2, sizeof(LyricRequest *));
  lyricResultQueue = xQueueCreate(4, sizeof(LyricResult *));
  playbackQueue = xQueueCreate(8, sizeof(PendingRadioPlay *));
  webJobQueue = xQueueCreate(maxWebJobs, sizeof(uint8_t));
  webJobMutex = xSemaphoreCreateMutex();
  ytmRequestQueue = xQueueCreate(3, sizeof(YtmRequest *));
  ytmResultQueue = xQueueCreate(3, sizeof(YtmResult *));
  ytmCoverRequestQueue = xQueueCreate(2, sizeof(YtmCoverRequest *));
  ytmCoverResultQueue = xQueueCreate(2, sizeof(YtmCoverResult *));
  BaseType_t networkCore = uiCoreId == 1 ? 0 : 1;
  if (lyricRequestQueue && lyricResultQueue) {
    xTaskCreatePinnedToCore(lyricWorkerTask, "lyric-net", 16384, nullptr, 1, nullptr, networkCore);
  }
  if (ytmRequestQueue && ytmResultQueue) {
    xTaskCreatePinnedToCore(ytmWorkerTask, "ytm-net", 16384, nullptr, 1, nullptr, networkCore);
  }
  if (ytmCoverRequestQueue && ytmCoverResultQueue) {
    xTaskCreatePinnedToCore(ytmCoverWorkerTask, "ytm-cover", 12288, nullptr, 1, nullptr, networkCore);
  }
  if (playbackQueue && webJobQueue && webJobMutex) {
    if (xTaskCreatePinnedToCore(networkWorkerTask, "web-net", 20480, nullptr, 1, nullptr, networkCore) == pdPASS) {
      networkWorkerReady = true;
    }
  }
  // Keep button sampling on the same core as Arduino's UI/control loop.
  // The ESP-IDF Wi-Fi/LwIP workers retain their framework-managed affinity.
  if (keyEventQueue && xTaskCreatePinnedToCore(inputTask, "button-input", 3072, nullptr, 2, &inputTaskHandle, uiCoreId) != pdPASS) {
    vQueueDelete(keyEventQueue); keyEventQueue = nullptr;
  }
  lastScreenInput = lastLyricInput = millis();
  displayAsleep = false;
  applyCompanionSettings();
  if (bleEnabled) {
    if (!IosCompanion::start(true)) {
      bleEnabled = false;
      showUiNotice("Không khởi động được BLE", 3000);
    }
  }
  watchfaceView = true; homeView = false; quickShadeView = false; notificationsView = false;
  settingsView = false; radioMenuView = false; ytmView = false; nowPlayingView = false; showLyrics = false;
  dirty = true;
}

void loop() {
  const uint32_t nowMs = millis();
  if (nowMs - lastHeadphoneSample >= 1000) { lastHeadphoneSample = nowMs; sampleHeadphoneDetect(); }
  audio.loop();
  server.handleClient();
  IosCompanion::loop();
  processPendingPlayback();
  pollWifiScan();
  processStreamMetadata();
  processLocalMetadata();
  processPendingLocalLyricLookup(nowMs);
  processLyricResults();
  processYtmResults();
  processYtmCoverResults();
  updateFindAlarm(nowMs);
  updateBarkJob();
  static bool prevBarkBusy = false, prevBarkOk = false;
  if (prevBarkBusy && !barkBusy) {
    if (!displayAsleep) showUiNotice(barkLastOk ? "Bark Critical Alert đã gửi" : "Gửi Bark thất bại", 2200);
    dirty = true;
  } else if (prevBarkBusy != barkBusy || prevBarkOk != barkLastOk) {
    dirty = true;
  }
  prevBarkBusy = barkBusy; prevBarkOk = barkLastOk;
  if (ytmView && ytmScreen == YTM_SCREEN_LOADING && nowMs - ytmLastAnim >= 250) {
    ytmLastAnim = nowMs;
    dirty = true;
  }
  if (pendingNetActionCount && (int32_t)(nowMs - pendingNetActions[0].dueAt) >= 0) {
    PendingNetAction act = pendingNetActions[0];
    for (uint8_t i = 1; i < pendingNetActionCount; ++i) pendingNetActions[i - 1] = pendingNetActions[i];
    --pendingNetActionCount;
    if (act.action == 1) {
      wifiSsid = act.ssid; wifiPassword = act.password;
      saveWifiAndConnect();
    } else if (act.action == 2) {
      // Re-resolve by SSID: a delete in between may have shifted the indexes.
      int idx = -1;
      for (uint8_t i = 0; i < savedWifiCount; ++i) if (savedWifiSsids[i] == act.ssid) { idx = i; break; }
      if (idx >= 0) connectSavedWifi((uint8_t)idx);
    } else if (act.action == 3) {
      WiFi.softAPdisconnect(true); playerApEnabled = false;
      prefs.begin("cbi-player", false); prefs.putBool("apDisabled", true); prefs.end();
      dirty = true;
    }
  }
  bool manualRescan = false;
  if (!downloadBusy.load() && pendingLibraryRescan.exchange(false)) {
    if (isPlaying && !radioMode) stopTrack();
    invalidateSdStorageCache();
    dirty = true;
    manualRescan = true;
  }
  if (sdReady && !downloadBusy.load() && !sdIndexScan.active &&
      (manualRescan || sdIndexDirty.load() || !sdIndexCache.valid)) {
    if (manualRescan || !sdIndexLastFailAt ||
        (uint32_t)(nowMs - sdIndexLastFailAt) >= 2500UL) {
      sdLock();
      if (sdReady && !downloadBusy.load() && !sdIndexScan.active)
        sdIndexStartLocked(manualRescan);
      sdUnlock();
    }
  }
  processSdIndexScan();
  if (wifiConnecting) {
    wl_status_t wifiStatus = WiFi.status();
    bool sameSsid = wifiStatus == WL_CONNECTED && WiFi.SSID() == wifiSsid;
    if (wifiWaitForDrop) {
      // Reconnecting to the currently associated SSID: require observing a
      // drop first so the stale association is never mistaken for success.
      if (wifiStatus != WL_CONNECTED || WiFi.SSID() != wifiSsid) wifiWaitForDrop = false;
      sameSsid = false;
    }
    if (sameSsid) {
      if (!wifiConnectedAt) wifiConnectedAt = nowMs;
      if (nowMs - wifiConnectedAt >= 500) {
        wifiConnecting = false; wifiWaitForDrop = false; dirty = true;
        if (restartAfterWifiConnect) {
          restartAfterWifiConnect = false;
          prefs.begin("cbi-player", false); prefs.putBool("apDisabled", true); prefs.end();
          playerApEnabled = false;
          WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA);
          delay(150); ESP.restart();
        }
      }
    } else {
      wifiConnectedAt = 0;
      if (nowMs - wifiConnectStartedAt >= 20000) {
        wifiConnecting = false; wifiWaitForDrop = false; restartAfterWifiConnect = false; dirty = true;
      }
    }
  }
  // If the AP was disabled for a saved network but that network is gone,
  // automatically bring the hotspot back so the player is reachable again.
  if (!playerApEnabled && !wifiConnecting && WiFi.status() != WL_CONNECTED) {
    if (!wifiDownSince) wifiDownSince = nowMs;
    else if (nowMs - wifiDownSince >= 30000) { wifiDownSince = 0; enablePlayerHotspot(false); }
  } else if (WiFi.status() == WL_CONNECTED) {
    wifiDownSince = 0;
  }
  // ANCS notification popups wake the display when enabled. Popups are
  // overlays; the underlying screen (including Lyrics) stays intact.
  uint32_t popSerial = IosCompanion::popupSerial();
  if (popSerial != notifPopupSeenSerial) {
    notifPopupSeenSerial = popSerial;
    uint32_t popupUid = 0; uint8_t popupCategory = 0;
    if (IosCompanion::takePopupUid(popupUid, popupCategory) && ancsEnabled) {
      if (displayAsleep) wakeDisplay(false);
      lastScreenInput = nowMs;
      lastLyricInput = nowMs;
      if (popupCategory == 1) {
        notifPopupActive = false; notifPopupUid = 0;
      } else {
        notifPopupActive = true; notifPopupUid = popupUid; notifPopupCategory = popupCategory; notifPopupShownAt = nowMs;
      }
      dirty = true;
    }
  }
  if (notifPopupActive) {
    IosCompanion::Notification popupNote;
    if (!ancsEnabled || !IosCompanion::getNotificationByUid(notifPopupUid, popupNote) ||
        (uint32_t)(nowMs - notifPopupShownAt) >= 6000UL) {
      closeNotificationPopup();
    }
  }
  if (!IosCompanion::hasIncomingCall()) callOverlayDismissedUid = 0;
  static uint32_t seenNotifVersion = 0;
  uint32_t notifVersion = IosCompanion::eventVersion();
  if (notifVersion != seenNotifVersion) {
    seenNotifVersion = notifVersion;
    dirty = true;
    if (notificationsView) {
      uint8_t nCount = IosCompanion::notificationCount();
      if (!nCount) { notificationsSelected = 0; notificationDetail = false; }
      else if (notificationsSelected >= nCount) notificationsSelected = nCount - 1;
    }
  }
  static int8_t lastBleState = -1;
  int8_t bleState = !bleEnabled ? 0 : (!IosCompanion::isInitialized() ? 1 : (IosCompanion::isLinkReady() ? 3 : (IosCompanion::isConnected() ? 2 : 1)));
  if (bleState != lastBleState) { lastBleState = bleState; dirty = true; }

  bool ended;
  portENTER_CRITICAL(&metadataMux);
  ended = audioEnded; audioEnded = false;
  portEXIT_CRITICAL(&metadataMux);
  if (ended) {
    if (findAlarmActive && findBeepStarted) {
      // Short Find ESP32 beep finished; updateFindAlarm() repeats it.
    } else if (hasPendingPlayback()) {
      // A newer track is queued; processPendingPlayback() will start it.
    } else if (ytMusicMode && radioMode && ytmPlayingFromList) {
      ytmHandleTrackEnded();
    } else if (!radioMode && trackCount > 1) {
      // playTrack() saves keepLyrics and calls stopTrack() itself; calling
      // stopTrack() here first would clear showLyrics/nowPlayingView and drop
      // the lyric screen on every automatic track change.
      uint8_t nextIdx = 0;
      if (nextTrackIndexSafe(nextIdx)) playTrack(nextIdx);
    } else { stopTrack(); dirty = true; }
  }
  monitorYtmPlayback(nowMs);
  Key inputEvent;
  if (keyEventQueue) {
    while (xQueueReceive(keyEventQueue, &inputEvent, 0) == pdTRUE) handleKey(inputEvent);
  } else {
    for (uint8_t i = 0; i < 4; ++i) if (pressed(buttons[i])) handleKey(static_cast<Key>(i));
    if (readSelectEvent(inputEvent)) handleKey(inputEvent);
  }
  // Timed lyrics auto-open after 15 s idle in Now Playing using its own timer,
  // and only while the display is awake and no overlay is covering the screen.
  if (!lyricsEnabled || !nowPlayingView) showLyrics = false;
  bool overlayBlocking = notifPopupActive || activeCallOverlay() || findAlarmActive;
  bool canAutoOpenLyrics = nowPlayingView && !showLyrics && lyricsEnabled && isPlaying && !paused &&
                           !watchfaceView && !homeView && !quickShadeView && !notificationsView &&
                           !settingsView && !radioMenuView && !ytmView && wifiUi == WIFI_UI_OFF &&
                           !displayAsleep && !overlayBlocking;
  if (canAutoOpenLyrics && (uint32_t)(nowMs - lastLyricInput) >= 15000UL) {
    showLyrics = true;
    resetLyricAnimation();
    lastFrame = 0;
    dirty = true;
  }
  // Lower button polling load while media is active; keep settings/navigation
  // responsive when idle. The I2S DMA continues independently of this cadence.
  inputPollIntervalMs = (isPlaying || showLyrics) ? 8 : 5;
  // Screen timeout. Only caffeine, lyricAwake (when actively playing lyrics),
  // and find/call/notification overlays hold the display awake.
  if (!displayAsleep && screenTimeout > 0 && !findAlarmActive && !notifPopupActive && !activeCallOverlay()) {
    bool policyPause = caffeine || (lyricAwake && showLyrics && isPlaying && !paused && lyricCount > 0);
    if (!policyPause && (uint32_t)(nowMs - lastScreenInput) >= (uint32_t)screenTimeout * 1000UL) {
      sleepDisplay();
    }
  }
  if (!displayAsleep && showLyrics && lyricCount) {
    uint16_t oldLyricIndex = lyricIndex;
    computeLyricIndex(millis());
    if (lyricIndex != oldLyricIndex) dirty = true;
    if (lyricIndex >= lyricCount) lyricIndex = 0;
    static uint32_t lastLyricBucket = 0;
    uint32_t lyricBucket = millis() / 300;
    // Only measure with the real font when a 300 ms marquee tick has elapsed.
    if (lyricScroll && lyricBucket != lastLyricBucket) {
      lastLyricBucket = lyricBucket;
      gfx->setFont(lyricFont == 1 ? u8g2_font_unifont_t_vietnamese2 : u8g2_font_unifont_t_vietnamese1);
      gfx->setTextSize(lyricScale);
      int16_t maxTextWidth = lyricAlign ? (screenW - 2) : (screenW - 12);
      if (textPixelWidth(lyrics[lyricIndex].text) > maxTextWidth) dirty = true;
    }
    uint32_t animNow = millis();
    bool lyricAnimating = lyricMotion != 0 || lyricColorMode == 2 || lyricAppear == 1 ||
                          (lyricAppear != 0 && animNow - lyricShownAt < 420) ||
                          (lyricPrevIndex < lyricCount && animNow - lyricPrevAt < 420);
    if (lyricAnimating && animNow - lastFrame >= 33) dirty = true;
  }
  if (millis() - lastStatusRefresh >= 30000) { lastStatusRefresh = millis(); dirty = true; }
  bool directRefreshOk = !displayAsleep && nowPlayingView && !showLyrics &&
                         !findAlarmActive && !notifPopupActive && !activeCallOverlay();
  static uint32_t progressRefresh = 0;
  bool ytmProgressOk = ytMusicMode && ytmPlayingFromList && ytmPlayingTrack.dur > 0;
  if (!displayAsleep && isPlaying && !paused && !findAlarmActive && !notifPopupActive &&
      !activeCallOverlay() && millis() - progressRefresh >= 500) {
    if (directRefreshOk && (!radioMode || ytmProgressOk)) {
      drawNowPlayingProgress(); progressRefresh = millis();
      if (uiNotice.length() && (int32_t)(millis() - uiNoticeUntil) < 0) drawUiNoticeOverlay();
    } else if (watchfaceView && !homeView && !quickShadeView && !notificationsView &&
               !settingsView && !radioMenuView && !ytmView && wifiUi == WIFI_UI_OFF) {
      drawPlaybackProgressBar(14, 242, 142, 4, uiAccent(), 0x4208);
      progressRefresh = millis();
    }
  }
  static uint32_t lastTitleBucket = 0;
  uint32_t titleBucket = millis() / 300;
  if (directRefreshOk && titleOverflow && titleBucket != lastTitleBucket) {
    lastTitleBucket = titleBucket;
    drawNowPlayingTitle();
    if (uiNotice.length() && (int32_t)(millis() - uiNoticeUntil) < 0) drawUiNoticeOverlay();
  }
  if (uiNotice.length() && (int32_t)(millis() - uiNoticeUntil) >= 0) { uiNotice = ""; dirty = true; }
  if (!displayAsleep && dirty && millis() - lastFrame >= 33) {
    drawScreen();
    drawUiNoticeOverlay();
    lastFrame = millis();
  }
  delay(1);
}
