// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
#include "usb_access_policy.h"
#include "authorization_machine.h"

// Descriptor identification and card authorization only; no PC USB bridge.
namespace UsbInspector {
extern bool ready, present, identified, approved, accessGranted;
extern bool controllerConnected;
extern uint8_t controllerRevision;
extern uint16_t vendorId, productId;
extern String identity, status, serial;
extern UsbCardFeedback feedback;
extern AuthorizationMachine session;
extern String manufacturer, product;
extern bool persistentIdentity;
String fingerprint();
String recordsJson();
bool approveCurrent(AccessRole role,const String &actor,uint32_t token);
bool rejectCurrent(uint32_t token,const char *reason);
bool removeApproval(const String &hash);
bool manageApproval(const String &operation,const String &hash,uint16_t vid,uint16_t pid,
                    const String &serialText,const String &maker,const String &productText,bool enabled);
bool registryReady();
void syncSession();
void begin();
void poll();
void card(bool admin, bool employee, bool conditionsAllow,const String &actor);
void revoke(const char *reason);
}
