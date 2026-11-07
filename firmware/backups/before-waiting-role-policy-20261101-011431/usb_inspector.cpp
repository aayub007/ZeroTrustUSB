// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
// Use the library's ESP32 host configuration before the core's older TinyUSB.
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Adafruit_TinyUSB.h>
#include <SPI.h>
#include <Preferences.h>
#include <mbedtls/sha256.h>
#include "usb_inspector.h"
#include "usb_access_policy.h"
#include "inspection_budget.h"
extern bool usbConditionsAllow();
extern void blockUsbOutputs();
extern void logEvent(const char *kind,const String &message);
extern String quote(const String &s);

namespace UsbInspector {
bool ready=false, present=false, identified=false, approved=false, accessGranted=false;
bool controllerConnected=false;
uint8_t controllerRevision=0;
uint16_t vendorId=0, productId=0;
String identity, serial, status="MAX3421E starting";
UsbCardFeedback feedback=UsbCardFeedback::Waiting;
AuthorizationMachine session;
String manufacturer, product;
bool persistentIdentity=false;
static bool irqEnabled=false, attempted=false, storageReady=false;
static uint8_t address=0;
static uint32_t generation=0, mountedAt=0;
static tusb_desc_device_t descriptor;
static uint8_t configuration[256];
static uint16_t configurationLength=0;
static uint16_t stringBuffer[128];
static uint8_t approvals[16][32]={};
static uint8_t approvalCount=0;
static uint8_t disabled[16][32]={};
static uint8_t disabledCount=0;
static bool hashDisabled(const uint8_t *hash) {
  for(unsigned i=0;i<disabledCount;++i) if(!memcmp(hash,disabled[i],32)) return true;
  return false;
}
bool registryReady() { return storageReady; }
static uint8_t digest[32];
static uint16_t languageId=0x0409;
static bool identityBusy=false, metadataStarted=false;
static void readManufacturer();
struct RecordMetadata { uint8_t hash[32]={}; uint16_t vid=0,pid=0; char serial[64]={},manufacturer[64]={},product[64]={}; };
static RecordMetadata metadata[16];
String fingerprint() {
  if(!persistentIdentity) return "";
  char out[65]; for(unsigned i=0;i<32;++i) snprintf(out+2*i,3,"%02x",digest[i]); return out;
}
void syncSession() {
  accessGranted=session.granted();
  feedback=session.state==AccessState::Denied || session.state==AccessState::Fault?UsbCardFeedback::Denied:
    session.granted()?(session.role==AccessRole::EmployeeCard?UsbCardFeedback::Employee:UsbCardFeedback::Admin):UsbCardFeedback::Waiting;
  if(session.present || session.state==AccessState::Fault || session.state==AccessState::Denied) status=session.reason;
  static uint32_t last=0;
  if(last!=session.sequence) {
    last=session.sequence;
    logEvent("authorization",String(session.name())+": "+session.reason+" | "+session.roleName()+" "+session.actor+" | inspection-only; computer passthrough unavailable");
  }
}
String recordsJson() {
  String out="[";
  for(unsigned i=0;i<approvalCount;++i) {
    if(i) out+=',';
    char hash[65]; for(unsigned j=0;j<32;++j) snprintf(hash+j*2,3,"%02x",approvals[i][j]);
    const bool haveMetadata=!memcmp(metadata[i].hash,approvals[i],32);
    out+="{\"fingerprint\":"+quote(hash)+",\"enabled\":"+String(hashDisabled(approvals[i])?"false":"true")+",\"vid\":"+(haveMetadata?String(metadata[i].vid):String("null"))+",\"pid\":"+(haveMetadata?String(metadata[i].pid):String("null"))+
      ",\"serial\":"+quote(metadata[i].serial)+",\"manufacturer\":"+quote(metadata[i].manufacturer)+",\"product\":"+quote(metadata[i].product)+"}";
  }
  return out+"]";
}
bool approveCurrent(AccessRole role,const String &actor,uint32_t token) {
  // The approval must arrive before the deadline. NVS may finish slightly later;
  // evaluate the authorization against this accepted command time, not a new timeout.
  const uint32_t acceptedAt=millis();
  session.tick(acceptedAt);
  if(token!=session.insertion || session.state!=AccessState::PendingAdmin || session.faultActive || !present || !identified) return false;
  if(!usbConditionsAllow()) { session.fault("Light unavailable, stale or tamper active",millis()); syncSession(); return false; }
  if(role!=AccessRole::AdminCard && role!=AccessRole::DashboardAdmin) return false;
  if(!persistentIdentity) { session.deny("USB has no usable serial fingerprint; persistent approval refused",millis()); syncSession(); return false; }
  if(hashDisabled(digest)) { session.deny("USB approval disabled by administrator",millis());syncSession();return false; }
  if(!storageReady) { session.deny("USB approval storage unavailable",millis());syncSession();return false; }
  // An administrator may have manually added this real fingerprint while its
  // insertion was pending. Reuse it rather than storing a duplicate record.
  for(unsigned i=0;i<approvalCount;++i) if(!memcmp(approvals[i],digest,32)) {
    approved=true;const bool granted=session.authorize(role,actor.c_str(),token,acceptedAt,true);syncSession();return granted;
  }
  if(!storageReady || approvalCount>=16) { session.deny("USB approval registry unavailable or full",millis()); syncSession(); return false; }
  Preferences p; if(!p.begin("ztusb-usb",false)) { session.deny("USB approval storage unavailable",millis()); syncSession(); return false; }
  memcpy(approvals[approvalCount],digest,32);
  const size_t length=(approvalCount+1)*32;
  const bool saved=p.putBytes("approved",approvals,length)==length;
  if(saved) {
    auto &m=metadata[approvalCount]; memcpy(m.hash,digest,32); m.vid=vendorId; m.pid=productId;
    serial.toCharArray(m.serial,sizeof(m.serial)); manufacturer.toCharArray(m.manufacturer,sizeof(m.manufacturer)); product.toCharArray(m.product,sizeof(m.product));
    p.putBytes("metadata",metadata,sizeof(metadata));
    ++approvalCount; approved=true;
  }
  p.end();
  if(!saved) { session.deny("USB approval save failed; access blocked",millis()); syncSession(); return false; }
  if(!usbConditionsAllow()) { session.fault("Light unavailable, stale or tamper active",millis()); syncSession(); return false; }
  const bool granted=session.authorize(role,actor.c_str(),token,acceptedAt,true);
  logEvent("usb-management","Persisted USB approval "+fingerprint()+" by "+actor);
  syncSession(); return granted;
}
bool rejectCurrent(uint32_t token,const char *reason) {
  session.tick(millis());
  if(token!=session.insertion || !session.present || !session.pending() || session.faultActive) return false;
  session.deny(reason,millis()); syncSession(); return true;
}
bool removeApproval(const String &hash) {
  int index=-1;
  for(unsigned i=0;i<approvalCount;++i) {
    char h[65]; for(unsigned j=0;j<32;++j) snprintf(h+2*j,3,"%02x",approvals[i][j]);
    if(hash==h) index=i;
  }
  if(index<0 || !storageReady) return false;
  static uint8_t next[16][32]; memcpy(next,approvals,sizeof(next));
  for(unsigned i=index;i+1<approvalCount;++i) memcpy(next[i],next[i+1],32);
  Preferences p; if(!p.begin("ztusb-usb",false)) return false;
  const size_t bytes=(approvalCount-1)*32;
  // NVS zero-length writes are represented by removal; check its result.
  const bool saved=bytes?p.putBytes("approved",next,bytes)==bytes:p.remove("approved");
  if(saved) {
    memcpy(approvals,next,sizeof(next)); --approvalCount;
    for(unsigned i=index;i<approvalCount;++i) metadata[i]=metadata[i+1];
    metadata[approvalCount]=RecordMetadata(); p.putBytes("metadata",metadata,sizeof(metadata));
  }
  p.end();
  if(saved) {
    if(hash==fingerprint()) { approved=session.known=false; session.deny("USB approval revoked; unplug and reconnect",millis()); }
    logEvent("usb-management","Administrator revoked USB approval "+hash); syncSession();
  }
  return saved;
}
bool manageApproval(const String &operation,const String &hash,uint16_t vid,uint16_t pid,
                    const String &serialText,const String &maker,const String &productText,bool enabled) {
  if(!storageReady || hash.length()!=64) return false;
  uint8_t bytes[32];
  for(unsigned i=0;i<64;++i) if(!isxdigit((unsigned char)hash[i])) return false;
  for(unsigned i=0;i<32;++i) bytes[i]=strtoul(hash.substring(i*2,i*2+2).c_str(),nullptr,16);
  int index=-1;for(unsigned i=0;i<approvalCount;++i) if(!memcmp(bytes,approvals[i],32)) index=i;
  if(operation=="remove") return index>=0 && removeApproval(hash);
  if(operation=="add") {
    if(!enabled || index>=0 || approvalCount>=16 || serialText.length()>63 || maker.length()>63 || productText.length()>63) return false;
    Preferences p;if(!p.begin("ztusb-usb",false)) return false;
    memcpy(approvals[approvalCount],bytes,32);
    const size_t size=(approvalCount+1)*32;
    const bool saved=p.putBytes("approved",approvals,size)==size;
    if(saved) {
      auto &m=metadata[approvalCount];m=RecordMetadata();memcpy(m.hash,bytes,32);m.vid=vid;m.pid=pid;
      serialText.toCharArray(m.serial,64);maker.toCharArray(m.manufacturer,64);productText.toCharArray(m.product,64);
      ++approvalCount;p.putBytes("metadata",metadata,sizeof(metadata));
    }
    p.end();if(saved) logEvent("usb-management","Administrator added saved descriptor fingerprint "+hash+"; no insertion/access event");
    return saved;
  }
  if(operation!="update" || index<0) return false;
  static uint8_t nextDisabled[16][32];memcpy(nextDisabled,disabled,sizeof(disabled));
  unsigned count=disabledCount;int at=-1;
  for(unsigned i=0;i<count;++i) if(!memcmp(bytes,nextDisabled[i],32)) at=i;
  if(enabled && at>=0) { for(unsigned i=at;i+1<count;++i) memcpy(nextDisabled[i],nextDisabled[i+1],32);--count; }
  if(!enabled && at<0) { if(count>=16) return false;memcpy(nextDisabled[count++],bytes,32); }
  Preferences p;if(!p.begin("ztusb-usb",false)) return false;
  const bool saved=count?p.putBytes("disabled",nextDisabled,count*32)==count*32:!p.isKey("disabled") || p.remove("disabled");
  p.end();if(!saved) return false;
  memcpy(disabled,nextDisabled,sizeof(disabled));disabledCount=count;
  if(!enabled && hash==fingerprint()) { approved=false;session.known=false;session.deny("USB approval disabled; reconnect after admin enables it",millis());syncSession(); }
  logEvent("usb-management",String("USB record ")+(enabled?"enabled ":"disabled ")+hash);return true;
}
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
  blockUsbOutputs();
  session.detach(millis()); session.fault(status.c_str(),millis()); syncSession();
  Serial.println("[usb] "+status);
  return false;
}
void begin() {
  pinMode(9,INPUT_PULLUP);
  digitalWrite(4,LOW); pinMode(4,OUTPUT);
  Preferences p;
  storageReady=p.begin("ztusb-usb",false);
  if(storageReady) {
    const size_t size=p.isKey("approved")?p.getBytesLength("approved"):0;
    storageReady=size<=sizeof(approvals) && size%32==0;
    if(storageReady && size) storageReady=p.getBytes("approved",approvals,size)==size;
    if(storageReady) approvalCount=size/32;
    const size_t disabledSize=p.isKey("disabled")?p.getBytesLength("disabled"):0;
    storageReady=storageReady && disabledSize<=sizeof(disabled) && disabledSize%32==0;
    if(storageReady && disabledSize) storageReady=p.getBytes("disabled",disabled,disabledSize)==disabledSize;
    if(storageReady) disabledCount=disabledSize/32;
    if(p.isKey("metadata") && p.getBytesLength("metadata")==sizeof(metadata)) {
      p.getBytes("metadata",metadata,sizeof(metadata));
      for(unsigned i=0;i<16;++i) {
        auto &m=metadata[i]; m.serial[63]=m.manufacturer[63]=m.product[63]=0;
        if(i>=approvalCount || memcmp(m.hash,approvals[i],32)) m=RecordMetadata();
      }
    }
    p.end();
  }
}
void revoke(const char *reason) {
  if(session.granted()) { session.deny(reason,millis()); syncSession(); }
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
  persistentIdentity=validSerial && configurationLength;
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
  session.identify(approved,persistentIdentity,millis()); syncSession();
  if(!storageReady) { session.deny("USB approval registry unavailable or invalid",millis());syncSession(); }
  else if(persistentIdentity && hashDisabled(digest)) { approved=false;session.deny("USB approval disabled by administrator",millis());syncSession(); }
  Serial.printf("[usb] %s | %s\n",identity.c_str(),status.c_str());
  readManufacturer();
}
static String displayString(tuh_xfer_t *xfer) {
  if(xfer->result!=XFER_RESULT_SUCCESS || xfer->actual_len<4) return "";
  unsigned length=stringBuffer[0]&255;
  if(length<4 || length>xfer->actual_len || length>sizeof(stringBuffer) || length%2 || (stringBuffer[0]>>8)!=TUSB_DESC_STRING) return "";
  String value;
  for(unsigned i=1;i<length/2 && value.length()<90;++i) {
    uint16_t c=stringBuffer[i];
    if(c<32 || c==127) continue;
    if(c<128) value+=char(c);
    else if(c<2048) { value+=char(0xc0|(c>>6)); value+=char(0x80|(c&63)); }
    else if(c<0xd800 || c>0xdfff) { value+=char(0xe0|(c>>12)); value+=char(0x80|((c>>6)&63)); value+=char(0x80|(c&63)); }
    else value+='?';
  }
  return value;
}
static void productDone(tuh_xfer_t *xfer) {
  if(xfer->user_data!=generation || xfer->daddr!=address || !present) return;
  product=displayString(xfer);
}
static void readProduct() {
  memset(stringBuffer,0,sizeof(stringBuffer));
  if(descriptor.iProduct) tuh_descriptor_get_product_string(address,languageId,stringBuffer,sizeof(stringBuffer),productDone,generation);
}
static void manufacturerDone(tuh_xfer_t *xfer) {
  if(xfer->user_data!=generation || xfer->daddr!=address || !present) return;
  manufacturer=displayString(xfer); readProduct();
}
static void readManufacturer() {
  if(identityBusy || metadataStarted || !present) return;
  metadataStarted=true;
  memset(stringBuffer,0,sizeof(stringBuffer));
  if(!descriptor.iManufacturer || !tuh_descriptor_get_manufacturer_string(address,languageId,stringBuffer,sizeof(stringBuffer),manufacturerDone,generation)) readProduct();
}
static void serialDone(tuh_xfer_t *xfer) {
  if(xfer->user_data!=generation || xfer->daddr!=address) return;
  identityBusy=false;
  if(identified) { readManufacturer(); return; }
  finishIdentity(xfer->result==XFER_RESULT_SUCCESS && xfer->actual_len>=(stringBuffer[0]&0xff));
}
static void languageDone(tuh_xfer_t *xfer) {
  if(xfer->user_data!=generation || xfer->daddr!=address) return;
  identityBusy=false;
  if(identified) { readManufacturer(); return; }
  if(xfer->result!=XFER_RESULT_SUCCESS || xfer->actual_len<4 ||
     (stringBuffer[0]>>8)!=TUSB_DESC_STRING || (stringBuffer[0]&0xff)<4) { finishIdentity(false); return; }
  const uint16_t language=languageId=stringBuffer[1]; memset(stringBuffer,0,sizeof(stringBuffer));
  identityBusy=descriptor.iSerialNumber && tuh_descriptor_get_serial_string(address,language,stringBuffer,sizeof(stringBuffer),serialDone,generation);
  if(!identityBusy) finishIdentity(false);
}
void card(bool admin,bool employee,bool conditionsAllow,const String &actor) {
  session.tick(millis());
  if(session.faultActive) { syncSession(); return; }
  if(!usbConditionsAllow()) session.fault("Light unavailable, stale or tamper active",millis());
  if(!conditionsAllow || session.faultActive) { syncSession(); return; }
  if(session.granted() && !admin && !employee) {
    session.deny("Invalid or revoked RFID card; access revoked",millis()); syncSession(); return;
  }
  if(!session.present || !session.pending()) return;
  if(session.state==AccessState::PendingAdmin && admin) { approveCurrent(AccessRole::AdminCard,actor,session.insertion); return; }
  if(session.state==AccessState::PendingEmployee && employee) {
    session.authorize(AccessRole::EmployeeCard,actor.c_str(),session.insertion,millis()); syncSession(); return;
  }
  session.deny(session.state==AccessState::PendingEmployee && admin?"Employee card required; admin is not employee verification":
    employee?"Admin approval required; employee cannot enroll USB":"Invalid or revoked RFID card",millis());
  syncSession();
  return;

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
  session.tick(millis()); syncSession();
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
  if(active) { digitalWrite(6,HIGH);digitalWrite(8,HIGH);SPI.beginTransaction(SPISettings(UsbInspector::MAX_SPI_HZ,MSBFIRST,SPI_MODE0)); digitalWrite(10,LOW); }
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
  if(present || bus.hub_addr) { session.deny("Denied: hubs / multiple devices unsupported",millis()); syncSession(); return false; }
  if(!InspectionBudget::permitsUsbConfiguration(config->bMaxPower)) { session.deny("USB configuration exceeds nominal 500mA descriptor budget",millis());syncSession();return false; }
  configurationLength=0;
  if(config->wTotalLength<=sizeof(configuration) && config->wTotalLength>=sizeof(*config)) {
    configurationLength=config->wTotalLength; memcpy(configuration,config,configurationLength);
  }
  if(!configurationLength) { session.deny("Denied: unsupported USB configuration",millis()); syncSession(); return false; }
  for(uint16_t pos=0;pos<configurationLength;) {
    const uint8_t len=configuration[pos];
    if(len<2 || pos+len>configurationLength) { session.deny("Denied: invalid USB descriptor",millis()); syncSession(); return false; }
    if(configuration[pos+1]==TUSB_DESC_INTERFACE && len>=9 && configuration[pos+5]==TUSB_CLASS_HUB) {
      session.deny("Denied: USB hubs unsupported; connect directly",millis()); syncSession(); return false;
    }
    pos+=len;
  }
  return true;
}
void tuh_mount_cb(uint8_t daddr) {
  using namespace UsbInspector;
  // Only a directly attached device is supported, never a downstream hub.
  tuh_bus_info_t bus={}; tuh_bus_info_get(daddr,&bus);
  if(present || bus.hub_addr) { session.deny("Denied: hubs / multiple devices unsupported",millis()); syncSession(); return; }
  address=daddr; present=true; identified=approved=accessGranted=false;
  session.attach(millis()); persistentIdentity=false; manufacturer=product="";
  identityBusy=metadataStarted=false; languageId=0x0409;
  feedback=UsbCardFeedback::Waiting;
  ++generation; mountedAt=millis(); serial="";
  if(!tuh_descriptor_get_device_local(daddr,&descriptor)) { status="USB descriptor unavailable"; return; }
  vendorId=descriptor.idVendor; productId=descriptor.idProduct;
  char id[32]; snprintf(id,sizeof(id),"USB %04X:%04X",descriptor.idVendor,descriptor.idProduct); identity=id;
  status="Reading USB identity: wait then tap card";
  memset(stringBuffer,0,sizeof(stringBuffer));
  identityBusy=tuh_descriptor_get_string_langid(daddr,stringBuffer,sizeof(stringBuffer),languageDone,generation);
  if(!identityBusy) finishIdentity(false);
}
void tuh_umount_cb(uint8_t daddr) {
  using namespace UsbInspector;
  if(daddr!=address) return;
  present=identified=approved=accessGranted=false; ++generation;
  session.detach(millis()); persistentIdentity=false;
  feedback=UsbCardFeedback::Waiting;
  address=0; configurationLength=0; identity=serial=""; status="USB removed: access revoked";
  vendorId=productId=0;
  Serial.println("[usb] "+status);
}
}
