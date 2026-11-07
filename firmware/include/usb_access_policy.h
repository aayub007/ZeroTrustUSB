// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include "authorization_machine.h"
// Backward-compatible telemetry label only. All decisions are made by session.
enum class UsbCardFeedback { Waiting, Denied, Admin, Employee };
