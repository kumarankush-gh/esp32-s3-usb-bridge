#include "status.h"

const char *wifiModeToString(WifiModeState mode) {
  switch (mode) {
    case WifiModeState::Boot: return "BOOT";
    case WifiModeState::ApConfig: return "AP_CONFIG";
    case WifiModeState::StaConnecting: return "STA_CONNECTING";
    case WifiModeState::StaReady: return "STA_READY";
    case WifiModeState::StaFallbackAp: return "STA_FALLBACK_AP";
    default: return "UNKNOWN";
  }
}