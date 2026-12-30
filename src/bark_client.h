#pragma once
#include <Arduino.h>

// Bark (https://github.com/Finb/Bark) Critical Alert helper.
// buildCriticalUrl() is safe to call from loop(); sendCritical() performs
// blocking network I/O and must only be called from networkWorkerTask.
namespace BarkClient {

constexpr char defaultServer[] = "https://api.day.app";

// Trims whitespace, adds https:// when no scheme is present, removes trailing
// slashes and rejects empty/invalid hosts or control characters. Returns an
// empty String when the input cannot be used.
String normalizeServer(const String &input);

// Percent-encodes every byte except RFC 3986 unreserved characters (spaces
// become %20, never '+') so Vietnamese titles/bodies work in URL path segments.
String encodeSegment(const String &value);

// Builds: <server>/<key>/<title>/<body>?level=critical&volume=10&call=1
// The key is encoded as a single path segment. Returns "" when server/key are
// empty. Never log or return this URL through /api/state.
String buildCriticalUrl(const String &server, const String &key,
                        const String &title, const String &body);

// Blocking HTTPS GET. Returns true for HTTP 2xx. Never includes the request URL
// (which contains the Bark key) in responseOut.
bool sendCritical(const String &url, int &httpStatusOut, String &responseOut);

} // namespace BarkClient
