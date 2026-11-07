// ZeroTrustUSB: developed with ChatGPT assistance.
#pragma once
#include <stdint.h>
// MIC2099 Table 2 and Current Limit 5 Click v101. See documentation for
// tolerances: this is a nominal model, not a bench-verified current limit.
namespace InspectionBudget {
constexpr uint16_t MILLIAMPS=500, WIPER=239;
constexpr float TARGET_OHMS=412.0f;
constexpr float bottom(uint16_t n) { return 5000.0f*n/256.0f; }
constexpr float resistance(uint16_t n) {
  return 5000.0f-bottom(n)+bottom(n)*75.0f/(bottom(n)+75.0f);
}
constexpr float error(uint16_t n) {
  return resistance(n)>TARGET_OHMS?resistance(n)-TARGET_OHMS:TARGET_OHMS-resistance(n);
}
constexpr bool permitsUsbConfiguration(uint8_t units2mA) { return uint16_t(units2mA)*2<=MILLIAMPS; }
static_assert(error(WIPER)<error(WIPER-1) && error(WIPER)<error(WIPER+1),"Closest nominal ladder code");
static_assert(resistance(WIPER)>405.8f && resistance(WIPER)<405.9f,"Nominal ladder calculation");
static_assert(permitsUsbConfiguration(150) && permitsUsbConfiguration(250) && !permitsUsbConfiguration(251),"300/500mA allowed; 502mA rejected");
}
