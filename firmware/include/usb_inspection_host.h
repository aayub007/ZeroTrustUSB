// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
namespace InspectionHost {
extern bool ready,present;
extern uint16_t vid,pid;
extern String failure,manufacturer,product,serial,descriptorSummary;
extern String busSummary;
void snapshot();
String timeoutReason();
bool begin();
void poll();
void stop();
}
