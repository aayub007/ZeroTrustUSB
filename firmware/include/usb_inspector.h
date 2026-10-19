// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
#include "usb_access_policy.h"

// Descriptor identification and card authorization only; no PC USB bridge.
namespace UsbInspector {
extern bool ready, present, identified, approved, accessGranted;
extern bool controllerConnected;
extern uint8_t controllerRevision;
extern uint16_t vendorId, productId;
extern String identity, status, serial;
extern UsbCardFeedback feedback;
void begin();
void poll();
void card(bool admin, bool employee, bool conditionsAllow);
void revoke(const char *reason);
}
