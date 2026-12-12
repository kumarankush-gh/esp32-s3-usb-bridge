#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "config.h"
#include "status.h"
#include "wifi_portal.h"
#include "web_ui.h"
#include "hid_keyboard.h"
#include "hid_output.h"
#include "input_controller.h"

class WebApp {
public:
  void begin(StatusState &status, WifiPortal &wifiPortal, HidKeyboard &hid, InputController &input,
             HidOutput &output);
  void loop();

private:
  void handleRoot();
  void handleStatus();
  void handleWifiSave();
  void handleWsClaim();
  void handleWsRelease();
  void handleWsReleaseAll();
  void handleKey();
  void handleText();
  void handleMouseMove();
  void handleMouseButton();
  void handleCaptureState();
  void handleOutput();
  void handleReset();
  void handleNotFound();
  void sendJson(int code, const JsonDocument &doc);
  void sendError(int code, const char *error);
  bool readJsonBody(JsonDocument &doc);
  bool requirePin();

  WebServer server_{Config::HTTP_PORT};
  StatusState *status_ = nullptr;
  WifiPortal *wifiPortal_ = nullptr;
  HidKeyboard *hid_ = nullptr;
  InputController *input_ = nullptr;
  HidOutput *output_ = nullptr;
};
