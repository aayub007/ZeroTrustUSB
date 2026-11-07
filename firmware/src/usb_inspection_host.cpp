// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
#include "arduino/ports/esp32/tusb_config_esp32.h"
#include <Adafruit_TinyUSB.h>
#include <SPI.h>
#include "host/hcd.h"
#include "usb_inspection_host.h"
#include "inspection_budget.h"

namespace InspectionHost {
bool ready=false,present=false;
uint16_t vid=0,pid=0;
String failure,manufacturer,product,serial,descriptorSummary;
String busSummary="Host bus has not been sampled";
static uint32_t busSampleAt=0;
static volatile uint32_t eventCount=0;
static volatile bool attachObserved=false;
static bool irqEnabled=false;
static uint32_t generation=0,lastPoll=0;
static uint8_t address=0,stringStage=0;
static uint16_t language=0x0409,stringBuffer[128];
static tusb_desc_device_t device;
static bool stringBusy=false;
static uint8_t initFailure=0;
uint8_t reg(uint8_t r) {
  digitalWrite(6,HIGH);digitalWrite(8,HIGH);
  SPI.beginTransaction(SPISettings(4000000,MSBFIRST,SPI_MODE0));
  digitalWrite(10,LOW);SPI.transfer(r);const uint8_t v=SPI.transfer(0);
  digitalWrite(10,HIGH);SPI.endTransaction();return v;
}
void snapshot() {
  if(!ready) return;
  const uint8_t hirq=reg(0xC8),hien=reg(0xD0),mode=reg(0xD8),hrsl=reg(0xF8);
  char b[200];
  snprintf(b,sizeof(b),"IRQ9=%d HIRQ=%02X HIEN=%02X MODE=%02X HRSL=%02X J=%u K=%u host-connected=%u attach-event=%u events=%lu",
    digitalRead(9),hirq,hien,mode,hrsl,(hrsl>>7)&1,(hrsl>>6)&1,(mode>>3)&1,attachObserved?1:0,(unsigned long)eventCount);
  busSummary=b;Serial.printf("[USB bus] %s\n",b);
}
String timeoutReason() {
  snapshot();
  const String phase=vid?"Device descriptor received, but configuration did not complete":
    attachObserved?"USB attach detected, but no device descriptor received":"No USB attach event reported by MAX3421E; check PORT1 data path and receiver power";
  return "USB enumeration timeout after 10 seconds: "+phase+" | "+busSummary;
}
bool begin() {
  failure="";manufacturer=product=serial=descriptorSummary="";
  present=false;vid=pid=0;address=0;stringStage=0;stringBusy=false;++generation;initFailure=0;
  eventCount=0;attachObserved=false;busSampleAt=millis()-500;busSummary="Starting USB host";
  tuh_configure_param_t cfg={};cfg.max3421.max_nak=1;cfg.max3421.pinctl=0x08;
  const tusb_rhport_init_t init={.role=TUSB_ROLE_HOST,.speed=TUSB_SPEED_FULL};
  ready=tuh_configure(1,TUH_CFGID_MAX3421,&cfg) && tusb_init(1,&init);
  if(!ready) failure=initFailure==4?"MAX3421E host initialization: oscillator timeout":"MAX3421E host initialization failed";
  return ready;
}
void stop() {
  ++generation;stringBusy=false;address=0;
  if(tuh_rhport_is_active(1)) tuh_deinit(1);
  ready=false;irqEnabled=false;
}
static String text(tuh_xfer_t *x) {
  if(x->result!=XFER_RESULT_SUCCESS || x->actual_len<2) return "Unavailable (string transfer failed)";
  const unsigned bytes=stringBuffer[0]&255;
  if((stringBuffer[0]>>8)!=TUSB_DESC_STRING || bytes<2 || bytes>x->actual_len || bytes>sizeof(stringBuffer) || bytes%2) return "Unavailable (invalid string descriptor)";
  String out;
  for(unsigned i=1;i<bytes/2;++i) { const uint16_t c=stringBuffer[i];if(c>=32 && c<127) out+=char(c);else out+='?'; }
  return out;
}
static void stringDone(tuh_xfer_t *x) {
  if(x->user_data!=generation || x->daddr!=address || !ready) return;
  stringBusy=false;
  if(stringStage==0) {
    if(x->result==XFER_RESULT_SUCCESS && x->actual_len>=4 && (stringBuffer[0]>>8)==TUSB_DESC_STRING && (stringBuffer[0]&255)>=4) language=stringBuffer[1];
    else { manufacturer=product=serial="Unavailable (language descriptor failed)";stringStage=4;return; }
  } else {
    const String value=text(x);
    if(stringStage==1) manufacturer=value;else if(stringStage==2) product=value;else serial=value;
    Serial.printf("[USB descriptor] %s: %s\n",stringStage==1?"manufacturer":stringStage==2?"product":"serial",value.c_str());
  }
  ++stringStage;
}
void poll() {
  if(!ready) return;
  if(uint32_t(millis()-lastPoll)>=2) {
    lastPoll=millis();const uint8_t rev=reg(0x90);
    if(rev!=1 && rev!=0x12 && rev!=0x13) { failure="MAX3421E SPI communication lost";return; }
    if(irqEnabled) tuh_int_handler(1,false);
  }
  tuh_task_ext(0,false);
  if(uint32_t(millis()-busSampleAt)>=500) { busSampleAt=millis();snapshot(); }
  if(!present || stringBusy || stringStage>=4 || !failure.isEmpty()) return;
  memset(stringBuffer,0,sizeof(stringBuffer));
  const uint8_t index=stringStage==1?device.iManufacturer:stringStage==2?device.iProduct:device.iSerialNumber;
  if(stringStage && !index) {
    if(stringStage==1) manufacturer="Not supplied";else if(stringStage==2) product="Not supplied";else serial="Not supplied";
    ++stringStage;return;
  }
  stringBusy=stringStage==0?tuh_descriptor_get_string_langid(address,stringBuffer,sizeof(stringBuffer),stringDone,generation):
    tuh_descriptor_get_string(address,index,language,stringBuffer,sizeof(stringBuffer),stringDone,generation);
}
}
extern "C" {
void tuh_event_hook_cb(uint8_t,uint32_t eventid,bool) {
  ++InspectionHost::eventCount;
  if(eventid==HCD_EVENT_DEVICE_ATTACH) InspectionHost::attachObserved=true;
}
void ztusb_max3421_init_stage(uint8_t stage,uint8_t value) {
  if(stage==4) InspectionHost::initFailure=4;
  Serial.printf("[USB host init] stage=%u value=0x%02X\n",stage,value);
}
void tuh_max3421_spi_cs_api(uint8_t,bool active) {
  if(active) {
    digitalWrite(6,HIGH);digitalWrite(8,HIGH);
    SPI.beginTransaction(SPISettings(4000000,MSBFIRST,SPI_MODE0));digitalWrite(10,LOW);
  } else { digitalWrite(10,HIGH);SPI.endTransaction(); }
}
bool tuh_max3421_spi_xfer_api(uint8_t,const uint8_t *tx,uint8_t *rx,size_t n) { SPI.transferBytes(tx,rx,n);return true; }
void tuh_max3421_int_api(uint8_t,bool enabled) { InspectionHost::irqEnabled=enabled; }
void tuh_enum_descriptor_device_cb(uint8_t,const tusb_desc_device_t *d) {
  using namespace InspectionHost;vid=d->idVendor;pid=d->idProduct;device=*d;
  Serial.printf("[USB descriptor] VID=%04X PID=%04X bcdUSB=%04X class=%02X subclass=%02X protocol=%02X configurations=%u\n",vid,pid,d->bcdUSB,d->bDeviceClass,d->bDeviceSubClass,d->bDeviceProtocol,d->bNumConfigurations);
  char b[100];snprintf(b,sizeof(b),"VID=%04X PID=%04X USB=%04X class=%02X configurations=%u",vid,pid,d->bcdUSB,d->bDeviceClass,d->bNumConfigurations);descriptorSummary=b;
  if(d->bDeviceClass==TUSB_CLASS_HUB) failure="USB hubs are unsupported in this single-device test";
}
bool tuh_enum_descriptor_configuration_cb(uint8_t,uint8_t,const tusb_desc_configuration_t *c) {
  using namespace InspectionHost;
  Serial.printf("[USB descriptor] configuration=%u bytes=%u interfaces=%u requested=%u mA\n",c->bConfigurationValue,c->wTotalLength,c->bNumInterfaces,unsigned(c->bMaxPower)*2);
  if(!failure.isEmpty()) return false;
  if(!InspectionBudget::permitsUsbConfiguration(c->bMaxPower)) { failure="Configuration requests "+String(unsigned(c->bMaxPower)*2)+" mA; nominal test budget is "+String(InspectionBudget::MILLIAMPS)+" mA";return false; }
  if(c->wTotalLength<sizeof(*c) || c->wTotalLength>256) { failure="Unsupported configuration descriptor length";return false; }
  const uint8_t *data=reinterpret_cast<const uint8_t*>(c);
  for(unsigned pos=0;pos<c->wTotalLength;) {
    const uint8_t length=data[pos];
    if(length<2 || pos+length>c->wTotalLength) { failure="Malformed USB descriptor length";return false; }
    if(data[pos+1]==TUSB_DESC_INTERFACE && length>=9) {
      Serial.printf("[USB descriptor] interface=%u class=%02X subclass=%02X protocol=%02X\n",data[pos+2],data[pos+5],data[pos+6],data[pos+7]);
      if(data[pos+5]==TUSB_CLASS_HUB) { failure="USB hub interface unsupported";return false; }
    }
    pos+=length;
  }
  return true;
}
void tuh_mount_cb(uint8_t daddr) {
  using namespace InspectionHost;
  if(present) { failure="Multiple USB devices unsupported";return; }
  tuh_bus_info_t bus={};tuh_bus_info_get(daddr,&bus);
  if(bus.hub_addr) { failure="Downstream hub device unsupported";return; }
  address=daddr;present=true;stringStage=0;stringBusy=false;
  Serial.printf("[USB inspection] Enumerated VID=%04X PID=%04X; PORT1 only, no computer access\n",vid,pid);
}
void tuh_umount_cb(uint8_t daddr) {
  using namespace InspectionHost;
  if(daddr==address && ready) { present=false;++generation;failure="USB device disconnected"; }
}
}
