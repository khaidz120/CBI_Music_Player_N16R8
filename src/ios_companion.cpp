#include "ios_companion.h"

#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <atomic>
#include <vector>
#include <string.h>

namespace {
constexpr char kDeviceName[] = "CBI Music S3";
constexpr char kAdvName[] = "CBI Music";
constexpr uint32_t kOnDemandMs = 18000;
constexpr uint8_t kMaxRawEvents = 24;
constexpr uint8_t kMaxAttrQueue = 10;

const NimBLEUUID kAncsServiceUuid("7905F431-B5CE-4E99-A40F-4B1E122D00D0");
const NimBLEUUID kAncsSourceUuid("9FBF120D-6301-42D9-8C58-25E699A21DBD");
const NimBLEUUID kAncsControlUuid("69D1D8F3-45E1-49A8-9821-9BBDFDAAD9D9");
const NimBLEUUID kAncsDataUuid("22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB");

const NimBLEUUID kAmsServiceUuid("89D3502B-0F36-433A-8EF4-C502AD55F8DC");
const NimBLEUUID kAmsRemoteCommandUuid("9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2");
const NimBLEUUID kAmsEntityUpdateUuid("2F7CABCE-808D-411F-9A0C-BB92BA96C102");
const NimBLEUUID kAmsEntityAttributeUuid("C6B2F38C-23AB-46D8-A6AB-A3A870BBD5D7");

// Consumer Control report: one 16-bit usage, report ID 1.
const uint8_t kHidReportMap[] = {
  0x05, 0x0C,       // Usage Page (Consumer)
  0x09, 0x01,       // Usage (Consumer Control)
  0xA1, 0x01,       // Collection (Application)
  0x85, 0x01,       //   Report ID (1)
  0x15, 0x00,       //   Logical Minimum (0)
  0x26, 0xFF, 0x03, //   Logical Maximum (0x03FF)
  0x19, 0x00,       //   Usage Minimum (0)
  0x2A, 0xFF, 0x03, //   Usage Maximum (0x03FF)
  0x75, 0x10,       //   Report Size (16)
  0x95, 0x01,       //   Report Count (1)
  0x81, 0x00,       //   Input (Data, Array, Absolute)
  0xC0              // End Collection
};

struct RawEvent {
  uint8_t eventId = 0, flags = 0, category = 0;
  uint32_t uid = 0;
};

std::atomic<bool> gInitialized{false};
std::atomic<bool> gPersistent{false};
std::atomic<bool> gOnDemand{false};
std::atomic<uint32_t> gOnDemandDeadline{0};
std::atomic<bool> gConnected{false};
std::atomic<bool> gAuthenticated{false};
std::atomic<bool> gHidSubscribed{false};
std::atomic<uint16_t> gConnHandle{0xFFFF};
std::atomic<bool> gAncsEnabled{true};
std::atomic<bool> gAmsEnabled{false};
std::atomic<bool> gMediaBoost{false};
std::atomic<bool> gAncsReady{false};
std::atomic<bool> gAmsReady{false};
std::atomic<bool> gFindPending{false};
std::atomic<uint8_t> gBatteryLevel{100};

NimBLEServer* gServer = nullptr;
NimBLEHIDDevice* gHid = nullptr;
NimBLECharacteristic* gHidInput = nullptr;

SemaphoreHandle_t gMutex = nullptr;
RawEvent gRawEvents[kMaxRawEvents];
uint8_t gRawHead = 0, gRawCount = 0;
String gDataBuffer;

// The following state is owned and touched only by the main loop task.
NimBLEClient* gClient = nullptr;
NimBLERemoteCharacteristic* gAncsSource = nullptr;
NimBLERemoteCharacteristic* gAncsControl = nullptr;
NimBLERemoteCharacteristic* gAncsData = nullptr;
NimBLERemoteCharacteristic* gAmsRemote = nullptr;
NimBLERemoteCharacteristic* gAmsEntityUpdate = nullptr;
NimBLERemoteCharacteristic* gAmsEntityAttribute = nullptr;
bool gAncsAttempted = false, gAmsAttempted = false;
bool gAncsSubscribed = false, gAmsSubscribed = false;
uint32_t gAncsRetryAt = 0, gAmsRetryAt = 0;
uint32_t gSecurityRetryAt = 0;
bool gConnParamsApplied = false;
uint32_t gConnectedAt = 0;

uint32_t gAttrQueue[kMaxAttrQueue];
uint8_t gAttrHead = 0, gAttrCount = 0;
uint32_t gLastAttrWriteAt = 0;
std::vector<uint8_t> gDataAccum;

IosCompanion::Notification gNotifications[IosCompanion::maxNotifications];
uint8_t gNotificationCount = 0;
uint32_t gEventVersion = 0;
uint32_t gPopupSerial = 0;
bool gPopupPending = false;
uint32_t gPopupUid = 0;
uint8_t gPopupCategory = 0;
uint32_t gCallUid = 0;

uint16_t gHidQueue[16];
uint8_t gHidHead = 0, gHidCount = 0;
bool gHidPressed = false;
uint32_t gHidReleaseAt = 0;
uint32_t gHidNextAt = 0;

bool timeReached(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) >= 0;
}

uint32_t le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

const char *appNameForBundle(const String &bundleIn) {
  String b = bundleIn;
  b.trim();
  if (b == "com.apple.MobileSMS") return "Tin nhắn";
  if (b == "com.apple.mobilephone") return "Điện thoại";
  if (b == "com.apple.MobileMail") return "Mail";
  if (b == "com.apple.mobilecal") return "Lịch";
  if (b == "com.apple.reminders") return "Nhắc việc";
  if (b == "com.apple.mobileslideshow") return "Ảnh";
  if (b == "com.apple.Music") return "Nhạc";
  if (b == "com.apple.AppStore") return "App Store";
  if (b == "com.apple.Preferences") return "Cài đặt";
  if (b == "com.apple.SafariViewService" || b == "com.apple.mobilesafari") return "Safari";
  if (b == "com.apple.springboard") return "iPhone";
  if (b == "com.facebook.Messenger") return "Messenger";
  if (b == "com.facebook.Facebook") return "Facebook";
  if (b == "com.vng.zalo") return "Zalo";
  if (b == "ph.telegra.Telegraph") return "Telegram";
  if (b == "com.burbn.instagram") return "Instagram";
  if (b == "com.google.Gmail") return "Gmail";
  if (b == "com.google.ios.youtube") return "YouTube";
  if (b == "com.zhiliaoapp.musically") return "TikTok";
  if (b == "com.apple.shortcuts") return "Shortcuts";
  return nullptr;
}

void bumpVersion() { ++gEventVersion; }
void bumpPopup() { ++gPopupSerial; }

void clearAttrQueue() { gAttrHead = 0; gAttrCount = 0; }
void clearHidQueue() { gHidHead = 0; gHidCount = 0; gHidPressed = false; }

void resetLinkState() {
  gClient = nullptr;
  gAncsSource = gAncsControl = gAncsData = nullptr;
  gAmsRemote = gAmsEntityUpdate = gAmsEntityAttribute = nullptr;
  gAncsAttempted = gAmsAttempted = false;
  gAncsSubscribed = gAmsSubscribed = false;
  gAncsRetryAt = gAmsRetryAt = 0;
  gAncsReady = false;
  gAmsReady = false;
  gHidSubscribed = false;
  gSecurityRetryAt = 0;
  gConnParamsApplied = false;
  gConnectedAt = 0;
  clearAttrQueue();
  clearHidQueue();
  gDataAccum.clear();
  if (gMutex) {
    xSemaphoreTake(gMutex, portMAX_DELAY);
    gRawHead = 0;
    gRawCount = 0;
    gDataBuffer = "";
    xSemaphoreGive(gMutex);
  }
}

void clearNotifications() {
  for (uint8_t i = 0; i < IosCompanion::maxNotifications; ++i) gNotifications[i] = IosCompanion::Notification();
  gNotificationCount = 0;
  gCallUid = 0;
  gPopupPending = false;
  gPopupUid = 0;
  gDataAccum.clear();
  clearAttrQueue();
  bumpVersion();
  bumpPopup();
}

void pushRawEvent(uint8_t eventId, uint8_t flags, uint8_t category, uint32_t uid) {
  if (!gMutex) return;
  xSemaphoreTake(gMutex, portMAX_DELAY);
  if (gRawCount < kMaxRawEvents) {
    uint8_t slot = (uint8_t)((gRawHead + gRawCount) % kMaxRawEvents);
    gRawEvents[slot] = {eventId, flags, category, uid};
    ++gRawCount;
  }
  xSemaphoreGive(gMutex);
}

bool popRawEvent(RawEvent &out) {
  if (!gMutex) return false;
  bool ok = false;
  xSemaphoreTake(gMutex, portMAX_DELAY);
  if (gRawCount) {
    out = gRawEvents[gRawHead];
    gRawHead = (uint8_t)((gRawHead + 1) % kMaxRawEvents);
    --gRawCount;
    ok = true;
  }
  xSemaphoreGive(gMutex);
  return ok;
}

int findNotificationIndex(uint32_t uid) {
  for (uint8_t i = 0; i < gNotificationCount; ++i)
    if (gNotifications[i].uid == uid) return i;
  return -1;
}

void requestAttributes(uint32_t uid) {
  if (gAttrCount >= kMaxAttrQueue) return;
  uint8_t tail = (uint8_t)((gAttrHead + gAttrCount) % kMaxAttrQueue);
  gAttrQueue[tail] = uid;
  ++gAttrCount;
}

void addNotification(const RawEvent &ev, uint32_t now) {
  int existing = findNotificationIndex(ev.uid);
  bool fresh = existing < 0;
  if (fresh) {
    if (gNotificationCount >= IosCompanion::maxNotifications) {
      for (uint8_t i = IosCompanion::maxNotifications - 1; i > 0; --i) gNotifications[i] = gNotifications[i - 1];
      gNotificationCount = IosCompanion::maxNotifications - 1;
    } else {
      for (uint8_t i = gNotificationCount; i > 0; --i) gNotifications[i] = gNotifications[i - 1];
      ++gNotificationCount;
    }
    IosCompanion::Notification &n = gNotifications[0];
    n = IosCompanion::Notification();
    n.uid = ev.uid;
    n.receivedAt = now;
    n.unread = true;
    n.category = ev.category;
    n.flags = ev.flags;
    n.activeCall = ev.category == 1;
    existing = 0;
    // ANCS flags bit 2 (0x04) = pre-existing notification: do not pop up.
    if (!(ev.flags & 0x04)) {
      gPopupPending = true;
      gPopupUid = ev.uid;
      gPopupCategory = ev.category;
      bumpPopup();
    }
  } else {
    IosCompanion::Notification &n = gNotifications[existing];
    n.category = ev.category;
    n.flags = ev.flags;
    n.activeCall = ev.category == 1;
    n.unread = true;
  }
  if (ev.category == 1) gCallUid = ev.uid;
  requestAttributes(ev.uid);
  bumpVersion();
}

void removeNotification(uint32_t uid) {
  int idx = findNotificationIndex(uid);
  if (idx >= 0) {
    for (uint8_t i = (uint8_t)idx; i + 1 < gNotificationCount; ++i) gNotifications[i] = gNotifications[i + 1];
    --gNotificationCount;
    gNotifications[gNotificationCount] = IosCompanion::Notification();
  }
  if (gCallUid == uid) gCallUid = 0;
  if (gPopupPending && gPopupUid == uid) { gPopupPending = false; gPopupUid = 0; bumpPopup(); }
  bumpVersion();
}

void applyAttribute(uint32_t uid, uint8_t attr, const uint8_t *data, uint16_t len) {
  int idx = findNotificationIndex(uid);
  if (idx < 0) return;
  IosCompanion::Notification &n = gNotifications[idx];
  bool changed = false;
  if (attr == 0x00) { // AppIdentifier
    String bundle; bundle.concat((const char *)data, len); bundle.trim();
    const char *mapped = appNameForBundle(bundle);
    n.app = mapped ? String(mapped) : bundle;
    changed = true;
  } else if (attr == 0x01) { // Title
    String value; value.concat((const char *)data, len); value.trim();
    if (value.length()) { n.title = value; changed = true; }
  } else if (attr == 0x03) { // Message
    String value; value.concat((const char *)data, len); value.trim();
    n.message = value;
    changed = true;
  } else if (attr == 0x05 && len >= 4) { // Date
    n.date = le32(data);
    changed = true;
  }
  if (changed) bumpVersion();
}

void handleSourceData(const uint8_t *data, size_t len) {
  if (!gAncsEnabled.load() || !data || len < 8) return;
  uint8_t eventId = data[0];
  if (eventId > 2) return;
  pushRawEvent(eventId, data[1], data[2], le32(data + 4));
}

void handleDataChunk(const uint8_t *data, size_t len) {
  if (!gAncsEnabled.load() || !gMutex || !data || !len) return;
  xSemaphoreTake(gMutex, portMAX_DELAY);
  gDataBuffer.concat((const char *)data, len);
  xSemaphoreGive(gMutex);
}

void processRawEvents(uint32_t now) {
  RawEvent ev;
  while (popRawEvent(ev)) {
    if (ev.eventId == 0 || ev.eventId == 1) addNotification(ev, now);
    else if (ev.eventId == 2) removeNotification(ev.uid);
  }
}

// ANCS Data Source response parser for the attributes requested by
// writeAncsRequest(): AppIdentifier (0x00), Title (0x01), Message (0x03) are
// length-prefixed UTF-8 strings; Date (0x05) is a raw 4-byte little-endian
// timestamp with no length prefix. The response can span notifications, so
// incomplete tails are kept until more bytes arrive.
void processDataBuffer() {
  if (!gMutex) return;
  String incoming;
  xSemaphoreTake(gMutex, portMAX_DELAY);
  incoming = gDataBuffer;
  gDataBuffer = "";
  xSemaphoreGive(gMutex);
  if (incoming.length()) {
    gDataAccum.insert(gDataAccum.end(), (const uint8_t *)incoming.c_str(), (const uint8_t *)incoming.c_str() + incoming.length());
  }
  while (gDataAccum.size() >= 1) {
    if (gDataAccum[0] != 0x00) {
      gDataAccum.erase(gDataAccum.begin());
      continue;
    }
    if (gDataAccum.size() < 5) break;
    uint32_t uid = le32(&gDataAccum[1]);
    size_t pos = 5;
    bool complete = false;
    while (pos + 1 <= gDataAccum.size()) {
      uint8_t attr = gDataAccum[pos];
      if (attr == 0x05) {
        if (pos + 1 + 4 > gDataAccum.size()) break;
        applyAttribute(uid, attr, &gDataAccum[pos + 1], 4);
        pos += 5;
        complete = true;
        break;
      }
      if (attr != 0x00 && attr != 0x01 && attr != 0x03) {
        // Unknown attribute: cannot determine length safely, resync.
        gDataAccum.erase(gDataAccum.begin(), gDataAccum.begin() + 1);
        complete = false;
        pos = 0;
        break;
      }
      if (pos + 3 > gDataAccum.size()) { complete = false; break; }
      uint16_t len = (uint16_t)gDataAccum[pos + 1] | ((uint16_t)gDataAccum[pos + 2] << 8);
      if (pos + 3 + len > gDataAccum.size()) { complete = false; break; }
      applyAttribute(uid, attr, &gDataAccum[pos + 3], len);
      pos += 3 + len;
    }
    if (complete) {
      gDataAccum.erase(gDataAccum.begin(), gDataAccum.begin() + pos);
    } else {
      break;
    }
  }
  if (gDataAccum.size() > 1024) gDataAccum.erase(gDataAccum.begin(), gDataAccum.begin() + (gDataAccum.size() - 512));
}

bool pushHidUsage(uint16_t usage) {
  if (gHidCount >= 16) return false;
  uint8_t tail = (uint8_t)((gHidHead + gHidCount) % 16);
  gHidQueue[tail] = usage;
  ++gHidCount;
  return true;
}

void processHidQueue(uint32_t now) {
  if (!gHidInput || !IosCompanion::isLinkReady()) return;
  if (gHidPressed) {
    if (!timeReached(now, gHidReleaseAt)) return;
    uint8_t release[2] = {0x00, 0x00};
    gHidInput->notify(release, sizeof(release));
    gHidPressed = false;
    gHidNextAt = now + 55;
    return;
  }
  if (!gHidCount || !timeReached(now, gHidNextAt)) return;
  uint16_t usage = gHidQueue[gHidHead];
  gHidHead = (uint8_t)((gHidHead + 1) % 16);
  --gHidCount;
  uint8_t report[2] = {(uint8_t)(usage & 0xFF), (uint8_t)(usage >> 8)};
  gHidInput->setValue(report, sizeof(report));
  gHidInput->notify(report, sizeof(report));
  gHidPressed = true;
  gHidReleaseAt = now + 55;
}

void writeAncsRequest(uint32_t uid, uint32_t now) {
  if (!gAncsControl) return;
  // Command 0x00 GetNotificationAttributes:
  // AppIdentifier(0x00,max 64), Title(0x01,max 64), Message(0x03,max 128), Date(0x05)
  const uint8_t req[] = {
    0x00,
    (uint8_t)(uid & 0xFF), (uint8_t)((uid >> 8) & 0xFF), (uint8_t)((uid >> 16) & 0xFF), (uint8_t)((uid >> 24) & 0xFF),
    0x00, 64, 0,
    0x01, 64, 0,
    0x03, 128, 0,
    0x05
  };
  if (gAncsControl->writeValue(req, sizeof(req), true)) gLastAttrWriteAt = now;
}

void flushAttrQueue(uint32_t now) {
  if (!gAncsControl || !gAttrCount) return;
  if (gLastAttrWriteAt && (uint32_t)(now - gLastAttrWriteAt) < 90) return;
  uint32_t uid = gAttrQueue[gAttrHead];
  gAttrHead = (uint8_t)((gAttrHead + 1) % kMaxAttrQueue);
  --gAttrCount;
  writeAncsRequest(uid, now);
}

void amsEntityCallback(NimBLERemoteCharacteristic *, uint8_t *pData, size_t length, bool) {
  // Values are not needed for notification mirroring; touching the callback
  // confirms the subscription is alive and keeps the optional AMS link ready.
  (void)pData; (void)length;
}

bool setupAncs(uint32_t now) {
  if (!gClient || !gClient->isConnected()) return false;
  if (gAncsRetryAt && !timeReached(now, gAncsRetryAt)) return false;
  NimBLERemoteService *svc = gClient->getService(kAncsServiceUuid);
  if (!svc) { gAncsRetryAt = now + 3000; return false; }
  NimBLERemoteCharacteristic *src = svc->getCharacteristic(kAncsSourceUuid);
  NimBLERemoteCharacteristic *ctl = svc->getCharacteristic(kAncsControlUuid);
  NimBLERemoteCharacteristic *dat = svc->getCharacteristic(kAncsDataUuid);
  if (!src || !ctl || !dat) { gAncsRetryAt = now + 3000; return false; }
  if (!gAncsSubscribed) {
    if (!dat->subscribe(true, [](NimBLERemoteCharacteristic *, uint8_t *pData, size_t length, bool) {
          handleDataChunk(pData, length);
        })) { gAncsRetryAt = now + 3000; return false; }
    if (!src->subscribe(true, [](NimBLERemoteCharacteristic *, uint8_t *pData, size_t length, bool) {
          handleSourceData(pData, length);
        })) { gAncsRetryAt = now + 3000; return false; }
    gAncsSubscribed = true;
  }
  gAncsSource = src;
  gAncsControl = ctl;
  gAncsData = dat;
  gAncsReady = true;
  gAncsAttempted = true;
  return true;
}

bool setupAms(uint32_t now) {
  if (!gClient || !gClient->isConnected()) return false;
  if (gAmsRetryAt && !timeReached(now, gAmsRetryAt)) return false;
  NimBLERemoteService *svc = gClient->getService(kAmsServiceUuid);
  if (!svc) { gAmsRetryAt = now + 3000; return false; }
  NimBLERemoteCharacteristic *cmd = svc->getCharacteristic(kAmsRemoteCommandUuid);
  NimBLERemoteCharacteristic *upd = svc->getCharacteristic(kAmsEntityUpdateUuid);
  NimBLERemoteCharacteristic *att = svc->getCharacteristic(kAmsEntityAttributeUuid);
  if (!upd) { gAmsRetryAt = now + 3000; return false; }
  if (!gAmsSubscribed) {
    if (!upd->subscribe(true, amsEntityCallback)) { gAmsRetryAt = now + 3000; return false; }
    if (cmd && cmd->canNotify() && !cmd->subscribe(true, amsEntityCallback)) {
      // Remote Command subscription is optional.
    }
    gAmsSubscribed = true;
  }
  // Subscribe to Player (entity 0: PlaybackState, PlaybackRate, Volume),
  // Queue (entity 1: Index, Count, ShuffleMode, RepeatMode) and
  // Track (entity 2: Artist, Album, Title, Duration) changes.
  if (upd->canWrite()) {
    const uint8_t playerSub[] = {0, 0, 1, 2};
    const uint8_t queueSub[] = {1, 0, 1, 2, 3};
    const uint8_t trackSub[] = {2, 0, 1, 2, 3};
    if (!upd->writeValue(playerSub, sizeof(playerSub), true) ||
        !upd->writeValue(queueSub, sizeof(queueSub), true) ||
        !upd->writeValue(trackSub, sizeof(trackSub), true)) {
      gAmsRetryAt = now + 3000;
      return false;
    }
  }
  gAmsRemote = cmd;
  gAmsEntityUpdate = upd;
  gAmsEntityAttribute = att;
  gAmsReady = true;
  gAmsAttempted = true;
  return true;
}

void processLink(uint32_t now) {
  if (!gServer) return;
  if (!gConnected.load()) {
    if (gClient || gAncsReady.load() || gAmsReady.load()) {
      resetLinkState();
      bumpVersion();
    }
    return;
  }
  uint16_t handle = gConnHandle.load();
  if (handle == 0xFFFF) return;
  if (!gClient) {
    gClient = gServer->getClient(handle);
    gConnectedAt = now;
    gSecurityRetryAt = 0;
    gConnParamsApplied = false;
    gAncsAttempted = gAmsAttempted = false;
    gAncsSubscribed = gAmsSubscribed = false;
    if (!gClient) return;
  }
  NimBLEConnInfo info = gServer->getPeerInfoByHandle(handle);
  bool encrypted = info.isEncrypted() || gAuthenticated.load();
  if (!encrypted) {
    if (gConnectedAt && (uint32_t)(now - gConnectedAt) >= 120 &&
        (!gSecurityRetryAt || timeReached(now, gSecurityRetryAt))) {
      if (NimBLEDevice::startSecurity(handle)) gSecurityRetryAt = now + 2500;
      else gSecurityRetryAt = now + 1000;
    }
    return;
  }
  if (!gConnParamsApplied) {
    gConnParamsApplied = true;
    if (gClient->isConnected()) {
      if (gMediaBoost.load()) gClient->updateConnParams(6, 12, 0, 200);
      else gClient->updateConnParams(24, 40, 0, 400);
      gClient->setDataLen(185);
    }
  }
  if (gAncsEnabled.load() && !gAncsReady.load() && !gAncsAttempted) setupAncs(now);
  if (gAmsEnabled.load() && !gAmsReady.load() && !gAmsAttempted) setupAms(now);
  if (gFindPending.load() && IosCompanion::isLinkReady()) {
    if (IosCompanion::sendFindIphone()) gFindPending = false;
  }
}

void setupAdvertising() {
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  if (!adv) return;
  adv->clearData();
  adv->enableScanResponse(true);
  adv->setAppearance(0x03C0); // Generic HID
  adv->addServiceUUID(NimBLEUUID((uint16_t)0x1812)); // HID over GATT
  if (gAncsEnabled.load()) adv->addServiceUUID(kAncsServiceUuid);
  if (gAmsEnabled.load()) adv->addServiceUUID(kAmsServiceUuid);
  adv->setName(kAdvName);
  adv->setMinInterval(0x20);
  adv->setMaxInterval(0x30);
  adv->start(0);
}

void rebuildAdvertising() {
  if (!gInitialized.load() || gConnected.load()) return;
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  if (!adv) return;
  adv->stop();
  setupAdvertising();
}

bool initStack() {
  if (gInitialized.load()) return true;
  if (!gMutex) gMutex = xSemaphoreCreateMutex();
  if (!gMutex) return false;
  if (!NimBLEDevice::init(kDeviceName)) return false;
  NimBLEDevice::setMTU(247);
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setPower(3);
  gServer = NimBLEDevice::createServer();
  if (!gServer) { NimBLEDevice::deinit(true); return false; }
  class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *, NimBLEConnInfo &connInfo) override {
      gConnHandle.store(connInfo.getConnHandle());
      gConnected.store(true);
      gAuthenticated.store(connInfo.isEncrypted());
    }
    void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override {
      gConnected.store(false);
      gConnHandle.store(0xFFFF);
      gAuthenticated.store(false);
      gHidSubscribed.store(false);
    }
    void onAuthenticationComplete(NimBLEConnInfo &connInfo) override {
      gAuthenticated.store(connInfo.isEncrypted());
    }
    void onPassKeyEntry(NimBLEConnInfo &connInfo) override {
      NimBLEDevice::injectPassKey(connInfo, 123456);
    }
    void onConfirmPassKey(NimBLEConnInfo &connInfo, uint32_t) override {
      NimBLEDevice::injectConfirmPasskey(connInfo, true);
    }
  };
  static ServerCallbacks serverCallbacks;
  gServer->setCallbacks(&serverCallbacks, false);
  gServer->advertiseOnDisconnect(true);
  gHid = new NimBLEHIDDevice(gServer);
  if (!gHid) { NimBLEDevice::deinit(true); gServer = nullptr; return false; }
  gHid->setReportMap((uint8_t *)kHidReportMap, sizeof(kHidReportMap));
  gHid->setManufacturer("khaidz");
  gHid->setPnp(0x02, 0x16C0, 0x0001, 0x0100);
  gHid->setHidInfo(0x00, 0x02);
  gHid->setBatteryLevel(gBatteryLevel.load());
  gHidInput = gHid->getInputReport(1);
  if (!gHidInput) {
    delete gHid; gHid = nullptr;
    NimBLEDevice::deinit(true); gServer = nullptr;
    return false;
  }
  class HidCallbacks : public NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic *, NimBLEConnInfo &, uint16_t subValue) override {
      gHidSubscribed.store(subValue != 0);
    }
  };
  static HidCallbacks hidCallbacks;
  gHidInput->setCallbacks(&hidCallbacks);
  if (!gServer->start()) {
    delete gHid; gHid = nullptr; gHidInput = nullptr;
    NimBLEDevice::deinit(true); gServer = nullptr;
    return false;
  }
  setupAdvertising();
  resetLinkState();
  gInitialized.store(true);
  return true;
}

void deinitInternal() {
  if (!gInitialized.load()) {
    gPersistent = false; gOnDemand = false;
    return;
  }
  gAncsReady = false; gAmsReady = false;
  if (gServer) {
    auto peers = gServer->getPeerDevices();
    for (auto h : peers) gServer->disconnect(h);
  }
  delete gHid; gHid = nullptr; gHidInput = nullptr; gServer = nullptr;
  NimBLEDevice::deinit(true);
  gInitialized.store(false);
  gConnected.store(false);
  gAuthenticated.store(false);
  gHidSubscribed.store(false);
  gConnHandle.store(0xFFFF);
  gPersistent = false;
  gOnDemand = false;
  gFindPending = false;
  resetLinkState();
}

} // namespace

namespace IosCompanion {

const char *categoryLabel(uint8_t category) {
  switch (category) {
    case 0: return "Khác";
    case 1: return "Cuộc gọi đến";
    case 2: return "Cuộc gọi nhỡ";
    case 3: return "Thư thoại";
    case 4: return "Mạng xã hội";
    case 5: return "Lịch";
    case 6: return "Email";
    case 7: return "Tin tức";
    case 8: return "Sức khỏe";
    case 9: return "Công việc";
    case 10: return "Vị trí";
    case 11: return "Giải trí";
    default: return "Thông báo";
  }
}

bool start(bool persistent) {
  if (gInitialized.load()) {
    if (persistent) { gPersistent = true; gOnDemand = false; }
    return true;
  }
  if (!initStack()) return false;
  gPersistent = persistent;
  if (persistent) gOnDemand = false;
  return true;
}

bool startOnDemand(uint32_t durationMs) {
  if (durationMs < 15000) durationMs = 15000;
  if (durationMs > 20000) durationMs = 20000;
  if (!gInitialized.load()) {
    if (!start(false)) return false;
  } else if (gPersistent.load()) {
    return true; // full companion stack already owns the radio
  }
  gOnDemand = true;
  gOnDemandDeadline = millis() + durationMs;
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  if (adv && !adv->isAdvertising() && !isConnected()) adv->start(0);
  return true;
}

bool startOnDemand() { return startOnDemand(kOnDemandMs); }

void stopPermanent() {
  gPersistent = false;
  gOnDemand = false;
  if (gInitialized.load()) deinitInternal();
}

bool resetPairing() {
  gFindPending = false;
  clearNotifications();
  if (gInitialized.load()) {
    if (gServer) {
      auto peers = gServer->getPeerDevices();
      for (auto h : peers) gServer->disconnect(h);
    }
    bool ok = NimBLEDevice::deleteAllBonds();
    resetLinkState();
    bumpVersion();
    return ok;
  }
  if (!NimBLEDevice::init(kDeviceName)) return false;
  bool ok = NimBLEDevice::deleteAllBonds();
  NimBLEDevice::deinit(true);
  bumpVersion();
  return ok;
}

void loop() {
  uint32_t now = millis();
  if (!gInitialized.load()) return;
  // End an on-demand Find iPhone window and release BLE RAM again.
  if (gOnDemand.load() && !gPersistent.load()) {
    uint32_t deadline = gOnDemandDeadline.load();
    if (timeReached(now, deadline)) {
      bool grace = isConnected() && !timeReached(now, deadline + 1800);
      if (!grace) {
        deinitInternal();
        return;
      }
    }
  }
  processLink(now);
  processRawEvents(now);
  processDataBuffer();
  flushAttrQueue(now);
  processHidQueue(now);
  if (gPersistent.load() && gOnDemand.load()) gOnDemand = false;
}

bool isInitialized() { return gInitialized.load(); }
bool isConnected() { return gInitialized.load() && gConnected.load(); }
bool isAdvertising() {
  if (!gInitialized.load()) return false;
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  return adv && adv->isAdvertising();
}
bool isOnDemandActive() { return gOnDemand.load(); }
bool isLinkReady() {
  if (!isConnected() || !gHidInput) return false;
  if (!gHidSubscribed.load()) return false; // iPhone must subscribe to HID input reports first
  if (gAuthenticated.load()) return true;
  uint16_t handle = gConnHandle.load();
  return gServer && handle != 0xFFFF && gServer->getPeerInfoByHandle(handle).isEncrypted();
}
bool isAncsReady() { return gAncsReady.load(); }
bool isAmsReady() { return gAmsReady.load(); }

void setAncsEnabled(bool enabled) {
  bool was = gAncsEnabled.exchange(enabled);
  if (was != enabled) {
    if (!enabled) { gAncsReady = false; gAncsSource = gAncsControl = gAncsData = nullptr; }
    gAncsAttempted = false;
    gAncsSubscribed = false;
    gAncsRetryAt = 0;
    rebuildAdvertising();
  }
}
void setAmsEnabled(bool enabled) {
  bool was = gAmsEnabled.exchange(enabled);
  if (was != enabled) {
    if (!enabled) { gAmsReady = false; gAmsRemote = gAmsEntityUpdate = gAmsEntityAttribute = nullptr; }
    gAmsAttempted = false;
    gAmsSubscribed = false;
    gAmsRetryAt = 0;
    rebuildAdvertising();
  }
}
void setMediaBoost(bool enabled) { gMediaBoost = enabled; }
void setBatteryLevel(uint8_t percent) {
  gBatteryLevel = constrain(percent, 0, 100);
  if (gHid && gInitialized.load()) gHid->setBatteryLevel(gBatteryLevel.load(), true);
}

bool sendMediaUsage(uint16_t usage) {
  if (!isLinkReady()) return false;
  return pushHidUsage(usage);
}

bool sendFindIphone() {
  if (!isLinkReady()) return false;
  bool ok = pushHidUsage(0x00E9); // Consumer Volume Up
  ok = pushHidUsage(0x00CD) && ok; // Consumer Play/Pause
  return ok;
}

bool requestFindIphone() {
  if (!gInitialized.load()) {
    if (!startOnDemand(kOnDemandMs)) return false;
  }
  gFindPending = true;
  if (isLinkReady()) {
    if (sendFindIphone()) gFindPending = false;
  } else if (!isConnected()) {
    NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
    if (adv && !adv->isAdvertising()) adv->start(0);
  }
  return true;
}

bool hasPendingFindIphone() { return gFindPending.load(); }

uint8_t notificationCount() { return gNotificationCount; }
bool getNotification(uint8_t index, Notification &out) {
  if (index >= gNotificationCount) return false;
  out = gNotifications[index];
  return true;
}
uint8_t unreadCount() {
  uint8_t count = 0;
  for (uint8_t i = 0; i < gNotificationCount; ++i) if (gNotifications[i].unread) ++count;
  return count;
}
void markAllRead() {
  bool changed = false;
  for (uint8_t i = 0; i < gNotificationCount; ++i) {
    if (gNotifications[i].unread) { gNotifications[i].unread = false; changed = true; }
  }
  if (changed) bumpVersion();
}
uint32_t eventVersion() { return gEventVersion; }
bool hasIncomingCall() { return gCallUid != 0 && findNotificationIndex(gCallUid) >= 0; }
uint32_t incomingCallUid() { return gCallUid; }

bool answerCall(bool accept) {
  if (!gCallUid || !gAncsControl || !isConnected()) return false;
  uint32_t uid = gCallUid;
  uint8_t cmd[6] = {0x02, (uint8_t)(uid & 0xFF), (uint8_t)((uid >> 8) & 0xFF),
                    (uint8_t)((uid >> 16) & 0xFF), (uint8_t)((uid >> 24) & 0xFF),
                    (uint8_t)(accept ? 0x00 : 0x01)}; // ANCS Positive=0, Negative=1
  bool ok = gAncsControl->writeValue(cmd, sizeof(cmd), true);
  if (ok) {
    int idx = findNotificationIndex(uid);
    if (idx >= 0) gNotifications[idx].activeCall = false;
    gCallUid = 0;
    bumpVersion();
  }
  return ok;
}

void dismissCall() {
  if (!gCallUid) return;
  int idx = findNotificationIndex(gCallUid);
  if (idx >= 0) gNotifications[idx].activeCall = false;
  gCallUid = 0;
  bumpVersion();
}

uint32_t popupSerial() { return gPopupSerial; }
bool takePopupUid(uint32_t &uid, uint8_t &category) {
  if (!gPopupPending) return false;
  uid = gPopupUid;
  category = gPopupCategory;
  gPopupPending = false;
  return true;
}
bool getNotificationByUid(uint32_t uid, Notification &out) {
  int idx = findNotificationIndex(uid);
  if (idx < 0) return false;
  out = gNotifications[idx];
  return true;
}

} // namespace IosCompanion
