#pragma once
// Included within the integrated namespace, after hardware/state helpers.
String jsonQuote(const String &s) {
  String o="\"";
  for(size_t i=0;i<s.length();++i) {
    uint8_t c=s[i];
    if(c=='"'||c=='\\') {o+='\\';o+=char(c);}
    else if(c=='\n') o+="\\n"; else if(c=='\r') o+="\\r";
    else if(c=='\t') o+="\\t"; else if(c>=32) o+=char(c);
  }
  return o+'"';
}
String hex4(uint16_t v) {char b[5];snprintf(b,5,"%04X",v);return b;}
String productStateJson() {
  uint32_t now=millis();
  bool iv=latestInaSample.valid && uint32_t(now-latestInaSampleAt)<=2000;
  bool lv=vemlSampleValid && uint32_t(now-lastVemlSampleAt)<=2000;
  bool admin=adminSessionValid() && webServer.header("Cookie")==String("ztadmin=")+adminToken;
  String j; j.reserve(18000);
  j="{\"uptime\":"+String(now)+",\"admin\":"+String(admin?"true":"false");
  j+=",\"state\":"+jsonQuote(approvalStateName())+",\"reason\":"+jsonQuote(approvalReason);
  j+=",\"route\":"+jsonQuote(pcRouteActive?"PORT2 / PC":maxRouteActive?"PORT1 / MAX":"OFF");
  j+=",\"inserted\":"+String(insertionPresent()?"true":"false")+",\"switchRaw\":"+String(digitalRead(INSERTION_PIN))+",\"stable\":"+String(insertionStable?"true":"false");
  j+=",\"session\":"+String(physicalSession)+",\"request\":"+String(pendingInsertion)+",\"approved\":"+String(approvedForInsertion?"true":"false")+",\"tamper\":"+String(tamperLatched?"true":"false");
  j+=",\"voltage\":"+(iv?String(latestInaSample.busVolts,4):String("null"))+",\"current\":"+(iv?String(latestInaSample.currentMilliamps,4):String("null"))+",\"inaAt\":"+String(latestInaSampleAt);
  j+=",\"lux\":"+(lv?String(latestLux,3):String("null"))+",\"luxAt\":"+String(lastVemlSampleAt)+",\"threshold\":"+String(tamperThreshold,2);
  j+=",\"en\":"+String(digitalRead(LIMITER_EN_PIN))+",\"oe\":"+String(digitalRead(TS3_OE_PIN))+",\"flt\":"+String(digitalRead(LIMITER_FLT_PIN))+",\"st\":"+String(digitalRead(TPS_ST_PIN));
  j+=",\"vin\":"+jsonQuote(digitalRead(TPS_PR1_PIN)?"VIN1 / external requested":"VIN2 / PC requested")+",\"max\":"+jsonQuote(maxHostReady?"Host initialized":maxHostAttempted?"Initialization failed":"Not started");
  j+=",\"rfid\":"+jsonQuote(rfidReady?lastRfidUid:"Unavailable")+",\"rfidAt\":"+String(lastRfidReadAt)+",\"rfidDecision\":"+jsonQuote(rfidReady?lastCardDecision:String("Reader communication error"))+",\"rgb\":"+jsonQuote(ringState);
  j+=",\"tft\":"+jsonQuote(tftReady?(tftRecoveryRequested?"Recovery queued until OFF":"Drawing available; visibility needs physical check"):"Unavailable");
  j+=",\"tftContent\":"+String(tftContent);
  j+=",\"diagnostics\":{\"usbMaxServiceGapUs\":"+String(usbMaxServiceGapUs)+",\"usbServiceCalls\":"+String(usbServiceCalls)+",\"tftMaxStripeUs\":"+String(tftMaxStripUs)+",\"lastEnumError\":"+jsonQuote(usbLastFailure)+"}";
  bool playing;portENTER_CRITICAL(&ManualSpeaker::mux);playing=ManualSpeaker::active;portEXIT_CRITICAL(&ManualSpeaker::mux);
  j+=",\"speaker\":"+jsonQuote(!ManualSpeaker::ready?"Unavailable":playing?"Playing":"Idle")+",\"volume\":"+String(ManualSpeaker::volumePercent);
  uint8_t cls=usb.deviceClass==0?usb.interfaceClass:usb.deviceClass;
  j+=",\"usb\":{\"available\":"+String(usb.descriptorSeen?"true":"false")+",\"configured\":"+String(usb.configured?"true":"false")+",\"manufacturer\":"+jsonQuote(usb.manufacturer)+",\"product\":"+jsonQuote(usb.product);
  j+=",\"vid\":"+jsonQuote(hex4(usb.vid))+",\"pid\":"+jsonQuote(hex4(usb.pid))+",\"class\":"+jsonQuote(String("0x")+String(cls,HEX)+" / "+usbClassName(cls))+",\"capacity\":"+(usb.capacityBytes?String(double(usb.capacityBytes)/1e9,3):String("null"))+"}";
  j+=",\"history\":[";
  for(uint8_t i=0;i<inaHistoryUsed;++i) {auto &p=inaHistory[(inaHistoryNext+INA_HISTORY_SIZE-inaHistoryUsed+i)%INA_HISTORY_SIZE];if(i)j+=',';j+="["+String(p.at)+","+String(p.volts,4)+","+String(p.milliamps,4)+"]";}
  j+="],\"lightHistory\":[";
  for(uint8_t i=0;i<lightUsed;++i) {uint8_t n=(lightNext+60-lightUsed+i)%60;if(i)j+=',';j+="["+String(lightTimes[n])+","+String(lightLux[n],3)+"]";}
  j+="],\"eventOverwrites\":"+String(webEventOverwrites)+",\"events\":[";
  for(uint8_t i=0;i<webEventUsed;++i) {uint8_t n=(webEventNext+WEB_EVENT_COUNT-webEventUsed+i)%WEB_EVENT_COUNT;if(i)j+=',';j+="{\"t\":"+String(webEventTimes[n])+",\"text\":"+jsonQuote(webEvents[n])+"}";}
  j+="],\"rules\":[";
  bool comma=false;for(uint8_t i=0;i<approvedKeyCount;++i) {if(!approvedKeys[i].length()||approvedKeys[i]=="disabled")continue;if(comma)j+=',';comma=true;j+="{\"id\":"+String(i)+",\"identifiers\":"+jsonQuote(approvedKeys[i])+"}";}
  j+="],\"cards\":[";
  if(admin)for(uint8_t i=0;i<cardCount;++i) {if(i)j+=',';j+="{\"uid\":"+jsonQuote(cards[i].uid)+",\"role\":"+String(cards[i].role)+"}";}
  return j+"]}";
}

bool validUid(const String &uid) {
  if(uid.length()!=11 && uid.length()!=20 && uid.length()!=29)return false;
  for(size_t i=0;i<uid.length();++i)if(i%3==2?uid[i]!=':':!isxdigit(uint8_t(uid[i])))return false;
  return true;
}
bool saveCards() {
  String records;for(uint8_t i=0;i<cardCount;++i)records+=cards[i].uid+","+String(cards[i].role)+"\n";
  records+="#\n"; // Persist an explicitly empty registry without ambiguous zero-byte writes.
  return accessStoreReady && accessStore.putString("cards-v1",records)==records.length();
}
void registerProductWeb() {
  webServer.on("/api/state",HTTP_GET,[]{webServer.sendHeader("Cache-Control","no-store");webServer.send(200,"application/json",productStateJson());});
  webServer.on("/api/logout",HTTP_POST,[]{if(!requireAdmin())return;adminToken="";adminSessionUntil=0;webServer.sendHeader("Set-Cookie","ztadmin=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");webServer.send(200,"text/plain","Signed out");});
  webServer.on("/api/admin",HTTP_POST,[]{
    if(!requireAdmin())return;
    if(!accessStoreReady){webServer.send(503,"text/plain","Storage unavailable");return;}
    String action=webServer.arg("action");bool ok=false;
    if(action=="threshold") {
      String s=webServer.arg("value");char *end=nullptr;float v=strtof(s.c_str(),&end);
      if(s.length() && end && !*end && isfinite(v) && v>=0 && v<=100000){ok=accessStore.putFloat("threshold",v)==sizeof(float);if(ok)tamperThreshold=v;}
    } else if(action=="rgb") {
      String s=webServer.arg("value");
      if(s=="auto"){rgbOverride=false;ok=true;}
      else if(s.length()==7 && s[0]=='#'){char *end=nullptr;uint32_t v=strtoul(s.c_str()+1,&end,16);if(end && !*end){rgbOverrideColor=v;rgbOverride=true;ok=true;}}
    } else if(action=="tft") {
      String s=webServer.arg("value");if(s=="0"||s=="1"||s=="2"){tftContent=s.toInt();ok=accessStore.putUChar("tft",tftContent)==1;tftFirstDraw=true;}
    } else if(action=="redraw"){requestTftRecovery();ok=true;
    } else if(action=="rule_add"){if(usb.descriptorSeen && insertionPresent() && inspectedForInsertion)ok=rememberUsb();
    } else if(action=="rule_remove"){
      String s=webServer.arg("id");char *end=nullptr;long n=strtol(s.c_str(),&end,10);
      if(s.length() && end && !*end && n>=0 && n<approvedKeyCount){String key="usb"+String(n);ok=accessStore.putString(key.c_str(),"disabled")>0;if(ok)approvedKeys[n]="disabled";}
    } else if(action=="card_add" || action=="card_remove" || action=="card_delete"){
      String uid=webServer.arg("uid");uid.toUpperCase();String role=webServer.arg("role");
      if(validUid(uid) && (action=="card_remove"||action=="card_delete"||role=="1"||role=="2")){
        int found=-1;for(uint8_t i=0;i<cardCount;++i)if(cards[i].uid==uid)found=i;
        if(action=="card_add" && found<0 && cardCount<24){found=cardCount++;cards[found].uid=uid;}
        if(found>=0 && action=="card_delete") {
          String records;for(uint8_t i=0;i<cardCount;++i)if(i!=found)records+=cards[i].uid+","+String(cards[i].role)+"\n";
          records+="#\n";ok=accessStore.putString("cards-v1",records)==records.length();
          if(ok){for(uint8_t i=found;i+1<cardCount;++i)cards[i]=cards[i+1];--cardCount;}
        } else if(found>=0){uint8_t old=cards[found].role;cards[found].role=action=="card_remove"?0:role.toInt();ok=saveCards();if(!ok)cards[found].role=old;}
      }
    } else if(action=="unlock"){
      if(vemlSampleValid && uint32_t(millis()-lastVemlSampleAt)<=2000 && latestLux<=tamperThreshold){ok=accessStore.putBool("tamper",false)==1;if(ok){tamperLatched=false;setApprovalState(ApprovalState::Off,"Admin cleared safe-light tamper lock; employee restart required");}}
    }
    addWebEvent("Admin %s: %s",action.c_str(),ok?"accepted":"rejected");
    webServer.send(ok?200:409,"text/plain",ok?"Accepted; live status will update":"Rejected: invalid input, unavailable device, storage error or unmet safety condition");
  });
  webServer.on("/api/logs",HTTP_GET,[]{
    if(!requireAdmin())return;webServer.sendHeader("Content-Disposition","attachment; filename=zerotrustusb-events.txt");
    String s="Uptime ms | event\n";for(uint8_t i=0;i<webEventUsed;++i){uint8_t n=(webEventNext+WEB_EVENT_COUNT-webEventUsed+i)%WEB_EVENT_COUNT;s+=String(webEventTimes[n])+" | "+webEvents[n]+"\n";}webServer.send(200,"text/plain",s);
  });
}
