#pragma once
// Web pages. Everything a device or person can name is put in with textContent, never as HTML.
static const char CSS[] = R"css(<style>
:root{--bg:#f4f5f7;--card:#fff;--ink:#16202b;--mute:#65717e;--line:#dfe3e8;--acc:#0b6bcb;--warn:#b54708;--good:#18794e}
@media(prefers-color-scheme:dark){:root{--bg:#10151b;--card:#1a212a;--ink:#e8edf2;--mute:#93a0ad;--line:#2b3540;--acc:#6cb2ff;--warn:#ffb067;--good:#5bd19b}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.4 system-ui,sans-serif}
main{max-width:900px;margin:auto;padding:12px}nav{display:flex;gap:16px;flex-wrap:wrap;padding:12px;max-width:900px;margin:auto}
nav a,a{color:var(--acc);text-decoration:none}nav b{margin-right:auto}h2{font-size:17px;margin:20px 0 8px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));gap:12px}.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px}
.top{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:12px;margin-bottom:12px}.big{font-size:28px;font-weight:650}
.mute{color:var(--mute);font-size:13px}.warn{color:var(--warn);font-size:14px}.good{color:var(--good)}.stale .vals{opacity:.45}
.vals{display:grid;grid-template-columns:1fr auto;gap:2px 12px;margin-top:8px}.vals span:nth-child(even){font-variant-numeric:tabular-nums;text-align:right}
input,select,button{font:inherit;width:100%;padding:9px;margin:3px 0 12px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--ink)}
button{background:var(--acc);color:#fff;border:0;width:auto;padding:9px 16px}button.s{padding:5px 10px;margin:0}@media(prefers-color-scheme:dark){button{color:#08121c}}
.row{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:9px 0;border-bottom:1px solid var(--line)}pre{white-space:pre-wrap;font-size:12px}
</style>)css";

static const char DASH[] = R"html(<main><div class=top id=top></div><div class=grid id=g></div><p class=mute id=f>Loading…</p></main><script>
const L={soc:'Battery',soc_estimate:'Battery (estimate)',battery_v:'Battery voltage',battery_a:'Battery current',used_ah:'Used',time_left_h:'Time left',yield_wh:'Solar today',
solar_w:'Solar power',solar_v:'Panel voltage',solar_a:'Panel current',load_a:'Load current',load_w:'Load power',starter_v:'Starter battery',mid_v:'Mid voltage',temp_c:'Temperature',unit_temp_c:'Device temperature',
humidity:'Humidity',sensor_batt:'Sensor battery',input_v:'Input voltage',input_a:'Input current',output_v:'Output voltage',output_a:'Output current',output_on:'Output',shore_on:'Shore power',shore_v:'Shore voltage',
ac_in_w:'Shore power in',ac_out_w:'AC power out',ac_v:'AC voltage',ac_a:'AC current',ac_va:'AC load',ac_hz:'AC frequency',alternator_w:'Alternator power',alternator_v:'Alternator voltage',alternator_a:'Alternator current',
left_ah:'Charge left',capacity_ah:'Capacity',cell_min_v:'Lowest cell',cell_max_v:'Highest cell',current_a:'Current',load_pct:'Load'};
const $=(t,c,x)=>{let e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=x;return e};
const ago=s=>s==null?'never':s<90?s+' s ago':s<5400?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago';
const val=(k,v)=>/_on$/.test(k)?(v[0]?'on':'off'):v[0]+' '+v[1];
async function u(){try{let r=await fetch('/data.json');let d=await r.json(),T=[],g=document.getElementById('g');
let live=d.devices.filter(x=>!x.stale),bm=live.find(x=>x.v.soc&&/monitor|BMS|shunt/.test(x.what))||live.find(x=>x.v.soc);
if(bm){T.push([val('soc',bm.v.soc),'Battery']);if(bm.v.battery_a)T.push([val('',bm.v.battery_a),bm.v.battery_a[0]<0?'Discharging':'Charging'])}
let s=live.filter(x=>x.v.solar_w);if(s.length)T.push([s.reduce((a,x)=>a+x.v.solar_w[0],0)+' W','Solar now']);
let y=live.filter(x=>x.v.yield_wh);if(y.length)T.push([y.reduce((a,x)=>a+x.v.yield_wh[0],0)+' Wh','Solar today']);
live.filter(x=>x.kind=='thermometer'&&x.v.temp_c).forEach(x=>T.push([val('',x.v.temp_c),x.name]));
document.getElementById('top').replaceChildren(...T.map(t=>{let c=$('div','card');c.append($('div','big',t[0]),$('div','mute',t[1]));return c}));
g.replaceChildren(...d.devices.map(x=>{let c=$('div','card'+(x.stale?' stale':''));c.append($('b','',x.name),$('div','mute',x.what+(x.state?' · '+x.state:'')));
if(x.alarm)c.append($('div','warn','⚠ '+x.alarm));if(x.note)c.append($('div','warn',x.note));let v=$('div','vals');for(let k in x.v)v.append($('span','',L[k]||k),$('span','',val(k,x.v[k])));
c.append(v,$('div','mute','updated '+ago(x.age)+(x.rssi?' · signal '+x.rssi+' dBm':'')));return c}));
if(!d.devices.length){let c=$('div','card');c.append($('b','','No devices yet'),$('p','','Open Devices to see what the hub can hear and add it.'));g.replaceChildren(c)}
document.getElementById('f').textContent='Firmware '+d.fw+' · up '+Math.round(d.uptime_s/60)+' min · '+d.wifi+' · Google Sheet: '+d.upload+(d.ble?'':' · Bluetooth is OFF (safe mode after crashes)')}
catch(e){document.getElementById('f').textContent='No connection to the hub'}}u();setInterval(u,5000)</script>)html";

static const char DEVPAGE[] = R"html(<main><h2>My devices</h2><div class=card id=m></div><h2>Heard nearby</h2>
<div class=card><form method=post action=/scan><button class=s>Search again</button> <span class=mute>Close VictronConnect and the Renogy app first: a connected device is silent.</span></form><div id=s></div></div>
<h2 id=ft>Add a device</h2><form class=card method=post action=/device id=form><input type=hidden name=i value=-1>
Name<input name=name maxlength=31 placeholder="e.g. Roof solar">Type<select name=kind><option value=victron>Victron (any with Bluetooth)<option value=thermometer>Thermometer (Xiaomi)
<option value=renogy-controller>Renogy solar controller<option value=renogy-dcdc>Renogy DC-DC charger<option value=renogy-battery>Renogy battery<option value=renogy-inverter>Renogy inverter<option value=renogy-shunt>Renogy smart shunt (untested)</select>
Bluetooth address<input name=mac required placeholder="A1:B2:C3:D4:E5:F6">
Key, 32 characters <span class=mute>(Victron: VictronConnect → device → ⚙ → ⋮ → Product info → Instant readout → Show. Xiaomi: the "bind key". Renogy: none. Blank = keep.)</span><input name=key autocomplete=off>
Modbus ID <span class=mute>(Renogy only; 255 = the device on this Bluetooth module)</span><input name=mbid type=number min=1 max=255 value=255><button>Save</button></form></main><script>
const $=(t,c,x)=>{let e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=x;return e},F=document.getElementById('form').elements;
function edit(i,x){F.i.value=i;F.name.value=i<0?'':x.name;F.kind.value=x.kind||'victron';F.mac.value=x.mac;F.mbid.value=x.mbid||255;F.key.value='';document.getElementById('ft').textContent=i<0?'Add a device':'Change '+x.name;document.getElementById('ft').scrollIntoView()}
function row(a,b,...k){let r=$('div','row'),l=$('div');l.append($('b','',a),$('div','mute',b));r.append(l,...k);return r}
function btn(t,f){let b=$('button','s',t);b.type='button';b.onclick=f;return b}
async function u(){let d=await(await fetch('/devices.json')).json();let mine=new Set(d.devices.map(x=>x.mac));
document.getElementById('m').replaceChildren(...(d.devices.length?d.devices.map(x=>row(x.name,x.what+' · '+x.mac+(x.key?' · key saved':'')+(x.note?' · '+x.note:' · OK'),btn('Change',()=>edit(x.i,x)),btn('Remove',async()=>{if(confirm('Remove '+x.name+'?')){await fetch('/device-del?i='+x.i,{method:'POST'});u()}}))):[$('p','mute','None yet. Pick one below.')]));
let s=d.seen.sort((a,b)=>(!a.kind-!b.kind)||b.rssi-a.rssi);
document.getElementById('s').replaceChildren(...s.map(x=>row(x.name||x.what||'?',(x.what||'other device')+' · '+x.mac+' · '+x.rssi+' dBm',mine.has(x.mac)?$('span','good','added'):x.kind?btn('Add',()=>edit(-1,x)):$('span'))))}
u();setInterval(u,5000)</script>)html";
