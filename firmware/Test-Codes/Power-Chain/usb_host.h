// ZeroTrustUSB: developed with ChatGPT assistance.
// Integration copy of the working MAX3421E test; its individual source is untouched.
#pragma once
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Adafruit_TinyUSB.h>
#include "host/hcd.h"
#include "class/msc/msc_host.h"

namespace PowerUsb {
struct LogLine { char text[220]; };
static QueueHandle_t logQueue = nullptr, eventQueue = nullptr;
static TaskHandle_t workerHandle = nullptr;
static portMUX_TYPE stateLock = portMUX_INITIALIZER_UNLOCKED;
static bool statusRequested = false;
static uint32_t droppedLogs = 0, droppedEvents = 0, droppedRoutine = 0;
void recordDrop(bool important) {
  portENTER_CRITICAL(&stateLock);
  ++droppedLogs;
  if(important) ++droppedEvents; else ++droppedRoutine;
  portEXIT_CRITICAL(&stateLock);
}
static char hostSummary[40] = "USB not started";
static char stringSummary[40] = "USB strings: not retrieved";
void summary(const char *format, ...) {
  char line[40]; va_list args; va_start(args,format);
  vsnprintf(line,sizeof(line),format,args); va_end(args);
  portENTER_CRITICAL(&stateLock);
  memcpy(hostSummary,line,sizeof(hostSummary));
  portEXIT_CRITICAL(&stateLock);
}
// The USB worker never waits for Serial; whole bounded lines are drained by main.
// Long lines are split, not written from a driver/IRQ callback to the display.
class QueuedLog : public Print {
  LogLine line = {}; size_t used = 0;
 public:
  using Print::write;
  bool important = false;
  size_t write(uint8_t c) override {
    if(c=='\r') return 1;
    if(c=='\n' || used==sizeof(line.text)-1) {
      line.text[used]='\0';
      QueueHandle_t destination=important ? eventQueue : logQueue;
      if(!destination || xQueueSend(destination,&line,0)!=pdTRUE) recordDrop(important);
      used=0;
      if(c=='\n') return 1;
    }
    line.text[used++]=char(c); return 1;
  }
} log;
class ImportantLog {
  bool previous;
 public:
  ImportantLog():previous(log.important) { log.important=true; }
  ~ImportantLog() { log.important=previous; }
};
namespace {
constexpr uint8_t CS = 12, IRQ = 13, RESET = 14, PORT = 1;
constexpr uint32_t SPI_HZ = 4000000;
bool hostReady = false, irqEnabled = false;
uint8_t revision = 0, initStage = 0;
volatile uint32_t attaches = 0, removals = 0;
uint32_t printedAttaches = 0, printedRemovals = 0, statusAt = 0, servicedAt = 0;
uint32_t hostTaskCalls = 0, irqServices = 0, traceLines = 0, suppressedTraces = 0;
uint32_t lastErrorTraceAt = 0;
bool errorTraceSeen = false;
const char *lastErrorPhase = nullptr;
uint8_t lastErrorAddress = 0;
uint32_t lastErrorAt = 0, lastErrorA = 0, lastErrorB = 0, lastErrorC = 0, suppressedErrors = 0;
struct Device {
  bool mounted = false;
  bool observed = false, mscExpected = false, stackConfigured = false;
  bool warned = false, enumerationFailed = false;
  uint8_t setConfigResult = 0xFF;
  uint32_t seenAt = 0;
  const char *lastPhase = "no progress recorded";
  uint32_t lastA = 0, lastB = 0, lastC = 0;
  uint32_t generation = 0;
  tusb_desc_device_t descriptor = {};
  uint16_t strings[64] = {};
  uint16_t language = 0;
  char manufacturer[40] = "not retrieved", product[40] = "not retrieved";
  uint8_t stringStage = 0;
};
Device devices[CFG_TUH_DEVICE_MAX + 1];


uint8_t readReg(uint8_t reg) {
  power_chain_spi_lock();
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW);
  SPI.transfer(reg);
  const uint8_t value = SPI.transfer(0);
  digitalWrite(CS, HIGH);
  SPI.endTransaction(); power_chain_spi_unlock();
  return value;
}

void status() {
  unsigned configured = 0, completed = 0, mscReady = 0;
  for (uint8_t i = 1; i <= CFG_TUH_DEVICE_MAX; ++i) {
    configured += hostReady && tuh_mounted(i);
    completed += hostReady && devices[i].mounted;
    mscReady += hostReady && tuh_msc_mounted(i);
  }
  log.printf("[status @%lu ms] alive | revision=0x%02X | host=%s | stack USB-configured=%u | all-class callbacks=%u | MSC ready=%u | attach=%lu remove=%lu | IRQ13=%d\n",
                (unsigned long)millis(), revision, hostReady ? "STARTED" : "FAILED/UNAVAILABLE", configured, completed, mscReady,
                (unsigned long)attaches, (unsigned long)removals, digitalRead(IRQ));
  log.printf("[service] host task calls=%lu | IRQ services=%lu | trace lines suppressed=%lu\n",
                (unsigned long)hostTaskCalls, (unsigned long)irqServices, (unsigned long)suppressedTraces);
  for (uint8_t i = 1; i <= CFG_TUH_DEVICE_MAX; ++i) {
    const auto &dev = devices[i];
    if (!dev.observed) continue;
    log.printf("[address %u] connected=%u USB-configured=%u all-class-ready=%u MSC-expected=%u MSC-ready=%u enum-failure-reported=%u SET_CONFIG-result=0x%02X (FF=not observed) | age=%lu ms\n",
                  i, hostReady && tuh_connected(i), hostReady && tuh_mounted(i), hostReady && dev.mounted,
                  dev.mscExpected, hostReady && tuh_msc_mounted(i), dev.enumerationFailed, dev.setConfigResult, (unsigned long)(millis() - dev.seenAt));
    log.printf("[USB descriptor address=%u] VID=%04X PID=%04X | manufacturer=%s | product=%s\n", i, dev.descriptor.idVendor, dev.descriptor.idProduct, dev.manufacturer, dev.product);
    log.printf("[last progress address=%u] %s | a=0x%lX b=0x%lX c=0x%lX\n", i, dev.lastPhase,
                  (unsigned long)dev.lastA, (unsigned long)dev.lastB, (unsigned long)dev.lastC);
  }
  if(lastErrorPhase) log.printf("[last USB error @%lu addr=%u] %s a=0x%lX b=0x%lX c=0x%lX | repeated errors suppressed=%lu\n",
    (unsigned long)lastErrorAt,lastErrorAddress,lastErrorPhase,(unsigned long)lastErrorA,(unsigned long)lastErrorB,(unsigned long)lastErrorC,(unsigned long)suppressedErrors);
  if (hostReady) log.printf("[bus] HIRQ=0x%02X MODE=0x%02X HRSL=0x%02X | no configured device can mean empty socket OR incomplete enumeration\n",
                              readReg(0xC8), readReg(0xD8), readReg(0xF8));
  log.println("[meaning] USB-configured is the stack flag; inspect SET_CONFIG result (0=success) separately. All-class-ready waits for class setup. Neither means a filesystem is mounted.");
  log.println("[power] FeatherWing USB-A is external 5V BEFORE TPS; limiter OFF does NOT cut USB power; INA219 measures resistor + switch board, NOT direct USB drive.");
  log.printf("[USB logs] dropped total=%lu events=%lu routine=%lu | trace suppressed=%lu (not queued); no authorization success claimed\n",
    (unsigned long)droppedLogs,(unsigned long)droppedEvents,(unsigned long)droppedRoutine,(unsigned long)suppressedTraces);
}

void observeStack() {
  for (uint8_t address = 1; address <= CFG_TUH_DEVICE_MAX; ++address) {
    Device &dev = devices[address];
    if (!dev.observed) continue;
    const bool configured = tuh_mounted(address);
    if (configured != dev.stackConfigured) {
      dev.stackConfigured = configured;
      log.printf("[USB address=%u] TinyUSB USB-configured flag -> %u | all-class callback=%u | MSC-ready=%u\n",
                    address, configured, dev.mounted, tuh_msc_mounted(address));
    }
    if (!dev.mounted && !dev.warned && uint32_t(millis() - dev.seenAt) >= 10000) {
      ImportantLog priority;
      dev.warned = true;
      summary("USB class setup pending >10s");
      log.printf("[enumeration diagnostic address=%u] Class setup NOT complete after 10 seconds; not declaring hardware failure or forcing success. USB-configured=%u MSC-ready=%u\n",
                    address, configured, tuh_msc_mounted(address));
      // Full diagnostics are available on usb_status; do not burst a full dump here.
    }
  }
}

// UTF-16 descriptors are bounded by received length and buffer size. Print safe
// ASCII verbatim and escape other UTF-16 code units, avoiding terminal controls.
void printString(const Device &dev, uint32_t actualLength) {
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(dev.strings);
  size_t length = bytes[0];
  if (length > actualLength) length = actualLength;
  if (length > sizeof(dev.strings)) length = sizeof(dev.strings);
  for (size_t i = 2; i + 1 < length; i += 2) {
    const uint16_t ch = uint16_t(bytes[i]) | (uint16_t(bytes[i + 1]) << 8);
    if (ch >= 32 && ch <= 126) log.write(uint8_t(ch));
    else log.printf("\\u%04X", ch);
  }
  if (bytes[0] > length) log.print(" [truncated]");
  log.println();
}

void requestNextString(uint8_t address);
void stringDone(tuh_xfer_t *xfer) {
  ImportantLog priority;
  const uint8_t address = xfer->daddr;
  if (!address || address > CFG_TUH_DEVICE_MAX) return;
  Device &dev = devices[address];
  if (!dev.mounted || xfer->user_data != dev.generation) return;
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(dev.strings);
  const bool valid = xfer->result == XFER_RESULT_SUCCESS && xfer->actual_len >= 2 &&
                     bytes[1] == TUSB_DESC_STRING && bytes[0] >= 2 && !(bytes[0] & 1);
  if (dev.stringStage == 0) {
    if (!valid || xfer->actual_len < 4 || bytes[0] < 4) {
      log.printf("[strings address=%u] Language descriptor unavailable; manufacturer/product not retrieved\n", address);
      return;
    }
    dev.language = uint16_t(bytes[2]) | (uint16_t(bytes[3]) << 8);
  } else {
    log.printf("[strings address=%u] %s: ", address, dev.stringStage == 1 ? "manufacturer" : "product");
    if (valid) {
      printString(dev, xfer->actual_len);
      const size_t length = min(size_t(bytes[0]), min(size_t(xfer->actual_len), sizeof(dev.strings)));
      char text[40] = {}; size_t used = 0;
      for (size_t i=2; i+1<length && used<sizeof(text)-1; i+=2) {
        const uint16_t ch = uint16_t(bytes[i]) | (uint16_t(bytes[i+1])<<8);
        text[used++] = ch>=32 && ch<=126 ? char(ch) : '?';
      }
      snprintf(dev.stringStage==1 ? dev.manufacturer : dev.product,40,"%s",text);
      portENTER_CRITICAL(&stateLock);
      snprintf(stringSummary, sizeof(stringSummary), "%s: %.29s", dev.stringStage==1 ? "Mfr" : "Product", text);
      portEXIT_CRITICAL(&stateLock);
    }
    else log.println("NOT RETRIEVED (transfer/descriptor error)");
  }
  ++dev.stringStage;
  requestNextString(address);
}

void requestNextString(uint8_t address) {
  Device &dev = devices[address];
  while (dev.stringStage <= 2) {
    const uint8_t index = dev.stringStage == 0 ? 0 : dev.stringStage == 1 ? dev.descriptor.iManufacturer : dev.descriptor.iProduct;
    if (dev.stringStage && !index) {
      log.printf("[strings address=%u] %s: not provided by device\n", address, dev.stringStage == 1 ? "manufacturer" : "product");
      ++dev.stringStage;
      continue;
    }
    memset(dev.strings, 0, sizeof(dev.strings));
    if (!tuh_descriptor_get_string(address, index, dev.stringStage ? dev.language : 0,
                                   dev.strings, sizeof(dev.strings), stringDone, dev.generation))
      log.printf("[strings address=%u] Request not queued; remaining strings NOT RETRIEVED\n", address);
    return;
  }
}

void initializeHost() {
  ImportantLog priority;
  // RES is active LOW, datasheet permits a 200 ns pulse. Use 10 ms LOW,
  // then 20 ms settling; HCD separately waits for OSCOK with bounded timeout.
  digitalWrite(CS, HIGH); pinMode(CS, OUTPUT);
  digitalWrite(RESET, LOW); pinMode(RESET, OUTPUT);
  pinMode(IRQ, INPUT_PULLUP);
  // Shared SPI was initialized once before this worker starts.
  log.println("[reset] GPIO14 LOW for 10 ms, then HIGH; 20 ms settling");
  delay(10);
  digitalWrite(RESET, HIGH);
  delay(20);
  // Enable FDUPSPI and level interrupt before reading the MISO revision.
  power_chain_spi_lock();
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW); SPI.transfer(0x88 | 2); SPI.transfer(0x18);
  digitalWrite(CS, HIGH); SPI.endTransaction(); power_chain_spi_unlock();
  revision = readReg(0x90);
  log.printf("[controller] Raw REVISION=0x%02X | ", revision);
  if (revision == 0 || revision == 0xFF) {
    log.println("SPI communication/power problem; host NOT initialized. Check wiring/power/reset.");
    return;
  }
  log.println("SPI responds; response alone does not prove controller health or enumeration");
  tuh_configure_param_t config = {};
  config.max3421.max_nak = 1;
  config.max3421.pinctl = 0x08; // Level active-low IRQ, serviced in main loop.
  const bool configured = tuh_configure(PORT, TUH_CFGID_MAX3421, &config);
  log.printf("[host] MAX configuration %s | SPI=%lu Hz\n", configured ? "ACCEPTED" : "FAILED", (unsigned long)SPI_HZ);
  const tusb_rhport_init_t init = {.role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_FULL};
  hostReady = configured && tusb_init(PORT, &init);
  log.printf("[host] Initialization %s | stage=%u | USB enumeration is a SEPARATE test\n", hostReady ? "SUCCESS" : "FAILED", initStage);
  if (!hostReady) log.println("[host] Diagnose SPI/IRQ/reset/3V3/oscillator; correct wiring then reset ESP32. Do not interpret as USB success.");
}

}

extern "C" {
void ztusb_enum_trace(const char *phase, uint8_t address, uint32_t a, uint32_t b, uint32_t c) {
  if (address && address <= CFG_TUH_DEVICE_MAX) {
    Device &dev = devices[address];
    dev.lastPhase = phase;
    dev.lastA = a; dev.lastB = b; dev.lastC = c;
    if (!strcmp(phase, "ENUM finished: success")) {
      dev.enumerationFailed = !a;
      if(!a) summary("USB enumeration FAILED addr %u",address);
    }
    if (!strcmp(phase, "SET_CONFIGURATION completion result")) dev.setConfigResult = uint8_t(a);
  }
  // Preserve progress bookkeeping above, but do not enqueue every control/bulk
  // stage. Repeated errors are rate limited; counts/latest details stay visible.
  const bool finished = !strcmp(phase,"ENUM finished: success");
  const bool error = strstr(phase,"ERROR") ||
      (!strncmp(phase,"ENUM_",5) && a!=0) ||
      (!strcmp(phase,"SET_CONFIGURATION completion result") && a!=0) ||
      (!strcmp(phase,"MSC bulk completed: stage/endpoint/result") && c!=0) ||
      (!strcmp(phase,"MSC CSW: opcode/status/residue") && b!=0) ||
      (finished && !a);
  if(error) {
    lastErrorPhase=phase; lastErrorAddress=address; lastErrorAt=millis();
    lastErrorA=a; lastErrorB=b; lastErrorC=c;
  }
  if(finished && a) {
    ImportantLog priority;
    ++traceLines; log.printf("[USB enum] complete address=%u success=%lu\n",address,(unsigned long)a);
  } else if(error && (!errorTraceSeen || uint32_t(millis()-lastErrorTraceAt)>=1000)) {
    ImportantLog priority;
    errorTraceSeen=true; lastErrorTraceAt=millis(); ++traceLines;
    log.printf("[USB enum error @%lu addr=%u] %s a=0x%lX b=0x%lX c=0x%lX\n",
      (unsigned long)millis(),address,phase,(unsigned long)a,(unsigned long)b,(unsigned long)c);
  } else { ++suppressedTraces; if(error) ++suppressedErrors; }

}
void ztusb_max3421_init_stage(uint8_t stage, uint8_t value) {
  if (stage <= 6) initStage = stage;
  switch (stage) {
    case 1: log.println("[host init] Entered MAX3421 HCD"); break;
    case 2: log.printf("[host init] Driver revision=0x%02X\n", value); break;
    case 3: log.println("[oscillator] Waiting for OSCOK (100 ms deadline)"); break;
    case 4: summary("USB oscillator ERROR"); log.printf("[oscillator] FAILED: OSCOK timeout | USBIRQ=0x%02X\n", value); break;
    case 5: log.println("[oscillator] OSCOK observed; controller host driver started"); break;
    case 6: log.println("[host init] CHIPRES held for 2 timer ticks before restart"); break;
    case 7: log.printf("[host init] USBCTL reset asserted readback=0x%02X\n", value); break;
    case 8: log.printf("[host init] USBCTL reset released readback=0x%02X\n", value); break;
    case 9: log.printf("[host init] Timeout PINCTL=0x%02X\n", value); break;
    case 10: log.printf("[host init] Timeout REVISION=0x%02X\n", value); break;
    case 11: log.printf("[host init] Timeout USBCTL=0x%02X\n", value); break;
  }
}
void tuh_max3421_spi_cs_api(uint8_t, bool active) {
  if (active) {
    power_chain_spi_lock();
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
    digitalWrite(CS, LOW);
  } else { digitalWrite(CS, HIGH); SPI.endTransaction(); power_chain_spi_unlock(); }
}
bool tuh_max3421_spi_xfer_api(uint8_t, const uint8_t *tx, uint8_t *rx, size_t count) {
  SPI.transferBytes(tx, rx, count);
  return true; // SPI API has no electrical ACK; separate revision/USB checks matter.
}
void tuh_max3421_int_api(uint8_t, bool enabled) { irqEnabled = enabled; }
void tuh_event_hook_cb(uint8_t port, uint32_t eventid, bool) {
  if (port != PORT) return;
  if (eventid == HCD_EVENT_DEVICE_ATTACH) ++attaches;
  else if (eventid == HCD_EVENT_DEVICE_REMOVE) ++removals;
}
void tuh_enum_descriptor_device_cb(uint8_t address, const tusb_desc_device_t *desc) {
  if (address && address <= CFG_TUH_DEVICE_MAX) {
    Device &dev = devices[address];
    dev.observed = true;
    dev.warned = dev.enumerationFailed = dev.mscExpected = false;
    dev.setConfigResult = 0xFF;
    snprintf(dev.manufacturer,40,"not retrieved"); snprintf(dev.product,40,"not retrieved");
    dev.seenAt = millis();
    dev.descriptor = *desc;
    summary("USB enumerating %04X:%04X", desc->idVendor, desc->idProduct);
  }
  log.printf("[enumerating] Address=%u VID=%04X PID=%04X device class=0x%02X subclass=0x%02X protocol=0x%02X (not yet configured)\n",
                address, desc->idVendor, desc->idProduct, desc->bDeviceClass, desc->bDeviceSubClass, desc->bDeviceProtocol);
}
bool tuh_enum_descriptor_configuration_cb(uint8_t address, uint8_t, const tusb_desc_configuration_t *config) {
  log.printf("[configuration] Address=%u interfaces=%u descriptor bytes=%u\n", address, config->bNumInterfaces, config->wTotalLength);
  const uint8_t *data = reinterpret_cast<const uint8_t *>(config);
  const size_t total = config->wTotalLength < CFG_TUH_ENUMERATION_BUFSIZE ? config->wTotalLength : CFG_TUH_ENUMERATION_BUFSIZE;
  for (size_t offset = 0; offset + 2 <= total;) {
    const uint8_t length = data[offset];
    if (length < 2 || offset + length > total) break;
    if (data[offset + 1] == TUSB_DESC_INTERFACE && length >= 9) {
      log.printf("[interface] Address=%u number=%u alternate=%u class=0x%02X subclass=0x%02X protocol=0x%02X\n",
                    address, data[offset + 2], data[offset + 3], data[offset + 5], data[offset + 6], data[offset + 7]);
      if (address && address <= CFG_TUH_DEVICE_MAX && data[offset + 5] == 0x08) {
        devices[address].mscExpected = true;
        log.printf("[MSC match] SCSI/BOT=%s | CFG_TUH_MSC=%u | configuration callback ACCEPTS device; no access policy\n",
                      data[offset + 6] == 0x06 && data[offset + 7] == 0x50 ? "YES (08/06/50)" : "NO", CFG_TUH_MSC);
      }
    } else if (data[offset + 1] == TUSB_DESC_ENDPOINT && length >= 7) {
      log.printf("[endpoint] Address=%u ep=0x%02X attributes=0x%02X maxPacket=%u interval=%u\n",
                    address, data[offset + 2], data[offset + 3], unsigned(data[offset + 4] | (uint16_t(data[offset + 5]) << 8)), data[offset + 6]);
    }
    offset += length;
  }
  return true; // No authorization policy in this diagnostic.
}
void tuh_mount_cb(uint8_t address) {
  ImportantLog priority;
  if (!address || address > CFG_TUH_DEVICE_MAX) return;
  Device &dev = devices[address];
  ++dev.generation;
  dev.mounted = true;
  summary("USB configured %04X:%04X", dev.descriptor.idVendor, dev.descriptor.idProduct);
  log.printf("[USB] ENUMERATION SUCCESS / ALL CLASS SETUP COMPLETE | address=%u | USB-configured=%u MSC-ready=%u\n",
                address, tuh_mounted(address), tuh_msc_mounted(address));
  if (!tuh_descriptor_get_device_local(address, &dev.descriptor)) {
    log.println("[USB] Cached device descriptor unavailable; VID/PID not reported");
    return;
  }
  const auto &desc = dev.descriptor;
  log.printf("[USB] Address=%u VID=%04X PID=%04X class=0x%02X subclass=0x%02X protocol=0x%02X\n",
                address, desc.idVendor, desc.idProduct, desc.bDeviceClass, desc.bDeviceSubClass, desc.bDeviceProtocol);
  dev.stringStage = 0;
  requestNextString(address);
}
void tuh_umount_cb(uint8_t address) {
  ImportantLog priority;
  if (address && address <= CFG_TUH_DEVICE_MAX) {
    devices[address].mounted = false;
    devices[address].observed = false;
    devices[address].stackConfigured = false;
    ++devices[address].generation;
  }
  summary("USB device removed");
  log.printf("[USB] Device removed/unmounted | address=%u\n", address);
}
void tuh_msc_mount_cb(uint8_t address) {
  ImportantLog priority;
  log.printf("[MSC] Discovery complete | address=%u | MSC-ready=%u | LUN count=%u | no filesystem mounted\n",
                address, tuh_msc_mounted(address), tuh_msc_get_maxlun(address));
}
void tuh_msc_umount_cb(uint8_t address) {
  ImportantLog priority;
  log.printf("[MSC] Device removed | address=%u | no storage writes performed\n", address);
}
}


void worker(void *) {
  summary("USB initializing");
  log.println("[USB] MOSI16 SCK17 MISO18 CS12 IRQ13 RST14 | 4MHz MODE0 | task-context IRQ service only");
  log.printf("[USB build] TinyUSB3.7.7 CFG_TUH_MSC=%u; bounded oscillator and traced enumeration retained\n", CFG_TUH_MSC);
  initializeHost();
  summary(hostReady ? "USB host ready / socket empty?" : "USB controller INIT FAILED");
  log.println("[power] Limiter controls 1k load + switch board; FeatherWing USB-A power separate/unmeasured; OFF does not remove USB power.");
  for (;;) {
    if(hostReady) {
      if(irqEnabled && (digitalRead(IRQ)==LOW || uint32_t(millis()-servicedAt)>=2)) {
        servicedAt=millis();
        const uint8_t liveRevision=readReg(0x90);
        if(liveRevision==0 || liveRevision==0xFF) {
          ImportantLog priority;
          hostReady=false; summary("USB SPI communication LOST");
          log.printf("[USB] LOST revision=0x%02X; host stopped, reset after correcting wiring/power\n",liveRevision);
        } else { ++irqServices; tuh_int_handler(PORT,false); }
      }
      if(hostReady) { ++hostTaskCalls; tuh_task_ext(0,false); observeStack(); }
    }
    if(printedAttaches!=attaches) {
      ImportantLog priority;
      printedAttaches=attaches; // Counters are cumulative, never hidden/reset on insertion.
      summary("USB attachment / enumerating");
      portENTER_CRITICAL(&stateLock);
      snprintf(stringSummary,sizeof(stringSummary),"USB strings: not retrieved");
      portEXIT_CRITICAL(&stateLock);
      log.printf("[bus] USB attachment observed count=%lu; not yet enumeration success\n",(unsigned long)printedAttaches);
    }
    if(printedRemovals!=removals) {
      ImportantLog priority;
      printedRemovals=removals; summary("USB removed / socket empty");
      portENTER_CRITICAL(&stateLock);
      snprintf(stringSummary,sizeof(stringSummary),"USB strings: no device");
      portEXIT_CRITICAL(&stateLock);
      log.printf("[bus] USB removal observed count=%lu\n",(unsigned long)printedRemovals);
    }
    portENTER_CRITICAL(&stateLock);
    const bool requested=statusRequested; statusRequested=false;
    portEXIT_CRITICAL(&stateLock);
    if(requested) status();
    if(uint32_t(millis()-statusAt)>=30000) {
      statusAt=millis();
      log.printf("[USB alive] host=%s attach=%lu remove=%lu tasks=%lu dropped=%lu(events=%lu routine=%lu) trace-suppressed=%lu\n",
        hostReady?"STARTED":"ERROR",(unsigned long)attaches,(unsigned long)removals,(unsigned long)hostTaskCalls,
        (unsigned long)droppedLogs,(unsigned long)droppedEvents,(unsigned long)droppedRoutine,(unsigned long)suppressedTraces);
    }
    vTaskDelay(1);
  }
}
void begin() {
  logQueue=xQueueCreate(24,sizeof(LogLine));
  eventQueue=xQueueCreate(16,sizeof(LogLine));
  if(!logQueue || !eventQueue || xTaskCreatePinnedToCore(worker,"power_chain_usb",8192,nullptr,2,&workerHandle,0)!=pdPASS) {
    workerHandle=nullptr;
    if(logQueue) { vQueueDelete(logQueue); logQueue=nullptr; }
    if(eventQueue) { vQueueDelete(eventQueue); eventQueue=nullptr; }
    summary("USB worker allocation ERROR");
    Serial.println("[USB] Worker/queue FAILED; Serial off remains available");
  }
}
void requestStatus() {
  if(!workerHandle) { Serial.println("[USB] Worker unavailable; limiter controls independent"); return; }
  portENTER_CRITICAL(&stateLock); statusRequested=true; portEXIT_CRITICAL(&stateLock);
}
void serviceLogs() {
  // Main owns Serial. Drain high-value events first with a bounded budget;
  // command parsing always runs before this function. Never wait for USB.
  LogLine line;
  for(unsigned i=0;i<3;++i) {
    if(eventQueue && xQueueReceive(eventQueue,&line,0)==pdTRUE) Serial.println(line.text);
    else if(logQueue && xQueueReceive(logQueue,&line,0)==pdTRUE) Serial.println(line.text);
    else break;
  }
  static uint32_t reportedDrops=0, noticeAt=0;
  portENTER_CRITICAL(&stateLock);
  const uint32_t drops=droppedLogs, events=droppedEvents, routine=droppedRoutine;
  portEXIT_CRITICAL(&stateLock);
  if(drops!=reportedDrops && uint32_t(millis()-noticeAt)>=1000) {
    reportedDrops=drops; noticeAt=millis();
    Serial.printf("[USB log overflow] dropped total=%lu events=%lu routine=%lu; usb_status has latest state\n",
      (unsigned long)drops,(unsigned long)events,(unsigned long)routine);
  }
}

void copyScreen(char *host, char *strings) {
  portENTER_CRITICAL(&stateLock);
  memcpy(host,hostSummary,40); memcpy(strings,stringSummary,40);
  portEXIT_CRITICAL(&stateLock);
}
} // namespace PowerUsb
