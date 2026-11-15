'use strict';

// Bounded, real-only history. A failed/stale sensor reading is a gap, never zero.

const IotCore=(()=>{

 const finite=v=>typeof v==='number'&&Number.isFinite(v);

 function validate(s){if(!s||typeof s.bootId!=='string'||!finite(s.uptimeMs)||!s.usb||s.usb.available!==false||!s.sensors||!s.indicator||!s.power||!s.card||!Array.isArray(s.events)||!s.command)throw Error('Unsupported controller response');for(const k of ['voltage','current','lux'])if(s.sensors[k]!==null&&!finite(s.sensors[k]))throw Error('Invalid sensor data');return s;}

 function sample(s,at){return {at,v:s.sensors.inaConnected&&finite(s.sensors.voltage)?s.sensors.voltage:null,i:s.sensors.inaConnected&&finite(s.sensors.current)?s.sensors.current:null};}

 function append(h,p){h.push(p);while(h.length>901||h.length&&h[0].at<p.at-900000)h.shift();return h;}

 function path(points,key,start,end,min,max){let d='',open=false,previous=0;for(const p of points){if(p.at<start||p.at>end)continue;const v=p[key];if(!finite(v)){open=false;continue;}if(previous&&p.at-previous>2500)open=false;const x=48+(p.at-start)/(end-start)*455,y=165-(v-min)/(max-min)*145;d+=(open?'L':'M')+x.toFixed(2)+','+y.toFixed(2)+' ';open=true;previous=p.at;}return d;}

 function mask(uid){const h=String(uid).replace(/[^a-f0-9]/gi,'');return h.length>4?'•••• '+h.slice(-4).toUpperCase():'••••';}

 return {finite,validate,sample,append,path,mask};

})();

const $=id=>document.getElementById(id);let current=null,lastReceived=0,connectionStarted=0,boot='',range=60,history=[],lastInaAt=-1,session=null,pending=null,editing=null,registryRevision=0,pollTimer=null,toastTimer=null,offlineGapAt=0,outputDraftsLoaded=false,awaitingPowerQualification=false;

const text=(id,value)=>{$(id).textContent=value;};

function notify(message){text('toast',message);$('toast').hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('toast').hidden=true,6500);}

async function api(path,body){const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),3500);try{const headers={'X-ZeroTrustUSB-Request':'dashboard'};const response=await fetch(path,{method:body?'POST':'GET',headers,body:body?new URLSearchParams(body):undefined,credentials:'same-origin',cache:'no-store',signal:controller.signal});let data;try{data=await response.json();}catch{throw Error('Controller returned an unreadable response');}if(response.status===401&&path!=='/api/login'){signedOut();throw Error('Session expired. Sign in again.');}if(!response.ok)throw Error(data.error||'Controller request failed');return data;}finally{clearTimeout(timer);}}

function signedOut(){session=null;pending=null;outputDraftsLoaded=false;awaitingPowerQualification=false;lastReceived=0;connectionStarted=0;history=[];current=null;boot='';lastInaAt=-1;clearTimeout(pollTimer);clearTimeout(toastTimer);$('toast').hidden=true;$('loginGate').hidden=false;$('app').hidden=true;text('indicatorValue','Unknown');text('powerValue','Unknown');text('powerHint','Waiting for controller telemetry.');text('powerStripTitle','Waiting for controller');text('powerStripHint','Output state is unknown.');text('inaStatus','INA219 · waiting');displayNumber('luxValue',null,'lux',1);displayNumber('voltageValue',null,'V',3);displayNumber('currentValue',null,'mA',2);text('luxHint','Waiting for a valid light reading.');text('cardName','No card scanned');text('cardRole','Waiting for a real card presentation.');text('avatar','?');text('cardTime','No card scanned in this session.');text('managementMessage','Waiting for saved records.');commandText('No command pending.');empty($('cardRows'),'Waiting for saved cards.',5);empty($('deviceRows'),'Waiting for saved USB policy.',5);empty($('eventRows'),'No events received.',3);cancelEdit();drawCharts();}

function isOnline(){return !!lastReceived&&Date.now()-lastReceived<4000&&current?.controller==='Online';}

function controls(){const unavailable=!isOnline()||session?.role!=='admin';for(const id of ['lightOn','lightOff','adminLightOn','adminLightOff','releaseLight'])$(id).disabled=unavailable||!!pending;for(const id of ['applyDisplay','applyColour','applyVolume','speakerBeep'])$(id).disabled=unavailable||!!pending;for(const id of ['overviewPowerOff','powerOff','speakerStop'])$(id).disabled=unavailable;for(const id of ['overviewPowerOn','powerOn'])$(id).disabled=unavailable||!!pending||!current?.power?.enableAvailable||['Enabled','Starting'].includes(current?.power?.state);}

function connection(){if(pending&&Date.now()-pending.at>5000){pending=null;commandText('Acknowledgement timed out. Check controller state before retrying.');}const online=isOnline(),connecting=!lastReceived&&connectionStarted&&Date.now()-connectionStarted<4000;text('connection',online?'Online':connecting?'Connecting':'Offline');$('connection').className='pill '+(online?'good':connecting?'':'bad');$('connectionWarning').hidden=online||!session||connecting;text('lastUpdate',lastReceived?(online?'Updated ':'Last update ')+new Date(lastReceived).toLocaleTimeString():'Waiting for controller');if(!online&&current){text('powerStripTitle','Controller offline');text('powerStripHint','Output state is unknown until fresh telemetry returns.');text('inaStatus','INA219 · unknown');text('indicatorValue','Unknown');text('powerValue','Unknown');text('powerHint','Last known: '+current.power.state+'. Live state unavailable.');text('luxHint','Last known reading. Live sensor state unavailable.');text('cardRole',(current.card.role||'Unknown')+' · Historical scan; controller offline');if(!offlineGapAt||Date.now()-offlineGapAt>1000){IotCore.append(history,{at:Date.now(),v:null,i:null});offlineGapAt=Date.now();}drawCharts();}controls();}

function commandText(message){text('commandStatus',message);text('adminCommandStatus',message);}

function relative(at,s=current){if(!at||!s)return 'No scan yet';return new Date(Date.now()-((s.uptimeMs-at)>>>0)).toLocaleTimeString();}

function displayNumber(id,value,unit,digits){$(id).replaceChildren(document.createTextNode(IotCore.finite(value)?value.toFixed(digits)+' ':'— '));const small=document.createElement('small');small.textContent=unit;$(id).append(small);}

function render(s){if(current&&boot===s.bootId&&((s.uptimeMs-current.uptimeMs)|0)<0)return;const changedRevision=current&&current.registryRevision!==s.registryRevision;current=s;lastReceived=Date.now();if(boot!==s.bootId){if(boot)notify('Controller restarted; history cleared and pending controls cancelled.');boot=s.bootId;outputDraftsLoaded=false;awaitingPowerQualification=false;history=[];lastInaAt=-1;pending=null;}if(changedRevision)refreshAdminIfVisible();

 const point=IotCore.sample(s,lastReceived);if(!s.sensors.inaConnected||s.sensors.sampleAtMs!==lastInaAt){IotCore.append(history,point);lastInaAt=s.sensors.sampleAtMs;}

 text('indicatorValue',s.indicator.state);text('powerValue',s.power.state);text('powerHint',s.power.state==='Fault'?'Controller reported a fault. See Admin Console for details.':s.power.state==='Starting'?'Starting output; checking fresh INA219 voltage.':s.power.state==='Enabled'?'Controller reports output enabled on the monitored branch.':s.power.state==='Disabled'?'Controller reports output disabled. Physical USB isolation is unverified.':'Output state unavailable.');text('adminPowerDetails',s.power.reason||'No power telemetry available.');text('powerStripTitle',s.power.state==='Enabled'?'5 V output is on':s.power.state==='Starting'?'Starting 5 V output':s.power.state==='Fault'?'Output stopped: check the fault reason':'5 V output is off');text('powerStripHint',s.power.state==='Fault'?s.power.reason:s.power.state==='Starting'?'Waiting for a full fresh voltage window. Raw readings are shown below.':s.power.state==='Disabled'?'An off output normally measures close to 0 V. Use Turn 5 V on for a powered reading.':'Only the monitored supply is enabled; USB data stays disconnected.');text('inaStatus',s.sensors.inaConnected?'INA219 · live':s.sensors.inaDetected?'INA219 · waiting':'INA219 · sensor error');$('inaStatus').className='pill '+(s.sensors.inaConnected?'good':'warn');displayNumber('luxValue',s.sensors.lux,'lux',1);text('luxHint',s.sensors.lightConnected?s.sensors.lightStatus:'SENSOR ERROR · No valid light reading.');displayNumber('voltageValue',s.sensors.voltage,'V',3);displayNumber('currentValue',s.sensors.current,'mA',2);

 text('cardName',s.card.name||'No card scanned');text('cardRole',(s.card.role||'Unknown')+' · '+(s.card.status||'No scan'));text('avatar',s.card.name&&s.card.scannedAtMs?s.card.name.slice(0,1).toUpperCase():'?');text('cardTime',s.card.scannedAtMs?'Last scanned '+relative(s.card.scannedAtMs,s)+' · Recognition history only':'Recognition history only. USB authorization unavailable.');

 text('managementMessage',s.management?.message||'No management pending.');$('saveCard').disabled=!!s.management?.pending;

 if(pending&&s.command.ackId===pending.id){const result=s.command.result||'Controller acknowledged';if(pending.action==='power_on')awaitingPowerQualification=result.startsWith('Pending:');commandText(result);notify(result);pending=null;refreshAdminIfVisible();}else if(pending&&Date.now()-pending.at>5000){commandText('Acknowledgement timed out. Check controller state before retrying.');pending=null;}

 if(awaitingPowerQualification&&s.power.state==='Enabled'){awaitingPowerQualification=false;commandText('Success: 5 V output qualified by fresh INA219 readings.');}else if(awaitingPowerQualification&&['Fault','Disabled'].includes(s.power.state)){awaitingPowerQualification=false;commandText('Output stopped: '+s.power.reason);}renderEvents(s);connection();renderOutputs(s);drawCharts();}

function drawChart(id,key,color,unit){const host=$(id),svg=host.querySelector('svg'),now=Date.now(),start=now-range*1000,points=history.filter(p=>p.at>=start);const valid=points.filter(p=>IotCore.finite(p[key]));let min=0,max=key==='v'?6:10;if(valid.length){const low=Math.min(...valid.map(p=>p[key])),high=Math.max(...valid.map(p=>p[key]));min=key==='v'?Math.max(0,low-.3):Math.min(0,low);max=Math.max(min+(key==='v'?.5:1),high+Math.max(Math.abs(high)*.15,key==='v'?.2:1));}

 const ns='http://www.w3.org/2000/svg';svg.replaceChildren();const make=(tag,attrs,value)=>{const el=document.createElementNS(ns,tag);for(const [k,v]of Object.entries(attrs))el.setAttribute(k,String(v));if(value!==undefined)el.textContent=value;svg.append(el);return el;};

 for(let i=0;i<4;i++){const y=20+i*145/3,v=max-i*(max-min)/3;make('line',{x1:48,x2:503,y1:y,y2:y,stroke:'#e8edf3','stroke-dasharray':'3 4'});make('text',{x:39,y:y+4,'text-anchor':'end',fill:'#7a8697','font-size':11},v.toFixed(key==='v'?2:1));}

 for(let i=0;i<3;i++)make('text',{x:48+i*455/2,y:191,'text-anchor':i===0?'start':i===2?'end':'middle',fill:'#7a8697','font-size':11},i===2?'Now':Math.round(range*(1-i/2)/60*10)/10+' min ago');

 make('path',{d:IotCore.path(points,key,start,now,min,max),fill:'none',stroke:color,'stroke-width':2.5,'stroke-linejoin':'round'});if(valid.length){const last=valid.at(-1);make('circle',{cx:48+(last.at-start)/(now-start)*455,cy:165-(last[key]-min)/(max-min)*145,r:3,fill:color});}

 host.querySelector('.chart-empty').hidden=valid.length>0;svg.onpointermove=e=>{const bounds=svg.getBoundingClientRect(),target=start+Math.max(0,Math.min(1,((e.clientX-bounds.left)/bounds.width*520-48)/455))*(now-start);const nearest=points.reduce((best,p)=>!best||Math.abs(p.at-target)<Math.abs(best.at-target)?p:best,null);if(nearest){const tip=host.querySelector('.tooltip');tip.hidden=false;tip.textContent=new Date(nearest.at).toLocaleTimeString()+' · '+(IotCore.finite(nearest[key])?nearest[key].toFixed(key==='v'?3:2)+' '+unit:'No valid sample');}};svg.onpointerleave=()=>host.querySelector('.tooltip').hidden=true;}

function drawCharts(){drawChart('voltageChart','v','#2859d9','V');drawChart('currentChart','i','#268879','mA');}

function cells(row,values){for(const v of values){const td=document.createElement('td');td.textContent=v;row.append(td);}return row;}

function empty(tbody,message,n){const row=document.createElement('tr'),td=document.createElement('td');td.colSpan=n;td.className='empty-row';td.textContent=message;row.append(td);tbody.replaceChildren(row);}

function renderEvents(s){const tbody=$('eventRows');tbody.replaceChildren();for(const e of [...s.events].reverse()){const row=document.createElement('tr');cells(row,[relative(e.atMs,s),e.action,e.result]);tbody.append(row);}if(!s.events.length)empty(tbody,'No controller events yet.',3);text('drops',s.droppedCardEvents?'RFID events dropped: '+s.droppedCardEvents+'. Some history may be missing.':'');}

function actionButton(label,callback,danger=false){const b=document.createElement('button');b.textContent=label;if(danger)b.className='danger';b.onclick=async()=>{b.disabled=true;try{await callback();}catch(e){notify(e.message);}finally{b.disabled=false;}};return b;}

async function refreshAdmin(){try{const [c,d]=await Promise.all([api('/api/cards'),api('/api/policy')]);registryRevision=c.revision;$('firstAdmin').hidden=!c.needsProvisioning;const tbody=$('cardRows');tbody.replaceChildren();for(const card of c.cards){const tr=document.createElement('tr');cells(tr,[card.name,card.role,IotCore.mask(card.uid),card.enabled?'Active':'Disabled']);const actions=document.createElement('td');if(c.editable){actions.append(actionButton('Edit',()=>{editing=card;text('saveCard','Save changes');$('cancelEdit').hidden=false;$('cardOwner').value=card.name;$('cardUid').value=card.uid;$('cardUid').readOnly=true;$('cardRoleInput').value=card.role.toLowerCase();$('cardOwner').focus();}),actionButton(card.enabled?'Disable':'Enable',()=>stageCard('update',{uid:card.uid,enabled:String(!card.enabled)})),actionButton('Remove',()=>{if(confirm('Remove this saved card? A fresh admin-card tap will be required.'))return stageCard('remove',{uid:card.uid});},true));}tr.append(actions);tbody.append(tr);}if(!c.cards.length)empty(tbody,'No saved cards. Use explicit first-admin setup below.',5);

 const devices=$('deviceRows');devices.replaceChildren();for(const record of d.records){const tr=document.createElement('tr'),hex=v=>typeof v==='number'?v.toString(16).padStart(4,'0').toUpperCase():'Unknown';cells(tr,[record.product||'Saved USB device',hex(record.vid)+' / '+hex(record.pid),record.fingerprint.slice(0,8)+'…',record.enabled?'Enabled policy':'Disabled policy']);const td=document.createElement('td');if(d.editable)td.append(actionButton(record.enabled?'Disable policy':'Enable policy',async()=>{await api('/api/policy/update',{fingerprint:record.fingerprint,enabled:String(!record.enabled)});notify('Saved policy updated. USB enforcement remains unavailable.');await refreshAdmin();}));tr.append(td);devices.append(tr);}if(!d.records.length)empty(devices,d.editable?'No saved USB device records. Discovery requires the replacement module.':'Saved USB policy storage unavailable; no records invented.',5);

 }catch(e){notify(e.message);}}

function refreshAdminIfVisible(){if(!$('admin').hidden)refreshAdmin();}

async function stageCard(operation,fields){await api('/api/cards/'+operation,{...fields,revision:String(registryRevision)});notify('Pending: remove and tap a registered admin card within 60 seconds.');await refreshAdmin();await refresh();}

async function control(action,fields={}){if(!isOnline()||(pending&&!['power_off','speaker_stop'].includes(action)))return;if(['indicator_on','indicator_color'].includes(action)&&!confirm('Confirm the ring has external 5 V, common ground and DIN on GPIO48. The data line is direct 3.3 V. Continue?'))return;if(action==='power_off')awaitingPowerQualification=false;const request={id:-1,at:Date.now(),action};pending=request;commandText('Pending · waiting for controller acknowledgement…');controls();try{const ack=await api('/api/control',{action,bootId:boot,powerConfirmed:['indicator_on','indicator_color'].includes(action)?'true':'false',...fields});if(!Number.isInteger(ack.id))throw Error('Controller did not return a command ID');if(pending!==request)return;request.id=ack.id;await refresh();}catch(e){if(pending!==request)return;pending=null;commandText('Error: '+e.message);notify(e.message);controls();}}

function showTab(admin){$('overview').hidden=admin;$('admin').hidden=!admin;$('navOverview').setAttribute('aria-current',admin?'false':'page');$('navAdmin').setAttribute('aria-current',admin?'page':'false');text('pageTitle',admin?'Admin Console':'Overview');text('pageSub',admin?'Manage saved records and controller settings.':'A clear view of your live controller.');if(admin)refreshAdmin();else drawCharts();}

async function refresh(){if(!session)return;try{render(IotCore.validate(await api('/api/state')));}catch(e){connection();if(session)text('commandStatus','Connection: '+e.message);}}

async function poll(){await refresh();if(session)pollTimer=setTimeout(poll,1000);}

async function loginSuccess(s){if(s.role!=='admin')throw Error('This console requires an authenticated administrator.');session=s;connectionStarted=Date.now();$('loginGate').hidden=true;$('app').hidden=false;text('account',s.username+' · Administrator');$('password').value='';await poll();}

$('loginForm').onsubmit=async e=>{e.preventDefault();$('loginButton').disabled=true;$('loginError').hidden=true;try{await loginSuccess(await api('/api/login',{username:$('username').value,password:$('password').value}));}catch(err){text('loginError',err.message);$('loginError').hidden=false;}finally{$('loginButton').disabled=false;}};

async function logout(){try{await api('/api/logout',{});}catch{}signedOut();}

$('signOut').onclick=logout;$('mobileLogout').onclick=logout;$('navOverview').onclick=()=>showTab(false);$('navAdmin').onclick=()=>showTab(true);

for(const id of ['lightOn','adminLightOn'])$(id).onclick=()=>control('indicator_on');for(const id of ['lightOff','adminLightOff'])$(id).onclick=()=>control('indicator_off');for(const id of ['powerOff','overviewPowerOff'])$(id).onclick=()=>control('power_off');for(const id of ['overviewPowerOn','powerOn'])$(id).onclick=()=>control('power_on');$('releaseLight').onclick=()=>control('indicator_release');$('refreshAdmin').onclick=refreshAdmin;

for(const b of document.querySelectorAll('[data-range]'))b.onclick=()=>{range=Number(b.dataset.range);for(const other of document.querySelectorAll('[data-range]'))other.setAttribute('aria-pressed',String(other===b));drawCharts();};

$('cardForm').onsubmit=async e=>{e.preventDefault();try{await stageCard(editing?'update':'add',{uid:$('cardUid').value,name:$('cardOwner').value,role:$('cardRoleInput').value});cancelEdit();}catch(err){notify(err.message);}};

$('useLastCard').onclick=()=>{if(editing){notify('Cancel editing before adding a different card.');return;}if(!isOnline()||!current?.card?.uid||!current.card.scannedAtMs){notify('Present a card to the reader first.');return;}$('cardUid').value=current.card.uid;notify('Last scanned UID copied. Enter the name and role, then explicitly add the card.');};

function cancelEdit(){editing=null;$('cardUid').readOnly=false;$('cardForm').reset();text('saveCard','Add card');$('cancelEdit').hidden=true;}$('cancelEdit').onclick=cancelEdit;

$('provision').onclick=async()=>{if(!confirm('Arm FIRST ADMIN provisioning for the exact UID entered? No card is enrolled until a fresh matching tap.'))return;try{await api('/api/cards/provision',{uid:$('cardUid').value,name:$('cardOwner').value,confirm:'FIRST_ADMIN'});notify('Setup armed. Remove and retap that exact card within 60 seconds.');await refresh();}catch(e){notify(e.message);}};

setInterval(connection,1000);window.addEventListener('resize',()=>{if(session)drawCharts();});

(async()=>{try{const s=await api('/api/session');await loginSuccess(s);}catch{signedOut();}})();



function renderOutputs(s){
 if(!outputDraftsLoaded&&isOnline()&&s.display&&s.speaker&&typeof s.ringColour==='number'){
  $('displayMode').value=s.display.mode;$('displayMessage').value=s.display.message||'';$('ringColourInput').value='#'+s.ringColour.toString(16).padStart(6,'0');$('speakerVolumeInput').value=s.speaker.volume;text('speakerVolumeDraft',s.speaker.volume+'%');outputDraftsLoaded=true;
 }


 text('displayReported',s.display?'Controller: '+(s.display.mode==='message'?'Custom message':s.display.mode==='blank'?'Blank screen':'Live status'):'Display control unavailable');

 text('colourReported',typeof s.ringColour==='number'?'Controller colour: #'+s.ringColour.toString(16).padStart(6,'0').toUpperCase():'Controller colour unknown.');

 text('speakerReported',s.speaker?(s.speaker.ready?'Controller volume: '+s.speaker.volume+'%'+(s.speaker.playing?' · Playing':' · Silent'):'Speaker initialization unavailable'):'Speaker control unavailable');

 if(!s.speaker?.ready)$('speakerBeep').disabled=true;

}

$('displayForm').onsubmit=async e=>{e.preventDefault();await control('display_set',{mode:$('displayMode').value,message:$('displayMessage').value});};

$('applyColour').onclick=()=>control('indicator_color',{colour:$('ringColourInput').value});

$('speakerVolumeInput').oninput=()=>text('speakerVolumeDraft',$('speakerVolumeInput').value+'%');

$('applyVolume').onclick=()=>control('speaker_volume',{volume:$('speakerVolumeInput').value});

$('speakerBeep').onclick=()=>control('speaker_beep');$('speakerStop').onclick=()=>control('speaker_stop');

