#pragma once
#include <Arduino.h>

// Unified NimBLE 2.x companion stack for iPhone:
// - BLE HID consumer-control device (Find iPhone media keys)
// - ANCS client on the same BLE connection (notifications + incoming calls)
// - Optional Apple Media Service (AMS) client
// All public methods are intended to be called from the main Arduino loop task.
namespace IosCompanion {

constexpr uint8_t maxNotifications = 10;

struct Notification {
  uint32_t uid = 0;
  uint8_t category = 0;
  uint8_t flags = 0;
  bool activeCall = false;
  bool unread = false;
  uint32_t date = 0;
  uint32_t receivedAt = 0;
  String app;
  String title;
  String message;
};

bool start(bool persistent);
bool startOnDemand(uint32_t durationMs);
bool startOnDemand();                 // default 18 s window
void stopPermanent();
bool resetPairing();
void loop();

bool isInitialized();
bool isConnected();
bool isAdvertising();
bool isOnDemandActive();
bool isLinkReady();                   // connected + encrypted, HID notifications usable
bool isAncsReady();
bool isAmsReady();
void setAncsEnabled(bool enabled);
void setAmsEnabled(bool enabled);
void setMediaBoost(bool enabled);
void setBatteryLevel(uint8_t percent);

// Find iPhone HID helpers. Only the connected HID link can send keys.
bool sendFindIphone();                // Volume Up + Play/Pause consumer keys
bool requestFindIphone();             // queue and send as soon as link is ready
bool hasPendingFindIphone();
bool sendMediaUsage(uint16_t usage);

// Notification ring buffer (newest first), safe for the main loop / HTTP handlers.
uint8_t notificationCount();
bool getNotification(uint8_t index, Notification &out);
uint8_t unreadCount();
void markAllRead();
uint32_t eventVersion();              // bumps on add/modify/remove/attr update
bool hasIncomingCall();
uint32_t incomingCallUid();
bool answerCall(bool accept);         // true = ANCS Positive, false = Negative
void dismissCall();

// Popup signalling: each newly added fresh notification bumps this.
uint32_t popupSerial();
bool takePopupUid(uint32_t &uid, uint8_t &category);
bool getNotificationByUid(uint32_t uid, Notification &out);

const char *categoryLabel(uint8_t category);

} // namespace IosCompanion
