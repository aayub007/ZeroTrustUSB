// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once

enum class UsbCardDecision { NoDevice, Blocked, Wait, Denied, AdminSession, Enroll, Grant };
enum class UsbCardFeedback { Waiting, Denied, Admin, Employee };
enum class UsbLedColour { Red, Yellow, Blue, Green };
constexpr UsbLedColour usbLedColour(bool present, bool allowed, UsbCardFeedback feedback, bool scanning) {
  return !present || !allowed || feedback==UsbCardFeedback::Denied ? UsbLedColour::Red :
    scanning ? UsbLedColour::Yellow : feedback==UsbCardFeedback::Admin ? UsbLedColour::Blue :
    feedback==UsbCardFeedback::Employee ? UsbLedColour::Green : UsbLedColour::Yellow;
}
// Pure policy, exercised by test/usb-policy.cpp with the firmware compiler.
constexpr UsbCardDecision usbCardDecision(bool present, bool identified, bool allowed,
                                        bool admin, bool employee, bool approved, bool serial) {
  return !present ? UsbCardDecision::NoDevice : !allowed ? UsbCardDecision::Blocked :
    !identified ? UsbCardDecision::Wait : (!admin && !employee) ? UsbCardDecision::Denied :
    approved ? UsbCardDecision::Grant : !admin ? UsbCardDecision::Denied :
    serial ? UsbCardDecision::Enroll : UsbCardDecision::AdminSession;
}
