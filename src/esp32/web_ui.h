#pragma once

#include <Arduino.h>
#include "../version.h"

static const char kWebUi[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Meshcore Updater</title>
<style>
:root{--ink:#202823;--muted:#606962;--paper:#f8faf8;--line:#d4dcd5;--green:#126344;--amber:#976121;--danger:#ab2929}
*{box-sizing:border-box}body{margin:0;background:var(--paper);color:var(--ink);font:16px "Trebuchet MS",sans-serif;letter-spacing:0}
header{border-bottom:1px solid var(--line);padding:22px 24px;background:#edf2ee}
.wrap{max-width:960px;margin:auto}header .wrap{display:flex;align-items:center;justify-content:space-between;gap:16px}
h1{font-family:Bahnschrift,"Trebuchet MS",sans-serif;font-size:26px;margin:0;font-weight:600}.hardware{font-size:13px;color:var(--muted)}
.header-brand{display:grid;gap:6px;min-width:0}
.header-meta{display:grid;gap:6px;min-width:0;text-align:right}.connection{display:flex;justify-content:flex-end;flex-wrap:wrap;gap:4px 16px;margin:0;font-size:13px;overflow-wrap:anywhere}.connection span{min-width:0}
nav{display:flex;flex-wrap:wrap;gap:8px 24px;padding:16px 24px 0}nav a{display:block;padding:8px 0;text-decoration:none;border-bottom:2px solid transparent}nav a[aria-current=page]{border-color:var(--green);font-weight:bold}
main{padding:12px 24px 32px}section{padding:26px 0;border-bottom:1px solid var(--line)}h2{font-size:18px;margin:0 0 18px}
.statusline{display:flex;justify-content:space-between;gap:16px;align-items:center;margin-bottom:16px}#state{overflow-wrap:anywhere;font-size:18px}
#percent{font:24px Bahnschrift,sans-serif;font-variant-numeric:tabular-nums;min-width:64px;text-align:right}
.transfer-timing{margin:10px 0 0;color:var(--muted);font-size:13px;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
.signal-top{display:flex;justify-content:space-between;align-items:baseline;gap:16px}.signal-top h2{margin-bottom:10px}
#signal-rssi{font:26px Bahnschrift,sans-serif;font-variant-numeric:tabular-nums;white-space:nowrap}
.signal-meta{display:flex;flex-wrap:wrap;gap:8px 24px;color:var(--muted);font-size:13px;margin:12px 0;overflow-wrap:anywhere}
#signal-state{margin:0 0 12px;color:var(--muted);font-size:14px}#signal-meter{display:block;width:100%;height:14px;accent-color:var(--green)}
.signal-chart{height:224px;width:100%;position:relative;margin-top:16px}#signal-chart{display:block;width:100%;height:100%}
progress{display:block;width:100%;height:12px;accent-color:var(--green)}.facts{display:flex;gap:24px;flex-wrap:wrap;margin:16px 0 0;color:var(--muted);font-size:13px}
.storage-summary{margin-bottom:24px}#storage-meter{display:block;width:100%;height:16px;accent-color:var(--green)}
.columns{display:grid;grid-template-columns:1fr 1fr;gap:36px}.columns section{min-width:0}
label{display:block;font-size:14px;margin-bottom:10px}input[type=file]{width:100%;font:inherit;font-size:14px;margin:0 0 18px}
input::file-selector-button{padding:10px 12px;border:1px solid var(--line);background:#fff;border-radius:4px;margin-right:10px;cursor:pointer}
select{width:100%;min-width:0;height:44px;margin-bottom:12px;border:1px solid var(--line);border-radius:4px;padding:8px;background:#fff;color:var(--ink);font:14px "Trebuchet MS",sans-serif}
input[type=text],input[type=password]{width:100%;min-width:0;height:44px;margin-bottom:16px;border:1px solid var(--line);border-radius:4px;padding:10px;background:#fff;color:var(--ink);font:16px "Trebuchet MS",sans-serif}
.wifi-layout{display:grid;grid-template-columns:1fr 1fr;gap:36px;margin-top:22px}.wifi-layout>*{min-width:0}.wifi-layout h3{font-size:15px;margin:0 0 16px}
.wifi-status{margin:0 0 10px;overflow-wrap:anywhere}
#wifi-networks{list-style:none;padding:0;margin:0}#wifi-networks li{display:flex;align-items:center;justify-content:space-between;gap:12px;border-bottom:1px solid var(--line);padding:12px 0}
.wifi-name{min-width:0;overflow-wrap:anywhere}.wifi-name small{display:block;color:var(--muted);font-size:12px;margin-top:4px}.wifi-actions{display:flex;gap:8px;flex-wrap:wrap;flex-shrink:0}.wifi-actions button{padding:9px 10px;font-size:13px}
button.danger{color:var(--danger);border-color:var(--danger);background:transparent}
.wifi-actions button.wifi-move{width:36px;padding:0;font-size:20px;line-height:1}
button{font:inherit;font-size:14px;font-weight:bold;padding:11px 16px;min-height:42px;border:1px solid var(--green);border-radius:4px;background:var(--green);color:#fff;cursor:pointer}
button.secondary{background:transparent;color:var(--green)}button:disabled{opacity:.45;cursor:not-allowed}button:focus-visible,a:focus-visible,input:focus-visible,textarea:focus-visible{outline:3px solid #b37b2d;outline-offset:3px}
textarea{width:100%;resize:vertical;min-height:255px;border:1px solid var(--line);border-radius:4px;padding:12px;background:#fff;color:var(--ink);font:13px/1.6 Consolas,monospace;margin-bottom:12px}
.actions{display:flex;align-items:center;gap:12px;flex-wrap:wrap}.fileinfo{min-height:40px;margin:0 0 20px;font-size:14px;color:var(--muted);overflow-wrap:anywhere}
#notice{min-height:24px;margin-top:18px;color:var(--green);overflow-wrap:anywhere}#notice.error{color:var(--danger)}
#notice:empty{display:none}
#format{background:var(--amber);border-color:var(--amber)}[hidden]{display:none!important}
.loghead{display:flex;justify-content:space-between;align-items:center;gap:12px;margin-bottom:14px}.loghead h2{margin:0}a{color:var(--green);font-size:14px}
pre{margin:0;max-height:300px;min-height:120px;overflow:auto;background:#eaf0ec;border-left:3px solid var(--green);padding:14px;font:12px/1.65 Consolas,monospace;white-space:pre-wrap;overflow-wrap:anywhere}
@media(max-width:650px){header{padding:18px 16px}header .wrap{align-items:flex-start;flex-direction:column;gap:6px}.header-meta{max-width:100%;text-align:left}.connection{justify-content:flex-start}nav{padding:12px 16px 0}main{padding:6px 16px 24px}.columns{grid-template-columns:1fr;gap:0}.facts{gap:10px 20px}h1{font-size:24px}.statusline{align-items:flex-start}.wifi-layout{grid-template-columns:1fr;gap:24px}#wifi-networks li{align-items:flex-start;flex-direction:column}.wifi-actions{flex-shrink:1}}
</style>
</head>
<body>
<header><div class="wrap"><div class="header-brand"><h1>Meshcore Updater</h1><span id="header-version" class="hardware">FW v)HTML" UPDATER_VERSION R"HTML(</span></div><div class="header-meta"><span class="hardware">ESP32 / Nordic Legacy DFU</span><p class="connection" role="status"><span id="header-wifi">Wi-Fi: --</span><span id="header-ip">IP: --</span></p></div></div></header>
<nav class="wrap" aria-label="Main navigation"><a id="nav-updater" href="/" aria-current="page">Updater</a><a id="nav-targets" href="/targets">Targets</a><a id="nav-firmware" href="/firmware">Firmware</a><a id="nav-settings" href="/settings">Settings</a></nav>
<main class="wrap">
<section id="device-status" aria-label="Update status" hidden><div class="statusline"><strong id="state" role="status">Connecting</strong><span id="percent">0%</span></div>
<progress id="progress" max="100" value="0" aria-label="Firmware transfer"></progress><p id="transfer-eta" class="transfer-timing" hidden></p></section>
<div id="notice" role="status" aria-live="polite"></div><button id="format" hidden>Initialize Storage</button>
<div id="updater-view">
<section aria-labelledby="signal-heading"><div class="signal-top"><h2 id="signal-heading">Target Signal</h2><strong id="signal-rssi">-- dBm</strong></div>
<p id="signal-state" role="status">Checking signal</p><meter id="signal-meter" min="-120" max="0" low="-80" high="-60" optimum="0" value="-120" aria-label="Target BLE signal" aria-valuetext="No signal"></meter>
<div class="signal-meta"><span id="signal-target">Target MAC: --</span><span id="signal-observed">Observed MAC: --</span><span id="signal-seen">Last seen: --</span></div>
<div class="signal-chart"><canvas id="signal-chart" role="img" aria-label="BLE signal history. RSSI in dBm, time in seconds ago over the last 120 seconds."></canvas></div></section>
<section><h2>Firmware</h2><label for="updater-target">Target</label><select id="updater-target" disabled><option value="">Current / unsaved target</option></select>
<label for="bundle">Stored bundle</label><select id="bundle" disabled><option value="">No firmware loaded</option></select>
<p id="fileinfo" class="fileinfo">No firmware selected</p><button id="start" type="button" disabled>Start Update</button></section>
<section><div class="loghead"><h2>Session Log</h2><a href="/api/log" target="_blank" rel="noopener">Open Log</a></div><pre id="log" aria-label="Session log"></pre></section>
</div>
<section id="firmware-view" aria-labelledby="firmware-heading" hidden><h2 id="firmware-heading">Firmware</h2>
<div class="storage-summary"><div class="statusline"><strong>Storage</strong><span id="storage-percent" role="status">--</span></div>
<meter id="storage-meter" min="0" max="100" low="75" high="90" optimum="0" value="0" aria-label="Storage used" hidden></meter>
<div class="facts"><span id="capacity">Storage: --</span><span id="flash">Flash: --</span></div></div>
<label for="firmware-bundle">Stored bundle</label><select id="firmware-bundle" disabled><option value="">No firmware loaded</option></select>
<p id="firmware-info" class="fileinfo">No firmware selected</p><button id="delete" class="danger" type="button" disabled>Delete ZIP</button>
<form id="uploadform" style="margin-top:24px"><label for="firmware">Nordic DFU bundles</label><input id="firmware" type="file" accept=".zip" multiple required><button id="upload" type="submit" class="secondary">Upload ZIPs</button></form></section>
<section id="targets-view" aria-labelledby="targets-heading" hidden><h2 id="targets-heading">Target Configuration</h2><label for="target-profile">Saved targets <span id="target-count"></span></label><select id="target-profile" disabled><option value="">Current / unsaved target</option></select>
<div class="actions" style="margin-bottom:20px"><button id="target-new" type="button" class="secondary" disabled>New Target</button><button id="target-delete" type="button" class="danger" disabled>Delete Target</button></div>
<form id="configform"><label for="target-name">Target name</label><input id="target-name" type="text" maxlength="64" required autocomplete="off" autocapitalize="off" spellcheck="false" disabled>
<label for="config">CONFIG.TXT</label><textarea id="config" spellcheck="false" autocapitalize="off" aria-label="Target configuration"></textarea><button id="save" type="submit" class="secondary" disabled>Save Target</button></form></section>
<section id="settings-view" aria-labelledby="wifi-heading" hidden><h2 id="wifi-heading">Wi-Fi</h2><p id="wifi-state" class="wifi-status" role="status">Checking connection</p>
<div class="wifi-layout"><div><h3>Saved networks <span id="wifi-count"></span></h3><ul id="wifi-networks"></ul></div>
<form id="wifiform"><h3 id="wifi-form-title">Add Network</h3><label for="wifi-ssid">Network name (SSID)</label><input id="wifi-ssid" type="text" maxlength="32" required autocomplete="off" autocapitalize="off" spellcheck="false" disabled>
<label for="wifi-password">Password (empty for an open network)</label><input id="wifi-password" type="password" minlength="8" maxlength="63" autocomplete="new-password" disabled>
<div class="actions"><button id="wifi-save" type="submit" disabled>Save Network</button><button id="wifi-cancel" type="button" class="secondary" hidden>Cancel</button></div></form></div></section>
</main>
<script>
const element=id=>document.getElementById(id);
const settingsPage=location.pathname==='/settings';
const targetsPage=location.pathname==='/targets';
const firmwarePage=location.pathname==='/firmware';
const updaterPage=!settingsPage&&!targetsPage&&!firmwarePage;
element('device-status').hidden=!updaterPage;
element('updater-view').hidden=!updaterPage;element('targets-view').hidden=!targetsPage;element('firmware-view').hidden=!firmwarePage;element('settings-view').hidden=!settingsPage;
for(const [id,active] of [['nav-updater',updaterPage],['nav-targets',targetsPage],['nav-firmware',firmwarePage],['nav-settings',settingsPage]]){element(id).removeAttribute('aria-current');if(active)element(id).setAttribute('aria-current','page');}
if(settingsPage)document.title='Settings / Meshcore Updater';
if(targetsPage)document.title='Targets / Meshcore Updater';
if(firmwarePage)document.title='Firmware / Meshcore Updater';
let pending=false,configLoaded=false,lastRunning=false,dirty=false;
let bundles=[],selectedName='',busy=true;
let profiles=[],profileId='',profilesLoaded=false,maxProfiles=25;
let wifiBusy=true;
let signalSamples=[],signalTarget='',signalSequence=null;
function drawSignal(){
const canvas=element('signal-chart'),context=canvas.getContext('2d');
const width=canvas.clientWidth,height=canvas.clientHeight,scale=window.devicePixelRatio||1;
if(!width||!height)return;
canvas.width=Math.round(width*scale);canvas.height=Math.round(height*scale);context.scale(scale,scale);
const left=44,right=width-14,top=28,bottom=height-44,plotWidth=right-left,plotHeight=bottom-top;
const horizontal=age=>left+(1-age/120000)*plotWidth;
const vertical=rssi=>bottom-(Math.max(-120,Math.min(0,rssi))+120)/120*plotHeight;
context.font='12px "Trebuchet MS",sans-serif';context.fillStyle='#606962';context.textBaseline='middle';
context.fillText('RSSI (dBm)',left,11);
context.textAlign='center';context.fillText('Time (s ago)',left+plotWidth/2,height-8);
for(let level=-120;level<=0;level+=20){
const position=vertical(level);context.strokeStyle='#d4dcd5';context.lineWidth=1;
context.beginPath();context.moveTo(left,position);context.lineTo(right,position);context.stroke();
context.fillStyle='#606962';context.textAlign='right';context.fillText(String(level),left-9,position);
}
for(const seconds of [120,90,60,30,0]){
const position=horizontal(seconds*1000);context.strokeStyle='#e3e9e4';
context.beginPath();context.moveTo(position,top);context.lineTo(position,bottom);context.stroke();
context.fillStyle='#606962';context.textAlign='center';context.fillText(String(seconds),position,bottom+16);
}
context.strokeStyle='#8c9a90';context.beginPath();context.moveTo(left,top);context.lineTo(left,bottom);context.lineTo(right,bottom);context.stroke();
const now=Date.now();signalSamples=signalSamples.filter(sample=>now-sample.time<=120000&&now>=sample.time&&Number.isFinite(sample.rssi));
const segments=[];let segment=[];
for(const sample of signalSamples){
if(segment.length&&sample.time-segment[segment.length-1].time>=10000){segments.push(segment);segment=[];}
segment.push({...sample,horizontal:horizontal(now-sample.time),vertical:vertical(sample.rssi)});
}
if(segment.length)segments.push(segment);
context.save();context.beginPath();context.rect(left-3,top-3,plotWidth+6,plotHeight+6);context.clip();
for(const points of segments){
context.beginPath();context.moveTo(points[0].horizontal,bottom);
for(const point of points)context.lineTo(point.horizontal,point.vertical);
context.lineTo(points[points.length-1].horizontal,bottom);context.closePath();context.fillStyle='rgba(18,99,68,0.09)';context.fill();
context.beginPath();context.moveTo(points[0].horizontal,points[0].vertical);
for(const point of points)context.lineTo(point.horizontal,point.vertical);
context.strokeStyle='#126344';context.lineWidth=2;context.lineJoin='round';context.stroke();
context.fillStyle='#126344';
for(const point of points){context.beginPath();context.arc(point.horizontal,point.vertical,2,0,Math.PI*2);context.fill();}
}
context.restore();
if(!signalSamples.length){context.fillStyle='#606962';context.textAlign='center';context.fillText('No signal samples',left+plotWidth/2,top+plotHeight/2);}
canvas.setAttribute('aria-label','BLE signal history. RSSI from -120 to 0 dBm; time from 120 to 0 seconds ago. '+(signalSamples.length?'Latest sample: '+signalSamples[signalSamples.length-1].rssi+' dBm.':'No signal samples.'));
}
function renderSignal(data){if(!data){element('signal-state').textContent='Signal monitor unavailable';return;}if(signalTarget!==data.target_mac){signalTarget=data.target_mac;signalSamples=[];signalSequence=null;}element('signal-target').textContent='Target MAC: '+(data.target_mac||'--');element('signal-observed').textContent='Observed MAC: '+(data.seen?data.observed_mac:'--');element('signal-seen').textContent='Last seen: '+(data.seen?Math.floor(data.last_seen_ms/1000)+' s ago':'--');const live=data.enabled&&data.fresh&&!data.paused&&!data.scan_error;element('signal-rssi').textContent=live?data.rssi+' dBm':'-- dBm';element('signal-meter').value=live?data.rssi:-120;element('signal-meter').setAttribute('aria-valuetext',live?data.rssi+' dBm':'No current signal');element('signal-state').textContent=!data.enabled?'No target MAC configured':data.paused?'Paused / updater busy':data.scan_error?'BLE scan unavailable / retrying':!data.seen?'Waiting for target':!data.fresh?'Target not detected':data.rssi>=-60?'Strong':data.rssi>=-80?'Moderate':'Weak';if(live&&signalSequence!==data.sequence){signalSamples.push({time:Date.now()-data.last_seen_ms,rssi:data.rssi});signalSequence=data.sequence;}drawSignal();}
if(updaterPage)window.addEventListener('resize',drawSignal);
function notice(text,error=false){element('notice').textContent=text;element('notice').className=error?'error':'';}
function size(bytes){return (bytes/1024).toFixed(1)+' KiB';}
function renderStorage(data){const available=data?.storage_ready&&Number.isFinite(data.total_bytes)&&data.total_bytes>0&&Number.isFinite(data.free_bytes)&&data.free_bytes>=0&&data.free_bytes<=data.total_bytes;
const meter=element('storage-meter');meter.hidden=!available;element('flash').textContent='Flash: '+(data&&Number.isFinite(data.flash_bytes)?size(data.flash_bytes):'--');
if(!available){element('storage-percent').textContent='--';element('capacity').textContent=data&&!data.storage_ready?'Storage not initialized':'Storage unavailable';meter.removeAttribute('aria-valuetext');return;}
const used=data.total_bytes-data.free_bytes,percent=used/data.total_bytes*100;meter.value=percent;element('storage-percent').textContent=percent.toFixed(1)+'% used';element('capacity').textContent=size(used)+' used / '+size(data.total_bytes)+' total / '+size(data.free_bytes)+' free';meter.setAttribute('aria-valuetext',percent.toFixed(1)+'% used, '+size(data.free_bytes)+' free');}
async function request(path,options={}){const response=await fetch(path,{cache:'no-store',...options});if(!response.ok){let detail;try{detail=(await response.json()).error;}catch{}throw Error(detail||'Request failed: '+response.status);}return response;}
async function loadConfig(){element('config').value=await(await request('/api/config')).text();configLoaded=true;dirty=false;}
async function loadTargets(preferredId=null){const data=await(await request('/api/targets')).json();profiles=data.profiles.sort((first,second)=>first.name.localeCompare(second.name));maxProfiles=data.max_profiles;profilesLoaded=true;
profileId=preferredId===null?String(profiles.find(profile=>profile.active)?.id??''):profiles.some(profile=>String(profile.id)===String(preferredId))?String(preferredId):'';
for(const id of ['target-profile','updater-target']){const select=element(id);select.replaceChildren(new Option('Current / unsaved target',''));for(const profile of profiles)select.add(new Option(profile.name+(profile.active?' (active)':''),String(profile.id)));select.value=profileId;}
element('target-name').value=profiles.find(profile=>String(profile.id)===profileId)?.name||'';element('target-count').textContent='('+profiles.length+'/'+maxProfiles+')';lock(pending||busy);updateSelection();}
function lock(active){for(const id of ['upload','save','firmware','config','format','bundle','firmware-bundle'])element(id).disabled=active;
for(const id of ['target-profile','target-name','updater-target'])element(id).disabled=active||!profilesLoaded;
element('target-new').disabled=active||!profilesLoaded||profiles.length>=maxProfiles;element('target-delete').disabled=active||!profileId;
element('save').disabled=active||!profilesLoaded||(!profileId&&profiles.length>=maxProfiles);}
function markDirty(){dirty=true;updateSelection();}
function newTarget(){profileId='';element('target-profile').value='';element('target-name').value='';markDirty();lock(pending||busy);element('target-name').focus();}
function lockWifi(active){for(const control of element('wifiform').querySelectorAll('input,button'))control.disabled=active;for(const control of element('wifi-networks').querySelectorAll('button'))control.disabled=active||control.dataset.boundary==='true';}
function resetWifiForm(){element('wifiform').reset();element('wifi-form-title').textContent='Add Network';element('wifi-save').textContent='Save Network';element('wifi-cancel').hidden=true;}
function renderConnection(data){element('header-wifi').textContent='Wi-Fi: '+(!data?'Connection lost':data.connected?data.ssid:(data.ap_ssid||'Access point')+' (AP)');element('header-ip').textContent='IP: '+(!data?'--':(data.connected?data.ip:data.ap_ip)||'--');}
function renderWifi(data){wifiBusy=lastRunning||!data?.settings_ready;if(!data){element('wifi-state').textContent='Wi-Fi status unavailable';lockWifi(true);return;}
element('wifi-state').textContent=data.state;element('wifi-count').textContent='('+(data.networks||[]).length+'/'+data.max_networks+')';
const signature=JSON.stringify([data.networks,data.connected,data.ssid]);const list=element('wifi-networks');if(list.dataset.signature!==signature){list.replaceChildren();if(!data.networks.length){const empty=document.createElement('li');empty.textContent='No saved networks';list.append(empty);}
for(const [index,network] of data.networks.entries()){const row=document.createElement('li'),name=document.createElement('div'),detail=document.createElement('small'),buttons=document.createElement('div');name.className='wifi-name';name.textContent=network.ssid;detail.textContent='Priority '+(index+1)+' / '+(data.connected&&data.ssid===network.ssid?'Connected / ':'')+(network.secured?'Password protected':'Open network');name.append(detail);buttons.className='wifi-actions';
for(const direction of [-1,1]){const button=document.createElement('button');button.type='button';button.className='secondary wifi-move';button.innerHTML=direction<0?'&uarr;':'&darr;';button.title=direction<0?'Increase priority':'Decrease priority';button.setAttribute('aria-label',button.title+' / '+network.ssid);button.dataset.boundary=String(direction<0?index===0:index===data.networks.length-1);button.addEventListener('click',()=>action(async()=>{await request('/api/wifi/priority',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:network.ssid,direction})});const updated=await(await request('/api/status')).json();renderWifi(updated.wifi);notice('Network priority saved');}));buttons.append(button);}
for(const [label,operation] of [['Connect',()=>action(async()=>{await request('/api/wifi/connect',{method:'POST',headers:{'Content-Type':'text/plain'},body:network.ssid});notice('Connecting to '+network.ssid);})],['Edit',()=>{element('wifi-ssid').value=network.ssid;element('wifi-password').value='';element('wifi-form-title').textContent='Edit Network';element('wifi-save').textContent='Save Changes';element('wifi-cancel').hidden=false;element('wifi-password').focus();}],['Forget',()=>{if(confirm('Forget '+network.ssid+'?'))action(async()=>{await request('/api/wifi?ssid='+encodeURIComponent(network.ssid),{method:'DELETE'});notice('Network removed');});}]]){const button=document.createElement('button');button.type='button';button.textContent=label;button.className=label==='Forget'?'danger':'secondary';button.addEventListener('click',operation);buttons.append(button);}row.append(name,buttons);list.append(row);}list.dataset.signature=signature;}lockWifi(pending||wifiBusy);}
function updateSelection(){const selected=bundles.find(item=>item.name===selectedName);for(const id of ['fileinfo','firmware-info'])element(id).textContent=selected?selected.name+' / '+size(selected.bytes):'No firmware selected';element('start').disabled=pending||busy||!selected||dirty||!profilesLoaded;element('delete').disabled=pending||busy||!selected;}
function renderBundles(items,activeName){bundles=items.sort((first,second)=>first.name.localeCompare(second.name));if(!bundles.some(item=>item.name===selectedName))selectedName=bundles.some(item=>item.name===activeName)?activeName:(bundles[0]?.name||'');const signature=JSON.stringify(bundles);for(const id of ['bundle','firmware-bundle']){const select=element(id);if(select.dataset.signature!==signature){select.replaceChildren();if(!bundles.length)select.add(new Option('No firmware loaded',''));for(const item of bundles)select.add(new Option(item.name,item.name));select.dataset.signature=signature;}select.value=selectedName;}updateSelection();}
function renderEta(data){const output=element('transfer-eta');const available=data&&data.running&&data.progress>0&&data.progress<100&&Number.isFinite(data.eta_seconds)&&data.eta_seconds>=0;output.hidden=!updaterPage||!available;output.textContent='';if(!available)return;const seconds=Math.ceil(data.eta_seconds);const hours=Math.floor(seconds/3600),minutes=Math.floor(seconds/60)%60;output.textContent='Estimated transfer remaining: '+(hours?hours+' h ':'')+(hours||minutes?minutes+' min ':'')+(seconds%60)+' s';}
async function refresh(){try{const data=await(await request('/api/status')).json();element('state').textContent=data.state;element('percent').textContent=data.progress+'%';element('progress').value=data.progress;renderEta(data);
if(firmwarePage)renderStorage(data);
element('format').hidden=data.storage_ready;busy=data.running||!data.storage_ready;
lock(pending||busy);element('format').disabled=pending||data.running;const wasRunning=lastRunning;lastRunning=data.running;
renderConnection(data.wifi);
if(settingsPage){renderWifi(data.wifi);}else{
if(targetsPage&&data.storage_ready&&!configLoaded)await loadConfig();if((updaterPage||targetsPage)&&data.storage_ready&&!profilesLoaded&&!pending)await loadTargets(profileId||null);
if(updaterPage||firmwarePage)renderBundles(data.bundles||[],data.active_bundle);
if(updaterPage){renderSignal(data.signal);const log=await(await request('/api/log')).text();const changed=element('log').textContent!==log;element('log').textContent=log;if(changed)element('log').scrollTop=element('log').scrollHeight;}}
if(wasRunning&&!data.running)notice(data.state,data.state.startsWith('Failed'));
}catch(error){busy=true;lock(true);updateSelection();renderConnection(null);renderEta(null);if(firmwarePage)renderStorage(null);if(settingsPage){wifiBusy=true;lockWifi(true);element('wifi-state').textContent='Connection to updater lost';}else if(updaterPage){renderSignal({enabled:!!signalTarget,target_mac:signalTarget,paused:true});element('signal-state').textContent='Connection to updater lost';}notice(error.message,true);}finally{setTimeout(refresh,2000);}}
async function action(operation){if(pending)return;pending=true;lock(true);lockWifi(true);updateSelection();try{await operation();}catch(error){notice(error.message,true);}finally{pending=false;lock(busy);lockWifi(wifiBusy);updateSelection();}}
element('wifi-cancel').addEventListener('click',resetWifiForm);
element('wifiform').addEventListener('submit',event=>{event.preventDefault();const ssid=element('wifi-ssid').value,password=element('wifi-password').value;const bytes=value=>new TextEncoder().encode(value).length;if(!bytes(ssid)||bytes(ssid)>32||(password&&(bytes(password)<8||bytes(password)>63))){notice('SSID must be 1-32 bytes; password must be empty or 8-63 bytes',true);return;}if(!password&&!confirm('Save '+ssid+' as an open network?'))return;action(async()=>{await request('/api/wifi',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid,password})});resetWifiForm();notice('Network saved');});});
for(const id of ['bundle','firmware-bundle'])element(id).addEventListener('change',()=>{selectedName=element(id).value;for(const select of ['bundle','firmware-bundle'])element(select).value=selectedName;updateSelection();});
element('config').addEventListener('input',markDirty);
element('target-name').addEventListener('input',markDirty);
element('target-new').addEventListener('click',()=>{if(dirty&&!confirm('Discard unsaved target changes?'))return;newTarget();});
async function selectTarget(chosen){if(dirty&&!confirm('Discard unsaved target changes?'))return;if(!chosen){if(targetsPage)newTarget();return;}
await action(async()=>{const profile=await(await request('/api/target?id='+encodeURIComponent(chosen))).json();await request('/api/config',{method:'POST',headers:{'Content-Type':'text/plain'},body:profile.config});element('config').value=profile.config;dirty=false;profileId=String(profile.id);await loadTargets(profileId);notice('Target selected: '+profile.name);});}
for(const id of ['target-profile','updater-target'])element(id).addEventListener('change',async()=>{await selectTarget(element(id).value);for(const select of ['target-profile','updater-target'])element(select).value=profileId;});
for(const link of document.querySelectorAll('nav a'))link.addEventListener('click',event=>{if(dirty&&!confirm('Discard unsaved target changes?'))event.preventDefault();});
element('target-delete').addEventListener('click',()=>{if(!profileId||!confirm('Delete saved target '+element('target-name').value+'? The active configuration will be kept.'))return;
action(async()=>{await request('/api/target?id='+encodeURIComponent(profileId),{method:'DELETE'});profileId='';await loadTargets('');notice('Saved target deleted');});});
element('uploadform').addEventListener('submit',event=>{event.preventDefault();const files=Array.from(element('firmware').files);if(files.some(file=>bundles.some(item=>item.name===file.name))&&!confirm('Replace stored ZIPs with matching names?'))return;action(async()=>{for(const file of files){if(file.size>1048576)throw Error(file.name+': ZIP limit is 1 MiB');const body=new FormData();body.append('firmware',file);notice('Uploading '+file.name);try{const result=await(await request('/api/upload',{method:'POST',body})).json();selectedName=result.name;}catch(error){throw Error(file.name+': '+error.message);}}element('firmware').value='';notice(files.length+' bundle(s) validated and saved');});});
element('configform').addEventListener('submit',event=>{event.preventDefault();const name=element('target-name').value.trim(),text=element('config').value;if(!name||new TextEncoder().encode(name).length>64){notice('Target name must be 1-64 bytes',true);return;}
action(async()=>{const saved=await(await request('/api/target',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:profileId?Number(profileId):-1,name,config:text})})).json();profileId=String(saved.id);profilesLoaded=false;
await request('/api/config',{method:'POST',headers:{'Content-Type':'text/plain'},body:text});dirty=false;await loadTargets(profileId);notice('Target saved and selected: '+name);});});
element('start').addEventListener('click',()=>{if(!selectedName||!confirm('Update the configured BLE target using '+selectedName+'?'))return;action(async()=>{await request('/api/start',{method:'POST',headers:{'Content-Type':'text/plain'},body:selectedName});notice('Update started: '+selectedName);});});
element('delete').addEventListener('click',()=>{if(!selectedName||!confirm('Delete '+selectedName+' from storage?'))return;action(async()=>{await request('/api/bundle?name='+encodeURIComponent(selectedName),{method:'DELETE'});selectedName='';notice('ZIP deleted');});});
element('format').addEventListener('click',()=>{if(!confirm('Initialize storage? Existing files in the storage partition will be erased.'))return;action(async()=>{await request('/api/format',{method:'POST'});configLoaded=false;profilesLoaded=false;notice('Storage initialized');});});
refresh();
</script>
</body></html>)HTML";