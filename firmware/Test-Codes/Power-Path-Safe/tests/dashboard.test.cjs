const {test}=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const root=path.resolve(__dirname,'..');
const ui=require('../speaker-data/dashboard.js');
const source=fs.readFileSync(path.join(root,'main.cpp'),'utf8');
const speaker=fs.readFileSync(path.join(root,'manual_speaker.h'),'utf8');
const api=fs.readFileSync(path.join(root,'product_web.h'),'utf8');
function body(text,signature){let begin=text.indexOf(signature);assert.ok(begin>=0,signature);begin=text.indexOf('{',begin);let depth=1,i=begin+1;for(;i<text.length&&depth;i++){if(text[i]==='{')depth++;if(text[i]==='}')depth--;}return text.slice(begin+1,i-1);}
test('graph excludes unmeasured/null values and old points',()=>{
  const rows=[[1000,4.9,8],[2000,null,9],[3000,5,NaN],[4000,5.1,10]];
  assert.deepEqual(ui.points(rows,4000,2500,1),[{t:3000,v:5},{t:4000,v:5.1}]);
  assert.deepEqual(ui.points(rows,4000,2500,2),[{t:2000,v:9},{t:4000,v:10}]);
});
test('read failure gaps are not joined as continuous measurements',()=>{
  assert.equal(ui.segments([{t:1000,v:5},{t:2000,v:5},{t:6000,v:5}]).length,2);
});
test('stale and rollover samples are classified without invented values',()=>{
  assert.equal(ui.fresh(4000,1000),false);assert.equal(ui.fresh(0x10,0xfffffff0),true);
});
test('admin decision controls reject anonymous, removed and non-pending state',()=>{
  const ok={admin:true,inserted:true,stable:true,tamper:false,request:7,state:'ADMIN APPROVAL REQUIRED'};
  assert.equal(ui.canDecide(ok),true);
  for(const patch of [{admin:false},{inserted:false},{tamper:true},{request:0},{state:'OFF'}])assert.equal(ui.canDecide({...ok,...patch}),false);
});

test('power is derived only from two actual finite measurements',()=>{
  assert.equal(ui.power(5,40),.2);
  for(const pair of [[null,40],[5,null],[NaN,40],[5,Infinity]])assert.equal(ui.power(...pair),null);
});

test('event filtering retains real records and does not generate totals or samples',()=>{
  const rows=[{t:1000,text:'USB configured: 0951:1666'},{t:2000,text:'Tamper locked'},{t:3000,text:'Power OFF'},{t:NaN,text:'Invalid timestamp'}];
  assert.deepEqual(ui.events(rows,'0951','usb'),[rows[0]]);
  assert.deepEqual(ui.events(rows,'','security'),[rows[1]]);
  assert.deepEqual(ui.events(rows,'does not exist'),[]);
  assert.equal(rows.length,4);
});

test('CSV quotes messages and neutralizes spreadsheet formulas',()=>{
  const csv=ui.csv([{t:1000,text:'=HYPERLINK("x")'},{t:2000,text:'USB says "ready", now'}]);
  assert.ok(csv.includes('"\'=HYPERLINK(""x"")"'));
  assert.ok(csv.includes('"USB says ""ready"", now"'));
  assert.ok(csv.includes('"00:00:01"'));
});

test('uptime is labelled as elapsed time rather than fabricated calendar dates',()=>{
  assert.equal(ui.uptime(3661000),'01:01:01');
  assert.equal(ui.uptime(null),'Unavailable');
});
test('actual removal ISR disconnects data before drive power',()=>{
  const code=body(source,'void IRAM_ATTR insertionRemovalISR()');
  assert.ok(code.indexOf('GPIO.out1_w1ts')<code.indexOf('GPIO.out_w1tc'));
  assert.match(code,/removalEdge=true/);
});
test('actual removal service clears session state and never enables route',()=>{
  const code=body(source,'void serviceInsertion() {');
  assert.match(code,/disableLimiter/);assert.match(code,/approvedForInsertion=inspectedForInsertion=false/);
  assert.match(code,/employeeStartQueued=cardApproveQueued=insertionScanQueued=false/);assert.match(code,/\+\+physicalSession/);
  assert.doesNotMatch(code,/selectPcPort2|selectMaxPort1|digitalWrite\([^\n]*LOW/);
});
test('PC route entry and final connect both enforce the real insertion policy',()=>{
  assert.match(body(source,'void startPcPort2Test()'),/InsertionPolicy::canRoutePc/);
  assert.match(body(source,'void selectPcPort2()'),/InsertionPolicy::canRoutePc/);
});
test('backend admin decision binds to inspected current insertion',()=>{
  const handler=source.slice(source.indexOf('webServer.on("/decision"'),source.indexOf('webServer.on("/revoke"'));
  assert.match(handler,/requireAdmin/);assert.match(handler,/InsertionPolicy::decisionAllowed/);assert.match(handler,/String\(pendingInsertion\)/);
});
test('all admin mutations have backend auth before dispatch',()=>{
  const code=api.slice(api.indexOf('webServer.on("/api/admin"'));
  const auth=code.indexOf('requireAdmin()'),dispatch=code.indexOf('String action');
  assert.ok(auth>=0 && dispatch>auth);
});
test('speaker test endpoints authorize and cannot route/approve/enroll',()=>{
  assert.match(speaker,/server.on\("\/speaker\/play",HTTP_POST,\[&server,authorize\]/);
  const handler=speaker.slice(speaker.indexOf('server.on("/speaker/play"'));
  assert.match(handler,/if\(!authorize\(\)\) return/);
  assert.doesNotMatch(speaker,/startPcPort2|startMaxPort1|approveCurrentUsb|handleRoleCard|LIMITER_EN_PIN|TS3_OE_PIN/);
});
test('fault shutdown code orders OE before EN and clears approval',()=>{
  const code=body(source,'void disableLimiter(const char *reason) {');
  assert.ok(code.indexOf('digitalWrite(TS3_OE_PIN, HIGH)')<code.indexOf('digitalWrite(LIMITER_EN_PIN, LOW)'));
  assert.match(code,/approvedForInsertion=inspectedForInsertion=false/);
});
test('known rules require employee verification for the current insertion',()=>{
  const code=body(source,'void serviceApproval()');
  assert.match(code,/PendingEmployee && employeeRecentlyIdentified\(\)\) approveCurrentUsb\(false\)/);
  assert.match(body(source,'void approveCurrentUsb(bool save)'),/PendingEmployee && employeeRecentlyIdentified\(\) && usbKnown\(\)/);
});
test('reboot does not load an active approval or enable output',()=>{
  const code=body(source,'void setup()');assert.doesNotMatch(code,/approvedForInsertion\s*=\s*true|selectPcPort2|selectMaxPort1/);
});
test('debounced insertion queues MAX without employee identification',()=>{
  assert.match(body(source,'void serviceInsertion() {'),/insertionScanQueued=true/);
  const code=body(source,'void serviceApproval()');
  const automatic=body(code,'if(insertionScanQueued && !maxDisconnectPending)');
  assert.match(automatic,/startMaxPort1Test\(true\)/);
  assert.doesNotMatch(automatic,/employeeRecentlyIdentified|approveCurrentUsb|startPcPort2Test/);
});
test('approval/denial/tamper audio are mapped only to event paths',()=>{
  assert.match(body(source,'void approveCurrentUsb(bool save)'),/if\(pcRouteActive\)[\s\S]*ManualSpeaker::queue\(ManualSpeaker::Cue::Approved\)/);
  assert.match(body(source,'void setApprovalState(ApprovalState state, const char *reason) {'),/state==ApprovalState::Denied[\s\S]*Cue::Denied/);
  assert.match(body(source,'void serviceVeml7700()'),/latestLux > tamperThreshold[\s\S]*Cue::WrongTamper/);
  assert.doesNotMatch(body(source,'void tuh_mount_cb(uint8_t address)'),/Cue::Approved/);
});
test('all literal dashboard element references exist and IDs are unique',()=>{
  const html=fs.readFileSync(path.join(root,'speaker-data/dashboard.html'),'utf8');
  const js=fs.readFileSync(path.join(root,'speaker-data/dashboard.js'),'utf8');
  const ids=[...html.matchAll(/\bid="([^"]+)"/g)].map(m=>m[1]);
  assert.equal(new Set(ids).size,ids.length);
  for(const m of js.matchAll(/(?<![A-Za-z])(?:\$|text)\('([^']+)'/g))assert.ok(ids.includes(m[1]),'Missing element '+m[1]);
});
test('speaker packaging includes real approved/denied/wrong-card files only',()=>{
  for(const name of ['approved.wav','denied.wav','wrong_card_tamper.wav']){
    const b=fs.readFileSync(path.join(root,'speaker-data/audio',name));
    assert.equal(b.toString('ascii',0,4),'RIFF');assert.equal(b.readUInt16LE(22),1);assert.equal(b.readUInt32LE(24),8000);assert.equal(b.readUInt16LE(34),16);
    assert.equal(b.readUInt32LE(40),b.length-44);
  }
});
