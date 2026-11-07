// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#pragma once
#include <Arduino.h>
#include <SPI.h>

// Register values match the installed TinyUSB MAX3421E driver. This diagnostic
// never starts that host stack, enumerates devices or controls USB VBUS.
namespace Max3421Diagnostic {
constexpr int CS=10,IRQ=9,RST=4,TFT_CS=6,RFID_CS=8;
constexpr uint8_t USBIRQ=0x68,USBCTL=0x78,CPUCTL=0x80,PINCTL=0x88,REVISION=0x90;
constexpr uint8_t CHIPRES=0x20,OSCOK=0x01,FULL_DUPLEX_LEVEL_IRQ=0x18;
static uint8_t stage=0,revision=0;
static bool communicationVerified=false;
static String status="MAX3421E startup diagnostic pending";
static uint32_t stageAt=0,lastPoll=0;
inline uint8_t transferRegister(uint8_t address,uint8_t value,bool write) {
  digitalWrite(TFT_CS,HIGH);digitalWrite(RFID_CS,HIGH);
  SPI.beginTransaction(SPISettings(4000000,MSBFIRST,SPI_MODE0));
  digitalWrite(CS,LOW);
  SPI.transfer(address | (write?0x02:0x00));
  const uint8_t result=SPI.transfer(value);
  digitalWrite(CS,HIGH);SPI.endTransaction();
  return result;
}
inline uint8_t read(uint8_t address) { return transferRegister(address,0,false); }
inline void write(uint8_t address,uint8_t value) { transferRegister(address,value,true); }
inline void begin() {
  // Caller has already initialized shared SPI. Never call SPI.begin() here.
  digitalWrite(CS,HIGH);pinMode(CS,OUTPUT);
  pinMode(IRQ,INPUT_PULLUP);
  digitalWrite(RST,LOW);pinMode(RST,OUTPUT);
  stage=0;stageAt=millis();communicationVerified=false;status="MAX3421E reset/startup in progress";
  Serial.println("[MAX3421E] Communication-only diagnostic: CS10 IRQ9 RST4; shared SCK12/MOSI11/MISO13.");
  Serial.println("[MAX3421E] Host enumeration disabled; no VBUS enable commanded. Keep USB port empty; VBUS is unverified.");
}
inline void fail(const char *reason) {
  stage=4;communicationVerified=false;status=reason;
  Serial.printf("[MAX3421E] %s | revision=0x%02X PINCTL=0x%02X USBCTL=0x%02X USBIRQ=0x%02X | IRQ9=%d\n",
    reason,read(REVISION),read(PINCTL),read(USBCTL),read(USBIRQ),digitalRead(IRQ));
}
inline void poll() {
  if(stage>=4) return;
  const uint32_t now=millis();
  if(stage==0) {
    // Preserve the existing driver's delayed hardware reset and settling time.
    if(uint32_t(now-stageAt)<2000) return;
    digitalWrite(RST,HIGH);stageAt=now;stage=1;return;
  }
  if(stage==1) {
    if(uint32_t(now-stageAt)<20) return;
    // Reset defaults to half-duplex; enable the MISO pin before readback.
    write(PINCTL,FULL_DUPLEX_LEVEL_IRQ);
    revision=read(REVISION);
    Serial.printf("[MAX3421E] revision=0x%02X | SPI 4000000 Hz, mode 0\n",revision);
    if((revision!=0x01 && revision!=0x12 && revision!=0x13) || read(PINCTL)!=FULL_DUPLEX_LEVEL_IRQ) {
      fail("SPI revision/configuration not verified; oscillator status UNKNOWN");return;
    }
    write(CPUCTL,0); // No controller IRQ output or host task is enabled.
    write(USBCTL,CHIPRES);
    if(read(USBCTL)!=CHIPRES) { fail("CHIPRES assertion readback failed; oscillator status UNKNOWN");return; }
    stageAt=now;stage=2;return;
  }
  if(stage==2) {
    if(uint32_t(now-stageAt)<2) return;
    write(USBCTL,0);
    if(read(USBCTL)!=0) { fail("CHIPRES release readback failed; oscillator status UNKNOWN");return; }
    stageAt=millis();lastPoll=stageAt-10;stage=3;
    Serial.println("[MAX3421E] Waiting for OSCOK; nonblocking 1000 ms timeout.");return;
  }
  if(uint32_t(now-lastPoll)<10) return;
  lastPoll=now;
  const uint8_t irq=read(USBIRQ);
  if(irq & OSCOK) {
    // Recheck communication: a floating 0xFF response must not claim OSCOK.
    if(read(REVISION)!=revision || read(PINCTL)!=FULL_DUPLEX_LEVEL_IRQ || read(USBCTL)!=0) {
      fail("SPI readback lost; oscillator status UNKNOWN");return;
    }
    stage=4;communicationVerified=true;status="MAX3421E SPI revision and oscillator OSCOK verified";
    Serial.printf("[MAX3421E] SPI communication verified | revision=0x%02X | oscillator OSCOK=YES | USBIRQ=0x%02X | IRQ9=%d\n",
      revision,irq,digitalRead(IRQ));
    Serial.println("[MAX3421E] Controller communication only; USB enumeration and VBUS NOT verified. USB data and load remain disabled.");
  } else if(uint32_t(now-stageAt)>=1000) fail("Oscillator OSCOK=NO: timeout after 1000 ms");
}
}
