#include "auth.h"

#include <esp_system.h>
#include <mbedtls/md.h>

#include <cstring>

namespace {
constexpr const char *kNamespace = "auth";
constexpr const char *kSaltKey = "salt";
constexpr const char *kHashKey = "hash";
constexpr const char *kIterKey = "iter";
constexpr const char *kDefaultKey = "isdef";

// Constant-time comparison for fixed-length secrets (avoids early exit).
bool constantTimeEquals(const char *a, const char *b, size_t len) {
  uint8_t diff = 0;
  for (size_t i = 0; i < len; ++i) {
    diff |= (uint8_t)(a[i] ^ b[i]);
  }
  return diff == 0;
}
}  // namespace

void AuthManager::begin(StatusState &status) {
  locked_ = true;
  lastInputMs_ = millis();
  ensurePin(status);
  updateStatus(status);
}

bool AuthManager::ensurePin(StatusState &status) {
  (void)status;
  if (loadPin()) return true;

  // First boot or erased NVS: install the bootstrap PIN.
  for (size_t i = 0; i < kSaltLen; ++i) salt_[i] = (uint8_t)(esp_random() & 0xFF);
  iterations_ = 2000;
  derive(Config::DEFAULT_PIN, salt_, iterations_, hash_);
  pinIsDefault_ = true;
  pinReady_ = true;
  storeSaltHash(salt_, hash_, iterations_, true);
  Serial.println("[auth] default PIN installed; change it from the web UI");
  return true;
}

bool AuthManager::loadPin() {
  if (!prefs_.begin(kNamespace, true)) return false;
  const size_t saltLen = prefs_.getBytesLength(kSaltKey);
  const size_t hashLen = prefs_.getBytesLength(kHashKey);
  bool ok = (saltLen == kSaltLen && hashLen == kHashLen);
  if (ok) {
    ok = prefs_.getBytes(kSaltKey, salt_, kSaltLen) == kSaltLen &&
         prefs_.getBytes(kHashKey, hash_, kHashLen) == kHashLen;
    iterations_ = prefs_.getUInt(kIterKey, 2000);
    if (iterations_ < 1000) iterations_ = 1000;
    pinIsDefault_ = prefs_.getBool(kDefaultKey, true);
  }
  prefs_.end();
  pinReady_ = ok;
  return ok;
}

bool AuthManager::storeSaltHash(const uint8_t *salt, const uint8_t *hash, uint32_t iterations,
                                bool isDefault) {
  if (!prefs_.begin(kNamespace, false)) return false;
  bool ok = prefs_.putBytes(kSaltKey, salt, kSaltLen) == kSaltLen &&
            prefs_.putBytes(kHashKey, hash, kHashLen) == kHashLen &&
            prefs_.putUInt(kIterKey, iterations) == sizeof(uint32_t) &&
            prefs_.putBool(kDefaultKey, isDefault) == 1;
  prefs_.end();
  return ok;
}

bool AuthManager::savePin(const String &pin, bool isDefault) {
  uint8_t salt[kSaltLen];
  for (size_t i = 0; i < kSaltLen; ++i) salt[i] = (uint8_t)(esp_random() & 0xFF);
  uint8_t hash[kHashLen];
  const uint32_t iterations = 2000;
  derive(pin, salt, iterations, hash);

  memcpy(salt_, salt, kSaltLen);
  memcpy(hash_, hash, kHashLen);
  iterations_ = iterations;
  pinIsDefault_ = isDefault;
  pinReady_ = true;
  return storeSaltHash(salt_, hash_, iterations_, isDefault);
}

static void hmacSha256(const mbedtls_md_info_t *md, const unsigned char *key, size_t keyLen,
                        const uint8_t *data, size_t dataLen, uint8_t out[32]) {
  // Minimal HMAC-SHA256 using hash-only mbedtls_md_* calls (compatible across
  // Arduino-ESP32 mbedTLS variants).
  uint8_t kpad[64];
  uint8_t khash[32];
  memset(kpad, 0, sizeof(kpad));

  if (keyLen > sizeof(kpad)) {
    mbedtls_md(md, key, keyLen, khash);
    memcpy(kpad, khash, sizeof(khash));
  } else {
    memcpy(kpad, key, keyLen);
  }

  uint8_t ipad[64];
  uint8_t opad[64];
  for (size_t i = 0; i < sizeof(kpad); ++i) {
    ipad[i] = (uint8_t)(kpad[i] ^ 0x36);
    opad[i] = (uint8_t)(kpad[i] ^ 0x5c);
  }

  uint8_t inner[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, md, 0);
  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, ipad, sizeof(ipad));
  mbedtls_md_update(&ctx, data, dataLen);
  mbedtls_md_finish(&ctx, inner);

  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, opad, sizeof(opad));
  mbedtls_md_update(&ctx, inner, sizeof(inner));
  mbedtls_md_finish(&ctx, out);
  mbedtls_md_free(&ctx);
}

void AuthManager::derive(const String &pin, const uint8_t *salt, uint32_t iterations,
                         uint8_t out[kHashLen]) const {
  const mbedtls_md_info_t *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (!md || iterations == 0) {
    memset(out, 0, kHashLen);
    return;
  }

  // PBKDF2-HMAC-SHA256, single 32-byte block (dkLen = HashLen).
  uint8_t block[kSaltLen + 4];
  memcpy(block, salt, kSaltLen);
  block[kSaltLen] = 0;
  block[kSaltLen + 1] = 0;
  block[kSaltLen + 2] = 0;
  block[kSaltLen + 3] = 1;

  uint8_t u[kHashLen];
  uint8_t t[kHashLen];
  const unsigned char *key = reinterpret_cast<const unsigned char *>(pin.c_str());
  const size_t keyLen = pin.length();

  hmacSha256(md, key, keyLen, block, sizeof(block), u);
  memcpy(t, u, kHashLen);
  for (uint32_t i = 1; i < iterations; ++i) {
    hmacSha256(md, key, keyLen, u, kHashLen, u);
    for (size_t j = 0; j < kHashLen; ++j) t[j] ^= u[j];
  }
  memcpy(out, t, kHashLen);
}

bool AuthManager::verifyPinValue(const String &pin) const {
  if (!pinReady_ || pin.length() == 0) return false;
  uint8_t candidate[kHashLen];
  derive(pin, salt_, iterations_, candidate);
  return constantTimeEquals(reinterpret_cast<const char *>(candidate),
                            reinterpret_cast<const char *>(hash_), kHashLen);
}

AuthManager::Attempt *AuthManager::attemptSlot(const String &ip) {
  for (auto &a : attempts_) {
    if (a.ip == ip) return &a;
  }
  for (auto &a : attempts_) {
    if (a.ip.length() == 0) {
      a.ip = ip;
      return &a;
    }
  }
  // Evict the entry whose lockout ends soonest (or a cleared entry).
  Attempt *oldest = &attempts_[0];
  for (auto &a : attempts_) {
    if ((int32_t)(a.blockedUntilMs - oldest->blockedUntilMs) < 0) oldest = &a;
  }
  *oldest = Attempt{};
  oldest->ip = ip;
  return oldest;
}

bool AuthManager::isBlocked(const String &ip, uint32_t &retryAfterMs) const {
  const uint32_t now = millis();
  for (const auto &a : attempts_) {
    if (a.ip != ip) continue;
    if ((int32_t)(now - a.blockedUntilMs) < 0) {
      retryAfterMs = a.blockedUntilMs - now;
      return true;
    }
    return false;
  }
  return false;
}

void AuthManager::recordFailure(const String &ip) {
  Attempt *a = attemptSlot(ip);
  if (a->failures < 255) a->failures++;
  if (a->failures < kLockoutAfter) return;

  uint8_t over = (uint8_t)(a->failures - kLockoutAfter);
  if (over > 4) over = 4;
  uint32_t wait = kLockoutBaseMs << over;
  if (wait > kLockoutMaxMs) wait = kLockoutMaxMs;
  a->blockedUntilMs = millis() + wait;
}

void AuthManager::clearFailures(const String &ip) {
  for (auto &a : attempts_) {
    if (a.ip == ip) {
      a.failures = 0;
      a.blockedUntilMs = 0;
      return;
    }
  }
}

AuthManager::PinResult AuthManager::verifyPin(const String &pin, const String &clientIp,
                                              uint32_t &retryAfterMs) {
  retryAfterMs = 0;
  if (pin.length() == 0) return PinResult::Missing;
  if (isBlocked(clientIp, retryAfterMs)) return PinResult::LockedOut;
  if (verifyPinValue(pin)) {
    clearFailures(clientIp);
    return PinResult::Ok;
  }
  recordFailure(clientIp);
  if (isBlocked(clientIp, retryAfterMs)) return PinResult::LockedOut;
  return PinResult::Bad;
}

bool AuthManager::issueToken(const String &pin, const String &clientIp, String &token,
                             uint32_t &retryAfterMs, String &error) {
  token = "";
  error = "";
  const PinResult result = verifyPin(pin, clientIp, retryAfterMs);
  if (result != PinResult::Ok) {
    if (result == PinResult::Missing) error = "pin_required";
    else if (result == PinResult::LockedOut) error = "too_many_attempts";
    else error = "bad_pin";
    return false;
  }

  size_t slot = 0;
  for (size_t i = 0; i < kMaxTokens; ++i) {
    if (tokens_[i].value[0] == 0) {
      slot = i;
      break;
    }
    if ((int32_t)(tokens_[i].lastUsedMs - tokens_[slot].lastUsedMs) < 0) slot = i;
  }

  char buf[33];
  for (size_t i = 0; i < 4; ++i) {
    snprintf(buf + i * 8, 9, "%08lx", (unsigned long)esp_random());
  }
  memcpy(tokens_[slot].value, buf, sizeof(buf));
  tokens_[slot].lastUsedMs = millis();

  locked_ = false;
  lastInputMs_ = millis();
  token = String(buf);
  return true;
}

bool AuthManager::validateToken(const String &token, bool touch) {
  if (token.length() != 32) return false;
  const uint32_t now = millis();
  for (auto &t : tokens_) {
    if (t.value[0] == 0) continue;
    if (!constantTimeEquals(t.value, token.c_str(), 32)) continue;
    if ((int32_t)(now - (t.lastUsedMs + kTokenTtlMs)) >= 0) {
      memset(t.value, 0, sizeof(t.value));
      t.lastUsedMs = 0;
      return false;
    }
    if (touch) t.lastUsedMs = now;
    return true;
  }
  return false;
}

size_t AuthManager::countValidTokens() {
  const uint32_t now = millis();
  size_t valid = 0;
  for (auto &t : tokens_) {
    if (t.value[0] == 0) continue;
    if ((int32_t)(now - (t.lastUsedMs + kTokenTtlMs)) >= 0) {
      memset(t.value, 0, sizeof(t.value));
      t.lastUsedMs = 0;
      continue;
    }
    ++valid;
  }
  return valid;
}

void AuthManager::invalidateTokens() {
  for (auto &t : tokens_) {
    memset(t.value, 0, sizeof(t.value));
    t.lastUsedMs = 0;
  }
}

void AuthManager::lock(const char *reason) {
  invalidateTokens();
  locked_ = true;
  if (onLock_) onLock_(reason ? reason : "locked");
  Serial.printf("[auth] locked (%s)\n", reason ? reason : "locked");
}

void AuthManager::loop(StatusState &status, uint32_t lastInputMs) {
  if (lastInputMs_ == 0) {
    lastInputMs_ = millis();
  } else if ((int32_t)(lastInputMs - lastInputMs_) > 0) {
    lastInputMs_ = lastInputMs;
  }

  const size_t valid = countValidTokens();
  if (!locked_ && valid == 0) {
    // Every token expired: run the normal lock path so inputs are released and
    // listeners are notified, rather than only flipping the flag.
    lock("token_expired");
  }

  if (!locked_ && autoLockMs_ > 0 &&
      (int32_t)(millis() - lastInputMs_) >= (int32_t)autoLockMs_) {
    lock("auto_lock");
  }
  updateStatus(status);
}

bool AuthManager::changePin(const String &currentPin, const String &newPin,
                            const String &clientIp, uint32_t &retryAfterMs, String &error) {
  error = "";
  retryAfterMs = 0;
  if (newPin.length() < kMinPinLength || newPin.length() > kMaxPinLength) {
    error = "pin_length";
    return false;
  }
  if (newPin == currentPin) {
    error = "pin_unchanged";
    return false;
  }

  const PinResult result = verifyPin(currentPin, clientIp, retryAfterMs);
  if (result != PinResult::Ok) {
    if (result == PinResult::Missing) error = "pin_required";
    else if (result == PinResult::LockedOut) error = "too_many_attempts";
    else error = "bad_current_pin";
    return false;
  }

  if (!savePin(newPin, false)) {
    error = "nvs_save_failed";
    return false;
  }
  lock("pin_changed");
  return true;
}

void AuthManager::factoryReset(StatusState &status) {
  prefs_.begin(kNamespace, false);
  prefs_.clear();
  prefs_.end();
  memset(salt_, 0, sizeof(salt_));
  memset(hash_, 0, sizeof(hash_));
  pinReady_ = false;
  pinIsDefault_ = true;
  locked_ = true;
  invalidateTokens();
  ensurePin(status);
  updateStatus(status);
}

void AuthManager::updateStatus(StatusState &status) const {
  status.authLocked = locked_;
  status.authPinIsDefault = pinIsDefault_;
  status.authAutoLockMs = autoLockMs_;
}
