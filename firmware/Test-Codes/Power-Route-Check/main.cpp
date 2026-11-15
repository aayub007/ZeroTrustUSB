// ZeroTrustUSB: developed with ChatGPT assistance.
// Read-only limiter diagnosis; MAX3421E completely disconnected, no USB routing.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <ctype.h>
#include <string.h>

namespace {
constexpr uint8_t OE=41, SELECT=40, EN=6, FLT=7, PR1=21, ST=47;
constexpr uint8_t SDA_PIN=4, SCL_PIN=5, MCP_ADDRESS=0x2F, INA_ADDRESS=0x40;
constexpr uint16_t INA_CONFIG=0x3E1F, INA_CAL=0x1000;
constexpr uint32_t SAMPLE_MS=250, STALE_MS=1000, RETRY_MS=2000, INA_SETTLE_MS=20;
// No verified physical limit/approved target exists for this wiring/session.
// A register value or an old nominal model is NOT sufficient evidence.
constexpr bool LIMIT_CONFIGURATION_ESTABLISHED=false;
static_assert(!LIMIT_CONFIGURATION_ESTABLISHED,"This diagnostic must stay locked until configuration is explicitly established");
static_assert(OE!=EN && EN!=PR1 && SELECT!=EN,"Separate control pins");
Adafruit_INA219 ina219(INA_ADDRESS);
bool i2cReady=false, inaAck=false, mcpAck=false, inaReady=false;
bool sampleValid=false, hadSample=false, mcpRegistersValid=false;
uint32_t sampleAt=0, sampleAttemptAt=0, inaConfiguredAt=0, pollAt=0, mcpAt=0;
uint16_t busRaw=0, shuntRaw=0, currentRaw=0, powerRaw=0;
uint16_t mcpRegisters[4]={};
const uint8_t MCP_REGISTERS[]={0x00,0x02,0x04,0x05};
const char *sampleReason="No accepted conversion yet";
bool scanning=true, scanComplete=false;
uint8_t scanAddress=0x08, pollStage=0;
unsigned scanCount=0;
char command[32]={};
size_t commandLength=0;
bool discardCommand=false;

const char *level(int value) { return value==HIGH?"HIGH":"LOW"; }
const char *errorName(uint8_t code) {
  switch(code) {
    case 0:return "ACK";case 1:return "buffer/length error";
    case 2:return "address NACK";case 3:return "data NACK";
    case 5:return "timeout";default:return "bus error";
  }
}
void keepDisabled() {
  digitalWrite(OE,HIGH); // Always before EN LOW, including every command path.
  digitalWrite(EN,LOW);
}
void powerOff(const char *reason) {
  digitalWrite(OE,HIGH);
  const int before=digitalRead(OE);
  digitalWrite(EN,LOW);
  Serial.printf("[power] OFF requested: %s | OE_before_EN_LOW=%s | OE41=%s EN6=%s\n",
    reason,level(before),level(digitalRead(OE)),level(digitalRead(EN)));
  Serial.println("[power] GPIO levels do not prove physical isolation or output voltage.");
}
uint8_t probe(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission(true); // Address only: no register changes.
}
bool read16(uint8_t address,uint8_t selector,uint16_t &value) {
  Wire.beginTransmission(address);
  Wire.write(selector);
  uint8_t result=Wire.endTransmission(false);
  if(result) {
    Serial.printf("[I2C] 0x%02X select 0x%02X failed: %u (%s)\n",address,selector,result,errorName(result));
    return false;
  }
  const size_t count=Wire.requestFrom(uint16_t(address),size_t(2),true);
  if(count!=2) {
    while(Wire.available())Wire.read();
    Serial.printf("[I2C] 0x%02X selector 0x%02X READ FAILED: %u/2 bytes; no zero substituted\n",address,selector,unsigned(count));
    return false;
  }
  value=uint16_t(uint8_t(Wire.read()))<<8;
  value|=uint8_t(Wire.read());
  return true;
}
bool writeInaConfig(uint16_t config) {
  Wire.beginTransmission(INA_ADDRESS);
  Wire.write(uint8_t(0x00));Wire.write(uint8_t(config>>8));Wire.write(uint8_t(config));
  const uint8_t result=Wire.endTransmission(true);
  if(result)Serial.printf("[INA219] Config write failed: %u (%s)\n",result,errorName(result));
  return result==0;
}
void initializeIna() {
  inaReady=sampleValid=false;
  sampleReason="INA initialization not complete";
  if(!ina219.begin(&Wire)) { Serial.println("[INA219] Initialization FAILED; address ACK alone is not identity");return; }
  ina219.setCalibration_32V_2A(); // Existing preset; assumes standard 0.1 ohm shunt.
  uint16_t config=0,cal=0;
  if(!ina219.success() || !read16(INA_ADDRESS,0x00,config) || !read16(INA_ADDRESS,0x05,cal) || config!=0x399F || cal!=INA_CAL) {
    Serial.println("[INA219] Preset write/readback FAILED; values INVALID");return;
  }
  // Reuse power_chain bus ADC16x. No digital-pot or EEPROM writes.
  if(!writeInaConfig((config & ~INA219_CONFIG_BADCRES_MASK) | INA219_CONFIG_BADCRES_12BIT_16S_8510US) ||
      !read16(INA_ADDRESS,0x00,config) || !read16(INA_ADDRESS,0x05,cal) || config!=INA_CONFIG || cal!=INA_CAL) {
    Serial.println("[INA219] Averaging/configuration readback FAILED; values INVALID");return;
  }
  inaReady=true;inaConfiguredAt=millis();sampleReason="Waiting for conversion";
  Serial.printf("[INA219] Initialized 0x40 | CONFIG=0x%04X CAL=0x%04X | 32V/2A preset, 0.1 ohm assumption\n",config,cal);
  Serial.println("[INA219] Bus ADC16x + shunt12-bit; nominal cycle ~9.042ms, allow20ms settling; not accuracy verification.");
}
void invalidateSample(const char *reason) {
  sampleValid=false;inaReady=false;sampleReason=reason;
  keepDisabled();
  Serial.printf("[INA219] INVALID: %s; no fabricated measurement; output stays OFF\n",reason);
}
void serviceSample() {
  const uint32_t now=millis();
  if(!inaReady || scanning || uint32_t(now-inaConfiguredAt)<INA_SETTLE_MS || uint32_t(now-sampleAttemptAt)<SAMPLE_MS)return;
  sampleAttemptAt=now;
  uint16_t config=0,cal=0,bus=0,shunt=0,current=0,power=0;
  if(!read16(INA_ADDRESS,0x00,config) || !read16(INA_ADDRESS,0x05,cal) || !read16(INA_ADDRESS,0x02,bus)) {invalidateSample("configuration/bus I2C read failed");return;}
  if(config!=INA_CONFIG || cal!=INA_CAL){invalidateSample("configuration/calibration reset or changed");return;}
  if(bus&1){invalidateSample("math overflow OVF=1");return;}
  if(bus&4){invalidateSample("unexpected reserved bus bit2");return;}
  if(!(bus&2)) {sampleReason="No new CNVR conversion; timestamp not refreshed";return;}
  // Read power LAST, because reading it clears CNVR. Companion registers are
  // sequential, not a simultaneous hardware-latched measurement.
  if(!read16(INA_ADDRESS,0x01,shunt) || !read16(INA_ADDRESS,0x04,current) || !read16(INA_ADDRESS,0x03,power)) {invalidateSample("companion register I2C read failed");return;}
  busRaw=bus;shuntRaw=shunt;currentRaw=current;powerRaw=power;
  sampleAt=millis();sampleValid=hadSample=true;sampleReason="Accepted conversion";
}
void serviceScan() {
  if(!scanning || !i2cReady)return;
  // One address per loop. Never spend the whole scan waiting on a stuck bus.
  const uint8_t result=probe(scanAddress);
  if(result==0) {
    ++scanCount;
    Serial.printf("[scan] ACK 0x%02X%s; ACK alone does not identify a device\n",scanAddress,
      scanAddress==MCP_ADDRESS?" (expected MCP4561)":scanAddress==INA_ADDRESS?" (expected INA219)":"");
  } else if(result!=2) {
    Serial.printf("[scan] INCOMPLETE at 0x%02X: %u (%s); remaining addresses unchecked\n",scanAddress,result,errorName(result));
    scanning=false;return;
  }
  if(scanAddress==0x77){scanning=false;scanComplete=true;Serial.printf("[scan] Complete: %u ACK(s)\n",scanCount);}
  else ++scanAddress;
}
void serviceDevices() {
  const uint32_t now=millis();
  if(!i2cReady) {
    if(uint32_t(now-pollAt)<RETRY_MS)return;
    pollAt=now;i2cReady=Wire.begin(SDA_PIN,SCL_PIN,100000);
    if(i2cReady){Wire.setTimeOut(25);scanning=true;scanComplete=false;scanAddress=0x08;scanCount=0;Serial.println("[I2C] Initialization retry succeeded; starting incremental scan");}
    else Serial.println("[I2C] Initialization retry FAILED; output remains OFF");
    return;
  }
  if(scanning)return;
  if(pollStage==0) {
    if(uint32_t(now-pollAt)<RETRY_MS)return;
    pollAt=now;pollStage=1;
  }
  switch(pollStage) {
    case 1: {
      const uint8_t result=probe(MCP_ADDRESS);mcpAck=result==0;mcpRegistersValid=false;
      Serial.printf("[MCP4561] 0x2F %s (%u); identity/current limit NOT verified\n",errorName(result),result);
      pollStage=2;return;
    }
    case 2: {
      const uint8_t result=probe(INA_ADDRESS);inaAck=result==0;
      if(!inaAck){sampleValid=inaReady=false;sampleReason="INA219 address did not acknowledge";}
      Serial.printf("[INA219] 0x40 %s (%u)\n",errorName(result),result);
      pollStage=3;return;
    }
    case 3:
      if(inaAck && !inaReady)initializeIna();
      pollStage=mcpAck?4:0;return;
    default: {
      const uint8_t index=pollStage-4;
      // MCP4561 CC=11 (READ), no data payload. 0C/2C/4C/5C only.
      const uint8_t selector=uint8_t((MCP_REGISTERS[index]<<4)|0x0C);
      if(!read16(MCP_ADDRESS,selector,mcpRegisters[index])){pollStage=0;return;}
      if(index==3){mcpRegistersValid=true;mcpAt=millis();pollStage=0;}
      else ++pollStage;
      return;
    }
  }
}
void status() {
  const uint32_t now=millis();
  Serial.println("\n--- power_route_check STATUS ---");
  Serial.printf("[requested] Data=DISCONNECTED OE41=HIGH SELECT40=LOW | limiter=OFF EN6=LOW | TPS VIN1 PR1=HIGH\n");
  Serial.printf("[GPIO] OE41=%s SELECT40=%s EN6=%s PR1=%s | ST47 RAW=%s FLT7 RAW=%s\n",
    level(digitalRead(OE)),level(digitalRead(SELECT)),level(digitalRead(EN)),level(digitalRead(PR1)),level(digitalRead(ST)),level(digitalRead(FLT)));
  if(digitalRead(OE)!=HIGH || digitalRead(SELECT)!=LOW || digitalRead(EN)!=LOW || digitalRead(PR1)!=HIGH)
    Serial.println("[GPIO] REQUEST/READBACK MISMATCH: check wiring/contention; do not infer physical isolation.");
  Serial.printf("[I2C] bus=%s SDA4/SCL5 100kHz | scan=%s | MCP0x2F last ACK=%s INA0x40 last ACK=%s | INA initialized=%s | probe-cycle age=%lu ms\n",
    i2cReady?"initialized":"FAILED",scanning?"in progress":scanComplete?"complete":"incomplete/failed",mcpAck?"YES":"NO/unknown",inaAck?"YES":"NO/unknown",inaReady?"YES":"NO",(unsigned long)(now-pollAt));
  if(sampleValid && uint32_t(now-sampleAt)<=STALE_MS) {
    Serial.printf("[INA219 LIVE] VIN- to GND=%.3f V | shunt=%.3f mV | current=%.3f mA | power=%.3f mW | accepted sample age=%lu ms\n",
      (busRaw>>3)*0.004f,int16_t(shuntRaw)*0.01f,int16_t(currentRaw)*0.1f,powerRaw*2.0f,(unsigned long)(now-sampleAt));
    Serial.printf("[INA219 raw] BUS=0x%04X SHUNT=0x%04X CURRENT=0x%04X POWER=0x%04X\n",busRaw,shuntRaw,currentRaw,powerRaw);
  } else {
    Serial.printf("[INA219 %s] voltage/current/power unavailable: %s; no 0 V substituted\n",sampleValid?"STALE":"INVALID",sampleReason);
    if(hadSample)Serial.printf("[INA219] Last accepted sample age=%lu ms; retained numbers are NOT live\n",(unsigned long)(now-sampleAt));
  }
  if(mcpRegistersValid && uint32_t(now-mcpAt)<=5000) {
    Serial.printf("[MCP READ ONLY] WIPER0=0x%04X NV_WIPER0=0x%04X TCON=0x%04X STATUS=0x%04X | age=%lu ms\n",mcpRegisters[0],mcpRegisters[1],mcpRegisters[2],mcpRegisters[3],(unsigned long)(now-mcpAt));
    if(mcpRegisters[0]>256 || mcpRegisters[1]>256)Serial.println("[MCP] Unexpected wiper range; do not interpret as a valid configured MCP4561.");
  } else Serial.println("[MCP] Register snapshot unavailable/stale; ACK is not a configured current limit.");
  Serial.println("[limit] UNKNOWN / NOT ESTABLISHED: power_on LOCKED. No pot/EEPROM writes or nominal setting applied.");
  Serial.println("[scope] INA VIN- is downstream POSITIVE supply, not GND; does not measure TPS VIN1, MAX current or every node.");
  Serial.println("[scope] ST/FLT are RAW, not proof of health when module power is absent. GPIO readback is not physical switching proof.");
  Serial.println("[scope] MAX DISCONNECTED/uninitialized; no drive inserted; no active USB route commands.");
}
void powerOn() {
  // Present hardware configuration has no verified/accepted limit. Do not use
  // the old nominal WIPER=239 helper as an implicit unlock or set a guessed code.
  powerOff("power_on precheck keeps outputs disabled");
  digitalWrite(PR1,HIGH); // Reassert the existing VIN1 request, never enable EN.
  if(!LIMIT_CONFIGURATION_ESTABLISHED) {
    Serial.println("[power_on] REJECTED: current-limit configuration UNKNOWN / not independently established.");
    Serial.println("[power_on] Read-only wiper/TCON/status can verify digital readback, NOT physical resistance/trip current. Paste status output for review.");
    return;
  }
  // Deliberately no EN HIGH path or runtime bypass in this diagnostic. A future
  // enabling revision needs explicit documented configuration + live checks.
}
void help() {
  Serial.println("Commands, one complete line + Enter: status | power_on | power_off | route_off | help");
  Serial.println("status: cached timestamped INA readings, read-only MCP registers, GPIO requests/readbacks, raw ST/FLT");
  Serial.println("power_on: CHECK ONLY, LOCKED while actual limiter configuration is unknown; cannot enable this build");
  Serial.println("power_off: OE HIGH before EN LOW; route_off: OE HIGH (both data routes disabled)");
  Serial.println("PR1 HIGH requests TPS VIN1 because MODE is wired 3V3. ST LOW is not automatically a fault.");
  Serial.println("Measure VIN1 and TPS VOUT separately with a meter. INA VIN- measures only downstream positive supply.");
  Serial.println("USB-C sockets empty. Leave damaged MAX COMPLETELY DISCONNECTED; never run a MAX test for this diagnosis.");
}
void runCommand() {
  command[commandLength]='\0';char *start=command;
  while(*start==' ' || *start=='\t')++start;
  char *end=start+strlen(start);while(end>start && isspace((unsigned char)end[-1]))*--end='\0';
  if(!strcmp(start,"power_off"))powerOff("manual command");
  else if(!strcmp(start,"route_off")){digitalWrite(OE,HIGH);Serial.printf("[route] DISCONNECTED requested; OE41=%s, SELECT40=%s; no active routes provided\n",level(digitalRead(OE)),level(digitalRead(SELECT)));}
  else if(!strcmp(start,"power_on"))powerOn();
  else if(!strcmp(start,"status"))status();
  else if(!strcmp(start,"help"))help();
  else if(*start)Serial.println("Unknown command. Use help; no MAX/laptop route-enable command exists.");
}
}

void setup() {
  // Required order, before Serial, I2C or sensor initialization.
  digitalWrite(OE,HIGH);pinMode(OE,OUTPUT);digitalWrite(OE,HIGH);
  digitalWrite(SELECT,LOW);pinMode(SELECT,OUTPUT);digitalWrite(SELECT,LOW);
  digitalWrite(EN,LOW);pinMode(EN,OUTPUT);digitalWrite(EN,LOW);
  digitalWrite(PR1,HIGH);pinMode(PR1,OUTPUT);digitalWrite(PR1,HIGH);
  for(uint8_t cs:{uint8_t(12),uint8_t(8),uint8_t(10)}){digitalWrite(cs,HIGH);pinMode(cs,OUTPUT);digitalWrite(cs,HIGH);}
  pinMode(ST,INPUT); // Physical external 10k pull-up to 3V3.
  pinMode(FLT,INPUT); // Click v101 R3=10k pull-up to logic VCC.
  Serial.begin(115200); // Never wait for a connected Serial client.
  Serial.println("\nPOWER_ROUTE_CHECK | MAX DISCONNECTED | Serial115200 | NO ACTIVE USB ROUTES");
  Serial.println("[startup] Requests: OE41 HIGH -> SELECT40 LOW -> EN6 LOW -> PR1 HIGH; CS12/8/10 HIGH");
  Serial.println("[limit] UNKNOWN: power_on LOCKED; no pot/EEPROM/current-limit changes");
  i2cReady=Wire.begin(SDA_PIN,SCL_PIN,100000);
  if(i2cReady){Wire.setTimeOut(25);Serial.println("[I2C] SDA4/SCL5 100kHz; scanning 0x08..0x77 one address per loop");}
  else {scanning=false;Serial.println("[I2C] Initialization FAILED; sensors unavailable, output OFF");}
  pollAt=millis()-RETRY_MS;
  help();
  Serial.println("[next] Wait for scan/INA initialization, then send status + Enter. No automatic enabling.");
}
void loop() {
  keepDisabled();
  unsigned budget=32;
  while(budget-- && Serial.available()) {
    const char c=char(Serial.read());
    if(c=='\r' || c=='\n') {
      if(discardCommand)Serial.println("Command too long; discarded, no action taken");
      else if(commandLength)runCommand();
      commandLength=0;discardCommand=false;
    } else if(!discardCommand) {
      if(commandLength<sizeof(command)-1)command[commandLength++]=char(tolower((unsigned char)c));
      else discardCommand=true;
    }
  }
  serviceScan();serviceDevices();serviceSample();
  keepDisabled();
  delay(1); // Yield, not a timed test or conversion-wait loop.
}
