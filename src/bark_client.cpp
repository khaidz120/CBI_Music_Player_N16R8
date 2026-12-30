#include "bark_client.h"

#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

namespace BarkClient {

String encodeSegment(const String &value) {
  static const char hex[] = "0123456789ABCDEF";
  String out;
  out.reserve(value.length() + value.length() / 2 + 8);
  for (size_t i = 0; i < value.length(); ++i) {
    uint8_t c = (uint8_t)value[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

String normalizeServer(const String &input) {
  String s = input;
  s.trim();
  // Reject control characters or embedded whitespace; a server URL is a single token.
  for (size_t i = 0; i < s.length(); ++i) {
    uint8_t c = (uint8_t)s[i];
    if (c <= 0x20 || c == 0x7F) return "";
  }
  if (!s.length()) return "";
  if (s.startsWith("http://")) {
    // allowed for local/self-hosted Bark-compatible endpoints
  } else if (s.startsWith("https://")) {
    // expected for api.day.app
  } else {
    s = "https://" + s;
  }
  while (s.endsWith("/")) s.remove(s.length() - 1);
  String lower = s;
  lower.toLowerCase();
  const char *prefix = lower.startsWith("https://") ? "https://" : "http://";
  size_t prefixLen = strlen(prefix);
  if (s.length() <= prefixLen) return "";
  if (s.indexOf('/', prefixLen) == 0) return "";
  if (s.length() > 180) return "";
  // Require a plausible host before any optional base path.
  int pathSlash = s.indexOf('/', prefixLen);
  String host = pathSlash >= 0 ? s.substring(prefixLen, pathSlash) : s.substring(prefixLen);
  if (!host.length() || host.startsWith(".") || host.indexOf('@') >= 0) return "";
  return s;
}

String buildCriticalUrl(const String &serverIn, const String &keyIn,
                        const String &title, const String &body) {
  String server = normalizeServer(serverIn);
  String key = keyIn;
  key.trim();
  if (!server.length() || !key.length()) return "";
  String url = server;
  url += '/';
  url += encodeSegment(key);
  url += '/';
  url += encodeSegment(title);
  url += '/';
  url += encodeSegment(body);
  url += "?level=critical&volume=10&call=1";
  return url;
}

bool sendCritical(const String &url, int &httpStatusOut, String &responseOut) {
  httpStatusOut = 0;
  responseOut = "";
  if (!WiFi.isConnected() || !url.length()) {
    responseOut = "Wi-Fi not connected";
    return false;
  }
  bool isHttps = url.startsWith("https://");
  if (!isHttps && !url.startsWith("http://")) {
    responseOut = "Invalid Bark URL";
    return false;
  }
  WiFiClient plainClient;
  WiFiClientSecure secureClient;
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  bool begun = false;
  if (isHttps) {
    secureClient.setInsecure();
    begun = http.begin(secureClient, url);
  } else {
    begun = http.begin(plainClient, url);
  }
  if (!begun) {
    responseOut = "HTTP begin failed";
    return false;
  }
  http.addHeader("User-Agent", "CBI-MusicPlayer/Bark");
  int code = http.GET();
  httpStatusOut = code;
  if (code > 0) {
    String payload = http.getString();
    if (payload.length() > 256) payload = payload.substring(0, 256);
    responseOut = payload;
  } else {
    responseOut = "Request failed";
  }
  http.end();
  return code >= 200 && code < 300;
}

} // namespace BarkClient
