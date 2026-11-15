// ZeroTrustUSB: developed with ChatGPT assistance.
#pragma once
#include "speaker_control.h"
// Main owns GPIO and all I2C. Network task owns HTTP/auth/NVS; bounded queues
// transfer plain snapshots and commands. No synchronous HTTP on the power loop.
struct DashTelemetry {
  uint32_t at=0,inaAt=0,lightAt=0,ackId=0,rfidDrops=0;
  bool inaDetected=false,powerQualified=false,powerEnableAvailable=false,inaValid=false,lightValid=false,power=false,fault=false,ringKnown=false,ringOn=false;
  float volts=0,current=0,lux=0;
  uint8_t st=0;
  uint8_t displayMode=0,speakerVolume=25;
  bool speakerReady=false,speakerPlaying=false;
  uint32_t ringColour=0x0000FF;
  char displayMessage[79]={};
  char ack[96]={},reason[96]={};
};
struct DashCommand { uint32_t id=0,at=0,value=0; uint8_t action=0;char text[79]={}; };
struct DashCard { char uid[32]={}; uint32_t at=0; };
struct DashRoleColour { uint32_t colour=0,at=0; };
QueueHandle_t dashTelemetry=nullptr,dashCommands=nullptr,dashCards=nullptr;
QueueHandle_t dashRoleColours=nullptr;
TaskHandle_t dashTask=nullptr;
portMUX_TYPE dashDropLock=portMUX_INITIALIZER_UNLOCKED;
uint32_t dashCardDrops=0;
constexpr int16_t DASH_RING_PIN=48; // User-confirmed ring DIN, not legacy GPIO3.
Adafruit_NeoPixel dashRing(16,-1,NEO_GRB+NEO_KHZ800);
bool dashRingKnown=false,dashRingOn=false;
bool dashRingReleased=false;
constexpr uint32_t cardRoleColour(bool registered,bool enabled,bool admin) {
  return !registered || !enabled ? 0xFF0000 : admin ? 0x0000FF : 0x00FF00;
}
static_assert(cardRoleColour(true,true,true)==0x0000FF,"Active admin blue");
static_assert(cardRoleColour(true,true,false)==0x00FF00,"Active employee green");
static_assert(cardRoleColour(false,false,false)==0xFF0000 && cardRoleColour(true,false,true)==0xFF0000 && cardRoleColour(true,false,false)==0xFF0000,"Unknown/disabled cards red");
uint32_t dashRingColour=0x0000FF;
uint32_t dashAudioStopId=0;
uint32_t dashPowerStopId=0;
bool dashPowerWatch=false,dashPowerQualified=false;
uint32_t dashPowerStarted=0;
void serviceDashPower() {
  if(!requestedOn){dashPowerWatch=false;dashPowerQualified=false;return;}
  const uint32_t now=millis();
  if(!dashPowerWatch){dashPowerWatch=true;dashPowerQualified=false;dashPowerStarted=now;}
  char reason[96]={};
  if(digitalRead(FLT)==LOW)snprintf(reason,sizeof(reason),"Limiter FLT LOW while EN requested HIGH");
  else if(digitalRead(EN)!=HIGH)snprintf(reason,sizeof(reason),"EN6 readback mismatch after 5 V enable request");
  else if(!inaReady || !mcpAck)snprintf(reason,sizeof(reason),"INA219 or limiter I2C communication unavailable");
  else if((!inaSample.valid || !voltage.fresh(now)) && uint32_t(now-dashPowerStarted)>200)snprintf(reason,sizeof(reason),"INA219 reading stale/invalid; 5 V disabled");
  else if(inaSample.valid && voltage.fresh(now)) {
    if(!dashPowerQualified && (inaSample.busRaw>>3) > VoltagePolicy::MAX_MV/4)snprintf(reason,sizeof(reason),"Overvoltage %.3f V above 5.25 V during startup",inaSample.bus);
    else if(voltage.qualified(now))dashPowerQualified=true;
    else if(dashPowerQualified && VoltagePolicy::tripsActiveRoute(voltage.verdict(now)))snprintf(reason,sizeof(reason),"5 V fault: %s | %.3f V %.2f mA",VoltagePolicy::name(voltage.verdict(now)),inaSample.bus,inaSample.current);
  }
  if(!reason[0] && !dashPowerQualified && uint32_t(now-dashPowerStarted)>=1500)snprintf(reason,sizeof(reason),"5 V qualification timed out: need 10 fresh samples in 4.75-5.25 V");
  if(reason[0]){disableOutput(reason);dashPowerWatch=false;dashPowerQualified=false;}
}

DashTelemetry dashLast;
#include "registry_auth.h"
String dashBoot=String(esp_random(),HEX)+String(esp_random(),HEX);
String scanName="No card scanned",scanRole="Unknown",scanStatus="No card scanned",scanUid="";
uint32_t scanAt=0;
uint32_t nextCommand=0,pendingCommand=0,lastCommandSent=0;
String pendingActor;
bool dashFsNotUsed=true;

void dashboardCard(const char *uid) {
  DashCard event; snprintf(event.uid,sizeof(event.uid),"%s",uid);event.at=millis();
  if(dashCards && xQueueSend(dashCards,&event,0)!=pdTRUE) {
    portENTER_CRITICAL(&dashDropLock);++dashCardDrops;portEXIT_CRITICAL(&dashDropLock);
  }
}
void dashRecognize(const DashCard &event) {
  RegisteredCard input;
  if(!parseUid(event.uid,input)) return;
  scanUid=uidText(input.uid,input.length);scanAt=event.at;++scanSequence;
  int index=findCard(input.uid,input.length);
  bool admin=index>=0 && registry.cards[index].enabled && registry.cards[index].admin;
  scanName=index<0?"Unknown card":String(registry.cards[index].name);
  scanRole=index<0?"Unknown":registry.cards[index].admin?"Admin":"Employee";
  scanStatus=index<0?"Not enrolled":registry.cards[index].enabled?"Recognized; USB inspection unavailable":"Disabled card";
  logEvent("RFID",scanName+" / "+scanRole+": "+scanStatus);
  if(cardManagement.pending && int32_t(event.at-(cardManagement.expires-60000))>0 && scanSequence>cardManagement.scan) {
    bool verified=cardManagement.first?adminCount()==0 && matches(cardManagement.target,input.uid,input.length):admin;
    cardManagement.pending=false;
    if(!verified || int32_t(millis()-cardManagement.expires)>=0 || cardManagement.revision!=registryRevision)
      cardManagement.result="Confirmation rejected; no card changes saved";
    else if(!saveRegistry(cardManagement.next)) cardManagement.result="Storage error; no changes applied";
    else { registry=cardManagement.next;++registryRevision;cardManagement.result="Card changes saved; USB enforcement unavailable"; }
    logEvent("RFID management",cardManagement.result);
    index=findCard(input.uid,input.length);
    scanName=index<0?"Unknown card":String(registry.cards[index].name);
    scanRole=index<0?"Unknown":registry.cards[index].admin?"Admin":"Employee";
    scanStatus=cardManagement.result;
  }
  // Recognition feedback only. Never authorizes USB or changes power.
  DashRoleColour feedback;feedback.at=event.at;
  feedback.colour=cardRoleColour(index>=0,index>=0 && registry.cards[index].enabled,index>=0 && registry.cards[index].admin);
  if(dashRoleColours)xQueueOverwrite(dashRoleColours,&feedback);
}
String nullable(bool valid,float value,int digits=3) { return valid && isfinite(value)?String(value,digits):String("null"); }
String stateJson() {
  uint32_t now=millis(); bool live=dashLast.at && uint32_t(now-dashLast.at)<=1500;
  bool iv=live && dashLast.inaValid && uint32_t(now-dashLast.inaAt)<=VoltagePolicy::STALE_MS;
  bool lv=live && dashLast.lightValid && uint32_t(now-dashLast.lightAt)<=3000;
  uint32_t drops;portENTER_CRITICAL(&dashDropLock);drops=dashCardDrops;portEXIT_CRITICAL(&dashDropLock);drops+=dashLast.rfidDrops;
  String out="{\"bootId\":"+quote(dashBoot)+",\"uptimeMs\":"+String(now)+",\"registryRevision\":"+String(registryRevision)+",\"sampleAtMs\":"+String(dashLast.at)+
    ",\"controller\":"+quote(live?"Online":"Offline")+",\"usb\":{\"available\":false,\"message\":\"USB inspection unavailable — module damaged; replacement pending.\"},\"indicator\":{\"state\":"+
    quote(!live || !dashLast.ringKnown?"Unknown":dashLast.ringOn?"On":"Off")+",\"feedback\":\"Controller-reported; no physical feedback sensor\"},\"power\":{\"state\":"+
    quote(!live?"Unknown":dashLast.fault?"Fault":dashLast.power?(dashLast.powerQualified?"Enabled":"Starting"):"Disabled")+",\"reason\":"+quote(dashLast.reason)+
    ",\"enableAvailable\":"+String(live && dashLast.powerEnableAvailable?"true":"false")+",\"note\":\"Output command readback; physical isolation not verified. INA219 measures the monitored branch, not the MAX module.\"},\"sensors\":{\"inaDetected\":"+String(live && dashLast.inaDetected?"true":"false")+",\"inaConnected\":"+String(iv?"true":"false")+
    ",\"sampleAtMs\":"+String(dashLast.inaAt)+",\"voltage\":"+nullable(iv,dashLast.volts)+",\"current\":"+nullable(iv,dashLast.current)+
    ",\"lux\":"+nullable(lv,dashLast.lux)+",\"lightConnected\":"+String(lv?"true":"false")+",\"lightStatus\":"+quote(!lv?"SENSOR ERROR":dashLast.lux<3?"Dark enclosure":"Bright enclosure")+
    "},\"card\":{\"uid\":"+quote(scanUid)+",\"name\":"+quote(scanName)+",\"role\":"+quote(scanRole)+",\"status\":"+quote(scanStatus)+",\"scannedAtMs\":"+String(scanAt)+
    "},\"management\":{\"pending\":"+String(cardManagement.pending?"true":"false")+",\"message\":"+quote(cardManagement.result)+"},\"command\":{\"id\":"+String(pendingCommand)+
    ",\"ackId\":"+String(dashLast.ackId)+",\"result\":"+quote(dashLast.ack)+"},\"droppedCardEvents\":"+String(drops)+",\"events\":[";
  for(size_t i=0;i<eventSize;++i) { auto &e=events[(eventHead+32-eventSize+i)%32]; if(i)out+=',';out+="{\"id\":"+String(e.id)+",\"atMs\":"+String(e.ms)+",\"action\":"+quote(e.kind)+",\"result\":"+quote(e.message)+"}"; }
  out+="],\"display\":{\"mode\":"+quote(dashLast.displayMode==1?"message":dashLast.displayMode==2?"blank":"live")+",\"message\":"+quote(dashLast.displayMessage)+"},\"speaker\":{\"ready\":"+String(live && dashLast.speakerReady?"true":"false")+",\"playing\":"+String(dashLast.speakerPlaying?"true":"false")+",\"volume\":"+String(dashLast.speakerVolume)+"},\"ringColour\":"+String(dashLast.ringColour);
  return out+"}";
}
struct SavedUsbMetadata { uint8_t hash[32];uint16_t vid,pid;char serial[64],manufacturer[64],product[64]; };
static_assert(sizeof(SavedUsbMetadata)==228,"Preserve saved USB metadata layout");
uint8_t savedHashes[16][32],disabledHashes[16][32];
SavedUsbMetadata savedMeta[16];
unsigned savedCount=0,disabledCount=0;
bool usbStoreValid=false;
String hashText(const uint8_t *hash) { char text[65];for(unsigned i=0;i<32;++i)snprintf(text+i*2,3,"%02x",hash[i]);return text; }
bool savedDisabled(const uint8_t *hash) { for(unsigned i=0;i<disabledCount;++i)if(!memcmp(hash,disabledHashes[i],32))return true;return false; }
void loadUsbPolicy() {
  Preferences p;if(!p.begin("ztusb-usb",true))return;
  size_t n=p.isKey("approved")?p.getBytesLength("approved"):0;
  size_t d=p.isKey("disabled")?p.getBytesLength("disabled"):0;
  usbStoreValid=n<=sizeof(savedHashes) && n%32==0 && d<=sizeof(disabledHashes) && d%32==0;
  if(usbStoreValid) {
    usbStoreValid=(!n || p.getBytes("approved",savedHashes,n)==n) && (!d || p.getBytes("disabled",disabledHashes,d)==d);
    if(usbStoreValid){savedCount=n/32;disabledCount=d/32;}
    if(p.isKey("metadata") && p.getBytesLength("metadata")==sizeof(savedMeta))p.getBytes("metadata",savedMeta,sizeof(savedMeta));
  }
  p.end();
}
String usbPolicyJson() {
  String out="{\"editable\":"+String(usbStoreValid?"true":"false")+",\"enforcementAvailable\":false,\"records\":[";
  for(unsigned i=0;i<savedCount;++i) { if(i)out+=','; auto &m=savedMeta[i];bool meta=!memcmp(m.hash,savedHashes[i],32) && memchr(m.product,0,64);
    out+="{\"fingerprint\":"+quote(hashText(savedHashes[i]))+",\"product\":"+quote(meta?m.product:"Saved USB device")+",\"enabled\":"+String(savedDisabled(savedHashes[i])?"false":"true")+",\"vid\":"+(meta?String(m.vid):String("null"))+",\"pid\":"+(meta?String(m.pid):String("null"))+"}";
  }return out+"]}";
}
void updateUsbPolicy() {
  if(!requireAdmin())return;
  if(!usbStoreValid){jsonResponse(503,"{\"error\":\"Saved USB storage unavailable\"}");return;}
  String hash=server.arg("fingerprint");hash.toLowerCase();int index=-1;
  for(unsigned i=0;i<savedCount;++i)if(hashText(savedHashes[i])==hash)index=i;
  const String enabled=server.arg("enabled");
  if(index<0 || (enabled!="true" && enabled!="false")){jsonResponse(400,"{\"error\":\"Select an existing record and enabled=true/false\"}");return;}
  static uint8_t next[16][32];memcpy(next,disabledHashes,sizeof(next));unsigned count=disabledCount;int at=-1;
  for(unsigned i=0;i<count;++i)if(!memcmp(next[i],savedHashes[index],32))at=i;
  if(enabled=="false" && at<0){if(count==16){jsonResponse(409,"{\"error\":\"Policy capacity reached\"}");return;}memcpy(next[count++],savedHashes[index],32);}
  if(enabled=="true" && at>=0){for(unsigned i=at;i+1<count;++i)memcpy(next[i],next[i+1],32);--count;}
  Preferences p;bool ok=p.begin("ztusb-usb",false);
  if(ok){ok=count?p.putBytes("disabled",next,count*32)==count*32:!p.isKey("disabled") || p.remove("disabled");p.end();}
  if(!ok){jsonResponse(503,"{\"error\":\"Policy save failed\"}");return;}
  memcpy(disabledHashes,next,sizeof(next));disabledCount=count;
  logEvent("USB policy",String(DASHBOARD_USERNAME)+": saved record "+(enabled=="true"?"enabled":"disabled")+"; hardware enforcement unavailable");
  jsonResponse(200,usbPolicyJson());
}
void enqueueDashboardCommand() {
  if(!requireAdmin())return;
  if(server.arg("bootId")!=dashBoot){jsonResponse(409,"{\"error\":\"Controller restarted; refresh before retrying\"}");return;}
  String action=server.arg("action");uint8_t code=action=="indicator_on"?1:action=="indicator_off"?2:action=="power_off"?3:action=="indicator_release"?4:action=="display_set"?5:action=="indicator_color"?6:action=="speaker_volume"?7:action=="speaker_beep"?8:action=="speaker_stop"?9:action=="power_on"?10:0;
  if(!code){jsonResponse(409,"{\"error\":\"Unsupported control; USB inspection and routing remain unavailable\"}");return;}
  if((code==1 || code==6) && server.arg("powerConfirmed")!="true"){jsonResponse(400,"{\"error\":\"Confirm ring external 5 V and common ground first\"}");return;}
  if(code!=3 && code!=9 && (!dashLast.at || uint32_t(millis()-dashLast.at)>1500)){jsonResponse(503,"{\"error\":\"Controller telemetry stale; command not queued\"}");return;}
  if(code!=3 && code!=9 && pendingCommand && dashLast.ackId!=pendingCommand && uint32_t(millis()-lastCommandSent)<3000){jsonResponse(409,"{\"error\":\"A command is pending\"}");return;}
  DashCommand command;command.id=++nextCommand;command.at=millis();command.action=code;
  if(code==5) {
    String mode=server.arg("mode"),message=server.arg("message");
    if((mode!="live" && mode!="message" && mode!="blank") || message.length()>78){jsonResponse(400,"{\"error\":\"Choose live, message or blank; maximum 78 characters\"}");return;}
    for(unsigned i=0;i<message.length();++i)if(message[i]<32 || message[i]>126){jsonResponse(400,"{\"error\":\"Display message must use printable English characters\"}");return;}
    command.value=mode=="message"?1:mode=="blank"?2:0;message.toCharArray(command.text,sizeof(command.text));
  }
  if(code==6) {
    String colour=server.arg("colour");if(colour.length()!=7 || colour[0]!='#'){jsonResponse(400,"{\"error\":\"Colour must be #RRGGBB\"}");return;}
    for(unsigned i=1;i<7;++i)if(!isxdigit((unsigned char)colour[i])){jsonResponse(400,"{\"error\":\"Invalid RGB colour\"}");return;}
    command.value=strtoul(colour.substring(1).c_str(),nullptr,16);
  }
  if(code==7) {
    String value=server.arg("volume");if(value.length()==0 || value.length()>3){jsonResponse(400,"{\"error\":\"Volume must be 0 to 100\"}");return;}
    for(unsigned i=0;i<value.length();++i)if(value[i]<'0' || value[i]>'9'){jsonResponse(400,"{\"error\":\"Invalid volume\"}");return;}
    command.value=value.toInt();if(command.value>100){jsonResponse(400,"{\"error\":\"Volume must be 0 to 100\"}");return;}
  }

  if(((code==3 || code==9)?xQueueSendToFront(dashCommands,&command,0):xQueueSend(dashCommands,&command,0))!=pdTRUE){jsonResponse(503,"{\"error\":\"Controller busy; retry\"}");return;}
  pendingCommand=command.id;lastCommandSent=millis();pendingActor=DASHBOARD_USERNAME;
  jsonResponse(202,"{\"id\":"+String(command.id)+",\"status\":\"Pending\"}");
}
void dashboardWorker(void *) {
  loadRegistry();loadUsbPolicy();
  WiFi.mode(WIFI_AP);
  bool ap=WiFi.softAP(AP_SSID,AP_PASSWORD);
  Serial.printf("[dashboard] AP %s | http://192.168.4.1 | existing credentials | MAX disabled\n",ap?"started":"FAILED");
  const char *headers[]={"Cookie","Origin","Sec-Fetch-Site","X-ZeroTrustUSB-Request"};server.collectHeaders(headers,4);
  server.on("/",HTTP_GET,[]{securityHeaders();server.sendHeader("Content-Security-Policy",IOT_CSP);server.sendHeader("Content-Encoding","gzip");server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",reinterpret_cast<const char*>(IOT_PAGE),sizeof(IOT_PAGE));});
  server.on("/api/login",HTTP_POST,loginDashboard);
  server.on("/api/session",HTTP_GET,[]{if(requireAdmin())jsonResponse(200,sessionJson());});
  server.on("/api/logout",HTTP_POST,[]{if(!requireAdmin())return;auto *s=currentSession();s->token="";s->admin=false;server.sendHeader("Set-Cookie","ztusb_session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");jsonResponse(200,"{\"ok\":true}");});
  server.on("/api/state",HTTP_GET,[]{if(requireAdmin())jsonResponse(200,stateJson());});
  server.on("/api/cards",HTTP_GET,[]{if(requireAdmin())jsonResponse(200,cardsJson());});
  server.on("/api/cards/add",HTTP_POST,[]{manageCard("add");});
  server.on("/api/cards/update",HTTP_POST,[]{manageCard("update");});
  server.on("/api/cards/remove",HTTP_POST,[]{manageCard("remove");});
  server.on("/api/cards/provision",HTTP_POST,provisionFirstAdmin);
  server.on("/api/policy",HTTP_GET,[]{if(requireAdmin())jsonResponse(200,usbPolicyJson());});
  server.on("/api/policy/update",HTTP_POST,updateUsbPolicy);
  server.on("/api/control",HTTP_POST,enqueueDashboardCommand);
  server.onNotFound([]{jsonResponse(404,"{\"error\":\"Endpoint unavailable; USB module damaged\"}");});server.begin();
  uint32_t recordedAck=0;
  for(;;) {
    DashTelemetry fresh;if(xQueueReceive(dashTelemetry,&fresh,0)==pdTRUE)dashLast=fresh;
    if(dashLast.ackId && dashLast.ackId!=recordedAck){recordedAck=dashLast.ackId;logEvent("Control",pendingActor+": "+dashLast.ack);}
    DashCard card;if(xQueueReceive(dashCards,&card,0)==pdTRUE && uint32_t(millis()-card.at)<=1500)dashRecognize(card);
    if(cardManagement.pending && int32_t(millis()-cardManagement.expires)>=0){cardManagement.pending=false;cardManagement.result="Confirmation timed out; no changes saved";logEvent("RFID management",cardManagement.result);}
    server.handleClient();vTaskDelay(pdMS_TO_TICKS(5));
  }
}
void dashboardBegin() {
  dashTelemetry=xQueueCreate(1,sizeof(DashTelemetry));dashCommands=xQueueCreate(4,sizeof(DashCommand));dashCards=xQueueCreate(8,sizeof(DashCard));
  dashRoleColours=xQueueCreate(1,sizeof(DashRoleColour));
  DashAudio::begin();
  pinMode(DASH_RING_PIN,INPUT); // GPIO48 ring DIN; stays high impedance until power confirmation.
  if(!dashTelemetry || !dashCommands || !dashCards || !dashRoleColours){Serial.println("[dashboard] Queue allocation failed; no network controls");return;}
  if(xTaskCreatePinnedToCore(dashboardWorker,"iot_http",16384,nullptr,1,&dashTask,0)!=pdPASS)Serial.println("[dashboard] HTTP task failed; no network controls");
}
void dashboardTick() {
  // Runs only on the established main owner. No I2C, networking or waits here.
  static DashTelemetry report;
  static uint32_t publishAt=0,lightAt=0;
  DashAudio::serviceCompletion();
  routeOff(); // Damaged MAX: no route, including Serial requests.
  DashRoleColour feedback;
  if(dashRoleColours && xQueueReceive(dashRoleColours,&feedback,0)==pdTRUE && uint32_t(millis()-feedback.at)<=1500 && !dashRingReleased) {
    dashRing.setPin(DASH_RING_PIN);
    if(dashRing.begin()) {
      dashRingColour=feedback.colour;dashRing.setBrightness(26);dashRing.fill(dashRingColour);dashRing.show();dashRingKnown=true;dashRingOn=true;
    } else {pinMode(DASH_RING_PIN,INPUT);dashRingKnown=false;}
  }
  DashCommand cmd;
  if(dashCommands && xQueueReceive(dashCommands,&cmd,0)==pdTRUE) {
    const char *result="Error: expired command; no change applied";
    if(uint32_t(millis()-cmd.at)<=2000) {
      if(cmd.action==10){if(int32_t(cmd.id-dashPowerStopId)<=0 || (dashboardOutputFault && int32_t(cmd.at-dashboardPowerFaultAt)<=0))result="Cancelled: enable request predates output OFF/fault";else if(requestedOn)result="Success: 5 V output already requested; no restart";else if(inaSample.valid && voltage.fresh(millis()) && inaSample.bus>ROUTE_MAX_V){disableOutput("Output already above 5.25 V; enable refused");result="Error: overvoltage before enable; output remains disabled";}else {enableOutput();result=requestedOn?"Pending: 5 V starting; waiting for fresh INA219 qualification":"Error: 5 V enable rejected; see output fault reason";}}
      else if(cmd.action==3){dashPowerStopId=cmd.id;disableOutput("authenticated dashboard OFF",false);result="Success: OE HIGH before EN LOW; output disabled request";}
      else if(cmd.action==1 || cmd.action==6){
        dashRingReleased=false;
        if(cmd.action==6)dashRingColour=cmd.value;
        dashRing.setPin(DASH_RING_PIN);
        if(dashRing.begin()) {dashRing.setBrightness(26);dashRing.fill(dashRingColour);dashRing.show();dashRingKnown=true;dashRingOn=dashRingColour!=0;result="Success: indicator On frame sent";}
        else {pinMode(DASH_RING_PIN,INPUT);dashRingKnown=false;result="Error: indicator driver initialization failed";}
      } else if(cmd.action==2){if(dashRingKnown){dashRing.clear();dashRing.show();dashRingOn=false;result="Success: indicator Off frame sent";}else result="Error: ring power not confirmed; DIN remains high impedance";}
      else if(cmd.action==5){if(!screenQueue || !screenTask){result="Error: TFT worker unavailable";}else {dashboardDisplayMode=cmd.value;snprintf(dashboardDisplayMessage,sizeof(dashboardDisplayMessage),"%s",cmd.text);result="Success: TFT content queued; physical visibility not verified";}}
      else if(cmd.action==7){if(DashAudio::ready){DashAudio::setVolume(cmd.value);result="Success: speaker volume updated";}else result="Error: speaker initialization unavailable";}
      else if(cmd.action==8){if(int32_t(cmd.id-dashAudioStopId)<=0)result="Cancelled: beep predates Stop";else if(DashAudio::ready){DashAudio::startPlayback(DashAudio::Playback::Beep);portENTER_CRITICAL(&DashAudio::outputLock);const bool accepted=DashAudio::active || DashAudio::completionPending;portEXIT_CRITICAL(&DashAudio::outputLock);result=accepted?"Success: short beep scheduled":"Error: speaker timer could not start";}else result="Error: speaker initialization unavailable";}
      else if(cmd.action==9){dashAudioStopId=cmd.id;DashAudio::stopPlayback("dashboard stop");result="Success: speaker playback stopped";}
      else if(cmd.action==4){dashRingReleased=true;pinMode(DASH_RING_PIN,INPUT);dashRingKnown=false;dashRingOn=false;result="Success: indicator DIN released before removing power";}
    }
    report.ackId=cmd.id;snprintf(report.ack,sizeof(report.ack),"%s",result);
  }
  serviceDashPower();
  if(uint32_t(millis()-lightAt)>=1000){lightAt=millis();printLightSample();}
  if(uint32_t(millis()-publishAt)<50)return;publishAt=millis();
  report.at=millis();report.inaAt=inaSample.at;report.inaValid=inaReady && inaSample.valid && voltage.fresh(millis());
  report.volts=inaSample.bus;report.current=inaSample.current;
  report.lightAt=lightSampleAt;report.lightValid=lightSampleValid && lightReady;report.lux=screenLux;
  report.power=requestedOn && digitalRead(EN)==HIGH;
  report.powerQualified=dashPowerQualified;report.powerEnableAvailable=mcpAck && inaReady && inaSample.valid && voltage.fresh(millis());report.inaDetected=inaReady;
  // FLT is not a health check when EN/external VEXT is off. Preserve raw policy.
  report.fault=dashboardOutputFault || routeFaultLatched || (report.power && digitalRead(FLT)==LOW);
  report.displayMode=dashboardDisplayMode;snprintf(report.displayMessage,sizeof(report.displayMessage),"%s",dashboardDisplayMessage);
  report.speakerReady=DashAudio::ready;report.speakerVolume=DashAudio::volumePercent;
  portENTER_CRITICAL(&DashAudio::outputLock);report.speakerPlaying=DashAudio::active;portEXIT_CRITICAL(&DashAudio::outputLock);
  report.ringColour=dashRingColour;
  report.ringKnown=dashRingKnown;report.ringOn=dashRingOn;report.st=digitalRead(ST);
  snprintf(report.reason,sizeof(report.reason),"%s",dashboardOutputFault?dashboardOutputReason:report.fault?(routeFaultLatched?lastRouteFault:"Limiter FLT asserted while output is requested ON"):report.power?(dashPowerQualified?"5 V output qualified by INA219; monitored branch only":"Starting 5 V output; INA219 raw readings visible during warmup"):"Controller reports EN LOW; monitored branch disabled request");
  portENTER_CRITICAL(&rfidLock);report.rfidDrops=rfidDropped;portEXIT_CRITICAL(&rfidLock);
  if(dashTelemetry)xQueueOverwrite(dashTelemetry,&report);
}
