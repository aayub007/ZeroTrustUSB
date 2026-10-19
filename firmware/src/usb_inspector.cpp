// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
// Use the library's ESP32 host configuration before the core's older TinyUSB.
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Adafruit_TinyUSB.h>
#include <SPI.h>
#include <Preferences.h>
#include <mbedtls/sha256.h>
#include "usb_inspector.h"
#include "usb_access_policy.h"

namespace UsbInspector {
bool ready=false, present=false, identified=false, approved=false, accessGranted=false;
bool controllerConnected=false;
uint8_t controllerRevision=0;
uint16_t vendorId=0, productId=0;
String identity, serial, status="MAX3421E starting";
UsbCardFeedback feedback=UsbCardFeedback::Waiting;
static bool irqEnabled=false, attempted=false, storageReady=false;
static uint8_t address=0;
static uint32_t generation=0, mountedAt=0;
static tusb_desc_device_t descriptor;
static uint8_t configuration[256];
static uint16_t configurationLength=0;
static uint16_t stringBuffer[128];
static uint8_t approvals[16][32]={};
static uint8_t approvalCount=0;
static uint8_t digest[32];
// Use the same conservative clock for the probe and the host driver. A successful
// 4 MHz probe must not be followed by an untested 12 MHz initialization.
static constexpr uint32_t MAX_SPI_HZ=4000000;
static uint8_t initStage=0;

static uint8_t readRegister(uint8_t reg) {
  SPI.beginTransaction(SPISettings(MAX_SPI_HZ,MSBFIRST,SPI_MODE0));
  digitalWrite(10,LOW); SPI.transfer(reg); uint8_t result=SPI.transfer(0);
  digitalWrite(10,HIGH); SPI.endTransaction(); return result;
}
static uint8_t revision() { return readRegister(0x90); }
static bool checkController() {
  const uint8_t rev=revision();
  if(rev==1 || rev==0x12 || rev==0x13) return true;
  controllerConnected=false;
  ready=present=identified=approved=accessGranted=false;
  feedback=UsbCardFeedback::Waiting;
  ++generation; status="MAX3421E lost: restart after reconnecting";
  Serial.println("[usb] "+status);
  return false;
}
void begin() {
  pinMode(9,INPUT_PULLUP);
  digitalWrite(4,LOW); pinMode(4,OUTPUT);
  Preferences p;
  storageReady=p.begin("ztusb-usb",false);
  if(storageReady) {
    const size_t size=p.getBytesLength("approved");
    storageReady=size<=sizeof(approvals) && size%32==0;
    if(storageReady && size) storageReady=p.getBytes("approved",approvals,size)==size;
    if(storageReady) approvalCount=size/32;
    p.end();
  }
}
void revoke(const char *reason) {
  if(accessGranted) { accessGranted=false; feedback=UsbCardFeedback::Denied; status=reason; }
}
static void finishIdentity(bool validSerial) {
  if(!present) return;
  serial="";
  const uint8_t length=stringBuffer[0]&0xff;
  // Store lossless USB serial bytes in the fingerprint. Do not silently truncate.
  validSerial=validSerial && length>=4 && length<=sizeof(stringBuffer) && !(length&1) &&
              (stringBuffer[0]>>8)==TUSB_DESC_STRING;
  if(validSerial) {
    for(unsigned i=1;i<length/2;i++) serial+=stringBuffer[i]>=32 && stringBuffer[i]<127?char(stringBuffer[i]):'?';
  }
  identified=true; approved=false;
  if(validSerial && configurationLength) {
    mbedtls_sha256_context ctx; mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts_ret(&ctx,0);
    mbedtls_sha256_update_ret(&ctx,reinterpret_cast<const uint8_t*>(&descriptor),sizeof(descriptor));
    mbedtls_sha256_update_ret(&ctx,configuration,configurationLength);
    mbedtls_sha256_update_ret(&ctx,reinterpret_cast<const uint8_t*>(stringBuffer),length);
    mbedtls_sha256_finish_ret(&ctx,digest); mbedtls_sha256_free(&ctx);
    for(uint8_t i=0;i<approvalCount;i++) if(!memcmp(approvals[i],digest,32)) approved=true;
  } else serial="";
  feedback=UsbCardFeedback::Waiting;
  status=approved?"Approved USB: employee ID required":"New USB: admin approval required";
  Serial.printf("[usb] %s | %s\n",identity.c_str(),status.c_str());
}
static void serialDone(tuh_xfer_t *xfer) {
  if(xfer->user_data!=generation || xfer->daddr!=address || identified) return;
  finishIdentity(xfer->result==XFER_RESULT_SUCCESS && xfer->actual_len>=(stringBuffer[0]&0xff));
}
static void languageDone(tuh_xfer_t *xfer) {
  if(xfer->user_data!=generation || xfer->daddr!=address || identified) return;
  if(xfer->result!=XFER_RESULT_SUCCESS || xfer->actual_len<4 ||
     (stringBuffer[0]>>8)!=TUSB_DESC_STRING || (stringBuffer[0]&0xff)<4) { finishIdentity(false); return; }
  const uint16_t language=stringBuffer[1]; memset(stringBuffer,0,sizeof(stringBuffer));
  if(!tuh_descriptor_get_serial_string(address,language,stringBuffer,sizeof(stringBuffer),serialDone,generation)) finishIdentity(false);
}
void card(bool admin,bool employee,bool conditionsAllow) {
  accessGranted=false;
  feedback=UsbCardFeedback::Denied;
  const auto decision=usbCardDecision(present,identified,conditionsAllow,admin,employee,approved,!serial.isEmpty());
  if(decision==UsbCardDecision::NoDevice) { feedback=UsbCardFeedback::Waiting; return; }
  if(decision==UsbCardDecision::Blocked) { status="Blocked: light / reader / tamper"; return; }
  if(decision==UsbCardDecision::Wait) { feedback=UsbCardFeedback::Waiting; status="USB identifying: remove and retap card"; return; }
  if(decision==UsbCardDecision::Denied) { status=employee?"Denied: admin rights required":"Denied: unrecognized card"; return; }
  if(!approved) {
    // Serial-less devices cannot be distinguished on reinsertion. Admin may
    // authorize this attachment, but employee reuse is deliberately disabled.
    if(decision==UsbCardDecision::AdminSession) { accessGranted=true; feedback=UsbCardFeedback::Admin; status="Admin session only: no unique USB serial"; return; }
    if(!storageReady || approvalCount>=16) { status="Denied: USB registry unavailable or full"; return; }
    Preferences p;
    if(!p.begin("ztusb-usb",false)) { status="Denied: USB approval save failed"; return; }
    memcpy(approvals[approvalCount],digest,32);
    const size_t size=(approvalCount+1)*32;
    bool saved=p.putBytes("approved",approvals,size)==size; p.end();
    if(!saved) { status="Denied: USB approval save failed"; return; }
    ++approvalCount; approved=true;
  }
  accessGranted=true;
  feedback=admin?UsbCardFeedback::Admin:UsbCardFeedback::Employee;
  status=admin?"Admin approved: access simulated":"Employee authorized: access simulated";
}
void poll() {
  if(!attempted && millis()>=2000) {
    attempted=true;
    // Release hardware reset, then let the next loop provide settling time.
    digitalWrite(4,HIGH); mountedAt=millis(); return;
  }
  static bool initialized=false;
  if(attempted && !initialized && millis()-mountedAt>=20) {
    initialized=true;
    // MAX3421E resets into half-duplex SPI. Enable MISO before probing it.
    SPI.beginTransaction(SPISettings(MAX_SPI_HZ,MSBFIRST,SPI_MODE0));
    digitalWrite(10,LOW); SPI.transfer(0x88|2); SPI.transfer(0x18);
    digitalWrite(10,HIGH); SPI.endTransaction();
    const uint8_t rev=controllerRevision=revision();
    controllerConnected=rev==1 || rev==0x12 || rev==0x13;
    if(rev==1 || rev==0x12 || rev==0x13) {
      tuh_configure_param_t config={};
      config.max3421.max_nak=1;
      config.max3421.pinctl=0x08; // Active-low level IRQ: reliably polled on main loop.
      const bool configured=tuh_configure(1,TUH_CFGID_MAX3421,&config);
      const tusb_rhport_init_t init={.role=TUSB_ROLE_HOST,.speed=TUSB_SPEED_FULL};
      initStage=0;
      Serial.printf("[usb init] host configuration %s | SPI %lu Hz\n", configured?"accepted":"rejected",(unsigned long)MAX_SPI_HZ);
      ready=configured && tusb_init(1,&init);
    }
    status=ready?"MAX3421E ready: plug in USB":!controllerConnected?"MAX3421E unavailable: SPI revision failed":
      initStage==4?"MAX3421E oscillator timeout; SPI probe passed":
      initStage==2?"MAX3421E host SPI revision failed":
      "MAX3421E host stack startup failed; see Serial";
    Serial.printf("[usb controller] revision=0x%02X | SPI %s | host %s | VBUS unverified\n",
                  controllerRevision,controllerConnected?"responding":"unavailable",ready?"started":"unavailable");
    Serial.println("[usb enumeration] "+status);
  }
  if(!ready) return;
  static uint32_t lastBusDiagnostic=0;
  if(millis()-lastBusDiagnostic>=2000) {
    lastBusDiagnostic=millis();
    const int irq=digitalRead(9);
    const uint8_t hirq=readRegister(0xc8),hien=readRegister(0xd0),
      mode=readRegister(0xd8),hrsl=readRegister(0xf8),cpuctl=readRegister(0x80);
    Serial.printf("[usb bus] IRQ9=%d HIRQ=0x%02X HIEN=0x%02X MODE=0x%02X HRSL=0x%02X CPUCTL=0x%02X mounted=%u | VBUS unverified\n",
                  irq,hirq,hien,mode,hrsl,cpuctl,present?1u:0u);
  }
  // All host SPI and callbacks run here, never in a background SPI interrupt.
  // Service actual controller flags periodically as well as IRQ9. A missed or
  // disconnected IRQ line must not silently prevent connection processing.
  // The driver reads its real HIRQ/HIEN flags; this does not invent an event.
  static uint32_t lastHostService=0;
  if(irqEnabled && (digitalRead(9)==LOW || millis()-lastHostService>=2)) {
    lastHostService=millis();
    // A removed controller can return all-one interrupt bytes. Do not hand
    // those to the driver as real receive/transfer events.
    if(!checkController()) return;
    tuh_int_handler(1,false);
  }
  tuh_task_ext(0,false);
  if(present && !identified && millis()-mountedAt>3000) finishIdentity(false);
}
}

extern "C" {
void ztusb_max3421_init_stage(uint8_t stage,uint8_t value) {
  // Register readbacks are supplementary evidence, not startup transitions.
  // Preserve stage 4 (oscillator timeout) when stages 9-11 print afterwards.
  if(stage<=6) UsbInspector::initStage=stage;
  switch(stage) {
    case 1: Serial.println("[usb init] entered MAX3421E driver"); break;
    case 2: Serial.printf("[usb init] driver revision=0x%02X\n",value); break;
    case 3: Serial.println("[usb init] waiting for OSCOK after chip reset"); break;
    case 4: Serial.printf("[usb init] OSCOK timeout after 100 ms | USBIRQ=0x%02X\n",value); break;
    case 5: Serial.println("[usb init] MAX3421E driver started"); break;
    case 6: Serial.println("[usb init] holding CHIPRES for at least 1 ms before oscillator restart"); break;
    case 7: Serial.printf("[usb init] USBCTL reset asserted: wrote 0x20, read 0x%02X\n",value); break;
    case 8: Serial.printf("[usb init] USBCTL reset released: wrote 0x00, read 0x%02X\n",value); break;
    case 9: Serial.printf("[usb init] timeout PINCTL=0x%02X (expected 0x18)\n",value); break;
    case 10: Serial.printf("[usb init] timeout REVISION=0x%02X\n",value); break;
    case 11: Serial.printf("[usb init] timeout USBCTL=0x%02X (CHIPRES=%u PWRDOWN=%u)\n",value,(value>>5)&1,(value>>4)&1); break;
  }
}
void tuh_max3421_spi_cs_api(uint8_t,bool active) {
  if(active) { SPI.beginTransaction(SPISettings(UsbInspector::MAX_SPI_HZ,MSBFIRST,SPI_MODE0)); digitalWrite(10,LOW); }
  else { digitalWrite(10,HIGH); SPI.endTransaction(); }
}
bool tuh_max3421_spi_xfer_api(uint8_t,const uint8_t *tx,uint8_t *rx,size_t count) {
  SPI.transferBytes(tx,rx,count); return true;
}
void tuh_max3421_int_api(uint8_t,bool enabled) { UsbInspector::irqEnabled=enabled; }
void tuh_enum_descriptor_device_cb(uint8_t daddr,const tusb_desc_device_t *desc) {
  Serial.printf("[usb enumerate] device descriptor address=%u VID=%04X PID=%04X class=%02X\n",
                daddr,desc->idVendor,desc->idProduct,desc->bDeviceClass);
  if(!UsbInspector::present) UsbInspector::status="USB descriptor received; configuring device";
}
bool tuh_enum_descriptor_configuration_cb(uint8_t daddr,uint8_t,const tusb_desc_configuration_t *config) {
  using namespace UsbInspector;
  Serial.printf("[usb enumerate] configuration address=%u bytes=%u interfaces=%u\n",
                daddr,config->wTotalLength,config->bNumInterfaces);
  tuh_bus_info_t bus={}; tuh_bus_info_get(daddr,&bus);
  if(present || bus.hub_addr) { accessGranted=false; feedback=UsbCardFeedback::Denied; status="Denied: hubs / multiple devices unsupported"; return false; }
  configurationLength=0;
  if(config->wTotalLength<=sizeof(configuration) && config->wTotalLength>=sizeof(*config)) {
    configurationLength=config->wTotalLength; memcpy(configuration,config,configurationLength);
  }
  if(!configurationLength) { status="Denied: unsupported USB configuration"; return false; }
  for(uint16_t pos=0;pos<configurationLength;) {
    const uint8_t len=configuration[pos];
    if(len<2 || pos+len>configurationLength) { status="Denied: invalid USB descriptor"; return false; }
    if(configuration[pos+1]==TUSB_DESC_INTERFACE && len>=9 && configuration[pos+5]==TUSB_CLASS_HUB) {
      status="Denied: USB hubs unsupported; connect directly"; return false;
    }
    pos+=len;
  }
  return true;
}
void tuh_mount_cb(uint8_t daddr) {
  using namespace UsbInspector;
  // Only a directly attached device is supported, never a downstream hub.
  tuh_bus_info_t bus={}; tuh_bus_info_get(daddr,&bus);
  if(present || bus.hub_addr) { accessGranted=false; feedback=UsbCardFeedback::Denied; status="Denied: hubs / multiple devices unsupported"; return; }
  address=daddr; present=true; identified=approved=accessGranted=false;
  feedback=UsbCardFeedback::Waiting;
  ++generation; mountedAt=millis(); serial="";
  if(!tuh_descriptor_get_device_local(daddr,&descriptor)) { status="USB descriptor unavailable"; return; }
  vendorId=descriptor.idVendor; productId=descriptor.idProduct;
  char id[32]; snprintf(id,sizeof(id),"USB %04X:%04X",descriptor.idVendor,descriptor.idProduct); identity=id;
  status="Reading USB identity: wait then tap card";
  memset(stringBuffer,0,sizeof(stringBuffer));
  if(!descriptor.iSerialNumber || !tuh_descriptor_get_string_langid(daddr,stringBuffer,sizeof(stringBuffer),languageDone,generation)) finishIdentity(false);
}
void tuh_umount_cb(uint8_t daddr) {
  using namespace UsbInspector;
  if(daddr!=address) return;
  present=identified=approved=accessGranted=false; ++generation;
  feedback=UsbCardFeedback::Waiting;
  address=0; configurationLength=0; identity=serial=""; status="USB removed: access revoked";
  vendorId=productId=0;
  Serial.println("[usb] "+status);
}
}
