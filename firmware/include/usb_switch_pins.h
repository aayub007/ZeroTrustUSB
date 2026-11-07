// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
// Confirmed TS3USB30 wiring. Keep a single definition for firmware and tests.
namespace UsbSwitchPins {
constexpr int OE=14; // HIGH disables both USB data paths.
constexpr int S=15;  // LOW selects PORT1; HIGH selects PORT2 only on manual TEST_PORT2.
static_assert(OE!=S,"TS3USB30 OE and S must use distinct GPIOs");
}
