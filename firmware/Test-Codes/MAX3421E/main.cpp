// Temporary Wi-Fi dashboard + MAX3421E read-only enumeration test.
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <SPI.h>
#include <string.h>
#include <esp_system.h>
#include "secrets.h"
#include <Adafruit_TinyUSB.h>
#include "host/hcd.h"
#include "class/msc/msc_host.h"

namespace {
constexpr uint8_t MAX_PORT = 1;
constexpr uint8_t PIN_MOSI = 16, PIN_MISO = 18, PIN_SCK = 17;
constexpr uint8_t PIN_CS = 12, PIN_IRQ = 13, PIN_RESET = 14;
constexpr uint32_t SPI_HZ = 4000000;
constexpr uint32_t ENUM_TIMEOUT_MS = 10000;
WebServer server(80);
portMUX_TYPE pageMux = portMUX_INITIALIZER_UNLOCKED;
bool hostReady = false, irqEnabled = false, serverTaskReady = false;
uint8_t maxRevision = 0;
uint32_t lastIrqPoll = 0, lastHeartbeat = 0, attachCount = 0, removeCount = 0;
uint32_t hostServiceCount = 0;

struct PageState {
  char maxStatus[80] = "Starting";
  char usbStatus[80] = "Waiting for MAX initialization";
  char manufacturer[64] = "Unavailable";
  char product[64] = "Unavailable";
  char serial[64] = "Unavailable";
  char capacity[48] = "Unavailable";
  char vid[16] = "Unavailable";
  char pid[16] = "Unavailable";
  char usbClass[64] = "Unavailable";
};
PageState pageState;

struct ActiveDevice {
  bool attached = false, descriptorSeen = false, configured = false;
  bool mscReady = false, capacityValid = false, enumerationTimedOut = false;
  uint8_t address = 0, deviceClass = 0, interfaceClass = 0xFF;
  uint8_t manufacturerIndex = 0, productIndex = 0, serialIndex = 0, stringStage = 0;
  uint16_t language = 0;
  uint16_t vid = 0, pid = 0;
  uint32_t generation = 0, attachedAt = 0, blockCount = 0, blockSize = 0;
  tusb_desc_device_t descriptor = {};
  uint16_t stringBuffer[64] = {};
  char manufacturer[64] = "Unavailable";
  char product[64] = "Unavailable";
  char serial[64] = "Unavailable";
  char usbStatus[80] = "No USB device";
};
ActiveDevice device;

const char *className(uint8_t value) {
  switch (value) {
    case 0x00: return "class at interface";
    case 0x02: return "Communications";
    case 0x03: return "HID";
    case 0x08: return "Mass Storage";
    case 0x09: return "Hub";
    case 0x0A: return "CDC Data";
    case 0xFF: return "Vendor-specific";
    default: return "Other";
  }
}

void setMaxStatus(const char *text) {
  portENTER_CRITICAL(&pageMux);
  snprintf(pageState.maxStatus, sizeof(pageState.maxStatus), "%s", text);
  portEXIT_CRITICAL(&pageMux);
}

void publishDevice() {
  PageState next;
  snprintf(next.usbStatus, sizeof(next.usbStatus), "%s", device.usbStatus);
  snprintf(next.manufacturer, sizeof(next.manufacturer), "%s", device.manufacturer);
  snprintf(next.product, sizeof(next.product), "%s", device.product);
  snprintf(next.serial, sizeof(next.serial), "%s", device.serial);
  if (device.descriptorSeen) {
    snprintf(next.vid, sizeof(next.vid), "%04X", device.vid);
    snprintf(next.pid, sizeof(next.pid), "%04X", device.pid);
  }
  const uint8_t code = device.deviceClass != 0 ? device.deviceClass : device.interfaceClass;
  if (device.descriptorSeen && code != 0xFF) {
    snprintf(next.usbClass, sizeof(next.usbClass), "0x%02X - %s", code, className(code));
  } else if (device.descriptorSeen && device.deviceClass == 0 && !device.configured) {
    snprintf(next.usbClass, sizeof(next.usbClass), "0x00 - waiting for interface descriptor");
  }
  if (device.capacityValid) {
    const uint64_t bytes = uint64_t(device.blockCount) * uint64_t(device.blockSize);
    const uint64_t whole = bytes / 1000000000ULL;
    const uint64_t milli = (bytes % 1000000000ULL) / 1000000ULL;
    snprintf(next.capacity, sizeof(next.capacity), "%llu.%03llu GB (decimal)",
             (unsigned long long)whole, (unsigned long long)milli);
  }
  portENTER_CRITICAL(&pageMux);
  snprintf(pageState.usbStatus, sizeof(pageState.usbStatus), "%s", next.usbStatus);
  snprintf(pageState.manufacturer, sizeof(pageState.manufacturer), "%s", next.manufacturer);
  snprintf(pageState.product, sizeof(pageState.product), "%s", next.product);
  snprintf(pageState.serial, sizeof(pageState.serial), "%s", next.serial);
  snprintf(pageState.vid, sizeof(pageState.vid), "%s", next.vid);
  snprintf(pageState.pid, sizeof(pageState.pid), "%s", next.pid);
  snprintf(pageState.usbClass, sizeof(pageState.usbClass), "%s", next.usbClass);
  snprintf(pageState.capacity, sizeof(pageState.capacity), "%s", next.capacity);
  portEXIT_CRITICAL(&pageMux);
}

void clearDevice(const char *status) {
  const uint32_t nextGeneration = device.generation + 1;
  device = ActiveDevice{};
  device.generation = nextGeneration;
  snprintf(device.usbStatus, sizeof(device.usbStatus), "%s", status);
  publishDevice();
}

void handleRoot() {
  static const char page[] PROGMEM = R"HTML(<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1"><title>ZeroTrustUSB MAX3421E test</title><style>
:root{color-scheme:dark}body{font:16px system-ui,sans-serif;background:#101820;color:#eef5f8;margin:0;padding:22px}main{max-width:720px;margin:auto}section{background:#1d2b35;border:1px solid #45606d;border-radius:14px;padding:20px;margin:14px 0}h1{margin:0 0 5px}.muted{color:#a9bdc7}dt{color:#a9bdc7;margin-top:13px}dd{margin:2px 0;font-weight:650;overflow-wrap:anywhere}.live{color:#56d6a0}
</style></head><body><main><section><h1>ZeroTrustUSB</h1><div class="muted">MAX3421E USB descriptor and storage-capacity test</div></section><section><dl><dt>MAX3421E initialization</dt><dd id="max">Loading…</dd><dt>USB connection</dt><dd id="usb">Loading…</dd><dt>Manufacturer</dt><dd id="manufacturer">Unavailable</dd><dt>Product</dt><dd id="product">Unavailable</dd><dt>Serial number</dt><dd id="serial">Unavailable</dd><dt>Capacity</dt><dd id="capacity">Unavailable</dd><dt>VID</dt><dd id="vid">Unavailable</dd><dt>PID</dt><dd id="pid">Unavailable</dd><dt>USB class</dt><dd id="class">Unavailable</dd></dl><p class="muted">Auto-refreshes every second. Capacity comes from the USB mass-storage capacity response. No filesystem is mounted and no disk blocks are read or written.</p></section></main><script>
const ids={max:'max',usb:'usb',manufacturer:'manufacturer',product:'product',serial:'serial',capacity:'capacity',vid:'vid',pid:'pid',usbClass:'class'};async function refresh(){try{const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw Error();const d=await r.json();for(const [k,id] of Object.entries(ids))document.getElementById(id).textContent=d[k]||'Unavailable';document.getElementById('usb').className='live'}catch(e){document.getElementById('usb').textContent='Dashboard temporarily unavailable'}}refresh();setInterval(refresh,1000);
</script></body></html>)HTML";
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html; charset=utf-8", page);
}

void jsonEscape(char *out, size_t outSize, const char *in) {
  size_t used = 0;
  if (!outSize) return;
  for (size_t i = 0; in[i] && used + 2 < outSize; ++i) {
    const unsigned char c = static_cast<unsigned char>(in[i]);
    if (c == '"' || c == '\\') { out[used++] = '\\'; out[used++] = char(c); }
    else if (c >= 0x20) out[used++] = char(c);
  }
  out[used] = '\0';
}

void handleStatus() {
  PageState snapshot;
  portENTER_CRITICAL(&pageMux);
  snapshot = pageState;
  portEXIT_CRITICAL(&pageMux);
  char max[180], usb[180], manufacturer[140], product[140], serial[140], capacity[120], usbClass[140];
  jsonEscape(max, sizeof(max), snapshot.maxStatus);
  jsonEscape(usb, sizeof(usb), snapshot.usbStatus);
  jsonEscape(manufacturer, sizeof(manufacturer), snapshot.manufacturer);
  jsonEscape(product, sizeof(product), snapshot.product);
  jsonEscape(serial, sizeof(serial), snapshot.serial);
  jsonEscape(capacity, sizeof(capacity), snapshot.capacity);
  jsonEscape(usbClass, sizeof(usbClass), snapshot.usbClass);
  char body[1100];
  snprintf(body, sizeof(body),
    "{\"max\":\"%s\",\"usb\":\"%s\",\"manufacturer\":\"%s\",\"product\":\"%s\",\"serial\":\"%s\",\"capacity\":\"%s\",\"vid\":\"%s\",\"pid\":\"%s\",\"usbClass\":\"%s\"}",
    max, usb, manufacturer, product, serial, capacity, snapshot.vid, snapshot.pid, usbClass);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", body);
}

void webServerTask(void *) {
  for (;;) {
    server.handleClient();
    vTaskDelay(1);
  }
}

void startWebServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
  serverTaskReady = xTaskCreatePinnedToCore(webServerTask, "usb_test_http", 6144, nullptr, 1, nullptr, 0) == pdPASS;
  Serial.printf("[dashboard] HTTP server start %s | http://%s\n",
                serverTaskReady ? "SUCCESS" : "task FAILED (main-loop fallback)", WiFi.softAPIP().toString().c_str());
}

uint8_t readRegister(uint8_t reg) {
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(uint8_t(0x80 | reg));
  const uint8_t value = SPI.transfer(0);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
  return value;
}

void writeRegister(uint8_t reg, uint8_t value) {
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(uint8_t(0x80 | reg | 0x02));
  SPI.transfer(value);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
}

void startStringRequests(uint8_t address);
void stringComplete(tuh_xfer_t *xfer) {
  if (!device.attached || !device.configured || xfer->daddr != device.address ||
      xfer->user_data != device.generation) return;
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(device.stringBuffer);
  const size_t actual = xfer->actual_len;
  const bool valid = xfer->result == XFER_RESULT_SUCCESS && actual >= 2 &&
                     bytes[1] == TUSB_DESC_STRING && bytes[0] >= 2 &&
                     !(bytes[0] & 1) && bytes[0] <= actual && bytes[0] <= sizeof(device.stringBuffer);
  if (device.stringStage == 0) {
    if (valid && actual >= 4) device.language = uint16_t(bytes[2]) | (uint16_t(bytes[3]) << 8);
    else {
      if (device.manufacturerIndex) snprintf(device.manufacturer, sizeof(device.manufacturer), "Unavailable");
      if (device.productIndex) snprintf(device.product, sizeof(device.product), "Unavailable");
      device.stringStage = 3;
      publishDevice();
      Serial.println("[USB strings] Language descriptor unavailable; string requests stopped");
      return;
    }
  } else {
    char *target = device.stringStage == 1 ? device.manufacturer : device.stringStage == 2 ? device.product : device.serial;
    if (valid) {
      size_t used = 0;
      for (size_t i = 2; i + 1 < bytes[0] && used + 1 < 64; i += 2) {
        const uint16_t ch = uint16_t(bytes[i]) | (uint16_t(bytes[i + 1]) << 8);
        target[used++] = ch >= 32 && ch <= 126 ? char(ch) : '?';
      }
      target[used] = '\0';
    } else snprintf(target, 64, "Unavailable");
    Serial.printf("[USB strings] %s: %s\n", device.stringStage == 1 ? "Manufacturer" : device.stringStage == 2 ? "Product" : "Serial", target);
    publishDevice();
  }
  ++device.stringStage;
  startStringRequests(device.address);
}

void startStringRequests(uint8_t address) {
  while (device.stringStage <= 3) {
    if (device.stringStage == 1 && !device.manufacturerIndex) {
      snprintf(device.manufacturer, sizeof(device.manufacturer), "Not provided");
      ++device.stringStage;
      continue;
    }
    if (device.stringStage == 2 && !device.productIndex) {
      snprintf(device.product, sizeof(device.product), "Not provided");
      ++device.stringStage;
      continue;
    }
    const uint8_t index = device.stringStage == 0 ? 0 :
                          device.stringStage == 1 ? device.manufacturerIndex : device.stringStage == 2 ? device.productIndex : device.serialIndex;
    memset(device.stringBuffer, 0, sizeof(device.stringBuffer));
    const uint16_t language = device.stringStage == 0 ? 0 : device.language;
    if (!tuh_descriptor_get_string(address, index, language, device.stringBuffer,
                                   sizeof(device.stringBuffer), stringComplete, device.generation)) {
      if (device.stringStage == 1) snprintf(device.manufacturer, sizeof(device.manufacturer), "Unavailable");
      if (device.stringStage == 2) snprintf(device.product, sizeof(device.product), "Unavailable");
      if (device.stringStage == 3) snprintf(device.serial, sizeof(device.serial), "Unavailable");
      if (device.stringStage == 3) snprintf(device.serial, sizeof(device.serial), "Unavailable");
      Serial.printf("[USB strings] Request for %s was not queued\n",
                    device.stringStage == 1 ? "manufacturer" : device.stringStage == 2 ? "product" : "language");
      ++device.stringStage;
      publishDevice();
      continue;
    }
    return;
  }
  publishDevice();
}

void initializeMax() {
  Serial.printf("[MAX] Wiring: MOSI16 MISO18 SCK17 CS12 IRQ13 RST14 | SPI=%lu Hz MODE0\n", (unsigned long)SPI_HZ);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_IRQ, INPUT_PULLUP);
  pinMode(PIN_RESET, OUTPUT);
  digitalWrite(PIN_RESET, LOW);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
  Serial.println("[MAX] Shared SPI initialized once; no other SPI modules present");
  delay(10);
  digitalWrite(PIN_RESET, HIGH);
  delay(20);

  // Enable MAX3421E full-duplex SPI and level-active-low interrupt mode before
  // reading REVISION. The library repeats this setup during host init.
  writeRegister(0x0A, 0x18);
  maxRevision = readRegister(0x10);
  Serial.printf("[MAX] Raw REVISION=0x%02X\n", maxRevision);
  if (maxRevision == 0x00 || maxRevision == 0xFF) {
    setMaxStatus("SPI communication failed (REVISION 0x00/0xFF)");
    Serial.println("[MAX] NOT INITIALIZED: REVISION indicates SPI/power/reset problem");
    return;
  }

  tuh_configure_param_t config = {};
  config.max3421.max_nak = 1;
  config.max3421.pinctl = 0x08;
  if (!tuh_configure(MAX_PORT, TUH_CFGID_MAX3421, &config)) {
    setMaxStatus("Host configuration failed");
    Serial.println("[MAX] tuh_configure failed; AP/dashboard remain active");
    return;
  }
  Serial.println("[MAX] Host configuration accepted; initializing controller/oscillator");
  const tusb_rhport_init_t init = {.role = TUSB_ROLE_HOST, .speed = TUSB_SPEED_FULL};
  hostReady = tusb_init(MAX_PORT, &init);
  if (hostReady) {
    char status[80];
    snprintf(status, sizeof(status), "HOST READY (REVISION 0x%02X)", maxRevision);
    setMaxStatus(status);
    Serial.printf("[MAX] HOST INITIALIZATION SUCCESS | REVISION=0x%02X | USB hosting active\n", maxRevision);
    device.attached = false;
    snprintf(device.usbStatus, sizeof(device.usbStatus), "No USB device connected");
  } else {
    setMaxStatus("Host initialization failed; see Serial");
    snprintf(device.usbStatus, sizeof(device.usbStatus), "Unavailable (MAX host failed)");
    Serial.printf("[MAX] HOST INITIALIZATION FAILED | REVISION=0x%02X | AP/dashboard remain active\n", maxRevision);
  }
  publishDevice();
}

} // namespace

extern "C" {
void ztusb_max3421_init_stage(uint8_t stage, uint8_t value) {
  switch (stage) {
    case 1: Serial.println("[MAX init] Entered TinyUSB MAX3421E HCD"); break;
    case 2: Serial.printf("[MAX init] Driver REVISION=0x%02X\n", value); break;
    case 3: Serial.println("[MAX oscillator] Waiting for OSCOK (100 ms timeout)"); break;
    case 4:
      setMaxStatus("OSCOK timeout; host initialization failed");
      Serial.printf("[MAX oscillator] ERROR: OSCOK timeout | USBIRQ=0x%02X\n", value); break;
    case 5: Serial.println("[MAX oscillator] OSCOK observed; host controller started"); break;
    case 6: Serial.println("[MAX init] CHIPRES held for bounded reset interval"); break;
    case 7: Serial.printf("[MAX init] USBCTL reset asserted readback=0x%02X\n", value); break;
    case 8: Serial.printf("[MAX init] USBCTL reset released readback=0x%02X\n", value); break;
    case 9: Serial.printf("[MAX init] Timeout PINCTL=0x%02X\n", value); break;
    case 10: Serial.printf("[MAX init] Timeout REVISION=0x%02X\n", value); break;
    case 11: Serial.printf("[MAX init] Timeout USBCTL=0x%02X\n", value); break;
  }
}

void tuh_max3421_spi_cs_api(uint8_t, bool active) {
  if (active) {
    SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_CS, LOW);
  } else {
    digitalWrite(PIN_CS, HIGH);
    SPI.endTransaction();
  }
}

bool tuh_max3421_spi_xfer_api(uint8_t, const uint8_t *tx, uint8_t *rx, size_t count) {
  if (tx && rx) SPI.transferBytes(tx, rx, count);
  else if (tx) for (size_t i = 0; i < count; ++i) SPI.transfer(tx[i]);
  else if (rx) for (size_t i = 0; i < count; ++i) rx[i] = SPI.transfer(0);
  else return false;
  return true;
}

void tuh_max3421_int_api(uint8_t, bool enabled) { irqEnabled = enabled; }

void tuh_event_hook_cb(uint8_t port, uint32_t eventid, bool in_isr) {
  (void)in_isr;
  if (port != MAX_PORT) return;
  if (eventid == HCD_EVENT_DEVICE_ATTACH) {
    ++attachCount;
    if (!device.attached) {
      clearDevice("USB connected; reading descriptors");
      device.attached = true;
      device.attachedAt = millis();
      snprintf(device.usbStatus, sizeof(device.usbStatus), "Connected; enumerating");
      Serial.printf("[USB] Device attached (event %lu); enumerating\n", (unsigned long)attachCount);
      publishDevice();
    }
  } else if (eventid == HCD_EVENT_DEVICE_REMOVE) {
    ++removeCount;
    clearDevice("No USB device connected");
    Serial.printf("[USB] Device removed (event %lu); state cleared\n", (unsigned long)removeCount);
  }
}

void ztusb_enum_trace(const char *event, uint8_t address, uint32_t a, uint32_t b, uint32_t c) {
  Serial.printf("[USB enum trace] %s | addr=%u a=%lu b=%lu c=%lu\n", event, address,
                (unsigned long)a, (unsigned long)b, (unsigned long)c);
}

void tuh_enum_descriptor_device_cb(uint8_t address, const tusb_desc_device_t *desc) {
  if (!desc || address == 0) return;
  if (!device.attached) {
    clearDevice("Device descriptor received");
    device.attached = true;
    device.attachedAt = millis();
  }
  device.descriptorSeen = true;
  device.configured = false;
  device.address = address;
  device.deviceClass = desc->bDeviceClass;
  device.vid = desc->idVendor;
  device.pid = desc->idProduct;
  device.manufacturerIndex = desc->iManufacturer;
  device.productIndex = desc->iProduct;
  device.serialIndex = desc->iSerialNumber;
  device.descriptor = *desc;
  snprintf(device.manufacturer, sizeof(device.manufacturer), "%s", desc->iManufacturer ? "Unavailable" : "Not provided");
  snprintf(device.product, sizeof(device.product), "%s", desc->iProduct ? "Unavailable" : "Not provided");
  snprintf(device.usbStatus, sizeof(device.usbStatus), "Device descriptor received; reading configuration");
  Serial.printf("[USB descriptor] address=%u VID=%04X PID=%04X device-class=0x%02X\n",
                address, device.vid, device.pid, device.deviceClass);
  publishDevice();
}

bool tuh_enum_descriptor_configuration_cb(uint8_t address, uint8_t, const tusb_desc_configuration_t *config) {
  if (!config) return false;
  const uint8_t *data = reinterpret_cast<const uint8_t *>(config);
  const size_t total = min(size_t(config->wTotalLength), size_t(CFG_TUH_ENUMERATION_BUFSIZE));
  uint8_t foundInterfaces = 0;
  for (size_t offset = 0; offset + 2 <= total;) {
    const uint8_t length = data[offset];
    if (length < 2 || offset + length > total) {
      Serial.printf("[USB descriptor] Malformed configuration descriptor at byte %u\n", unsigned(offset));
      break;
    }
    if (data[offset + 1] == TUSB_DESC_INTERFACE && length >= 9) {
      const uint8_t cls = data[offset + 5];
      if (address == device.address && device.interfaceClass == 0xFF) device.interfaceClass = cls;
      if (address == device.address && cls == 0x08) device.interfaceClass = cls;
      ++foundInterfaces;
      Serial.printf("[USB interface] address=%u number=%u class=0x%02X subclass=0x%02X protocol=0x%02X\n",
                    address, data[offset + 2], cls, data[offset + 6], data[offset + 7]);
    }
    offset += length;
  }
  if (address == device.address) {
    snprintf(device.usbStatus, sizeof(device.usbStatus), "Configuration received; setting up interfaces");
    publishDevice();
  }
  Serial.printf("[USB descriptor] Configuration parsed; interfaces=%u; descriptor-only inspection\n", foundInterfaces);
  return true;
}

void tuh_mount_cb(uint8_t address) {
  if (address != device.address) return;
  device.configured = true;
  device.enumerationTimedOut = false;
  snprintf(device.usbStatus, sizeof(device.usbStatus), "USB device configured");
  Serial.printf("[USB] Device configured at address=%u\n", address);
  if (!tuh_descriptor_get_device_local(address, &device.descriptor)) {
    snprintf(device.usbStatus, sizeof(device.usbStatus), "Configured; device descriptor cache unavailable");
    Serial.println("[USB descriptor] Cached device descriptor unavailable");
    publishDevice();
    return;
  }
  device.manufacturerIndex = device.descriptor.iManufacturer;
  device.productIndex = device.descriptor.iProduct;
  device.serialIndex = device.descriptor.iSerialNumber;
  snprintf(device.manufacturer, sizeof(device.manufacturer), "%s", device.manufacturerIndex ? "Unavailable" : "Not provided");
  snprintf(device.product, sizeof(device.product), "%s", device.productIndex ? "Unavailable" : "Not provided");
  device.stringStage = 0;
  startStringRequests(address);
  publishDevice();
}

void tuh_umount_cb(uint8_t address) {
  if (address == device.address) {
    Serial.printf("[USB] Device unmounted, address=%u\n", address);
    clearDevice("No USB device connected");
  }
}

void tuh_msc_mount_cb(uint8_t address) {
  if (address != device.address) return;
  device.mscReady = true;
  device.blockCount = tuh_msc_get_block_count(address, 0);
  device.blockSize = tuh_msc_get_block_size(address, 0);
  device.capacityValid = device.blockCount != 0 && device.blockSize != 0;
  snprintf(device.usbStatus, sizeof(device.usbStatus), "%s",
           device.capacityValid ? "Mass-storage capacity available" : "Mass storage ready; capacity unavailable");
  if (device.capacityValid) {
    const uint64_t bytes = uint64_t(device.blockCount) * uint64_t(device.blockSize);
    Serial.printf("[USB MSC] Ready; blocks=%lu block-size=%lu bytes capacity=%llu bytes (read-only capacity query)\n",
                  (unsigned long)device.blockCount, (unsigned long)device.blockSize, (unsigned long long)bytes);
  } else Serial.println("[USB MSC] Ready but capacity fields were zero/unavailable");
  publishDevice();
}

void tuh_msc_umount_cb(uint8_t address) {
  if (address == device.address) {
    device.mscReady = false;
    device.capacityValid = false;
    device.blockCount = device.blockSize = 0;
    snprintf(device.usbStatus, sizeof(device.usbStatus), "USB connected; mass-storage interface removed");
    publishDevice();
  }
}
} // extern "C"

void setup() {
  Serial.begin(115200);
  Serial.printf("[boot] reset_reason=%d | pins MOSI=%u MISO=%u SCK=%u CS=%u IRQ=%u RST=%u\n",
                int(esp_reset_reason()), PIN_MOSI, PIN_MISO, PIN_SCK, PIN_CS, PIN_IRQ, PIN_RESET);
  Serial.println("\nZeroTrustUSB temporary MAX3421E test | ESP32-S3 N16R8 | Arduino");
  Serial.println("No Serial wait; AP/web server start before MAX initialization; no router required.");
  Serial.println("MAX wiring: 3Vo=3V3 GND=common MOSI16 MISO18 SCK17 CS12 IRQ13 RST14.");
  Serial.println("MAX booster/BAT/USB power pins are not controlled. USB power is external at the female adapter; no filesystem or disk I/O.");

  WiFi.mode(WIFI_AP);
  const bool apStarted = WiFi.softAP(AP_SSID, AP_PASSWORD);
  if (apStarted) {
    const IPAddress ip = WiFi.softAPIP();
    Serial.printf("[Wi-Fi] AP STARTED | SSID=%s | IP=%u.%u.%u.%u\n", AP_SSID, ip[0], ip[1], ip[2], ip[3]);
  } else {
    Serial.printf("[Wi-Fi] AP START FAILED | SSID=%s; MAX test will continue\n", AP_SSID);
  }
  startWebServer();

  initializeMax();
  if (!hostReady) {
    if (maxRevision == 0 || maxRevision == 0xFF) {
      snprintf(device.usbStatus, sizeof(device.usbStatus), "Unavailable (MAX SPI failed)");
    } else if (strstr(pageState.maxStatus, "OSCOK")) {
      snprintf(device.usbStatus, sizeof(device.usbStatus), "Unavailable (MAX oscillator failed)");
    } else {
      snprintf(device.usbStatus, sizeof(device.usbStatus), "Unavailable (MAX host initialization failed)");
    }
    publishDevice();
  }
}

void loop() {
  if (!serverTaskReady) server.handleClient();
  if (hostReady) {
    const uint32_t now = millis();
    if (irqEnabled && (digitalRead(PIN_IRQ) == LOW || uint32_t(now - lastIrqPoll) >= 2)) {
      lastIrqPoll = now;
      tuh_int_handler(MAX_PORT, false);
    }
    tuh_task_ext(0, false);
    ++hostServiceCount;
    publishDevice();
  }
  if (uint32_t(millis() - lastHeartbeat) >= 5000) {
    lastHeartbeat = millis();
    Serial.printf("[status] MAX software=%s REVISION=0x%02X IRQ13=%d | USB software attached=%u descriptor=%u configured=%u addr=%u VID=%04X PID=%04X class=device:%02X/interface:%02X | MSC mounted=%u capacity-valid=%u blocks=%lu block-size=%lu | enum-timeout=%u | host-loop-services=%lu attach=%lu detach=%lu\n",
                  hostReady ? "READY" : "UNAVAILABLE", maxRevision, digitalRead(PIN_IRQ),
                  device.attached, device.descriptorSeen, device.configured, device.address,
                  device.vid, device.pid, device.deviceClass, device.interfaceClass,
                  device.mscReady, device.capacityValid, (unsigned long)device.blockCount,
                  (unsigned long)device.blockSize, device.enumerationTimedOut,
                  (unsigned long)hostServiceCount,
                  (unsigned long)attachCount, (unsigned long)removeCount);
  }
  delay(1);
}
