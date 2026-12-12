#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <functional>
#include <utility>

#include "config.h"
#include "status.h"

// Web/API authentication.
//
// The control PIN is stored as a salted, iterated HMAC-SHA256 hash in NVS.
// Successful PIN verification issues a short-lived bearer token so the PIN is
// not sent on every request. Failed attempts are rate-limited per client IP.
class AuthManager {
public:
  enum class PinResult : uint8_t { Ok, Missing, Bad, LockedOut };

  void begin(StatusState &status);
  void loop(StatusState &status, uint32_t lastInputMs);

  // Verifies a PIN, applying the per-IP rate limit.
  PinResult verifyPin(const String &pin, const String &clientIp, uint32_t &retryAfterMs);

  // Verifies the PIN and mints a token on success.
  bool issueToken(const String &pin, const String &clientIp, String &token,
                  uint32_t &retryAfterMs, String &error);

  bool validateToken(const String &token, bool touch = true);

  bool changePin(const String &currentPin, const String &newPin, const String &clientIp,
                 uint32_t &retryAfterMs, String &error);

  // Drops every token and tells the firmware to release inputs via onLock().
  void lock(const char *reason);

  bool isLocked() const { return locked_; }
  bool pinIsDefault() const { return pinIsDefault_; }
  uint32_t autoLockMs() const { return autoLockMs_; }
  static uint32_t tokenTtlMs() { return kTokenTtlMs; }

  void setOnLock(std::function<void(const char *reason)> cb) { onLock_ = std::move(cb); }

  // Erases the stored PIN hash and restores the bootstrap PIN (factory reset).
  void factoryReset(StatusState &status);

private:
  static constexpr size_t kSaltLen = 16;
  static constexpr size_t kHashLen = 32;
  static constexpr size_t kMaxTokens = 4;
  static constexpr size_t kMaxAttempts = 6;
  static constexpr uint32_t kTokenTtlMs = 15UL * 60UL * 1000UL;
  static constexpr uint32_t kLockoutBaseMs = 30UL * 1000UL;
  static constexpr uint32_t kLockoutMaxMs = 5UL * 60UL * 1000UL;
  static constexpr uint8_t kLockoutAfter = 5;
  static constexpr size_t kMinPinLength = 4;
  static constexpr size_t kMaxPinLength = 32;

  struct Token {
    char value[33] = {0};
    uint32_t lastUsedMs = 0;
  };

  struct Attempt {
    String ip;
    uint8_t failures = 0;
    uint32_t blockedUntilMs = 0;
  };

  bool ensurePin(StatusState &status);
  bool loadPin();
  bool savePin(const String &pin, bool isDefault);
  bool storeSaltHash(const uint8_t *salt, const uint8_t *hash, uint32_t iterations,
                     bool isDefault);
  void derive(const String &pin, const uint8_t *salt, uint32_t iterations,
              uint8_t out[kHashLen]) const;
  bool verifyPinValue(const String &pin) const;

  Attempt *attemptSlot(const String &ip);
  bool isBlocked(const String &ip, uint32_t &retryAfterMs) const;
  void recordFailure(const String &ip);
  void clearFailures(const String &ip);

  void invalidateTokens();
  size_t countValidTokens();
  void updateStatus(StatusState &status) const;

  Preferences prefs_;
  uint8_t salt_[kSaltLen] = {0};
  uint8_t hash_[kHashLen] = {0};
  uint32_t iterations_ = 2000;
  bool pinIsDefault_ = true;
  bool locked_ = true;
  bool pinReady_ = false;
  uint32_t autoLockMs_ = Config::AUTO_LOCK_MS;
  uint32_t lastInputMs_ = 0;
  Token tokens_[kMaxTokens];
  Attempt attempts_[kMaxAttempts];
  std::function<void(const char *reason)> onLock_;
};
