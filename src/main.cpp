#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <string.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include <atomic>
#include <time.h>
#include <ArduinoJson.h>
#include <qrcode.h>
#include <U8g2lib.h>
#include <Arduino_GFX_Library.h>
#include <TJpg_Decoder.h>
#include <Audio.h>
#include "web_ui.h"

namespace Pins {
constexpr int tftSck = 12, tftMosi = 11, tftCs = 10, tftDc = 9, tftReset = 8, tftBl = 21;
constexpr int sdSck = 17, sdMosi = 18, sdCs = 15, sdMiso = 16;
constexpr int i2sBclk = 4, i2sLrclk = 5, i2sData = 6;
constexpr int ampCtrl = 47, ampDetect = 48, batterySense = 1;
constexpr int keyUp = 38, keyDown = 39, keyLeft = 40, keyRight = 41, keySelect = 42;
}

constexpr uint16_t screenW = 170, screenH = 320;
constexpr uint8_t maxTracks = 200;
constexpr uint16_t maxLyrics = 200;
constexpr uint8_t maxSafeVolume = 14; // PCM5102A can output up to 2.1 Vrms; cap software volume
constexpr char firmwareVersion[] = "1.1.0";
constexpr char apSsid[] = "music DIY by khaidz";
constexpr char apPassword[] = "music1234";
SPIClass sdSpi(HSPI);
Arduino_DataBus *bus = new Arduino_ESP32SPIDMA(Pins::tftDc, Pins::tftCs,
    Pins::tftSck, Pins::tftMosi, GFX_NOT_DEFINED, FSPI, true);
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
bool sdReady = false, isPlaying = false, paused = false, dirty = true;
std::atomic<bool> downloadBusy{false}; // cross-core flag: web worker task <-> main loop
volatile bool pendingLibraryRescan = false;
uint32_t libraryVersion = 0;
std::atomic<uint32_t> coverVersion{0};
SemaphoreHandle_t sdMutex = nullptr;
std::atomic<bool> cancelDownload{false};
std::atomic<uint32_t> dlBytes{0}, dlTotal{0};
std::atomic<int> dlPercent{-1};
std::atomic<int> dlJobId{0};
std::atomic<uint8_t> dlState{0}; // 0=idle, 1=queued, 2=running, 3=done, 4=error, 5=cancelled
String dlTargetPath, dlStatusMessage;
String nowStreamUrl, nowTrackPath;
constexpr uint8_t maxPlayQueue = 16;
String playQueue[maxPlayQueue];
uint8_t playQueueCount = 0;
struct SdStats {
  uint64_t totalBytes = 0, usedBytes = 0, freeBytes = 0;
  uint32_t dirs = 0, audioFiles = 0, lrcFiles = 0, partFiles = 0, otherFiles = 0;
  bool valid = false;
};
SdStats sdStats;
bool sdStatsDirty = true;
String uploadTargetDir = "/";
inline bool lockSd(uint32_t timeoutMs = 5000) {
  return !sdMutex || xSemaphoreTake(sdMutex, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}
inline void unlockSd() {
  if (sdMutex) xSemaphoreGive(sdMutex);
}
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
bool homeView = true, settingsView = false, radioMenuView = false;
uint8_t homeSelected = 0, settingsSelected = 0, radioSelected = 0;
uint8_t settingsPage = 0;
String uiNotice;
uint32_t uiNoticeUntil = 0;
bool lyricsEnabled = true, showLyrics = false;
uint8_t lyricScale = 2, lyricAlign = 0, lyricColor = 0, lyricLayout = 0;
uint16_t lyricCount = 0, lyricIndex = 0;
bool lyricScroll = true, showAlbumArt = true;
uint8_t themeMode = 0;
uint8_t screenBrightness = 80, batteryPercent = 0;
float batteryVolts = 0.0f;
uint32_t lastBatterySample = 0;
uint8_t rememberedVolume = 8;
bool headphoneDetected = false;
uint32_t lastHeadphoneSample = 0;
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
uint32_t lastFrame = 0, lastInput = 0;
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
String uploadTempPath;
void scanTracks();
void playTrack(uint8_t index);
void playRadio(const String &url, const String &name);
void togglePause();
void saveVolumePreference();
void setVolumeLevel(int volume, bool persist = true);
Audio audio;
bool radioMode = false, metadataPending = false, audioEnded = false;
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
void scanTracks();
void flushPendingLyricWrites();
void processPendingPlayback();
void pollWifiScan();
void startSharedWifiScan();
int16_t textPixelWidth(const String &text);
String utf8FitWidth(const String &value, int16_t maxWidth);
String marqueeWindowPixels(const String &text, size_t phase, int16_t maxWidth);
bool argEnabled(const String &value);
String htmlPageStart();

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

void stopTrack() {
  audio.stopSong();
  isPlaying = false;
  paused = false;
  radioMode = false;
  nowTitle = ""; nowArtist = "";
  nowStreamUrl = ""; nowTrackPath = "";
  lyricCount = lyricIndex = 0;
  showLyrics = false;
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

void setScreenBrightness(uint8_t percent) {
  // Never allow 0%: a fully black panel is hard to recover on-device.
  screenBrightness = constrain(percent, 5, 100);
  ledcWrite(Pins::tftBl, (uint32_t)screenBrightness * 255 / 100);
}

void sampleBattery() {
  // Requires a 100k/100k divider from LiPo+ to GPIO1 and common GND.
  uint32_t pinMv = analogReadMilliVolts(Pins::batterySense);
  float measured = (pinMv * 2.0f) / 1000.0f;
  batteryVolts = batteryVolts == 0.0f ? measured : batteryVolts * 0.8f + measured * 0.2f;
  batteryPercent = constrain((int)((batteryVolts - 3.30f) * 100.0f / 0.90f), 0, 100);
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
  File f = SD.open(path + ".lrc", FILE_READ);
  if (!f) return;
  size_t size = f.size();
  if (size > 65536) size = 65536;
  String content;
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
  parseLyrics(content);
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
  gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 22); gfx->print("CBI MUSIC PLAYER");
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 40); gfx->print("Choose an app");
  const char *labels[] = {"MUSIC", "RADIO", "SETTINGS"};
  const char *sub[] = {"Play music on SD", "Radio presets", "Wi-Fi & lyrics"};
  for (uint8_t i = 0; i < 3; ++i) {
    int y = 56 + i * 62;
    gfx->fillRoundRect(8, y, 154, 52, 10, i == homeSelected ? 0x2945 : uiPanel());
    gfx->drawRoundRect(8, y, 154, 52, 10, i == homeSelected ? uiAccent() : 0x4208);
    gfx->setTextColor(i == homeSelected ? 0xFFE0 : uiText()); gfx->setCursor(20, y + 21); gfx->print(labels[i]);
    gfx->setTextColor(uiMuted()); gfx->setCursor(20, y + 40); gfx->print(utf8FitWidth(sub[i], 132));
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 262); gfx->print("UP/DN  SELECT: open");
  gfx->setCursor(8, 286); gfx->print(WiFi.isConnected() ? "Wi-Fi connected" : "Wi-Fi not connected");
}

void drawStatusBar(bool lightBackground = false) {
  // Wi-Fi screens draw on a fixed black/white background regardless of theme.
  const bool fixedBlack = !lightBackground && wifiUi != WIFI_UI_OFF;
  const uint16_t fg = lightBackground ? 0x2104 : (fixedBlack ? WHITE : uiText());
  const uint16_t muted = lightBackground ? 0x630C : (fixedBlack ? 0x7BEF : uiMuted());
  time_t now = time(nullptr);
  gfx->setTextSize(1); gfx->setTextColor(fg); gfx->setCursor(42, 11);
  if (now > 1700000000) {
    struct tm localTimeInfo;
    localtime_r(&now, &localTimeInfo);
    if (localTimeInfo.tm_hour < 10) gfx->print('0'); gfx->print(localTimeInfo.tm_hour);
    gfx->print(':'); if (localTimeInfo.tm_min < 10) gfx->print('0'); gfx->print(localTimeInfo.tm_min);
  } else gfx->print("--:--");

  const uint16_t icon = WiFi.status() == WL_CONNECTED ? (lightBackground ? 0x04A0 : 0x07E0) : muted;
  gfx->setCursor(2, 11); gfx->print(batteryPercent); gfx->print('%');
  int bars = 0;
  if (WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI(); bars = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
  }
  for (int i = 0; i < 4; ++i) gfx->fillRect(136 + i * 4, 13 - i * 2, 2, 2 + i * 2, i < bars ? icon : (lightBackground ? 0xBDF7 : 0x4208));
  gfx->drawRoundRect(156, 2, 11, 12, 2, fg);
  gfx->drawFastVLine(159, 4, 3, fg); gfx->drawFastVLine(163, 4, 3, fg);
  gfx->drawFastHLine(159, 10, 5, sdReady ? icon : 0xF800);
}

void drawSettings() {
  gfx->fillScreen(uiBackground()); gfx->setTextSize(1);
  static const char *titles[] = {"SETTINGS", "DISPLAY", "LYRICS", "SOUND", "STORAGE", "ABOUT"};
  gfx->setTextColor(uiAccent()); gfx->setCursor(8, 20); gfx->print(titles[settingsPage]);
  if (settingsPage == 0) {
    static const char *labels[] = {"Wi-Fi & network", "Display & art", "Sound & volume", "Storage & SD", "About player"};
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 42); gfx->print("DEVICE PREFERENCES");
    gfx->fillRoundRect(6, 52, 158, 194, 12, uiPanel());
    for (uint8_t i = 0; i < 5; ++i) {
      int y = 59 + i * 36;
      if (i == settingsSelected) gfx->fillRoundRect(11, y, 148, 32, 6, uiAccent());
      gfx->setTextColor(i == settingsSelected ? WHITE : uiText()); gfx->setCursor(18, y + 21);
      gfx->print(utf8FitWidth(labels[i], 122));
      gfx->setTextColor(i == settingsSelected ? WHITE : uiMuted()); gfx->setCursor(148, y + 21); gfx->print(">");
      if (i < 4) gfx->drawFastHLine(18, y + 33, 134, uiMuted());
    }
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 276); gfx->print("UP/DN: navigate");
    gfx->setCursor(8, 300); gfx->print("SEL open LEFT back"); return;
  }
  if (settingsPage == 1) {
    static const char *themes[] = {"MIDNIGHT", "LIGHT", "OCEAN"};
    String rows[] = {String("Theme: ") + themes[themeMode], String("Album art: ") + (showAlbumArt ? "ON" : "OFF"),
      String("Brightness: ") + screenBrightness + "%", "Lyric settings >"};
    gfx->fillRoundRect(6, 42, 158, 154, 12, uiPanel());
    gfx->setTextColor(uiMuted()); gfx->setCursor(16, 61); gfx->print("SCREEN & APPEARANCE");
    for (uint8_t i = 0; i < 4; ++i) {
      int y = 69 + i * 30;
      if (i == settingsSelected) gfx->fillRoundRect(11, y, 148, 27, 5, uiAccent());
      gfx->setTextColor(i == settingsSelected ? WHITE : uiText()); gfx->setCursor(16, y + 18); gfx->print(rows[i]);
      if (i < 3) gfx->drawFastHLine(16, y + 28, 137, uiMuted());
    }
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 232); gfx->print("SEL: change/open");
    gfx->setCursor(8, 258); gfx->print("UP/DN: select row");
    gfx->setCursor(8, 296); gfx->print("LEFT: back"); return;
  }
  if (settingsPage == 3) {
    uint8_t maxVol = maxSafeVolume, vol = audio.getVolume();
    gfx->fillRoundRect(6, 46, 158, 108, 12, uiPanel());
    gfx->setTextColor(uiMuted()); gfx->setCursor(16, 68); gfx->print("PLAYBACK VOLUME");
    gfx->setTextColor(uiText()); gfx->setCursor(16, 104); gfx->print("Level: "); gfx->print(vol); gfx->print(" / "); gfx->print(maxVol);
    gfx->fillRoundRect(16, 122, 138, 8, 4, 0x4208);
    if (maxVol) gfx->fillRoundRect(16, 122, (uint32_t)vol * 138 / maxVol, 8, 4, 0x4A9F);
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 196); gfx->print("UP/DN: volume");
    gfx->setCursor(8, 224); gfx->print("SEL: mute/unmute");
    gfx->setCursor(8, 296); gfx->print("LEFT: back"); return;
  }
  if (settingsPage == 4) {
    gfx->fillRoundRect(6, 46, 158, 112, 12, uiPanel());
    gfx->setTextColor(uiMuted()); gfx->setCursor(16, 68); gfx->print("SD CARD");
    gfx->setTextColor(uiText()); gfx->setCursor(16, 96); gfx->print(sdReady ? "Status: ready" : "Status: missing");
    gfx->setCursor(16, 122); gfx->print("Tracks: "); gfx->print(trackCount);
    gfx->setTextColor(uiMuted()); gfx->setCursor(8, 194); gfx->print("SEL: reload library");
    gfx->setCursor(8, 296); gfx->print("LEFT: back"); return;
  }
  if (settingsPage == 5) {
    gfx->fillRoundRect(6, 38, 158, 214, 12, uiPanel());
    gfx->setTextColor(uiAccent()); gfx->setCursor(14, 60); gfx->print("CBI Music v"); gfx->print(firmwareVersion);
    gfx->setTextColor(uiText());
    gfx->setCursor(14, 80); gfx->print("ESP32-S3 N16R8");
    gfx->setCursor(14, 100); gfx->print("ST7789 170x320");
    gfx->setCursor(14, 120); gfx->print("PCM5102A I2S DAC");
    gfx->setTextColor(uiMuted());
    String ip = WiFi.isConnected() ? WiFi.localIP().toString() : (playerApEnabled ? String("192.168.4.1") : String("offline"));
    gfx->setCursor(14, 142); gfx->print(utf8FitWidth(String("IP: ") + ip, 144));
    gfx->setCursor(14, 162); gfx->print("Heap: "); gfx->print(ESP.getFreeHeap() / 1024); gfx->print(" KB");
    gfx->setCursor(14, 182); gfx->print("PSRAM: "); gfx->print(ESP.getFreePsram() / 1024); gfx->print(" KB");
    gfx->setCursor(14, 202); gfx->print("Phones: "); gfx->print(headphoneDetected ? "plugged" : "unplugged");
    gfx->setCursor(14, 222); gfx->print("AP: "); gfx->print(playerApEnabled ? "on 192.168.4.1" : "off");
    gfx->setTextColor(0x7BEF); gfx->setCursor(8, 276); gfx->print("LEFT: back"); return;
  }
  static const char *colors[] = {"WHITE", "YELLOW", "CYAN", "PINK"};
  const String offsetText = (lyricOffsetMs > 0 ? String("+") : String("")) + String(lyricOffsetMs) + " ms";
  const String values[] = {lyricsEnabled ? "ON" : "OFF", String(lyricScale), lyricAlign ? "CENTER" : "LEFT",
    colors[lyricColor], lyricLayout ? "CURRENT" : "5 LINES", lyricScroll ? "SCROLL" : "STILL", offsetText};
  static const char *labels[] = {"Lyrics", "Text size", "Alignment", "Text color", "Layout", "Motion", "Offset"};
  gfx->fillRoundRect(6, 38, 158, 214, 12, uiPanel());
  gfx->setTextColor(uiMuted()); gfx->setCursor(16, 54); gfx->print("LYRIC STYLE");
  for (uint8_t i = 0; i < 7; ++i) {
    int y = 60 + i * 26;
    if (i == settingsSelected) gfx->fillRoundRect(11, y, 148, 24, 5, uiAccent());
    gfx->setTextColor(i == settingsSelected ? WHITE : uiText()); gfx->setCursor(16, y + 17); gfx->print(labels[i]);
    int16_t labelEnd = 16 + textPixelWidth(labels[i]);
    String value = values[i];
    int16_t valueSpace = 156 - (labelEnd + 4);
    if (valueSpace < 8) valueSpace = 8;
    if (textPixelWidth(value) > valueSpace) value = utf8FitWidth(value, valueSpace);
    int16_t valueX = 156 - textPixelWidth(value);
    if (valueX < labelEnd + 4) valueX = labelEnd + 4;
    gfx->setTextColor(i == settingsSelected ? WHITE : uiAccent()); gfx->setCursor(valueX, y + 17); gfx->print(value);
    if (i < 6) gfx->drawFastHLine(16, y + 25, 136, uiMuted());
  }
  gfx->setTextColor(uiMuted()); gfx->setCursor(8, 266); gfx->print("UP/DN SEL L/R offset");
  gfx->setCursor(8, 290); gfx->print("HOLD SEL: back");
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
// Web UI is stored in PROGMEM in src/web_ui.h (ADMIN_HTML) and served via server.send_P().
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
constexpr int httpErrCancelled = -6;
constexpr int httpErrNotAudio = -7;
constexpr int httpErrLiveStream = -8;
constexpr int httpErrNoSpace = -9;

using HttpWriteFn = bool (*)(void *ctx, const uint8_t *data, size_t len);
using HttpProgressFn = bool (*)(void *ctx, uint32_t bytes, uint32_t total);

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
                 HttpWriteFn sink, void *ctx, uint32_t &totalOut,
                 HttpProgressFn onProgress = nullptr, void *progressCtx = nullptr) {
  totalOut = 0;
  if (!stream) return httpErrGeneric;
  if (!chunked && contentLength > 0 && (uint32_t)contentLength > maxBytes) return httpErrTooLarge;
  size_t bufSize = 4096;
  uint8_t *buf = static_cast<uint8_t *>(malloc(bufSize));
  if (!buf) {
    bufSize = 1024;
    buf = static_cast<uint8_t *>(malloc(bufSize));
    if (!buf) return httpErrGeneric;
  }
  uint32_t lastData = millis();
  uint32_t knownTotal = (!chunked && contentLength > 0) ? (uint32_t)contentLength : 0;
  uint32_t lastProgAt = 0;
  int rc = 0;
  auto checkProgress = [&](bool force) -> bool {
    if (!onProgress) return true;
    uint32_t now = millis();
    if (force || now - lastProgAt >= 120) {
      lastProgAt = now;
      if (!onProgress(progressCtx, totalOut, knownTotal)) return false;
    }
    return true;
  };
  if (chunked) {
    for (;;) {
      if (onProgress && !onProgress(progressCtx, totalOut, knownTotal)) { rc = httpErrCancelled; break; }
      String line;
      for (;;) {
        uint8_t b = 0;
        if (!httpReadByte(stream, b, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) { rc = httpErrTimeout; break; }
        if (b == '\n') break;
        if (b != '\r' && line.length() < 64) line += char(b);
      }
      if (rc) break;
      line.trim();
      int semi = line.indexOf(';');
      if (semi >= 0) line = line.substring(0, semi);
      line.trim();
      if (!line.length()) { rc = httpErrGeneric; break; }
      for (size_t i = 0; i < line.length(); ++i) {
        if (!isxdigit((unsigned char)line[i])) { rc = httpErrGeneric; break; }
      }
      if (rc) break;
      char *endPtr = nullptr;
      unsigned long chunkLen = strtoul(line.c_str(), &endPtr, 16);
      if (endPtr == line.c_str() || *endPtr != '\0') { rc = httpErrGeneric; break; }
      if (chunkLen == 0) { rc = 0; break; }
      if ((uint32_t)chunkLen > maxBytes || totalOut > maxBytes - (uint32_t)chunkLen) { rc = httpErrTooLarge; break; }
      uint32_t left = (uint32_t)chunkLen;
      while (left > 0) {
        size_t want = left > bufSize ? bufSize : left;
        size_t got = 0;
        if (!httpReadSome(stream, buf, want, got, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) { rc = httpErrTimeout; break; }
        if (!sink || !sink(ctx, buf, got)) { rc = httpErrWrite; break; }
        totalOut += (uint32_t)got;
        left -= (uint32_t)got;
        if (!checkProgress(false)) { rc = httpErrCancelled; break; }
      }
      if (rc) break;
      uint8_t cr = 0, lf = 0;
      if (!httpReadByte(stream, cr, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) { rc = httpErrTimeout; break; }
      if (!httpReadByte(stream, lf, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) { rc = httpErrTimeout; break; }
      if (cr != '\r' || lf != '\n') { rc = httpErrGeneric; break; }
      if (millis() - startedAt > totalTimeoutMs) { rc = httpErrTimeout; break; }
    }
  } else if (contentLength > 0) {
    uint32_t remaining = (uint32_t)contentLength;
    while (remaining > 0) {
      size_t want = remaining > bufSize ? bufSize : remaining;
      size_t got = 0;
      if (!httpReadSome(stream, buf, want, got, startedAt, ioTimeoutMs, totalTimeoutMs, lastData)) { rc = httpErrTimeout; break; }
      if (totalOut + (uint32_t)got > maxBytes) { rc = httpErrTooLarge; break; }
      if (!sink || !sink(ctx, buf, got)) { rc = httpErrWrite; break; }
      totalOut += (uint32_t)got;
      remaining -= (uint32_t)got;
      if (!checkProgress(false)) { rc = httpErrCancelled; break; }
    }
  } else if (contentLength < 0) {
    // Close-delimited body (no Content-Length, not chunked).
    for (;;) {
      if (millis() - startedAt > totalTimeoutMs) { rc = httpErrTimeout; break; }
      if (onProgress && !checkProgress(false)) { rc = httpErrCancelled; break; }
      size_t avail = stream->available();
      if (avail) {
        size_t want = avail > bufSize ? bufSize : avail;
        int n = stream->readBytes(buf, want);
        if (n <= 0) { rc = httpErrGeneric; break; }
        if (totalOut + (uint32_t)n > maxBytes) { rc = httpErrTooLarge; break; }
        if (!sink || !sink(ctx, buf, (size_t)n)) { rc = httpErrWrite; break; }
        totalOut += (uint32_t)n;
        lastData = millis();
        continue;
      }
      if (!stream->connected()) { rc = 0; break; }
      if (millis() - lastData > ioTimeoutMs) { rc = httpErrTimeout; break; }
      delay(1);
    }
  }
  if (rc == 0) checkProgress(true);
  free(buf);
  return rc;
}

// Shared GET helper: manual redirects across http:// and https://, chunked decoding,
// bounded bytes/time, optional progress/cancel callback, and Content-Type/ICY inspection.
int httpGet(const String &url, HttpWriteFn sink, void *ctx, uint32_t maxBytes,
            uint32_t connectTimeoutMs, uint32_t ioTimeoutMs, uint32_t totalTimeoutMs,
            String *redirectOut = nullptr,
            HttpProgressFn onProgress = nullptr, void *progressCtx = nullptr,
            bool rejectNonAudio = false, String *contentTypeOut = nullptr) {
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
    const char *collected[] = {"Location", "Transfer-Encoding", "Content-Type", "icy-metaint"};
    http.collectHeaders(collected, 4);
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
    String contentType = http.header("Content-Type");
    String ctLower = contentType; ctLower.toLowerCase();
    if (contentTypeOut) *contentTypeOut = ctLower;
    String icyMeta = http.header("icy-metaint");
    String transferEncoding = http.header("Transfer-Encoding");
    transferEncoding.toLowerCase();
    bool chunked = transferEncoding.indexOf("chunked") >= 0;
    int contentLength = http.getSize();
    if (chunked) contentLength = -1;
    if (rejectNonAudio) {
      if (icyMeta.length() > 0) { http.end(); return httpErrLiveStream; }
      if (ctLower.indexOf("mpegurl") >= 0 || ctLower.indexOf("x-scpls") >= 0 ||
          ctLower.indexOf("text/html") >= 0 || ctLower.indexOf("application/json") >= 0 ||
          ctLower.indexOf("text/plain") >= 0 || ctLower.indexOf("application/xml") >= 0) {
        http.end();
        return httpErrNotAudio;
      }
      // Check free space when Content-Length is known
      if (contentLength > 0 && sdReady) {
        uint64_t totalB = SD.totalBytes();
        uint64_t usedB = SD.usedBytes();
        uint64_t freeB = totalB > usedB ? totalB - usedB : 0;
        if (freeB < (uint64_t)contentLength + 262144ULL) { http.end(); return httpErrNoSpace; }
      }
    }
    NetworkClient *stream = http.getStreamPtr();
    uint32_t total = 0;
    int result = httpReadBody(stream, contentLength, chunked, maxBytes, startedAt,
                              ioTimeoutMs, totalTimeoutMs, sink, ctx, total, onProgress, progressCtx);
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

String lookupLyricsOnline(const String &titleIn, const String &artistIn) {
  if (!WiFi.isConnected() || !titleIn.length()) return "";
  String artist = artistIn, title = titleIn;
  String url = "https://lrclib.net/api/get?track_name=" + urlEncode(title);
  if (artist.length()) url += "&artist_name=" + urlEncode(artist);
  String body = secureGet(url, 32768); JsonDocument doc; String lrc;
  if (body.length() && !deserializeJson(doc, body) && doc.is<JsonObject>()) lrc = doc["syncedLyrics"] | "";
  if (!lrc.length()) {
    body = secureGet("https://lrclib.net/api/search?track_name=" + urlEncode(title) + (artist.length() ? "&artist_name=" + urlEncode(artist) : ""), 32768);
    JsonDocument search;
    if (body.length() && !deserializeJson(search, body) && search.is<JsonArray>()) {
      for (JsonObject item : search.as<JsonArray>()) { lrc = item["syncedLyrics"] | ""; if (lrc.length()) break; }
    }
  }
  return lrc;
}

struct LyricRequest { bool stream = false; String track, title, artist; };
struct LyricResult { bool ok = false; bool stream = false; String track, title, artist, lrc; };
QueueHandle_t lyricRequestQueue = nullptr;
QueueHandle_t lyricResultQueue = nullptr;
struct PendingLyricWrite { String track; String content; bool found = false; };
constexpr uint8_t maxPendingLyricWrites = 6;
PendingLyricWrite pendingLyricWrites[maxPendingLyricWrites];
uint8_t pendingLyricWriteCount = 0;

void lyricWorkerTask(void *parameter) {
  (void)parameter;
  for (;;) {
    LyricRequest *req = nullptr;
    if (xQueueReceive(lyricRequestQueue, &req, portMAX_DELAY) != pdTRUE || !req) continue;
    String lrc = lookupLyricsOnline(req->title, req->artist);
    LyricResult *res = new LyricResult();
    if (res) {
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
  String base = sdPath(track);
  int dot = base.lastIndexOf('.');
  if (dot >= 0) base = base.substring(0, dot);
  String jpg = base + ".jpg";
  if (SD.exists(jpg)) return jpg;
  String jpeg = base + ".jpeg";
  if (SD.exists(jpeg)) return jpeg;
  return "";
}

void writeLyricCache(const String &track, const String &lrc, bool found) {
  if (!sdReady || downloadBusy || !track.length()) return;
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
  if (SD.exists(lrcPath) || SD.exists(lrcPath + ".miss")) return false;
  LyricRequest *req = new LyricRequest();
  if (!req) return false;
  req->stream = false; req->track = trackPath; req->title = cleanTitle; req->artist = cleanArtist;
  if (xQueueSend(lyricRequestQueue, &req, 0) != pdTRUE) { delete req; return false; }
  return true;
}

void processPendingLocalLyricLookup(uint32_t nowMs) {
  if (!localLyricLookupPending || (int32_t)(nowMs - localLyricWaitUntil) < 0) return;
  localLyricLookupPending = false;
  if (!isPlaying || radioMode || !lyricsEnabled || lyricCount || !sdReady || downloadBusy ||
      localLyricMissExists || localLyricSendCount >= 2 || currentTrackIndex >= trackCount) return;
  String trackPath = sdPath(tracks[currentTrackIndex]);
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

void requestStreamLyrics(const String &title, const String &artist) {
  if (!lyricsEnabled || !WiFi.isConnected() || !lyricRequestQueue || !title.length()) return;
  LyricRequest *req = new LyricRequest();
  if (!req) return;
  req->stream = true; req->title = title; req->artist = artist;
  if (xQueueSend(lyricRequestQueue, &req, 0) != pdTRUE) delete req;
}

void processLyricResults() {
  if (!lyricResultQueue) return;
  LyricResult *res = nullptr;
  while (xQueueReceive(lyricResultQueue, &res, 0) == pdTRUE && res) {
    if (res->stream) {
      if (radioMode && lyricsEnabled && nowTitle == res->title && nowArtist == res->artist && res->ok) {
        parseLyrics(res->lrc); lyricIndex = 0; dirty = true;
      }
    } else {
      bool isCurrent = isPlaying && !radioMode && currentTrackIndex < trackCount &&
                       sdPath(tracks[currentTrackIndex]) == res->track;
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

struct HttpFileSink {
  String path;
  File file;
  bool opened = false;
  bool failed = false;
  uint32_t bytes = 0;
  bool write(const uint8_t *data, size_t len) {
    if (!opened) {
      opened = true;
      if (SD.exists(path)) SD.remove(path);
      file = SD.open(path, FILE_WRITE);
      if (!file) { failed = true; return false; }
    }
    if (!file) { failed = true; return false; }
    if (!len) return true;
    if (file.write(data, len) != len) { failed = true; return false; }
    bytes += (uint32_t)len;
    return true;
  }
};
bool httpFileWrite(void *ctx, const uint8_t *data, size_t len) {
  return static_cast<HttpFileSink *>(ctx)->write(data, len);
}

bool isLrcFileName(String lowerName) {
  lowerName.toLowerCase();
  return lowerName.endsWith(".lrc");
}
bool isTempFileName(String lowerName) {
  lowerName.toLowerCase();
  return lowerName.endsWith(".part") || lowerName.endsWith(".tmp");
}
bool isImageFileName(String lowerName) {
  lowerName.toLowerCase();
  return lowerName.endsWith(".jpg") || lowerName.endsWith(".jpeg") || lowerName.endsWith(".png");
}
bool isTextPreviewFileName(String lowerName) {
  lowerName.toLowerCase();
  return lowerName.endsWith(".lrc") || lowerName.endsWith(".txt") || lowerName.endsWith(".log") || lowerName.endsWith(".md");
}
const char *sdFileCategory(const String &name, bool isDir) {
  if (isDir) return "dir";
  String lower = name; lower.toLowerCase();
  if (isAudioFileName(lower)) return "audio";
  if (isLrcFileName(lower)) return "lrc";
  if (isTempFileName(lower)) return "temp";
  if (isImageFileName(lower)) return "image";
  if (isTextPreviewFileName(lower)) return "text";
  return "other";
}
String sdBaseName(const String &path) {
  int slash = path.lastIndexOf('/');
  return slash >= 0 ? path.substring(slash + 1) : path;
}
String sdParentDir(const String &path) {
  if (path == "/" || !path.length()) return "/";
  int slash = path.lastIndexOf('/');
  if (slash <= 0) return "/";
  return path.substring(0, slash);
}
String sdFileExt(const String &name) {
  int dot = name.lastIndexOf('.');
  if (dot <= 0) return "";
  String ext = name.substring(dot);
  ext.toLowerCase();
  return ext;
}
bool normalizeSdPath(const String &raw, String &out) {
  out = "";
  if (!raw.length()) return false;
  // Reject null bytes, backslashes, and control characters explicitly
  for (size_t i = 0; i < raw.length(); ++i) {
    uint8_t c = (uint8_t)raw[i];
    if (c == 0 || c == '\\' || c < 0x20 || c == 0x7F ||
        c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
      return false;
    }
  }
  String p = raw;
  p.trim();
  if (!p.length()) return false;
  if (!p.startsWith("/")) p = "/" + p;
  String result = "";
  size_t i = 0;
  while (i < p.length()) {
    while (i < p.length() && p[i] == '/') ++i;
    if (i >= p.length()) break;
    size_t start = i;
    while (i < p.length() && p[i] != '/') ++i;
    String seg = p.substring(start, i);
    if (!seg.length() || seg == "." || seg == "..") return false;
    if (seg.length() > 100) return false;
    if (seg[seg.length() - 1] == ' ' || seg[seg.length() - 1] == '.') return false;
    result += "/";
    result += seg;
  }
  out = result.length() ? result : String("/");
  if (out.length() > 240) return false;
  return true;
}
bool isProtectedSdPath(const String &path) {
  String lower = path; lower.toLowerCase();
  if (lower == "/system volume information" || lower.startsWith("/system volume information/")) return true;
  String base = sdBaseName(lower);
  if (base == "wifi.conf" || base == "wifi.json" || base == "config.json" ||
      base == "settings.json" || base == "cbi.cfg" || base == "system.cfg" ||
      base == "wpa_supplicant.conf") return true;
  return false;
}
bool isSubPathOrSame(const String &src, const String &dst) {
  if (src == "/") return true;
  if (dst == src) return true;
  String prefix = src + "/";
  return dst.startsWith(prefix);
}
String joinSdPath(const String &dir, const String &name) {
  if (dir == "/" || !dir.length()) return "/" + name;
  return dir + "/" + name;
}
String uniqueSdPath(const String &desired) {
  if (!SD.exists(desired)) return desired;
  String dir = sdParentDir(desired);
  String base = sdBaseName(desired);
  String stem = base, ext = "";
  int dot = base.lastIndexOf('.');
  if (dot > 0) { stem = base.substring(0, dot); ext = base.substring(dot); }
  for (int i = 1; i <= 999; ++i) {
    String suffix = "_" + String(i);
    size_t maxStem = (ext.length() + suffix.length() < 100) ? (100 - ext.length() - suffix.length()) : 1;
    String candidate = joinSdPath(dir, utf8TruncateBytes(stem, maxStem) + suffix + ext);
    if (!SD.exists(candidate)) return candidate;
  }
  return desired;
}
String classifyStreamUrl(const String &url, String &reasonOut) {
  reasonOut = "";
  if (!url.length()) { reasonOut = "Chưa có nguồn phát"; return "none"; }
  String lower = url; lower.toLowerCase();
  if (!lower.startsWith("http://") && !lower.startsWith("https://")) {
    reasonOut = "Chỉ hỗ trợ lưu từ liên kết HTTP/HTTPS trực tiếp";
    return "none";
  }
  // Cut query string for extension inspection
  String pathPart = lower;
  int q = pathPart.indexOf('?');
  if (q >= 0) pathPart = pathPart.substring(0, q);
  if (pathPart.endsWith(".m3u8") || pathPart.endsWith(".m3u") || pathPart.endsWith(".pls") ||
      pathPart.endsWith(".asx") || pathPart.endsWith(".xspf") ||
      lower.indexOf(".m3u8") >= 0 || lower.indexOf("/hls/") >= 0 || lower.indexOf("format=hls") >= 0) {
    reasonOut = "Liên kết là HLS/playlist (.m3u8/.m3u/.pls), không hỗ trợ tải trực tiếp";
    return "hls";
  }
  for (uint8_t i = 0; i < radioPresetCount; ++i) {
    String presetUrl = radioPresets[i].url; presetUrl.toLowerCase();
    if (lower == presetUrl) {
      reasonOut = "Đài radio phát trực tiếp (luồng vô hạn), không thể lưu thành tệp";
      return "live_radio";
    }
  }
  if (lower.indexOf("somafm.com/") >= 0 || lower.indexOf("radioparadise.com/") >= 0 ||
      lower.indexOf("cdnstream1.com/") >= 0 || lower.indexOf(";stream") >= 0 ||
      lower.indexOf("icecast") >= 0 || lower.indexOf("shoutcast") >= 0 ||
      lower.endsWith("/live") || lower.indexOf("/live?") >= 0) {
    reasonOut = "Nguồn là luồng radio vô hạn, không hỗ trợ lưu trực tiếp";
    return "live_radio";
  }
  return "ok";
}
String extFromContentType(const String &ctLower) {
  if (ctLower.indexOf("audio/mpeg") >= 0 || ctLower.indexOf("audio/mp3") >= 0) return ".mp3";
  if (ctLower.indexOf("audio/mp4") >= 0 || ctLower.indexOf("audio/x-m4a") >= 0 || ctLower.indexOf("audio/aac") >= 0) return ".m4a";
  if (ctLower.indexOf("audio/wav") >= 0 || ctLower.indexOf("audio/x-wav") >= 0 || ctLower.indexOf("audio/wave") >= 0) return ".wav";
  if (ctLower.indexOf("audio/flac") >= 0 || ctLower.indexOf("audio/x-flac") >= 0) return ".flac";
  if (ctLower.indexOf("audio/ogg") >= 0 || ctLower.indexOf("application/ogg") >= 0) return ".ogg";
  return "";
}
bool trackHasLrcFile(const String &trackPath) {
  String lrc = lyricFilePath(trackPath);
  return SD.exists(lrc);
}
bool isPathPlaying(const String &path) {
  if (!isPlaying || radioMode || !nowTrackPath.length()) return false;
  return isSubPathOrSame(path, nowTrackPath);
}
bool sdRemoveRecursive(const String &path, uint8_t depth = 0) {
  if (depth > 6 || isProtectedSdPath(path)) return false;
  File f = SD.open(path);
  if (!f) return false;
  bool isDir = f.isDirectory();
  if (!isDir) { f.close(); return SD.remove(path); }
  String childPaths[24];
  uint8_t count = 0;
  for (;;) {
    File c = f.openNextFile();
    if (!c) break;
    String cp = c.path();
    if (!cp.length()) cp = joinSdPath(path, sdBaseName(String(c.name())));
    cp = sdPath(cp);
    c.close();
    if (count < 24) childPaths[count++] = cp;
    else { f.close(); return false; } // too many children in one pass; caller can retry or limit
  }
  f.close();
  // Drain remaining entries if directory had >24 children
  for (;;) {
    for (uint8_t i = 0; i < count; ++i) {
      if (!sdRemoveRecursive(childPaths[i], depth + 1)) return false;
    }
    count = 0;
    File f2 = SD.open(path);
    if (!f2) return false;
    for (;;) {
      File c = f2.openNextFile();
      if (!c) break;
      String cp = c.path();
      if (!cp.length()) cp = joinSdPath(path, sdBaseName(String(c.name())));
      cp = sdPath(cp);
      c.close();
      if (count < 24) childPaths[count++] = cp;
      else break;
    }
    f2.close();
    if (!count) break;
  }
  return SD.rmdir(path);
}
bool sdCopyFileChunked(const String &srcPath, const String &dstPath, uint64_t &bytesCopied, String &errOut) {
  bytesCopied = 0;
  errOut = "";
  if (isProtectedSdPath(dstPath)) { errOut = "Không thể ghi đè tệp hệ thống"; return false; }
  File src = SD.open(srcPath, FILE_READ);
  if (!src || src.isDirectory()) { if (src) src.close(); errOut = "Không mở được tệp nguồn"; return false; }
  uint64_t srcSize = src.size();
  uint64_t totalB = SD.totalBytes();
  uint64_t usedB = SD.usedBytes();
  uint64_t freeB = totalB > usedB ? totalB - usedB : 0;
  if (freeB < srcSize + 262144ULL) { src.close(); errOut = "Thẻ SD không đủ dung lượng trống"; return false; }
  size_t bufSize = 4096;
  uint8_t *buf = static_cast<uint8_t *>(malloc(bufSize));
  if (!buf) {
    bufSize = 1024;
    buf = static_cast<uint8_t *>(malloc(bufSize));
    if (!buf) { src.close(); errOut = "Thiếu RAM tạm"; return false; }
  }
  String tempPath = dstPath + ".part";
  if (SD.exists(tempPath)) SD.remove(tempPath);
  File dst = SD.open(tempPath, FILE_WRITE);
  if (!dst) { free(buf); src.close(); errOut = "Không tạo được tệp đích"; return false; }
  bool ok = true;
  while (src.available()) {
    size_t n = src.read(buf, bufSize);
    if (!n) break;
    if (dst.write(buf, n) != n) { ok = false; errOut = "Lỗi ghi thẻ SD (có thể đầy thẻ)"; break; }
    bytesCopied += n;
    delay(0);
  }
  dst.close();
  src.close();
  free(buf);
  if (!ok) {
    if (SD.exists(tempPath)) SD.remove(tempPath);
    return false;
  }
  if (SD.exists(dstPath)) SD.remove(dstPath);
  if (!SD.rename(tempPath, dstPath)) {
    if (SD.exists(tempPath)) SD.remove(tempPath);
    errOut = "Không thể hoàn tất đổi tên tệp đích";
    return false;
  }
  return true;
}
void scanSdStatsDir(File dir, uint8_t depth) {
  for (;;) {
    File f = dir.openNextFile();
    if (!f) break;
    String p = f.path();
    if (!p.length()) p = f.name();
    p = sdPath(p);
    String base = sdBaseName(p);
    if (f.isDirectory()) {
      if (!base.equalsIgnoreCase("System Volume Information") && !base.startsWith(".")) {
        ++sdStats.dirs;
        if (depth < 3) scanSdStatsDir(f, depth + 1);
      }
    } else {
      String lower = base; lower.toLowerCase();
      if (isAudioFileName(lower)) ++sdStats.audioFiles;
      else if (isLrcFileName(lower)) ++sdStats.lrcFiles;
      else if (isTempFileName(lower)) ++sdStats.partFiles;
      else ++sdStats.otherFiles;
    }
    f.close();
    delay(0);
  }
}
void recomputeSdStats() {
  sdStats = SdStats{};
  if (!sdReady) { sdStatsDirty = false; return; }
  sdStats.totalBytes = SD.totalBytes();
  sdStats.usedBytes = SD.usedBytes();
  sdStats.freeBytes = sdStats.totalBytes > sdStats.usedBytes ? sdStats.totalBytes - sdStats.usedBytes : 0;
  File root = SD.open("/");
  if (root) {
    scanSdStatsDir(root, 0);
    root.close();
  }
  sdStats.valid = true;
  sdStatsDirty = false;
}
void collectSdDirs(File dir, const String &dirPath, uint8_t depth, JsonArray &out, uint8_t &count) {
  if (depth >= 3 || count >= 60) return;
  for (;;) {
    if (count >= 60) break;
    File f = dir.openNextFile();
    if (!f) break;
    if (f.isDirectory()) {
      String cp = f.path();
      if (!cp.length()) cp = joinSdPath(dirPath, sdBaseName(String(f.name())));
      cp = sdPath(cp);
      String base = sdBaseName(cp);
      if (base.length() && !base.startsWith(".") && !base.equalsIgnoreCase("System Volume Information")) {
        out.add(cp);
        ++count;
        collectSdDirs(f, cp, depth + 1, out, count);
      }
    }
    f.close();
    delay(0);
  }
}
uint32_t cleanupTempFilesDir(File dir, const String &dirPath, uint8_t depth, uint64_t &freedBytes) {
  uint32_t deleted = 0;
  String toDelete[24];
  uint8_t delCount = 0;
  for (;;) {
    File f = dir.openNextFile();
    if (!f) break;
    String cp = f.path();
    if (!cp.length()) cp = joinSdPath(dirPath, sdBaseName(String(f.name())));
    cp = sdPath(cp);
    String base = sdBaseName(cp);
    if (f.isDirectory()) {
      if (depth < 3 && base.length() && !base.startsWith(".") && !base.equalsIgnoreCase("System Volume Information")) {
        deleted += cleanupTempFilesDir(f, cp, depth + 1, freedBytes);
      }
    } else if (isTempFileName(base) && !isProtectedSdPath(cp)) {
      freedBytes += f.size();
      if (delCount < 24) toDelete[delCount++] = cp;
    }
    f.close();
    delay(0);
  }
  for (uint8_t i = 0; i < delCount; ++i) {
    if (SD.remove(toDelete[i])) ++deleted;
  }
  return deleted;
}
bool saveLyricsSnapshotToSd(const String &audioPath, const String &lrcText) {
  if (!sdReady || !lrcText.length()) return false;
  String lrcPath = lyricFilePath(audioPath);
  String tempPath = lrcPath + ".part";
  if (SD.exists(tempPath)) SD.remove(tempPath);
  File f = SD.open(tempPath, FILE_WRITE);
  if (!f) return false;
  size_t written = f.print(lrcText);
  f.close();
  if (written == 0) { SD.remove(tempPath); return false; }
  if (SD.exists(lrcPath)) SD.remove(lrcPath);
  if (!SD.rename(tempPath, lrcPath)) { SD.remove(tempPath); return false; }
  String missPath = lrcPath + ".miss";
  if (SD.exists(missPath)) SD.remove(missPath);
  return true;
}
String serializeCurrentLyricsLrc() {
  if (!lyricCount) return "";
  String out;
  out.reserve(lyricCount * 36);
  for (uint16_t i = 0; i < lyricCount; ++i) {
    uint32_t ms = lyrics[i].ms;
    uint32_t mins = ms / 60000UL;
    uint32_t secs = (ms % 60000UL) / 1000UL;
    uint32_t cs = (ms % 1000UL) / 10UL;
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "[%02lu:%02lu.%02lu]", (unsigned long)mins, (unsigned long)secs, (unsigned long)cs);
    out += stamp;
    out += lyrics[i].text;
    out += '\n';
  }
  return out;
}
bool downloadProgressCb(void *ctx, uint32_t bytes, uint32_t total) {
  (void)ctx;
  dlBytes = bytes;
  dlTotal = total;
  if (total > 0) {
    int pct = (int)((uint64_t)bytes * 100ULL / total);
    dlPercent = constrain(pct, 0, 100);
  } else {
    dlPercent = -1;
  }
  return !cancelDownload.load();
}

int downloadToSd(const String &url, const String &path, uint32_t maxBytes, uint32_t timeoutMs = 120000,
                 bool trackProgress = false, bool rejectNonAudio = false, String *contentTypeOut = nullptr) {
  if (!sdReady) return -1;
  String target = sdPath(path);
  String temp = target + ".part";
  if (SD.exists(temp)) SD.remove(temp);
  HttpFileSink sink; sink.path = temp;
  int code = httpGet(url, httpFileWrite, &sink, maxBytes, 6000, 15000, timeoutMs,
                     nullptr,
                     trackProgress ? downloadProgressCb : nullptr,
                     nullptr,
                     rejectNonAudio,
                     contentTypeOut);
  if (sink.file) sink.file.close();
  bool ok = (code == HTTP_CODE_OK) && !sink.failed && sink.bytes > 0;
  if (!ok) {
    if (SD.exists(temp)) SD.remove(temp);
    if (code == httpErrTooLarge) return -3;
    if (code == httpErrCancelled) return -5;
    if (code == httpErrNotAudio) return -6;
    if (code == httpErrLiveStream) return -7;
    if (code == httpErrNoSpace) return -8;
    return sink.failed ? -1 : -2;
  }
  String targetLower = target; targetLower.toLowerCase();
  if (targetLower.endsWith(".jpg") || targetLower.endsWith(".jpeg")) {
    File check = SD.open(temp, FILE_READ);
    uint8_t magic[3] = {0, 0, 0};
    bool isJpeg = check && check.read(magic, 3) == 3 && magic[0] == 0xFF && magic[1] == 0xD8 && magic[2] == 0xFF;
    if (check) check.close();
    if (!isJpeg) {
      if (SD.exists(temp)) SD.remove(temp);
      return -4;
    }
  }
  if (SD.exists(target)) SD.remove(target);
  if (!SD.rename(temp, target)) {
    if (SD.exists(temp)) SD.remove(temp);
    return -1;
  }
  return (int)sink.bytes;
}

// ---------------------------------------------------------------------------
// Background network worker: searches, stream resolution and SD downloads
// run off loop() so browsing does not stutter radio playback or buttons.
// ---------------------------------------------------------------------------
enum WebJobType : uint8_t {
  JOB_NONE = 0, JOB_ARCHIVE, JOB_RADIO_SEARCH, JOB_AUDIUS_SEARCH,
  JOB_DOWNLOAD, JOB_AUDIUS_PLAY, JOB_RADIO_PLAY
};
enum WebJobState : uint8_t { JOB_EMPTY = 0, JOB_QUEUED, JOB_RUNNING, JOB_DONE, JOB_FAILED };
constexpr uint8_t maxWebJobs = 4;
struct WebJob {
  uint8_t type = JOB_NONE;
  uint8_t state = JOB_EMPTY;
  String arg1, arg2, arg3, arg4, arg5; // arg4=targetDir/lrcSnapshot, arg5=conflictMode
  String lrcText;
  bool saveLrc = false;
  String result, error;
  int status = 200;
  uint32_t startedAt = 0, finishedAt = 0;
};
WebJob webJobs[maxWebJobs];
SemaphoreHandle_t webJobMutex = nullptr;
QueueHandle_t webJobQueue = nullptr;
bool networkWorkerReady = false;

struct PendingRadioPlay {
  String url, name, artistOverride, lyricTitle, lyricArtist;
  bool requestLyrics = false;
};
QueueHandle_t playbackQueue = nullptr;

void lockWebJobs() { if (webJobMutex) xSemaphoreTake(webJobMutex, portMAX_DELAY); }
void unlockWebJobs() { if (webJobMutex) xSemaphoreGive(webJobMutex); }

bool isSearchJobType(uint8_t type) {
  return type == JOB_ARCHIVE || type == JOB_RADIO_SEARCH || type == JOB_AUDIUS_SEARCH;
}

int startWebJob(uint8_t type, const String &arg1, const String &arg2, const String &arg3, int &statusOut,
                const String &arg4 = "", const String &arg5 = "", bool saveLrc = false, const String &lrcText = "") {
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
  job.arg1 = arg1; job.arg2 = arg2; job.arg3 = arg3; job.arg4 = arg4; job.arg5 = arg5;
  job.saveLrc = saveLrc; job.lrcText = lrcText;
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

bool queuePendingRadioPlay(const String &url, const String &name, const String &artistOverride,
                           const String &lyricTitle, const String &lyricArtist, bool requestLyrics) {
  if (!playbackQueue) return false;
  PendingRadioPlay *cmd = new PendingRadioPlay();
  if (!cmd) return false;
  cmd->url = url; cmd->name = name; cmd->artistOverride = artistOverride;
  cmd->lyricTitle = lyricTitle; cmd->lyricArtist = lyricArtist;
  cmd->requestLyrics = requestLyrics;
  if (xQueueSend(playbackQueue, &cmd, 0) != pdTRUE) { delete cmd; return false; }
  return true;
}

void processPendingPlayback() {
  if (!playbackQueue) return;
  PendingRadioPlay *cmd = nullptr;
  while (xQueueReceive(playbackQueue, &cmd, 0) == pdTRUE && cmd) {
    if (WiFi.isConnected() && cmd->url.length()) {
      playRadio(cmd->url, cmd->name);
      if (isPlaying) {
        if (cmd->artistOverride.length()) nowArtist = cmd->artistOverride;
        if (cmd->requestLyrics && lyricsEnabled) requestStreamLyrics(cmd->lyricTitle, cmd->lyricArtist);
        dirty = true;
      }
    }
    delete cmd;
  }
}

void executeWebJob(uint8_t slot) {
  uint8_t type;
  String a1, a2, a3, a4, a5, lrcText;
  bool saveLrc = false;
  lockWebJobs();
  WebJob &jobRef = webJobs[slot];
  type = jobRef.type; a1 = jobRef.arg1; a2 = jobRef.arg2; a3 = jobRef.arg3;
  a4 = jobRef.arg4; a5 = jobRef.arg5; saveLrc = jobRef.saveLrc; lrcText = jobRef.lrcText;
  jobRef.state = JOB_RUNNING; jobRef.startedAt = millis();
  unlockWebJobs();

  String result, error;
  int status = 200;
  uint8_t finalState = JOB_DONE;
  const bool isDownload = (type == JOB_DOWNLOAD);

  if (isDownload) {
    dlBytes = 0; dlTotal = 0; dlPercent = 0; dlState = 2; dlStatusMessage = "Đang tải...";
  }

  if (!WiFi.isConnected()) {
    finalState = JOB_FAILED; error = "Chưa kết nối Wi-Fi"; status = 503;
  } else if (type == JOB_ARCHIVE) {
    result = archiveCatalogPage(a1);
  } else if (type == JOB_RADIO_SEARCH) {
    result = radioCatalogPage(a1);
  } else if (type == JOB_AUDIUS_SEARCH) {
    result = audiusCatalogPage(a1);
  } else if (type == JOB_DOWNLOAD) {
    String name = a2;
    String lower = name; lower.toLowerCase();
    String targetDir = "/";
    if (a4.length() && !normalizeSdPath(a4, targetDir)) targetDir = "/";
    if (!sdReady) {
      finalState = JOB_FAILED; error = "Chưa gắn thẻ SD"; status = 503;
    } else if (!validFatFilename(name) || !isAudioFileName(lower) || (!a1.startsWith("https://") && !a1.startsWith("http://"))) {
      finalState = JOB_FAILED; error = "Yêu cầu tải không hợp lệ (cần URL HTTP/HTTPS và đuôi nhạc hợp lệ)"; status = 400;
    } else {
      String reason;
      String cls = classifyStreamUrl(a1, reason);
      if (cls == "hls" || cls == "live_radio") {
        finalState = JOB_FAILED; error = reason; status = 415;
      } else if (!lockSd(10000)) {
        finalState = JOB_FAILED; error = "Thẻ SD đang bận"; status = 503;
      } else {
        if (targetDir != "/" && !SD.exists(targetDir)) SD.mkdir(targetDir);
        String targetPath = joinSdPath(targetDir, name);
        bool conflictBlocked = false;
        if (SD.exists(targetPath)) {
          if (a5 == "rename") {
            targetPath = uniqueSdPath(targetPath);
          } else if (a5 != "overwrite") {
            finalState = JOB_FAILED; error = "Tệp đã tồn tại trên thẻ SD"; status = 409;
            conflictBlocked = true;
          }
        }
        if (!conflictBlocked && isProtectedSdPath(targetPath)) {
          finalState = JOB_FAILED; error = "Không thể ghi đè tệp hệ thống"; status = 403;
          conflictBlocked = true;
        }
        if (!conflictBlocked) {
          dlTargetPath = targetPath;
          const uint32_t maxDownloadBytes = 25UL * 1024 * 1024;
          String ct;
          int written = downloadToSd(a1, targetPath, maxDownloadBytes, 120000, true, true, &ct);
          if (written <= 0) {
            finalState = JOB_FAILED;
            if (written == -3) { error = "Tệp quá lớn (tối đa 25 MB)"; status = 413; }
            else if (written == -5) { error = "Đã hủy tải xuống"; status = 499; }
            else if (written == -6) { error = "Nguồn không phải tệp âm thanh tải trực tiếp (" + ct + ")"; status = 415; }
            else if (written == -7) { error = "Nguồn là live radio/stream vô hạn (ICY), không hỗ trợ tải"; status = 415; }
            else if (written == -8) { error = "Thẻ SD không đủ dung lượng trống"; status = 507; }
            else { error = "Tải thất bại (rớt mạng hoặc lỗi ghi SD)"; status = 502; }
          } else {
            bool coverFailed = false;
            if (a3.startsWith("https://") || a3.startsWith("http://")) {
              String coverPath = targetPath;
              int dot = coverPath.lastIndexOf('.');
              if (dot >= 0) coverPath = coverPath.substring(0, dot);
              coverPath += ".jpg";
              if (downloadToSd(a3, coverPath, 2UL * 1024 * 1024, 30000) <= 0) coverFailed = true;
              else {
                int cdot = coverPath.lastIndexOf('.');
                if (cdot >= 0) {
                  String altCover = coverPath.substring(0, cdot) + ".jpeg";
                  if (SD.exists(altCover)) SD.remove(altCover);
                }
                ++coverVersion;
              }
            }
            bool lrcSaved = false;
            if (saveLrc && lrcText.length()) {
              lrcSaved = saveLyricsSnapshotToSd(targetPath, lrcText);
            }
            sdStatsDirty = true;
            pendingLibraryRescan = true;
            result = "Đã lưu: " + targetPath;
            if (lrcSaved) result += " (+ .lrc)";
            if (coverFailed) result += " (lỗi ảnh bìa)";
          }
        }
        unlockSd();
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
  } else {
    finalState = JOB_FAILED; error = "Unknown job"; status = 400;
  }

  if (isDownload) {
    if (finalState == JOB_DONE) { dlState = 3; dlPercent = 100; dlStatusMessage = result; }
    else if (cancelDownload.load()) { dlState = 5; dlStatusMessage = "Đã hủy tải xuống"; }
    else { dlState = 4; dlStatusMessage = error; }
    cancelDownload = false;
    downloadBusy = false;
  }
  lockWebJobs();
  WebJob &job = webJobs[slot];
  job.state = finalState;
  job.result = result;
  job.error = error;
  job.status = status;
  job.lrcText = "";
  job.finishedAt = millis();
  unlockWebJobs();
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
  lyricColor = prefs.getUChar("lyrcolor", 0) % 4;
  lyricLayout = prefs.getUChar("lyrlayout", 0) ? 1 : 0;
  lyricScroll = prefs.getBool("lyrscroll", true);
  themeMode = prefs.getUChar("theme", 0) % 3;
  screenBrightness = constrain(prefs.getUChar("brightness", 80), 5, 100);
  showAlbumArt = prefs.getBool("cover", true);
  uint8_t savedVolume = prefs.getUChar("volume", 8);
  rememberedVolume = constrain(prefs.getUChar("volmem", 8), 1, (int)maxSafeVolume);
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
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", ADMIN_HTML); });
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
    state["playing"] = isPlaying; state["paused"] = paused; state["radio"] = radioMode;
    state["volume"] = audio.getVolume(); state["volumeMax"] = maxSafeVolume;
    state["muted"] = audio.getVolume() == 0;
    state["sd"] = sdReady; state["lyrics"] = lyricsEnabled; state["offset"] = lyricOffsetMs;
    state["scale"] = lyricScale; state["align"] = lyricAlign; state["lyrColor"] = lyricColor;
    state["layout"] = lyricLayout; state["scroll"] = lyricScroll; state["theme"] = themeMode; state["cover"] = showAlbumArt;
    state["brightness"] = screenBrightness; state["batteryPercent"] = batteryPercent; state["batteryVolts"] = batteryVolts;
    state["trackCount"] = trackCount; state["trackIndex"] = currentTrackIndex; state["libraryVersion"] = libraryVersion; state["coverVersion"] = coverVersion.load();
    state["downloading"] = downloadBusy.load();
    state["trackPath"] = (!radioMode && nowTrackPath.length()) ? nowTrackPath : "";
    state["streamUrl"] = radioMode ? nowStreamUrl : "";
    state["hasLyrics"] = lyricCount > 0;
    state["queueCount"] = playQueueCount;
    String saveCapable = "none", saveReason = "Chưa có nguồn phát";
    if (!radioMode && isPlaying && nowTrackPath.length()) {
      saveCapable = "on_sd";
      saveReason = "Bài đang phát đã có sẵn trên thẻ SD";
    } else if (radioMode && nowStreamUrl.length()) {
      saveCapable = classifyStreamUrl(nowStreamUrl, saveReason);
    }
    state["saveCapable"] = saveCapable;
    state["saveReason"] = saveReason;
    state["dlState"] = dlState.load();
    state["dlPercent"] = dlPercent.load();
    state["dlBytes"] = dlBytes.load();
    state["dlTotal"] = dlTotal.load();
    state["dlTarget"] = dlTargetPath;
    state["dlJobId"] = dlJobId.load();
    state["dlMsg"] = dlStatusMessage;
    JsonArray savedArray = state["saved"].to<JsonArray>();
    for (uint8_t i = 0; i < savedWifiCount; ++i) {
      JsonObject item = savedArray.add<JsonObject>(); item["index"] = i; item["ssid"] = savedWifiSsids[i];
      item["current"] = WiFi.status() == WL_CONNECTED && WiFi.SSID() == savedWifiSsids[i];
    }
    String body; serializeJson(state, body); server.send(200, "application/json", body);
  });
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
    if (action == "play") {
      if (downloadBusy) { server.send(409, "text/plain", "Download in progress"); return; }
      int index = -1;
      if (!server.hasArg("index") || !parseNonNegIntArg(server.arg("index"), index)) {
        server.send(400, "text/plain", "Invalid track index"); return;
      }
      if (!sdReady || index < 0 || index >= trackCount) { server.send(400, "text/plain", "Invalid track"); return; }
      playTrack(index);
    } else if (action == "toggle") togglePause();
    else if (action == "stop") stopTrack();
    else if (action == "next" || action == "previous") {
      if (downloadBusy) { server.send(409, "text/plain", "Download in progress"); return; }
      if (radioMode) { server.send(409, "text/plain", "Not available in radio mode"); return; }
      if (!trackCount) { server.send(400, "text/plain", "No local tracks"); return; }
      if (action == "next") playTrack((currentTrackIndex + 1) % trackCount);
      else playTrack((currentTrackIndex + trackCount - 1) % trackCount);
    }
    else if (action == "volume") {
      long numeric = 0;
      if (!server.hasArg("value") || !parseIntArg(server.arg("value"), numeric)) {
        server.send(400, "text/plain", "Invalid value"); return;
      }
      setVolumeLevel((int)constrain(numeric, (long)0, (long)maxSafeVolume), true);
    }
    else if (action == "mute") { if (audio.getVolume()) { rememberedVolume = audio.getVolume(); setVolumeLevel(0, true); } else setVolumeLevel(rememberedVolume ? rememberedVolume : 8, true); }
    else if (action == "theme" || action == "brightness" || action == "cover" ||
             action == "lyrics" || action == "offset" || action == "scale" ||
             action == "align" || action == "lyrcolor" || action == "layout" ||
             action == "scroll") {
      if (!server.hasArg("value")) { server.send(400, "text/plain", "Missing value"); return; }
      String value = server.arg("value");
      bool numericAction = action == "theme" || action == "brightness" || action == "offset" ||
                           action == "scale" || action == "lyrcolor";
      long numeric = 0;
      if (numericAction && !parseIntArg(value, numeric)) {
        server.send(400, "text/plain", "Invalid value"); return;
      }
      if (action == "theme") { themeMode = constrain((int)numeric, 0, 2); prefs.begin("cbi-player", false); prefs.putUChar("theme", themeMode); prefs.end(); }
      else if (action == "brightness") { setScreenBrightness(constrain((int)numeric, 5, 100)); prefs.begin("cbi-player", false); prefs.putUChar("brightness", screenBrightness); prefs.end(); }
      else if (action == "cover") { showAlbumArt = argEnabled(value); prefs.begin("cbi-player", false); prefs.putBool("cover", showAlbumArt); prefs.end(); }
      else if (action == "lyrics") { lyricsEnabled = argEnabled(value); if (!lyricsEnabled) showLyrics = false; prefs.begin("cbi-player", false); prefs.putBool("lyrics", lyricsEnabled); prefs.end(); }
      else if (action == "offset") { lyricOffsetMs = constrain((int32_t)constrain(numeric, -60000L, 60000L), -60000, 60000); prefs.begin("cbi-player", false); prefs.putInt("offset", lyricOffsetMs); prefs.end(); }
      else if (action == "scale") { lyricScale = constrain((int)numeric, 1, 3); prefs.begin("cbi-player", false); prefs.putUChar("scale", lyricScale); prefs.end(); }
      else if (action == "align") { lyricAlign = argEnabled(value) ? 1 : 0; prefs.begin("cbi-player", false); prefs.putUChar("lyralign", lyricAlign); prefs.end(); }
      else if (action == "lyrcolor") { lyricColor = constrain((int)numeric, 0, 3); prefs.begin("cbi-player", false); prefs.putUChar("lyrcolor", lyricColor); prefs.end(); }
      else if (action == "layout") { lyricLayout = argEnabled(value) ? 1 : 0; prefs.begin("cbi-player", false); prefs.putUChar("lyrlayout", lyricLayout); prefs.end(); }
      else if (action == "scroll") { lyricScroll = argEnabled(value); prefs.begin("cbi-player", false); prefs.putBool("lyrscroll", lyricScroll); prefs.end(); }
    }
    else if (action == "rescan") {
      if (downloadBusy) { server.send(409, "text/plain", "Download in progress"); return; }
      if (!sdReady) { server.send(503, "text/plain", "SD unavailable"); return; }
      if (isPlaying && !radioMode) stopTrack();
      pendingLibraryRescan = true;
    }
    else if (action == "ap_on") enablePlayerHotspot();
    else if (action == "ap_off") queueNetAction(3);
    else if (action == "saved_wifi") {
      int index = -1;
      if (!server.hasArg("index") || !parseNonNegIntArg(server.arg("index"), index) || index >= savedWifiCount) {
        server.send(400, "text/plain", "Invalid saved network"); return;
      }
      queueNetAction(2, savedWifiSsids[index]);
    }
    else if (action == "saved_wifi_delete") {
      int index = -1;
      if (!server.hasArg("index") || !parseNonNegIntArg(server.arg("index"), index) || index >= savedWifiCount) {
        server.send(400, "text/plain", "Invalid saved network"); return;
      }
      deleteSavedWifi(index);
    }
    else if (action == "wifi") {
      String reqSsid = server.arg("ssid");
      String reqPassword = server.arg("password");
      if (!reqSsid.length()) { server.send(400, "text/plain", "SSID required"); return; }
      if (reqSsid.length() > 32 || reqPassword.length() > 63) {
        server.send(400, "text/plain", "SSID max 32 bytes, password max 63 bytes"); return;
      }
      queueNetAction(1, reqSsid, reqPassword);
    }
    else if (action == "url") {
      String url = server.arg("url"), name = server.arg("name");
      if (!url.startsWith("http://") && !url.startsWith("https://")) { server.send(400, "text/plain", "Invalid stream URL"); return; }
      if (!WiFi.isConnected()) { server.send(503, "text/plain", "Wi-Fi is not connected"); return; }
      playRadio(url, name.length() ? name : String("Radio stream"));
    }
    else { server.send(400, "text/plain", "Unknown action"); return; }
    dirty = true; server.send(200, "text/plain", "OK");
  });
  server.on("/cover", HTTP_GET, [] {
    if (downloadBusy) { server.send(503, "text/plain", "Download in progress"); return; }
    if (!sdReady || radioMode || !trackCount) { server.send(404, "text/plain", "No cover"); return; }
    uint8_t coverIndex = (isPlaying && currentTrackIndex < trackCount) ? currentTrackIndex : selected;
    if (coverIndex >= trackCount) coverIndex = 0;
    String path = findCoverFilePath(tracks[coverIndex]);
    if (!path.length()) { server.send(404, "text/plain", "No cover"); return; }
    File cover = SD.open(path, FILE_READ); if (!cover) { server.send(404, "text/plain", "No cover"); return; }
    server.streamFile(cover, "image/jpeg"); cover.close();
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
    if (job.type == JOB_DOWNLOAD) {
      reply["percent"] = dlPercent.load();
      reply["bytes"] = dlBytes.load();
      reply["total"] = dlTotal.load();
      reply["target"] = dlTargetPath;
    }
    if (job.state == JOB_FAILED) reply["message"] = job.error.length() ? job.error : String("Request failed");
    else if (job.state == JOB_DONE) reply["message"] = isSearchJobType(job.type) ? String("Done") : job.result;
    else reply["message"] = state;
    String body; serializeJson(reply, body); server.send(200, "application/json", body);
  });
  server.on("/api/download", HTTP_POST, [] {
    String url = server.arg("url"), name = server.arg("name"), cover = server.arg("cover");
    String dirRaw = server.arg("dir"), conflict = server.arg("conflict");
    bool saveLrc = server.hasArg("saveLrc") && argEnabled(server.arg("saveLrc"));
    url.trim(); name.trim();
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (!WiFi.isConnected()) { server.send(503, "text/plain; charset=utf-8", "Chưa kết nối Wi-Fi"); return; }
    if (!url.startsWith("https://") && !url.startsWith("http://")) {
      server.send(400, "text/plain; charset=utf-8", "URL phải bắt đầu bằng http:// hoặc https://"); return;
    }
    String streamReason;
    String streamClass = classifyStreamUrl(url, streamReason);
    if (streamClass == "hls" || streamClass == "live_radio") {
      server.send(415, "text/plain; charset=utf-8", streamReason); return;
    }
    String lower = name; lower.toLowerCase();
    if (!validFatFilename(name) || !isAudioFileName(lower)) {
      server.send(400, "text/plain; charset=utf-8", "Tên tệp không hợp lệ hoặc sai định dạng (.mp3/.wav/.flac/.m4a/.ogg)"); return;
    }
    String targetDir = "/";
    if (dirRaw.length() && !normalizeSdPath(dirRaw, targetDir)) {
      server.send(400, "text/plain; charset=utf-8", "Thư mục đích không hợp lệ"); return;
    }
    if (!conflict.length()) conflict = "cancel";
    String candidatePath = joinSdPath(targetDir, name);
    if (isProtectedSdPath(candidatePath)) {
      server.send(403, "text/plain; charset=utf-8", "Không thể ghi vào tệp hệ thống"); return;
    }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang có 1 tác vụ tải xuống khác chạy"); return; }
    if (SD.exists(candidatePath) && conflict == "cancel") {
      JsonDocument cdoc;
      cdoc["conflict"] = true;
      cdoc["path"] = candidatePath;
      cdoc["suggested"] = sdBaseName(uniqueSdPath(candidatePath));
      String cbody; serializeJson(cdoc, cbody);
      server.send(409, "application/json; charset=utf-8", cbody);
      return;
    }
    // Quick free space check (at least 1 MB free to start)
    uint64_t totalB = SD.totalBytes(), usedB = SD.usedBytes();
    uint64_t freeB = totalB > usedB ? totalB - usedB : 0;
    if (totalB > 0 && freeB < 1048576ULL) {
      server.send(507, "text/plain; charset=utf-8", "Thẻ SD gần đầy (dưới 1 MB trống)"); return;
    }
    String lrcSnap = saveLrc ? serializeCurrentLyricsLrc() : String("");
    cancelDownload = false;
    dlBytes = 0; dlTotal = 0; dlPercent = 0; dlState = 1; dlTargetPath = candidatePath; dlStatusMessage = "Đang xếp hàng...";
    downloadBusy = true;
    if (isPlaying && !radioMode) stopTrack();
    int status = 500;
    int jobId = startWebJob(JOB_DOWNLOAD, url, name, cover, status, targetDir, conflict, saveLrc && lrcSnap.length() > 0, lrcSnap);
    if (!jobId) { downloadBusy = false; dlState = 4; dlStatusMessage = "Không thể khởi tạo tác vụ tải"; server.send(status, "text/plain; charset=utf-8", "Không thể khởi tạo tác vụ tải"); return; }
    dlJobId = jobId;
    JsonDocument reply; reply["id"] = jobId; reply["state"] = "queued"; reply["target"] = candidatePath;
    String body; serializeJson(reply, body);
    server.send(202, "application/json", body);
  });
  server.on("/api/download/cancel", HTTP_POST, [] {
    if (!downloadBusy) { server.send(200, "application/json", "{\"ok\":true,\"busy\":false}"); return; }
    cancelDownload = true;
    dlStatusMessage = "Đang hủy...";
    server.send(200, "application/json", "{\"ok\":true,\"cancelling\":true}");
  });
  server.on("/api/download/status", HTTP_GET, [] {
    JsonDocument d;
    uint8_t st = dlState.load();
    d["busy"] = downloadBusy.load();
    d["jobId"] = dlJobId.load();
    d["state"] = st == 1 ? "queued" : st == 2 ? "running" : st == 3 ? "done" : st == 4 ? "error" : st == 5 ? "cancelled" : "idle";
    d["percent"] = dlPercent.load();
    d["bytes"] = dlBytes.load();
    d["total"] = dlTotal.load();
    d["target"] = dlTargetPath;
    d["message"] = dlStatusMessage;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  // ---------------- Queue APIs (in-RAM only, never written to SD) ----------------
  server.on("/api/queue", HTTP_GET, [] {
    JsonDocument d;
    d["count"] = playQueueCount;
    JsonArray arr = d["items"].to<JsonArray>();
    for (uint8_t i = 0; i < playQueueCount; ++i) {
      JsonObject o = arr.add<JsonObject>();
      o["path"] = playQueue[i];
      o["name"] = sdBaseName(playQueue[i]);
    }
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/queue/add", HTTP_POST, [] {
    String path;
    if (server.hasArg("index")) {
      int idx = -1;
      if (!parseNonNegIntArg(server.arg("index"), idx) || idx >= trackCount) { server.send(400, "text/plain; charset=utf-8", "Bài hát không hợp lệ"); return; }
      path = sdPath(tracks[idx]);
    } else if (!normalizeSdPath(server.arg("path"), path)) {
      server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ"); return;
    }
    if (playQueueCount >= maxPlayQueue) { server.send(429, "text/plain; charset=utf-8", "Hàng đợi đã đầy (tối đa 16 bài)"); return; }
    playQueue[playQueueCount++] = path;
    JsonDocument d; d["ok"] = true; d["count"] = playQueueCount;
    String body; serializeJson(d, body);
    server.send(200, "application/json", body);
  });
  server.on("/api/queue/next", HTTP_POST, [] {
    String path;
    if (server.hasArg("index")) {
      int idx = -1;
      if (!parseNonNegIntArg(server.arg("index"), idx) || idx >= trackCount) { server.send(400, "text/plain; charset=utf-8", "Bài hát không hợp lệ"); return; }
      path = sdPath(tracks[idx]);
    } else if (!normalizeSdPath(server.arg("path"), path)) {
      server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ"); return;
    }
    if (playQueueCount >= maxPlayQueue) {
      // Drop oldest tail to make room at front
      --playQueueCount;
    }
    for (int i = (int)playQueueCount; i > 0; --i) playQueue[i] = playQueue[i - 1];
    playQueue[0] = path;
    ++playQueueCount;
    JsonDocument d; d["ok"] = true; d["count"] = playQueueCount;
    String body; serializeJson(d, body);
    server.send(200, "application/json", body);
  });
  server.on("/api/queue/clear", HTTP_POST, [] {
    playQueueCount = 0;
    server.send(200, "application/json", "{\"ok\":true,\"count\":0}");
  });
  // ---------------- SD Card File Manager APIs ----------------
  server.on("/api/sd/status", HTTP_GET, [] {
    if (downloadBusy) { server.send(409, "application/json; charset=utf-8", "{\"error\":\"Đang tải file xuống SD\"}"); return; }
    bool refresh = server.hasArg("refresh") && argEnabled(server.arg("refresh"));
    if (sdReady && (sdStatsDirty || !sdStats.valid || refresh)) {
      if (lockSd(3000)) { recomputeSdStats(); unlockSd(); }
    }
    JsonDocument d;
    d["mounted"] = sdReady;
    d["totalBytes"] = sdReady ? sdStats.totalBytes : 0;
    d["usedBytes"] = sdReady ? sdStats.usedBytes : 0;
    d["freeBytes"] = sdReady ? sdStats.freeBytes : 0;
    d["dirs"] = sdReady ? sdStats.dirs : 0;
    d["audioFiles"] = sdReady ? sdStats.audioFiles : 0;
    d["lrcFiles"] = sdReady ? sdStats.lrcFiles : 0;
    d["partFiles"] = sdReady ? sdStats.partFiles : 0;
    d["otherFiles"] = sdReady ? sdStats.otherFiles : 0;
    d["trackCount"] = trackCount;
    d["libraryVersion"] = libraryVersion;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/unmount", HTTP_POST, [] {
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống, không thể ngắt thẻ SD"); return; }
    if (isPlaying && !radioMode) stopTrack();
    if (lockSd(5000)) {
      SD.end();
      sdReady = false;
      trackCount = 0; selected = 0; currentTrackIndex = 0;
      playQueueCount = 0;
      sdStats = SdStats{}; sdStatsDirty = true;
      ++libraryVersion;
      unlockSd();
    }
    dirty = true;
    server.send(200, "application/json; charset=utf-8", "{\"ok\":true,\"mounted\":false}");
  });
  server.on("/api/sd/remount", HTTP_POST, [] {
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống, không thể gắn lại SD"); return; }
    if (isPlaying && !radioMode) stopTrack();
    if (lockSd(5000)) {
      SD.end();
      sdReady = SD.begin(Pins::sdCs, sdSpi, 10000000, "/sd", 10);
      if (sdReady) { scanTracks(); recomputeSdStats(); }
      else { trackCount = 0; sdStats = SdStats{}; sdStatsDirty = true; ++libraryVersion; }
      unlockSd();
    }
    dirty = true;
    JsonDocument d;
    d["ok"] = sdReady;
    d["mounted"] = sdReady;
    d["trackCount"] = trackCount;
    String body; serializeJson(d, body);
    server.send(sdReady ? 200 : 503, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/dirs", HTTP_GET, [] {
    if (!sdReady) { server.send(503, "application/json; charset=utf-8", "{\"error\":\"Chưa gắn thẻ SD\",\"dirs\":[]}"); return; }
    if (downloadBusy) { server.send(409, "application/json; charset=utf-8", "{\"error\":\"Đang tải xuống\",\"dirs\":[]}"); return; }
    JsonDocument d;
    JsonArray arr = d["dirs"].to<JsonArray>();
    arr.add("/");
    if (lockSd(3000)) {
      File root = SD.open("/");
      uint8_t count = 1;
      if (root) { collectSdDirs(root, "/", 0, arr, count); root.close(); }
      unlockSd();
    }
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/library", HTTP_GET, [] {
    String q = server.arg("q"); q.toLowerCase(); q.trim();
    String dirFilter = server.arg("dir");
    if (dirFilter.length()) { String nd; if (normalizeSdPath(dirFilter, nd)) dirFilter = nd; else dirFilter = ""; }
    int offset = 0, limit = 50;
    if (server.hasArg("offset")) parseNonNegIntArg(server.arg("offset"), offset);
    if (server.hasArg("limit")) parseNonNegIntArg(server.arg("limit"), limit);
    if (limit < 1) limit = 40;
    if (limit > 50) limit = 50;
    JsonDocument d;
    d["mounted"] = sdReady;
    d["libraryVersion"] = libraryVersion;
    JsonArray arr = d["tracks"].to<JsonArray>();
    int total = 0;
    if (sdReady && !downloadBusy && lockSd(3000)) {
      for (uint8_t i = 0; i < trackCount; ++i) {
        String p = sdPath(tracks[i]);
        String dir = sdParentDir(p);
        if (dirFilter.length() && dir != dirFilter) continue;
        String fname = sdBaseName(p);
        String fl = fname; fl.toLowerCase();
        String pl = p; pl.toLowerCase();
        if (q.length() && fl.indexOf(q) < 0 && pl.indexOf(q) < 0) continue;
        if (total >= offset && (int)arr.size() < limit) {
          JsonObject o = arr.add<JsonObject>();
          o["index"] = i;
          o["path"] = p;
          o["dir"] = dir;
          o["fileName"] = fname;
          String disp = fname;
          int dot = disp.lastIndexOf('.');
          if (dot > 0) disp = disp.substring(0, dot);
          o["name"] = disp;
          o["ext"] = sdFileExt(fname);
          o["hasLrc"] = trackHasLrcFile(p);
          File f = SD.open(p, FILE_READ);
          o["size"] = f ? (uint32_t)f.size() : 0;
          if (f) f.close();
        }
        ++total;
      }
      unlockSd();
    }
    d["total"] = total;
    d["offset"] = offset;
    d["limit"] = limit;
    d["hasMore"] = (offset + (int)arr.size()) < total;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/list", HTTP_GET, [] {
    if (!sdReady) { server.send(503, "application/json; charset=utf-8", "{\"error\":\"Chưa gắn thẻ SD\"}"); return; }
    if (downloadBusy) { server.send(409, "application/json; charset=utf-8", "{\"error\":\"Đang tải xuống\"}"); return; }
    String rawPath = server.hasArg("path") ? server.arg("path") : String("/");
    String path;
    if (!normalizeSdPath(rawPath, path)) { server.send(400, "application/json; charset=utf-8", "{\"error\":\"Đường dẫn không hợp lệ\"}"); return; }
    String filter = server.arg("filter"); if (!filter.length()) filter = "all";
    String sort = server.arg("sort"); if (!sort.length()) sort = "name_asc";
    String q = server.arg("q"); q.toLowerCase(); q.trim();
    int offset = 0, limit = 40;
    if (server.hasArg("offset")) parseNonNegIntArg(server.arg("offset"), offset);
    if (server.hasArg("limit")) parseNonNegIntArg(server.arg("limit"), limit);
    if (limit < 1) limit = 40;
    if (limit > 50) limit = 50;

    struct DirItem { String name, path; bool isDir; uint32_t size; time_t mtime; const char *type; };
    constexpr int maxCollect = 250;
    std::vector<DirItem> collected;
    if (!lockSd(5000)) { server.send(503, "application/json; charset=utf-8", "{\"error\":\"Thẻ SD đang bận\"}"); return; }
    File dir = SD.open(path);
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      unlockSd();
      server.send(404, "application/json; charset=utf-8", "{\"error\":\"Không tìm thấy thư mục\"}");
      return;
    }
    for (;;) {
      File f = dir.openNextFile();
      if (!f) break;
      String cp = f.path();
      if (!cp.length()) cp = joinSdPath(path, sdBaseName(String(f.name())));
      cp = sdPath(cp);
      String name = sdBaseName(cp);
      bool isDir = f.isDirectory();
      uint32_t sz = isDir ? 0 : (uint32_t)f.size();
      time_t mt = f.getLastWrite();
      f.close();
      if (!name.length() || name == "." || name == "..") continue;
      if (name.equalsIgnoreCase("System Volume Information")) continue;
      const char *cat = sdFileCategory(name, isDir);
      if (filter != "all" && String(cat) != filter) {
        if (filter == "other" && (String(cat) == "text" || String(cat) == "image" || String(cat) == "other")) {
          // include text/image/other in "other"
        } else continue;
      }
      if (q.length()) {
        String nl = name; nl.toLowerCase();
        if (nl.indexOf(q) < 0) continue;
      }
      if ((int)collected.size() < maxCollect) {
        collected.push_back({name, cp, isDir, sz, mt, cat});
      }
      delay(0);
    }
    dir.close();

    auto cmp = [&](const DirItem &a, const DirItem &b) -> bool {
      if (a.isDir != b.isDir) return a.isDir; // folders first
      if (sort == "name_desc") return a.name.compareTo(b.name) > 0;
      if (sort == "size_desc") return a.size != b.size ? a.size > b.size : a.name.compareTo(b.name) < 0;
      if (sort == "size_asc") return a.size != b.size ? a.size < b.size : a.name.compareTo(b.name) < 0;
      if (sort == "type") {
        int tc = strcmp(a.type, b.type);
        return tc != 0 ? tc < 0 : a.name.compareTo(b.name) < 0;
      }
      if (sort == "date_desc") return a.mtime != b.mtime ? a.mtime > b.mtime : a.name.compareTo(b.name) < 0;
      return a.name.compareTo(b.name) < 0;
    };
    std::sort(collected.begin(), collected.end(), cmp);

    int total = (int)collected.size();
    JsonDocument d;
    d["path"] = path;
    d["parent"] = sdParentDir(path);
    d["total"] = total;
    d["offset"] = offset;
    d["limit"] = limit;
    JsonArray arr = d["items"].to<JsonArray>();
    for (int i = offset; i < total && (int)arr.size() < limit; ++i) {
      const DirItem &it = collected[i];
      JsonObject o = arr.add<JsonObject>();
      o["name"] = it.name;
      o["path"] = it.path;
      o["isDir"] = it.isDir;
      o["size"] = it.size;
      o["type"] = it.type;
      o["ext"] = it.isDir ? "" : sdFileExt(it.name);
      o["hasLrc"] = (!it.isDir && String(it.type) == "audio") ? trackHasLrcFile(it.path) : false;
      o["protected"] = isProtectedSdPath(it.path);
      o["mtime"] = (long long)it.mtime;
    }
    unlockSd();
    d["hasMore"] = (offset + (int)arr.size()) < total;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/check", HTTP_GET, [] {
    if (!sdReady) { server.send(503, "application/json; charset=utf-8", "{\"error\":\"Chưa gắn thẻ SD\"}"); return; }
    String path;
    if (!normalizeSdPath(server.arg("path"), path)) { server.send(400, "application/json; charset=utf-8", "{\"error\":\"Đường dẫn không hợp lệ\"}"); return; }
    JsonDocument d;
    d["path"] = path;
    if (lockSd(3000)) {
      bool exists = SD.exists(path);
      d["exists"] = exists;
      if (exists) {
        File f = SD.open(path, FILE_READ);
        d["isDir"] = f ? f.isDirectory() : false;
        d["size"] = (f && !f.isDirectory()) ? (uint32_t)f.size() : 0;
        if (f) f.close();
        String sug = uniqueSdPath(path);
        d["suggestedPath"] = sug;
        d["suggestedName"] = sdBaseName(sug);
      }
      unlockSd();
    }
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/info", HTTP_GET, [] {
    if (!sdReady) { server.send(503, "application/json; charset=utf-8", "{\"error\":\"Chưa gắn thẻ SD\"}"); return; }
    String path;
    if (!normalizeSdPath(server.arg("path"), path)) { server.send(400, "application/json; charset=utf-8", "{\"error\":\"Đường dẫn không hợp lệ\"}"); return; }
    if (!lockSd(3000)) { server.send(503, "application/json; charset=utf-8", "{\"error\":\"Thẻ SD đang bận\"}"); return; }
    File f = SD.open(path);
    if (!f) { unlockSd(); server.send(404, "application/json; charset=utf-8", "{\"error\":\"Không tìm thấy\"}"); return; }
    bool isDir = f.isDirectory();
    uint32_t sz = isDir ? 0 : (uint32_t)f.size();
    time_t mt = f.getLastWrite();
    f.close();
    String name = sdBaseName(path);
    const char *cat = sdFileCategory(name, isDir);
    bool hasLrc = (!isDir && String(cat) == "audio") ? trackHasLrcFile(path) : false;
    unlockSd();
    JsonDocument d;
    d["path"] = path; d["name"] = name; d["isDir"] = isDir; d["size"] = sz;
    d["type"] = cat; d["ext"] = isDir ? "" : sdFileExt(name);
    d["hasLrc"] = hasLrc;
    if (hasLrc) d["lrcPath"] = lyricFilePath(path);
    d["protected"] = isProtectedSdPath(path);
    d["mtime"] = (long long)mt;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/read", HTTP_GET, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String path;
    if (!normalizeSdPath(server.arg("path"), path)) { server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ"); return; }
    if (!isTextPreviewFileName(path)) { server.send(415, "text/plain; charset=utf-8", "Chỉ hỗ trợ xem trước tệp .lrc/.txt/.log/.md"); return; }
    if (!lockSd(3000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    File f = SD.open(path, FILE_READ);
    if (!f || f.isDirectory()) { if (f) f.close(); unlockSd(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy tệp"); return; }
    if (f.size() > 65536) { f.close(); unlockSd(); server.send(413, "text/plain; charset=utf-8", "Tệp quá lớn để xem trước (tối đa 64 KB)"); return; }
    server.streamFile(f, "text/plain; charset=utf-8");
    f.close();
    unlockSd();
  });
  server.on("/api/sd/download", HTTP_GET, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String path;
    if (!normalizeSdPath(server.arg("path"), path)) { server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ"); return; }
    if (!lockSd(5000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    File f = SD.open(path, FILE_READ);
    if (!f || f.isDirectory()) { if (f) f.close(); unlockSd(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy tệp"); return; }
    String fname = sdBaseName(path);
    fname.replace("\"", "_");
    server.sendHeader("Content-Disposition", "attachment; filename=\"" + fname + "\"");
    server.setContentLength(f.size());
    server.send(200, "application/octet-stream", "");
    WiFiClient client = server.client();
    size_t bufSize = 4096;
    uint8_t *buf = static_cast<uint8_t *>(malloc(bufSize));
    if (!buf) { bufSize = 1024; buf = static_cast<uint8_t *>(malloc(bufSize)); }
    if (buf) {
      while (f.available() && client.connected()) {
        size_t n = f.read(buf, bufSize);
        if (!n) break;
        client.write(buf, n);
        delay(0);
      }
      free(buf);
    }
    f.close();
    unlockSd();
  });
  server.on("/api/sd/mkdir", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String target;
    if (server.hasArg("parent") && server.hasArg("name")) {
      String parent, name = server.arg("name"); name.trim();
      if (!normalizeSdPath(server.arg("parent"), parent) || !validFatFilename(name)) {
        server.send(400, "text/plain; charset=utf-8", "Tên thư mục không hợp lệ"); return;
      }
      target = joinSdPath(parent, name);
    } else if (!normalizeSdPath(server.arg("path"), target)) {
      server.send(400, "text/plain; charset=utf-8", "Đường dẫn thư mục không hợp lệ"); return;
    }
    if (target == "/" || isProtectedSdPath(target)) { server.send(403, "text/plain; charset=utf-8", "Không được phép tạo tại đây"); return; }
    if (!lockSd(5000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    if (SD.exists(target)) { unlockSd(); server.send(409, "text/plain; charset=utf-8", "Thư mục đã tồn tại"); return; }
    bool ok = SD.mkdir(target);
    if (ok) sdStatsDirty = true;
    unlockSd();
    if (!ok) { server.send(500, "text/plain; charset=utf-8", "Không thể tạo thư mục"); return; }
    JsonDocument d; d["ok"] = true; d["path"] = target;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/rename", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String src, newName = server.arg("newName"); newName.trim();
    bool withLrc = server.hasArg("withLrc") && argEnabled(server.arg("withLrc"));
    if (!normalizeSdPath(server.arg("path"), src) || src == "/") { server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ"); return; }
    if (isProtectedSdPath(src)) { server.send(403, "text/plain; charset=utf-8", "Không được đổi tên tệp hệ thống"); return; }
    if (!validFatFilename(newName)) { server.send(400, "text/plain; charset=utf-8", "Tên mới chứa ký tự cấm FAT32 hoặc không hợp lệ"); return; }
    if (isPathPlaying(src)) stopTrack();
    if (!lockSd(5000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    if (!SD.exists(src)) { unlockSd(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy tệp"); return; }
    File sf = SD.open(src);
    bool isDir = sf && sf.isDirectory();
    if (sf) sf.close();
    if (!isDir) {
      String oldExt = sdFileExt(sdBaseName(src));
      if (oldExt.length() && !sdFileExt(newName).length()) newName += oldExt;
    }
    String dst = joinSdPath(sdParentDir(src), newName);
    if (isProtectedSdPath(dst)) { unlockSd(); server.send(403, "text/plain; charset=utf-8", "Tên đích bị bảo vệ"); return; }
    if (dst == src) { unlockSd(); server.send(200, "application/json; charset=utf-8", "{\"ok\":true}"); return; }
    if (SD.exists(dst)) { unlockSd(); server.send(409, "text/plain; charset=utf-8", "Tên mới đã tồn tại"); return; }
    bool ok = SD.rename(src, dst);
    bool lrcRenamed = false;
    if (ok && !isDir && withLrc && isAudioFileName(src)) {
      String oldLrc = lyricFilePath(src), newLrc = lyricFilePath(dst);
      if (SD.exists(oldLrc) && !SD.exists(newLrc)) lrcRenamed = SD.rename(oldLrc, newLrc);
    }
    if (ok) {
      sdStatsDirty = true;
      if (isDir || isAudioFileName(src) || isAudioFileName(dst)) pendingLibraryRescan = true;
    }
    unlockSd();
    if (!ok) { server.send(500, "text/plain; charset=utf-8", "Đổi tên thất bại"); return; }
    JsonDocument d; d["ok"] = true; d["path"] = dst; d["lrcRenamed"] = lrcRenamed;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/move", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String src, destDir;
    bool withLrc = server.hasArg("withLrc") && argEnabled(server.arg("withLrc"));
    if (!normalizeSdPath(server.arg("path"), src) || src == "/" || !normalizeSdPath(server.arg("destDir"), destDir)) {
      server.send(400, "text/plain; charset=utf-8", "Đường dẫn nguồn/đích không hợp lệ"); return;
    }
    if (isProtectedSdPath(src)) { server.send(403, "text/plain; charset=utf-8", "Không được di chuyển tệp hệ thống"); return; }
    if (isSubPathOrSame(src, destDir)) { server.send(400, "text/plain; charset=utf-8", "Không thể di chuyển thư mục vào chính nó hoặc thư mục con"); return; }
    if (isPathPlaying(src)) stopTrack();
    String dst = joinSdPath(destDir, sdBaseName(src));
    if (dst == src) { server.send(200, "application/json; charset=utf-8", "{\"ok\":true}"); return; }
    if (!lockSd(5000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    if (!SD.exists(src)) { unlockSd(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy nguồn"); return; }
    if (SD.exists(dst)) { unlockSd(); server.send(409, "text/plain; charset=utf-8", "Tệp/thư mục cùng tên đã có ở đích"); return; }
    File sf = SD.open(src); bool isDir = sf && sf.isDirectory(); if (sf) sf.close();
    bool ok = SD.rename(src, dst);
    if (ok && !isDir && withLrc && isAudioFileName(src)) {
      String oldLrc = lyricFilePath(src), newLrc = lyricFilePath(dst);
      if (SD.exists(oldLrc) && !SD.exists(newLrc)) SD.rename(oldLrc, newLrc);
    }
    if (ok) { sdStatsDirty = true; pendingLibraryRescan = true; }
    unlockSd();
    if (!ok) { server.send(500, "text/plain; charset=utf-8", "Di chuyển thất bại"); return; }
    JsonDocument d; d["ok"] = true; d["path"] = dst;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/copy", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String src, destDir;
    bool withLrc = server.hasArg("withLrc") && argEnabled(server.arg("withLrc"));
    if (!normalizeSdPath(server.arg("path"), src) || src == "/" || !normalizeSdPath(server.arg("destDir"), destDir)) {
      server.send(400, "text/plain; charset=utf-8", "Đường dẫn nguồn/đích không hợp lệ"); return;
    }
    if (isSubPathOrSame(src, destDir)) { server.send(400, "text/plain; charset=utf-8", "Không thể sao chép thư mục vào chính nó"); return; }
    if (isPlaying && !radioMode) stopTrack();
    if (!lockSd(10000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    File sf = SD.open(src);
    if (!sf) { unlockSd(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy nguồn"); return; }
    if (sf.isDirectory()) { sf.close(); unlockSd(); server.send(400, "text/plain; charset=utf-8", "Chưa hỗ trợ sao chép nguyên thư mục trên ESP32 (hãy sao chép từng tệp)"); return; }
    sf.close();
    String dst = uniqueSdPath(joinSdPath(destDir, sdBaseName(src)));
    uint64_t copied = 0; String err;
    bool ok = sdCopyFileChunked(src, dst, copied, err);
    if (ok && withLrc && isAudioFileName(src)) {
      String oldLrc = lyricFilePath(src);
      if (SD.exists(oldLrc)) {
        uint64_t lrcCopied = 0; String lrcErr;
        sdCopyFileChunked(oldLrc, lyricFilePath(dst), lrcCopied, lrcErr);
      }
    }
    if (ok) { sdStatsDirty = true; if (isAudioFileName(dst)) pendingLibraryRescan = true; }
    unlockSd();
    if (!ok) { server.send(500, "text/plain; charset=utf-8", err.length() ? err : String("Sao chép thất bại")); return; }
    JsonDocument d; d["ok"] = true; d["path"] = dst; d["bytes"] = copied;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/delete", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String target;
    bool withLrc = server.hasArg("withLrc") && argEnabled(server.arg("withLrc"));
    if (!normalizeSdPath(server.arg("path"), target) || target == "/") {
      server.send(400, "text/plain; charset=utf-8", "Đường dẫn không hợp lệ"); return;
    }
    if (isProtectedSdPath(target)) { server.send(403, "text/plain; charset=utf-8", "Không được phép xóa tệp hệ thống"); return; }
    if (isPathPlaying(target)) stopTrack();
    if (!lockSd(8000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    if (!SD.exists(target)) { unlockSd(); server.send(404, "text/plain; charset=utf-8", "Không tìm thấy tệp/thư mục"); return; }
    File sf = SD.open(target); bool isDir = sf && sf.isDirectory(); if (sf) sf.close();
    bool ok = sdRemoveRecursive(target, 0);
    bool lrcDeleted = false;
    if (ok && !isDir && withLrc && isAudioFileName(target)) {
      String lrc = lyricFilePath(target);
      if (SD.exists(lrc)) lrcDeleted = SD.remove(lrc);
      String miss = lrc + ".miss";
      if (SD.exists(miss)) SD.remove(miss);
    }
    if (ok) {
      sdStatsDirty = true;
      if (isDir || isAudioFileName(target)) pendingLibraryRescan = true;
    }
    unlockSd();
    if (!ok) { server.send(500, "text/plain; charset=utf-8", "Xóa thất bại"); return; }
    JsonDocument d; d["ok"] = true; d["lrcDeleted"] = lrcDeleted;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/batch", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    String action = server.arg("action");
    String pathsJson = server.arg("paths");
    String destDirRaw = server.arg("destDir");
    bool withLrc = server.hasArg("withLrc") && argEnabled(server.arg("withLrc"));
    if (action != "delete" && action != "move") { server.send(400, "text/plain; charset=utf-8", "Hành động không hợp lệ"); return; }
    String destDir = "/";
    if (action == "move" && !normalizeSdPath(destDirRaw, destDir)) {
      server.send(400, "text/plain; charset=utf-8", "Thư mục đích không hợp lệ"); return;
    }
    JsonDocument pdoc;
    if (deserializeJson(pdoc, pathsJson) || !pdoc.is<JsonArray>()) {
      server.send(400, "text/plain; charset=utf-8", "Danh sách đường dẫn không hợp lệ"); return;
    }
    int succeeded = 0, failed = 0;
    if (!lockSd(10000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    for (JsonVariant v : pdoc.as<JsonArray>()) {
      String raw = v.as<String>();
      String p;
      if (!normalizeSdPath(raw, p) || p == "/" || isProtectedSdPath(p)) { ++failed; continue; }
      if (isPathPlaying(p)) stopTrack();
      if (action == "delete") {
        File sf = SD.open(p); bool isDir = sf && sf.isDirectory(); if (sf) sf.close();
        if (sdRemoveRecursive(p, 0)) {
          if (!isDir && withLrc && isAudioFileName(p)) {
            String lrc = lyricFilePath(p); if (SD.exists(lrc)) SD.remove(lrc);
          }
          ++succeeded;
        } else ++failed;
      } else {
        if (isSubPathOrSame(p, destDir)) { ++failed; continue; }
        String dst = joinSdPath(destDir, sdBaseName(p));
        if (dst == p) { ++succeeded; continue; }
        if (SD.exists(dst)) { ++failed; continue; }
        File sf = SD.open(p); bool isDir = sf && sf.isDirectory(); if (sf) sf.close();
        if (SD.rename(p, dst)) {
          if (!isDir && withLrc && isAudioFileName(p)) {
            String ol = lyricFilePath(p), nl = lyricFilePath(dst);
            if (SD.exists(ol) && !SD.exists(nl)) SD.rename(ol, nl);
          }
          ++succeeded;
        } else ++failed;
      }
      delay(0);
    }
    if (succeeded > 0) { sdStatsDirty = true; pendingLibraryRescan = true; }
    unlockSd();
    JsonDocument d; d["ok"] = failed == 0; d["succeeded"] = succeeded; d["failed"] = failed;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/cleanup", HTTP_POST, [] {
    if (!sdReady) { server.send(503, "text/plain; charset=utf-8", "Chưa gắn thẻ SD"); return; }
    if (downloadBusy) { server.send(409, "text/plain; charset=utf-8", "Đang tải xuống"); return; }
    uint32_t deleted = 0; uint64_t freed = 0;
    if (!lockSd(8000)) { server.send(503, "text/plain; charset=utf-8", "Thẻ SD đang bận"); return; }
    File root = SD.open("/");
    if (root) { deleted = cleanupTempFilesDir(root, "/", 0, freed); root.close(); }
    if (deleted > 0) sdStatsDirty = true;
    unlockSd();
    JsonDocument d; d["ok"] = true; d["deleted"] = deleted; d["freedBytes"] = freed;
    String body; serializeJson(d, body);
    server.send(200, "application/json; charset=utf-8", body);
  });
  server.on("/api/sd/upload", HTTP_POST,
    [] {
      if (uploadFile) uploadFile.close();
      bool sawFile = uploadSawFile;
      size_t receivedBytes = uploadBytes;
      uploadSawFile = false; uploadBytes = 0;
      if (uploadRejected) { uploadRejected = false; uploadFailed = false; server.send(409, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"Đang tải file khác\"}"); return; }
      if (!sdReady) { uploadFailed = false; server.send(503, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"Chưa gắn thẻ SD\"}"); return; }
      if (!sawFile) { uploadFailed = false; server.send(400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"Không nhận được tệp\"}"); return; }
      if (uploadFailed || receivedBytes == 0) {
        uploadFailed = false;
        if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadTempPath = "";
        server.send(400, "application/json; charset=utf-8", receivedBytes == 0 ? "{\"ok\":false,\"error\":\"Tệp rỗng\"}" : "{\"ok\":false,\"error\":\"Tên tệp hoặc định dạng không hợp lệ\"}");
        return;
      }
      String finalPath;
      if (uploadTempPath.length()) {
        finalPath = uploadTempPath.substring(0, uploadTempPath.length() - 5);
        if (isProtectedSdPath(finalPath)) {
          if (SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
          uploadTempPath = "";
          server.send(403, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"Không được ghi đè tệp hệ thống\"}");
          return;
        }
        if (SD.exists(finalPath)) SD.remove(finalPath);
        if (!SD.rename(uploadTempPath, finalPath)) {
          if (SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
          uploadTempPath = "";
          server.send(500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"Không lưu được tệp lên SD\"}");
          return;
        }
        String finalLower = finalPath; finalLower.toLowerCase();
        if (finalLower.endsWith(".lrc")) {
          String missPath = finalPath + ".miss";
          if (SD.exists(missPath)) SD.remove(missPath);
        }
        if (finalLower.endsWith(".jpg") || finalLower.endsWith(".jpeg")) ++coverVersion;
        sdStatsDirty = true;
        if (isAudioFileName(finalLower)) pendingLibraryRescan = true;
        uploadTempPath = "";
      }
      dirty = true;
      JsonDocument d; d["ok"] = true; d["path"] = finalPath; d["bytes"] = receivedBytes;
      String body; serializeJson(d, body);
      server.send(200, "application/json; charset=utf-8", body);
    },
    [] {
      if (!sdReady) return;
      HTTPUpload &up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        uploadSawFile = true; uploadBytes = 0; uploadRejected = false; uploadFailed = false; uploadTempPath = "";
        if (downloadBusy) { uploadRejected = true; uploadFailed = true; return; }
        if (isPlaying && !radioMode) stopTrack();
        if (uploadFile) uploadFile.close();
        String dir = "/";
        if (server.hasArg("dir") && !normalizeSdPath(server.arg("dir"), dir)) dir = "/";
        uploadTargetDir = dir;
        if (uploadTargetDir != "/" && !SD.exists(uploadTargetDir)) SD.mkdir(uploadTargetDir);
        String name = up.filename; name.replace("\\", "/");
        int slash = name.lastIndexOf('/'); if (slash >= 0) name = name.substring(slash + 1);
        String lower = name; lower.toLowerCase();
        if (!validFatFilename(name) || !(isAllowedUploadName(name) || lower.endsWith(".txt"))) { uploadFailed = true; return; }
        String dest = joinSdPath(uploadTargetDir, name);
        if (isProtectedSdPath(dest)) { uploadFailed = true; return; }
        uploadTempPath = dest + ".part";
        if (SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadFile = SD.open(uploadTempPath, FILE_WRITE);
        if (!uploadFile) { uploadFailed = true; uploadTempPath = ""; }
      } else if (up.status == UPLOAD_FILE_WRITE) {
        if (uploadFailed) return;
        if (!uploadFile || uploadFile.write(up.buf, up.currentSize) != up.currentSize) {
          uploadFailed = true;
          if (uploadFile) uploadFile.close();
          if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
          uploadTempPath = "";
        } else uploadBytes += up.currentSize;
      } else if (up.status == UPLOAD_FILE_END && uploadFile) {
        uploadFile.close();
      } else if (up.status == UPLOAD_FILE_ABORTED) {
        uploadFailed = true;
        if (uploadFile) uploadFile.close();
        if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadTempPath = "";
      }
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
      if (uploadFile) uploadFile.close();
      bool sawFile = uploadSawFile;
      size_t receivedBytes = uploadBytes;
      uploadSawFile = false; uploadBytes = 0;
      if (uploadRejected) { uploadRejected = false; uploadFailed = false; server.send(409, "text/html; charset=utf-8", simpleResultPage("Upload rejected", "A download is in progress.")); return; }
      if (!sdReady) { uploadFailed = false; server.send(503, "text/html; charset=utf-8", simpleResultPage("Upload failed", "SD card is not available.")); return; }
      if (!sawFile) { uploadFailed = false; server.send(400, "text/html; charset=utf-8", simpleResultPage("Upload failed", "No file received.")); return; }
      if (uploadFailed || receivedBytes == 0) {
        uploadFailed = false;
        if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadTempPath = "";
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
        // Only new audio changes the library; .lrc/.jpg/.jpeg uploads just need a redraw/cover refresh.
        if (isAudioFileName(finalLower)) pendingLibraryRescan = true;
        uploadTempPath = "";
      }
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
        if (uploadFile) uploadFile.close();
        uploadFailed = false;
        uploadTempPath = "";
        String name = up.filename; name.replace("\\", "/");
        int slash = name.lastIndexOf('/'); if (slash >= 0) name = name.substring(slash + 1);
        if (!validFatFilename(name) || !isAllowedUploadName(name)) { uploadFailed = true; return; }
        uploadTempPath = "/" + name + ".part";
        if (SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
        uploadFile = SD.open(uploadTempPath, FILE_WRITE);
        if (!uploadFile) { uploadFailed = true; uploadTempPath = ""; }
      } else if (up.status == UPLOAD_FILE_WRITE) {
        if (uploadFailed) return;
        if (!uploadFile || uploadFile.write(up.buf, up.currentSize) != up.currentSize) {
          uploadFailed = true;
          if (uploadFile) uploadFile.close();
          if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
          uploadTempPath = "";
        } else uploadBytes += up.currentSize;
      } else if (up.status == UPLOAD_FILE_END && uploadFile) {
        uploadFile.close();
      } else if (up.status == UPLOAD_FILE_ABORTED) {
        uploadFailed = true;
        if (uploadFile) uploadFile.close();
        if (uploadTempPath.length() && SD.exists(uploadTempPath)) SD.remove(uploadTempPath);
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
  server.begin();
  if (MDNS.begin("music")) MDNS.addService("http", "tcp", 80);
}

void playTrack(uint8_t index) {
  if (downloadBusy) { showUiNotice("Download in progress"); return; }
  if (!sdReady || trackCount == 0) return;
  bool keepLyrics = showLyrics && nowPlayingView && lyricsEnabled;
  stopTrack();
  homeView = settingsView = radioMenuView = false;
  selected = index % trackCount;
  currentTrackIndex = selected;
  lastInput = millis();
  String trackPath = sdPath(tracks[selected]);
  String lyricFile = lyricFilePath(trackPath);
  bool hasLocalLyric = SD.exists(lyricFile);
  bool hasLyricMiss = !hasLocalLyric && SD.exists(lyricFile + ".miss");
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
    lyricCount = lyricIndex = 0; showLyrics = false;
    resetLocalLyricLookup();
    portENTER_CRITICAL(&metadataMux); audioEnded = false; portEXIT_CRITICAL(&metadataMux);
  } else {
    nowTrackPath = trackPath;
    nowStreamUrl = "";
    localLyricTrackPath = trackPath;
    localLyricMissExists = hasLyricMiss;
    if (!hasLocalLyric && !hasLyricMiss && lyricsEnabled) {
      localLyricLookupPending = true;
      localLyricWaitUntil = millis() + 450;
    }
  }
  dirty = true;
}

void playRadio(const String &url, const String &name) {
  if (!WiFi.isConnected()) return;
  stopTrack();
  homeView = settingsView = radioMenuView = false;
  lastInput = millis();
  radioMode = true; nowTitle = name.length() ? name : String("Radio stream"); nowArtist = "Radio";
  nowStreamUrl = url; nowTrackPath = "";
  lyricCount = lyricIndex = 0; showLyrics = false;
  portENTER_CRITICAL(&metadataMux);
  metadataPending = false; audioEnded = false;
  portEXIT_CRITICAL(&metadataMux);
  trackStartedAt = millis(); totalPausedMs = 0;
  isPlaying = audio.connecttohost(url.c_str()); paused = false; nowPlayingView = isPlaying; dirty = true;
  if (!isPlaying) {
    // Failed stream: do not stay in radio mode with a stale station name.
    radioMode = false; nowTitle = ""; nowArtist = "";
    nowStreamUrl = ""; nowTrackPath = "";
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
        sdReady && !downloadBusy && !localLyricMissExists && currentTrackIndex < trackCount) {
      String trackPath = sdPath(tracks[currentTrackIndex]);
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

void scanTracksInDir(File dir, uint8_t depth) {
  while (trackCount < maxTracks) {
    File f = dir.openNextFile();
    if (!f) break;
    String path = f.path();
    if (!path.length()) path = f.name();
    path = sdPath(path);
    if (f.isDirectory()) {
      String base = path; int slash = base.lastIndexOf('/'); if (slash >= 0) base = base.substring(slash + 1);
      if (depth < 3 && base.length() && !base.startsWith(".") && !base.equalsIgnoreCase("System Volume Information"))
        scanTracksInDir(f, depth + 1);
    } else if (isAudioFileName(path)) {
      tracks[trackCount++] = path;
    }
    f.close();
  }
}

void scanTracks() {
  if (downloadBusy) { pendingLibraryRescan = true; return; }
  ++libraryVersion;
  sdStatsDirty = true;
  trackCount = 0;
  if (!sdReady) { selected = 0; currentTrackIndex = 0; return; }
  File root = SD.open("/");
  if (!root) { selected = 0; currentTrackIndex = 0; return; }
  scanTracksInDir(root, 0);
  root.close();
  std::sort(tracks, tracks + trackCount, [](const String &a, const String &b) { return a.compareTo(b) < 0; });
  if (!trackCount) { selected = 0; currentTrackIndex = 0; }
  else {
    if (selected >= trackCount) selected = trackCount - 1;
    if (currentTrackIndex >= trackCount) currentTrackIndex = trackCount - 1;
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
  String sub = nowArtist.length() ? nowArtist : (radioMode ? "Radio stream" : "Local library");
  gfx->print(utf8FitWidth(sub, screenW - 16));
}

void drawNowPlayingProgress() {
  const uint16_t blue = 0x6F8A;
  gfx->fillRoundRect(10, 281, 150, 3, 2, uiPanel());
  if (!radioMode) {
    uint32_t size = audio.getFileSize(), pos = audio.getAudioFilePosition();
    if (size) {
      uint16_t progress = (uint64_t)pos * 150 / size;
      if (progress > 150) progress = 150;
      if (progress) gfx->fillRoundRect(10, 281, progress, 3, 2, blue);
    }
  }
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

void drawScreen() {
  const uint16_t bg = uiBackground();
  gfx->setFont(u8g2_font_unifont_t_vietnamese1);
  if (wifiUi == WIFI_UI_MENU) { drawWifiMenu(); drawStatusBar(); dirty = false; return; }
  if (wifiUi == WIFI_UI_SAVED) { drawSavedWifi(); drawStatusBar(); dirty = false; return; }
  if (wifiUi == WIFI_UI_SCAN) { drawWifiScan(); drawStatusBar(); dirty = false; return; }
  if (wifiUi == WIFI_UI_QR) { drawWifiQr(); drawStatusBar(true); dirty = false; return; }
  if (wifiUi == WIFI_UI_KEYBOARD) { drawKeyboard(); drawStatusBar(); dirty = false; return; }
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
    static const uint16_t darkLyricColors[] = {WHITE, 0xFFE0, 0x07FF, 0xF81F};
    static const uint16_t lightLyricColors[] = {0x2104, 0x8A80, 0x0353, 0xA81F};
    const uint16_t activeColor = themeMode == 1 ? lightLyricColors[lyricColor] : darkLyricColors[lyricColor];
    gfx->setTextColor(uiAccent()); gfx->setTextSize(1); gfx->setCursor(8, 20); gfx->print("LYRICS");
    int rows = lyricLayout ? 1 : (lyricScale >= 3 ? 3 : 5);
    int lineHeight = 16 * lyricScale + 6;
    int first = lyricLayout ? int(lyricIndex) : int(lyricIndex) - rows / 2;
    if (first < 0) first = 0;
    int top = 60 + (210 - rows * lineHeight) / 2;
    if (top < 56) top = 56;
    const int16_t maxTextWidth = lyricAlign ? (screenW - 2) : (screenW - 12);
    gfx->setTextSize(lyricScale);
    for (int i = 0; i < rows; ++i) {
      int lyricPos = first + i;
      if (lyricPos < 0 || lyricPos >= (int)lyricCount) continue;
      bool active = lyricPos == int(lyricIndex);
      String text = lyrics[lyricPos].text;
      if (textPixelWidth(text) > maxTextWidth) {
        if (active && lyricScroll) text = marqueeWindowPixels(text, millis() / 300, maxTextWidth);
        else text = utf8FitWidth(text, maxTextWidth);
      }
      int width = textPixelWidth(text);
      int x = lyricAlign ? (screenW - width) / 2 : 6;
      if (x < 2) x = 2;
      int y;
      if (lyricLayout) y = 162 + (lyricScale - 1) * 8;
      else y = top + i * lineHeight + 14 * lyricScale;
      gfx->setTextColor(active ? activeColor : uiMuted());
      gfx->setCursor(x, y);
      gfx->print(text);
    }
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
    const char *coverMessage = radioMode ? "RADIO" : (showAlbumArt ? "NO COVER" : "ART OFF");
    if (showAlbumArt && !radioMode && trackCount && !downloadBusy) {
      uint8_t coverIndex = currentTrackIndex < trackCount ? currentTrackIndex : selected;
      String jpg = findCoverFilePath(tracks[coverIndex]);
      if (jpg.length()) {
        uint16_t jw = 0, jh = 0;
        if (TJpgDec.getFsJpgSize(&jw, &jh, jpg.c_str(), SD) != JDR_OK || !jw || !jh) {
          coverMessage = "NO COVER";
        } else if (jw > 1040 || jh > 1040) {
          // TJpgDec supports at most 1/8 scale; larger images would exceed 130 px.
          coverMessage = "COVER TOO BIG";
        } else {
          uint8_t scale = 1;
          // TJpgDec rounds the decoded size up (ceil), so 521..523 px must
          // already go to 1/8 instead of staying at 1/4 and decoding 131 px.
          while (((jw + scale - 1) / scale > 130 || (jh + scale - 1) / scale > 130) && scale < 8) scale <<= 1;
          int dw = (jw + scale - 1) / scale, dh = (jh + scale - 1) / scale;
          if (dw <= 130 && dh <= 130) {
            jpgOffsetX = 20 + (130 - dw) / 2;
            jpgOffsetY = 26 + (130 - dh) / 2;
            TJpgDec.setJpgScale(scale);
            if (TJpgDec.drawFsJpg(jpgOffsetX, jpgOffsetY, jpg.c_str(), SD) == JDR_OK) {
              hasCover = true;
            } else {
              gfx->fillRect(20, 26, 130, 130, uiPanel());
              coverMessage = "NO COVER";
            }
          } else {
            coverMessage = "COVER TOO BIG";
          }
        }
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
    gfx->print(radioMode ? "RADIO" : "LOCAL");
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

void handleKey(Key k) {
  lastInput = millis();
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
    // When entering or leaving the command row, always land on DEL (token 0)
    // so a DOWN from row 5 can never accidentally activate GO/restart.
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
  if (homeView) {
    if (k == UP) homeSelected = (homeSelected + 2) % 3;
    else if (k == DOWN) homeSelected = (homeSelected + 1) % 3;
    else if (k == SELECT) {
      homeView = false;
      if (homeSelected == 0) {
        settingsView = false; radioMenuView = false;
        nowPlayingView = false;
        showLyrics = false;
        if (isPlaying && !radioMode && currentTrackIndex < trackCount) selected = currentTrackIndex;
      } else if (homeSelected == 1) {
        settingsView = false; nowPlayingView = false; radioMenuView = true; radioSelected = 0;
      } else {
        settingsPage = 0; settingsSelected = 0; settingsView = true; radioMenuView = false; nowPlayingView = false;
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
    if (!settingsPage) {
      if (k == UP) settingsSelected = (settingsSelected + 4) % 5;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 5;
      else if (k == LEFT || k == MENU) { settingsView = false; homeView = true; }
      else if (k == SELECT) {
        if (settingsSelected == 0) { wifiMenuSelected = 0; wifiUi = WIFI_UI_MENU; }
        else {
          settingsPage = settingsSelected == 1 ? 1 : settingsSelected == 2 ? 3 : settingsSelected == 3 ? 4 : 5;
          settingsSelected = 0;
        }
      }
      dirty = true; return;
    }
    if (settingsPage == 1) {
      if (k == UP) settingsSelected = (settingsSelected + 3) % 4;
      else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 4;
      else if (k == LEFT || k == MENU) { settingsPage = 0; settingsSelected = 1; }
      else if (k == SELECT) {
        if (settingsSelected == 0) {
          themeMode = (themeMode + 1) % 3;
          prefs.begin("cbi-player", false); prefs.putUChar("theme", themeMode); prefs.end();
        } else if (settingsSelected == 1) {
          showAlbumArt = !showAlbumArt;
          prefs.begin("cbi-player", false); prefs.putBool("cover", showAlbumArt); prefs.end();
        } else if (settingsSelected == 2) {
          uint8_t next = screenBrightness >= 100 ? 20 : ((screenBrightness / 20) + 1) * 20;
          if (next < 20) next = 20;
          if (next > 100) next = 100;
          setScreenBrightness(next);
          prefs.begin("cbi-player", false); prefs.putUChar("brightness", screenBrightness); prefs.end();
        } else if (settingsSelected == 3) { settingsPage = 2; settingsSelected = 0; }
      }
      dirty = true; return;
    }
    if (settingsPage == 3) {
      if (k == UP) setVolumeLevel(audio.getVolume() + 1, true);
      else if (k == DOWN) setVolumeLevel(audio.getVolume() > 0 ? audio.getVolume() - 1 : 0, true);
      else if (k == SELECT) {
        if (audio.getVolume()) { rememberedVolume = audio.getVolume(); setVolumeLevel(0, true); }
        else setVolumeLevel(rememberedVolume ? rememberedVolume : 8, true);
      } else if (k == LEFT || k == MENU) { settingsPage = 0; settingsSelected = 2; }
      dirty = true; return;
    }
    if (settingsPage == 4) {
      if (k == SELECT) {
        if (downloadBusy) showUiNotice("Download in progress");
        else if (!sdReady) showUiNotice("SD card missing");
        else {
          if (isPlaying && !radioMode) stopTrack();
          pendingLibraryRescan = true; dirty = true; showUiNotice("Reloading library");
        }
      } else if (k == LEFT || k == MENU) { settingsPage = 0; settingsSelected = 3; }
      dirty = true; return;
    }
    if (settingsPage == 5) {
      if (k == LEFT || k == MENU || k == SELECT) { settingsPage = 0; settingsSelected = 4; }
      dirty = true; return;
    }
    if (k == UP) settingsSelected = (settingsSelected + 6) % 7;
    else if (k == DOWN) settingsSelected = (settingsSelected + 1) % 7;
    else if (k == MENU) { settingsPage = 1; settingsSelected = 3; }
    else if (k == LEFT) {
      if (settingsSelected == 6) adjustLyricOffset(-50);
      else { settingsPage = 1; settingsSelected = 3; }
    } else if (k == RIGHT) {
      if (settingsSelected == 6) adjustLyricOffset(50);
    } else if (k == SELECT) {
      if (settingsSelected == 0) {
        lyricsEnabled = !lyricsEnabled; if (!lyricsEnabled) showLyrics = false;
        prefs.begin("cbi-player", false); prefs.putBool("lyrics", lyricsEnabled); prefs.end();
      } else if (settingsSelected == 1) {
        lyricScale = lyricScale >= 3 ? 1 : lyricScale + 1;
        prefs.begin("cbi-player", false); prefs.putUChar("scale", lyricScale); prefs.end();
      } else if (settingsSelected == 2) {
        lyricAlign = !lyricAlign; prefs.begin("cbi-player", false); prefs.putUChar("lyralign", lyricAlign); prefs.end();
      } else if (settingsSelected == 3) {
        lyricColor = (lyricColor + 1) % 4; prefs.begin("cbi-player", false); prefs.putUChar("lyrcolor", lyricColor); prefs.end();
      } else if (settingsSelected == 4) {
        lyricLayout = !lyricLayout; prefs.begin("cbi-player", false); prefs.putUChar("lyrlayout", lyricLayout); prefs.end();
      } else if (settingsSelected == 5) {
        lyricScroll = !lyricScroll; prefs.begin("cbi-player", false); prefs.putBool("lyrscroll", lyricScroll); prefs.end();
      } else {
        adjustLyricOffset(50);
      }
    }
    dirty = true; return;
  }
  if (k == MENU) {
    bool wasNowPlaying = nowPlayingView;
    if (wasNowPlaying && radioMode) {
      stopTrack(); settingsView = false; radioMenuView = false; homeView = true; dirty = true; return;
    }
    if (wasNowPlaying) {
      // Local playback keeps running while returning to Home.
      nowPlayingView = false; showLyrics = false;
      settingsView = false; radioMenuView = false; homeView = true; dirty = true; return;
    }
    if (!homeView && !settingsView && !radioMenuView) {
      // Library: stop active playback and stay, or return Home with a notice.
      if (isPlaying) { stopTrack(); showUiNotice("Playback stopped"); }
      else { homeView = true; showUiNotice("Home"); }
      dirty = true; return;
    }
    dirty = true; return;
  }
  if (nowPlayingView) {
    if (k == UP) setVolumeLevel(audio.getVolume() + 1, true);
    else if (k == DOWN) setVolumeLevel(audio.getVolume() > 0 ? audio.getVolume() - 1 : 0, true);
    else if (k == SELECT) togglePause();
    else if (k == LEFT && !radioMode && trackCount) playTrack((currentTrackIndex + trackCount - 1) % trackCount);
    else if (k == RIGHT && !radioMode && trackCount) playTrack((currentTrackIndex + 1) % trackCount);
    dirty = true; return;
  }
  // Library: LEFT always returns Home; long SELECT is handled above.
  if (k == LEFT) { homeView = true; dirty = true; return; }
  if (!trackCount) return;
  switch (k) {
    case UP: selected = (selected + trackCount - 1) % trackCount; dirty = true; break;
    case DOWN: selected = (selected + 1) % trackCount; dirty = true; break;
    case RIGHT: selected = (selected + 1) % trackCount; dirty = true; break;
    case SELECT:
      if (isPlaying && !radioMode && selected == currentTrackIndex) { nowPlayingView = true; showLyrics = false; }
      else playTrack(selected);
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
  analogReadResolution(12);
  analogSetPinAttenuation(Pins::batterySense, ADC_11db);
  sampleBattery();
  lastBatterySample = millis();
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
  sdSpi.begin(Pins::sdSck, Pins::sdMiso, Pins::sdMosi, Pins::sdCs);
  // Start conservative (10 MHz); raise only after confirming wiring/card stability.
  sdReady = SD.begin(Pins::sdCs, sdSpi, 10000000, "/sd", 10);
  if (sdReady) scanTracks();
  Audio::audio_info_callback = audioInfo;
  audio.setPinout(Pins::i2sBclk, Pins::i2sLrclk, Pins::i2sData);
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
  sdMutex = xSemaphoreCreateMutex();
  BaseType_t networkCore = uiCoreId == 1 ? 0 : 1;
  if (lyricRequestQueue && lyricResultQueue) {
    xTaskCreatePinnedToCore(lyricWorkerTask, "lyric-net", 16384, nullptr, 1, nullptr, networkCore);
  }
  if (playbackQueue && webJobQueue && webJobMutex) {
    if (xTaskCreatePinnedToCore(networkWorkerTask, "web-net", 16384, nullptr, 1, nullptr, networkCore) == pdPASS) {
      networkWorkerReady = true;
    }
  }
  // Keep button sampling on the same core as Arduino's UI/control loop.
  // The ESP-IDF Wi-Fi/LwIP workers retain their framework-managed affinity.
  if (keyEventQueue && xTaskCreatePinnedToCore(inputTask, "button-input", 3072, nullptr, 2, &inputTaskHandle, uiCoreId) != pdPASS) {
    vQueueDelete(keyEventQueue); keyEventQueue = nullptr;
  }
  lastInput = millis(); dirty = true;
}

void loop() {
  const uint32_t nowMs = millis();
  if (nowMs - lastBatterySample >= 30000) { lastBatterySample = nowMs; sampleBattery(); }
  if (nowMs - lastHeadphoneSample >= 1000) { lastHeadphoneSample = nowMs; sampleHeadphoneDetect(); }
  audio.loop();
  server.handleClient();
  processPendingPlayback();
  pollWifiScan();
  processStreamMetadata();
  processLocalMetadata();
  processPendingLocalLyricLookup(nowMs);
  processLyricResults();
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
  if (pendingLibraryRescan && !downloadBusy) {
    pendingLibraryRescan = false;
    if (isPlaying && !radioMode) stopTrack();
    scanTracks();
    dirty = true;
  }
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
  bool ended;
  portENTER_CRITICAL(&metadataMux);
  ended = audioEnded; audioEnded = false;
  portEXIT_CRITICAL(&metadataMux);
  if (ended) {
    if (!radioMode && playQueueCount > 0 && trackCount > 0) {
      String nextPath = playQueue[0];
      for (uint8_t i = 1; i < playQueueCount; ++i) playQueue[i - 1] = playQueue[i];
      playQueue[--playQueueCount] = "";
      int foundIdx = -1;
      for (uint8_t i = 0; i < trackCount; ++i) {
        if (sdPath(tracks[i]) == nextPath) { foundIdx = i; break; }
      }
      if (foundIdx >= 0) { playTrack((uint8_t)foundIdx); }
      else if (trackCount > 1) { playTrack((currentTrackIndex + 1) % trackCount); }
      else { stopTrack(); dirty = true; }
    } else if (!radioMode && trackCount > 1) {
      // playTrack() saves keepLyrics and calls stopTrack() itself; calling
      // stopTrack() here first would clear showLyrics/nowPlayingView and drop
      // the lyric screen on every automatic track change.
      playTrack((currentTrackIndex + 1) % trackCount);
    } else { stopTrack(); dirty = true; }
  }
  Key inputEvent;
  if (keyEventQueue) {
    while (xQueueReceive(keyEventQueue, &inputEvent, 0) == pdTRUE) handleKey(inputEvent);
  } else {
    for (uint8_t i = 0; i < 4; ++i) if (pressed(buttons[i])) handleKey(static_cast<Key>(i));
    if (readSelectEvent(inputEvent)) handleKey(inputEvent);
  }
  // Timed lyrics auto-open after 15 s idle in Now Playing, then stay visible
  // while volume/track/pause controls are used.
  bool canShowLyrics = nowPlayingView && wifiUi == WIFI_UI_OFF && !homeView && !settingsView &&
                       !radioMenuView && lyricsEnabled && isPlaying;
  if (!canShowLyrics) {
    if (showLyrics) { showLyrics = false; dirty = true; }
  } else if (!showLyrics && millis() - lastInput >= 15000) {
    showLyrics = true; dirty = true;
  }
  // Lower button polling load while media is active; keep settings/navigation
  // responsive when idle. The I2S DMA continues independently of this cadence.
  inputPollIntervalMs = (isPlaying || showLyrics) ? 8 : 5;
  if (showLyrics && lyricCount) {
    int64_t elapsedMs = (int64_t)(millis() - trackStartedAt) - (int64_t)totalPausedMs
                      - (paused ? (int64_t)(millis() - pausedAt) : 0) + lyricOffsetMs;
    if (elapsedMs < 0) elapsedMs = 0;
    uint32_t elapsed = (uint32_t)elapsedMs;
    uint16_t newIndex = lyricIndex;
    if (elapsed < lyrics[0].ms) newIndex = 0;
    else {
      while (newIndex > 0 && lyrics[newIndex].ms > elapsed) --newIndex;
      while (newIndex + 1 < lyricCount && lyrics[newIndex + 1].ms <= elapsed) ++newIndex;
    }
    if (newIndex != lyricIndex) { lyricIndex = newIndex; dirty = true; }
    static uint32_t lastLyricBucket = 0;
    uint32_t lyricBucket = millis() / 300;
    // Only measure with the real font when a 300 ms marquee tick has elapsed.
    if (lyricScroll && lyricBucket != lastLyricBucket) {
      lastLyricBucket = lyricBucket;
      gfx->setFont(u8g2_font_unifont_t_vietnamese1);
      gfx->setTextSize(lyricScale);
      int16_t maxTextWidth = lyricAlign ? (screenW - 2) : (screenW - 12);
      if (textPixelWidth(lyrics[lyricIndex].text) > maxTextWidth) dirty = true;
    }
  }
  if (millis() - lastStatusRefresh >= 30000) { lastStatusRefresh = millis(); dirty = true; }
  static uint32_t progressRefresh = 0;
  if (nowPlayingView && !showLyrics && isPlaying && !paused && !radioMode && millis() - progressRefresh >= 500) {
    drawNowPlayingProgress(); progressRefresh = millis();
    if (uiNotice.length() && (int32_t)(millis() - uiNoticeUntil) < 0) drawUiNoticeOverlay();
  }
  static uint32_t lastTitleBucket = 0;
  uint32_t titleBucket = millis() / 300;
  if (nowPlayingView && !showLyrics && titleOverflow && titleBucket != lastTitleBucket) {
    lastTitleBucket = titleBucket;
    drawNowPlayingTitle();
    if (uiNotice.length() && (int32_t)(millis() - uiNoticeUntil) < 0) drawUiNoticeOverlay();
  }
  if (uiNotice.length() && (int32_t)(millis() - uiNoticeUntil) >= 0) { uiNotice = ""; dirty = true; }
  if (dirty && millis() - lastFrame >= 33) { drawScreen(); drawUiNoticeOverlay(); lastFrame = millis(); }
  delay(1);
}
