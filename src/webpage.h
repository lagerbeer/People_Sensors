#pragma once
#include <Arduino.h>

// Single-page dashboard for the LD2410C radar, served directly from flash
// (no filesystem/LittleFS upload step needed). Talks to the device over a
// WebSocket at /ws.
const char INDEX_HTML[] PROGMEM = R"HTMLPAGE(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>People Sensor</title>
<style>
  :root{
    --bg:#0b0f14; --panel:#121821; --panel-2:#1a222e; --border:#232d3a;
    --text:#e7edf5; --muted:#8fa0b3; --accent:#3ea6ff; --good:#28c76f;
    --bad:#ff5461; --warn:#ffb02e; --moving:#3ea6ff; --stationary:#a06bff;
  }
  *{box-sizing:border-box}
  body{margin:0;background:var(--bg);color:var(--text);
    font-family:-apple-system,Segoe UI,Roboto,Helvetica,Arial,sans-serif;}
  .wrap{max-width:960px;margin:0 auto;padding:16px 16px 48px}
  header{display:flex;align-items:center;justify-content:space-between;
    gap:12px;flex-wrap:wrap;padding:8px 0 20px}
  h1{font-size:1.25rem;margin:0}
  .sub{color:var(--muted);font-size:.8rem;margin-top:2px}
  .conn{display:flex;align-items:center;gap:8px;font-size:.85rem;color:var(--muted)}
  .dot{width:10px;height:10px;border-radius:50%;background:var(--bad);
    box-shadow:0 0 8px var(--bad);transition:.2s}
  .dot.ok{background:var(--good);box-shadow:0 0 8px var(--good)}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:14px}
  .card{background:var(--panel);border:1px solid var(--border);border-radius:14px;
    padding:16px}
  .card h2{font-size:.8rem;text-transform:uppercase;letter-spacing:.06em;
    color:var(--muted);margin:0 0 12px;font-weight:600}
  .presence{display:flex;align-items:center;justify-content:center;
    flex-direction:column;padding:28px 16px}
  .presence .state{font-size:1.6rem;font-weight:700}
  .presence .state.present{color:var(--good)}
  .presence .state.clear{color:var(--muted)}
  .presence .dist{color:var(--muted);font-size:.85rem;margin-top:6px}
  .targets{display:grid;grid-template-columns:1fr 1fr;gap:12px}
  .target{background:var(--panel-2);border-radius:10px;padding:12px}
  .target .label{font-size:.75rem;color:var(--muted);display:flex;
    align-items:center;gap:6px;margin-bottom:6px}
  .swatch{width:8px;height:8px;border-radius:50%}
  .target .val{font-size:1.3rem;font-weight:700}
  .target .val small{font-size:.7rem;color:var(--muted);font-weight:400}
  .bar-track{height:6px;background:#0e141c;border-radius:4px;margin-top:8px;overflow:hidden}
  .bar-fill{height:100%;border-radius:4px;transition:width .2s}
  .gates{display:flex;gap:6px;align-items:flex-end;height:140px;margin-top:6px}
  .gate{flex:1;display:flex;flex-direction:column;align-items:center;
    justify-content:flex-end;height:100%;gap:2px}
  .gate-bars{display:flex;gap:2px;align-items:flex-end;height:110px;width:100%}
  .gate-bar{flex:1;background:#0e141c;border-radius:3px 3px 0 0;position:relative;
    height:100%;display:flex;align-items:flex-end;overflow:hidden}
  .gate-bar i{display:block;width:100%;border-radius:3px 3px 0 0;transition:height .2s}
  .gate-bar.moving i{background:var(--moving)}
  .gate-bar.stationary i{background:var(--stationary)}
  .gate-idx{font-size:.65rem;color:var(--muted)}
  .legend{display:flex;gap:16px;font-size:.75rem;color:var(--muted);margin-bottom:4px}
  .legend span{display:flex;align-items:center;gap:6px}
  .row{display:flex;align-items:center;justify-content:space-between;gap:10px;
    margin-bottom:12px}
  .row:last-child{margin-bottom:0}
  .field{display:flex;flex-direction:column;gap:4px;flex:1}
  .field label{font-size:.72rem;color:var(--muted)}
  input[type=number],input[type=range]{background:var(--panel-2);border:1px solid var(--border);
    color:var(--text);border-radius:8px;padding:6px 8px;font-size:.85rem;width:100%}
  input[type=range]{padding:0}
  table{width:100%;border-collapse:collapse;font-size:.78rem}
  th{color:var(--muted);text-align:left;font-weight:600;padding:4px 6px}
  td{padding:3px 6px}
  td input{width:64px}
  button{background:var(--panel-2);border:1px solid var(--border);color:var(--text);
    border-radius:8px;padding:9px 14px;font-size:.82rem;cursor:pointer;transition:.15s}
  button:hover{border-color:var(--accent)}
  button.primary{background:var(--accent);border-color:var(--accent);color:#04121f;font-weight:600}
  button.danger{color:var(--bad)}
  button.danger:hover{border-color:var(--bad)}
  .btnrow{display:flex;gap:8px;flex-wrap:wrap}
  .kv{display:grid;grid-template-columns:1fr auto;gap:6px 12px;font-size:.82rem}
  .kv div:nth-child(odd){color:var(--muted)}
  .kv div:nth-child(even){text-align:right}
  .toast{position:fixed;bottom:18px;left:50%;transform:translateX(-50%) translateY(20px);
    background:var(--panel-2);border:1px solid var(--border);padding:10px 16px;
    border-radius:10px;font-size:.82rem;opacity:0;transition:.25s;pointer-events:none;
    max-width:90vw;text-align:center}
  .toast.show{opacity:1;transform:translateX(-50%) translateY(0)}
  .toggle{display:flex;align-items:center;gap:8px;font-size:.82rem;color:var(--muted)}
  .switch{position:relative;width:38px;height:22px;flex:none}
  .switch input{opacity:0;width:0;height:0}
  .slider{position:absolute;inset:0;background:var(--panel-2);border:1px solid var(--border);
    border-radius:22px;cursor:pointer;transition:.2s}
  .slider:before{content:"";position:absolute;width:16px;height:16px;left:2px;top:2px;
    background:var(--muted);border-radius:50%;transition:.2s}
  input:checked + .slider{background:rgba(62,166,255,.25);border-color:var(--accent)}
  input:checked + .slider:before{transform:translateX(16px);background:var(--accent)}
  .hint{font-size:.72rem;color:var(--muted);margin-top:8px;line-height:1.4}
  .occ-chart{display:flex;align-items:flex-end;gap:2px;height:70px;margin-top:6px}
  .occ-bar{flex:1;background:#0e141c;border-radius:2px 2px 0 0;height:100%;
    display:flex;align-items:flex-end;overflow:hidden}
  .occ-bar i{display:block;width:100%;background:var(--accent);border-radius:2px 2px 0 0;
    transition:height .3s;min-height:2px}
  .occ-labels{display:flex;justify-content:space-between;font-size:.68rem;color:var(--muted);margin-top:4px}
  fieldset{border:1px solid var(--border);border-radius:10px;padding:12px;margin:0}
  fieldset legend{font-size:.72rem;color:var(--muted);padding:0 6px}
  .wiz-dots{display:flex;gap:6px;margin-bottom:14px}
  .wiz-dot{flex:1;height:4px;border-radius:2px;background:var(--panel-2)}
  .wiz-dot.done{background:var(--good)}
  .wiz-dot.current{background:var(--accent)}
  .wiz-grid{display:grid;grid-template-columns:repeat(9,1fr);gap:4px;margin-top:10px}
  .wiz-cell{background:var(--panel-2);border-radius:6px;padding:6px 2px;text-align:center;font-size:.68rem}
  .wiz-cell .gi{color:var(--muted);display:block;margin-bottom:2px}
  .wiz-cell .gm{color:var(--moving)}
  .wiz-cell .gs{color:var(--stationary)}
  .wiz-readout{display:flex;gap:20px;justify-content:center;padding:16px;background:var(--panel-2);
    border-radius:10px;margin-top:10px}
  .wiz-val{font-size:.9rem;display:flex;align-items:center;gap:8px}
  .wiz-val b{font-size:1.4rem}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>People Sensor</h1>
      <div class="sub">HLK-LD2410C mmWave radar &middot; ESP32-C3</div>
    </div>
    <div class="conn"><span class="dot" id="connDot"></span><span id="connText">connecting&hellip;</span></div>
  </header>

  <div class="grid">
    <div class="card presence">
      <div class="state clear" id="presenceState">CLEAR</div>
      <div class="dist" id="presenceDist">detection range: &mdash; cm</div>
    </div>

    <div class="card">
      <h2>Targets</h2>
      <div class="targets">
        <div class="target">
          <div class="label"><span class="swatch" style="background:var(--moving)"></span>Moving</div>
          <div class="val" id="movDist">&mdash; <small>cm</small></div>
          <div class="bar-track"><div class="bar-fill" id="movBar" style="width:0%;background:var(--moving)"></div></div>
        </div>
        <div class="target">
          <div class="label"><span class="swatch" style="background:var(--stationary)"></span>Stationary</div>
          <div class="val" id="statDist">&mdash; <small>cm</small></div>
          <div class="bar-track"><div class="bar-fill" id="statBar" style="width:0%;background:var(--stationary)"></div></div>
        </div>
      </div>
    </div>

    <div class="card" style="grid-column:1/-1">
      <div class="row" style="margin-bottom:10px">
        <h2 style="margin:0">Gate Energy (engineering mode)</h2>
        <label class="toggle">
          <span class="switch"><input type="checkbox" id="engToggle"><span class="slider"></span></span>
          enabled
        </label>
      </div>
      <div class="legend">
        <span><span class="swatch" style="background:var(--moving)"></span>moving</span>
        <span><span class="swatch" style="background:var(--stationary)"></span>stationary</span>
      </div>
      <div class="gates" id="gates"></div>
      <div class="hint">Each gate covers ~0.75m of range. Bars show reflected energy (0&ndash;100) per gate.</div>
    </div>

    <div class="card">
      <h2>Detection Range</h2>
      <div class="row">
        <div class="field">
          <label>Max moving gate (0&ndash;8)</label>
          <input type="number" id="maxMoving" min="0" max="8" value="8">
        </div>
        <div class="field">
          <label>Max stationary gate (0&ndash;8)</label>
          <input type="number" id="maxStationary" min="0" max="8" value="8">
        </div>
      </div>
      <div class="row">
        <div class="field">
          <label>No-one duration / timeout (s)</label>
          <input type="number" id="noOneTimeout" min="0" max="65535" value="5">
        </div>
      </div>
      <button class="primary" id="applyRange" style="width:100%">Apply</button>
    </div>

    <div class="card">
      <h2>Gate Sensitivity</h2>
      <table id="sensTable">
        <thead><tr><th>Gate</th><th>Moving</th><th>Stationary</th></tr></thead>
        <tbody></tbody>
      </table>
      <button class="primary" id="applySens" style="width:100%;margin-top:10px">Apply Sensitivity</button>
    </div>

    <div class="card" style="grid-column:1/-1">
      <h2>Calibration Wizard</h2>

      <div id="wizIdle">
        <div class="hint">Two steps: capture an empty-room baseline for all gates at once, then walk through each gate and capture a reading with someone actually there. Suggests a sensitivity threshold per gate automatically.</div>
        <button class="primary" id="wizStart" style="margin-top:10px">Start Calibration Wizard</button>
      </div>

      <div id="wizActive" style="display:none">
        <div class="wiz-dots" id="wizDots"></div>

        <div id="wizBaselineStep">
          <div class="hint">Step 1 of 2 &mdash; clear the room/area, wait a couple of seconds for it to settle, then capture the baseline for all 9 gates at once.</div>
          <div class="wiz-grid" id="wizBaselineGrid"></div>
          <button class="primary" id="wizCaptureBaselineAll" style="width:100%;margin-top:12px">Capture Empty Room (all gates)</button>
          <button id="wizCancel1" style="width:100%;margin-top:8px">Cancel</button>
        </div>

        <div id="wizGateStep" style="display:none">
          <div class="row" style="margin-bottom:6px">
            <div style="font-weight:600" id="wizGateLabel">Gate 0</div>
            <div class="hint" id="wizGateRange" style="margin:0">0.00m &ndash; 0.75m</div>
          </div>
          <div class="hint">Step 2 of 2 &mdash; stand or walk within this gate's range, then capture.</div>
          <div class="wiz-readout">
            <div class="wiz-val"><span class="swatch" style="background:var(--moving)"></span>Moving <b id="wizLiveM">0</b></div>
            <div class="wiz-val"><span class="swatch" style="background:var(--stationary)"></span>Stationary <b id="wizLiveS">0</b></div>
          </div>
          <button class="primary" id="wizCaptureOccupied" style="width:100%;margin-top:12px">Capture Person Here</button>
          <div id="wizCaptured" class="hint"></div>
          <div id="wizSuggestion" style="display:none;margin-top:10px">
            <div class="row">
              <div class="field"><label>Moving threshold</label><input type="number" id="wizSuggM" min="0" max="100"></div>
              <div class="field"><label>Stationary threshold</label><input type="number" id="wizSuggS" min="0" max="100"></div>
            </div>
            <button class="primary" id="wizApplyNext" style="width:100%;margin-top:8px">Apply &amp; Next Gate</button>
          </div>
          <div class="btnrow" style="margin-top:12px">
            <button id="wizSkip">Skip This Gate</button>
            <button class="danger" id="wizCancel2">Cancel Wizard</button>
          </div>
        </div>
      </div>

      <div id="wizSummary" style="display:none">
        <div class="hint">Calibration complete. Applied thresholds:</div>
        <table id="wizSummaryTable"><thead><tr><th>Gate</th><th>Moving</th><th>Stationary</th></tr></thead><tbody></tbody></table>
        <div id="wizRangeSuggestion" class="hint" style="margin-top:10px"></div>
        <button class="primary" id="wizApplyRange" style="width:100%;margin-top:8px;display:none">Apply Suggested Range</button>
        <button id="wizFinish" style="width:100%;margin-top:8px">Finish</button>
      </div>
    </div>

    <div class="card">
      <h2>Device</h2>
      <div class="kv" id="deviceInfo">
        <div>Firmware</div><div id="fwVer">&mdash;</div>
        <div>WiFi network</div><div id="ssid">&mdash;</div>
        <div>Signal</div><div id="rssi">&mdash;</div>
        <div>IP address</div><div id="ip">&mdash;</div>
        <div>MAC</div><div id="mac">&mdash;</div>
        <div>Uptime</div><div id="uptime">&mdash;</div>
        <div>Free heap</div><div id="heap">&mdash;</div>
        <div>App version</div><div id="appVer">&mdash;</div>
      </div>
    </div>

    <div class="card">
      <h2>Maintenance</h2>
      <div class="row">
        <label class="toggle">
          <span class="switch"><input type="checkbox" id="buzzerToggle" checked><span class="slider"></span></span>
          Entry chime (buzzer)
        </label>
      </div>
      <div class="btnrow">
        <button id="btnRestartSensor">Restart Sensor</button>
        <button id="btnRestartDevice">Restart Device</button>
        <button class="danger" id="btnFactoryReset">Factory Reset Sensor</button>
        <button class="danger" id="btnForgetWifi">Forget WiFi</button>
      </div>
      <div class="hint">Factory reset and forget-WiFi require confirmation and cannot be undone from here.</div>
    </div>

    <div class="card" style="grid-column:1/-1">
      <h2>Occupancy &mdash; last 24 hours</h2>
      <div class="occ-chart" id="occChart"></div>
      <div class="occ-labels"><span>24h ago</span><span>12h ago</span><span>now</span></div>
      <div class="hint">Each bar is a 30-minute window; height is the percentage of that window someone was present.</div>
    </div>

    <div class="card" style="grid-column:1/-1">
      <h2>Recent Activity</h2>
      <div id="historyList" style="display:flex;flex-direction:column;gap:6px;max-height:220px;overflow-y:auto"></div>
    </div>

    <div class="card">
      <div class="row" style="margin-bottom:10px">
        <h2 style="margin:0">Home Assistant / MQTT</h2>
        <span id="mqttStatus" style="font-size:.72rem;color:var(--muted)">disabled</span>
      </div>
      <div class="row">
        <label class="toggle">
          <span class="switch"><input type="checkbox" id="mqttEnabled"><span class="slider"></span></span>
          Enabled
        </label>
      </div>
      <div class="row">
        <div class="field"><label>Broker host</label>
          <input type="text" id="mqttHost" placeholder="192.168.0.10 or homeassistant.local">
        </div>
      </div>
      <div class="row">
        <div class="field"><label>Port</label><input type="number" id="mqttPort" value="1883"></div>
        <div class="field"><label>Username</label><input type="text" id="mqttUser" placeholder="optional"></div>
      </div>
      <div class="row">
        <div class="field"><label>Password</label><input type="password" id="mqttPass" placeholder="leave blank to keep current"></div>
      </div>
      <button class="primary" id="applyMqtt" style="width:100%">Save &amp; Connect</button>
      <div class="hint">Entities (presence, distance/energy, restart buttons, etc.) auto-appear in Home Assistant via MQTT discovery once connected &mdash; no YAML needed.</div>
    </div>

    <div class="card">
      <h2>Firmware Update</h2>
      <input type="file" id="otaFile" accept=".bin">
      <div class="bar-track" style="margin-top:10px"><div class="bar-fill" id="otaProgress" style="width:0%;background:var(--accent)"></div></div>
      <div class="hint" id="otaStatus">Select a .bin built for this board (pio run -e esp32-c3-devkitm-1), then upload. The device reboots automatically when done.</div>
      <button class="primary" id="btnOtaUpload" style="width:100%;margin-top:10px">Upload &amp; Flash</button>
    </div>

    <div class="card">
      <div class="row" style="margin-bottom:10px">
        <h2 style="margin:0">Security</h2>
        <span id="authStatus" style="font-size:.72rem;color:var(--muted)">login disabled</span>
      </div>
      <div class="row">
        <label class="toggle">
          <span class="switch"><input type="checkbox" id="authEnabled"><span class="slider"></span></span>
          Require login
        </label>
      </div>
      <div class="row">
        <div class="field"><label>Username</label><input type="text" id="authUser" value="admin"></div>
      </div>
      <div class="row">
        <div class="field"><label>Password</label><input type="password" id="authPass" placeholder="leave blank to keep current"></div>
      </div>
      <button class="primary" id="applyAuth" style="width:100%">Save</button>
      <div class="hint">Locked out? Hold the board's BOOT button for 3s while powering it on or resetting it &mdash; this clears the saved login only (WiFi is kept).</div>
    </div>

    <div class="card">
      <h2>Network</h2>
      <div class="row">
        <label class="toggle">
          <span class="switch"><input type="checkbox" id="netStatic"><span class="slider"></span></span>
          Use static IP
        </label>
      </div>
      <fieldset id="netFields">
        <legend>Static IP settings</legend>
        <div class="row"><div class="field"><label>IP address</label><input type="text" id="netIp" placeholder="192.168.0.50"></div></div>
        <div class="row">
          <div class="field"><label>Gateway</label><input type="text" id="netGw" placeholder="192.168.0.1"></div>
          <div class="field"><label>Subnet mask</label><input type="text" id="netSn" placeholder="255.255.255.0"></div>
        </div>
        <div class="row"><div class="field"><label>DNS (optional)</label><input type="text" id="netDns" placeholder="defaults to gateway"></div></div>
      </fieldset>
      <button class="primary" id="applyNetwork" style="width:100%;margin-top:10px">Save &amp; Reboot</button>
      <div class="hint">Switching between DHCP and static IP reboots the device to reconnect.</div>
    </div>
  </div>
</div>
<div class="toast" id="toast"></div>

<script>
let ws, reconnectDelay = 1000;
const $ = id => document.getElementById(id);

function toast(msg){
  const t = $('toast');
  t.textContent = msg;
  t.classList.add('show');
  clearTimeout(t._h);
  t._h = setTimeout(()=>t.classList.remove('show'), 2400);
}

function connect(){
  const proto = location.protocol === 'https:' ? 'wss' : 'ws';
  ws = new WebSocket(proto + '://' + location.host + '/ws');
  ws.onopen = () => {
    $('connDot').classList.add('ok');
    $('connText').textContent = 'connected';
    reconnectDelay = 1000;
  };
  ws.onclose = () => {
    $('connDot').classList.remove('ok');
    $('connText').textContent = 'reconnecting…';
    setTimeout(connect, reconnectDelay);
    reconnectDelay = Math.min(reconnectDelay * 1.6, 15000);
  };
  ws.onerror = () => ws.close();
  ws.onmessage = (ev) => {
    let msg;
    try { msg = JSON.parse(ev.data); } catch(e){ return; }
    if (msg.type === 'state') renderState(msg);
    else if (msg.type === 'config') renderConfig(msg);
    else if (msg.type === 'info') renderInfo(msg);
    else if (msg.type === 'settings') renderSettings(msg);
    else if (msg.type === 'history') renderHistory(msg);
    else if (msg.type === 'occupancy') renderOccupancy(msg);
    else if (msg.type === 'toast') toast(msg.text);
  };
}
connect();

function send(cmd, extra){
  if (ws && ws.readyState === 1) ws.send(JSON.stringify(Object.assign({cmd}, extra||{})));
}

function renderState(s){
  if (wiz && s.gatesMoving && s.gatesStationary){
    if (wiz.phase === 'baseline'){
      const cells = document.querySelectorAll('#wizBaselineGrid .wiz-cell');
      cells.forEach((c,i) => {
        c.querySelector('.gm').textContent = s.gatesMoving[i]||0;
        c.querySelector('.gs').textContent = s.gatesStationary[i]||0;
      });
      if (wiz.capturing){
        for (let i=0;i<WIZ_GATE_COUNT;i++){
          wiz._accM[i] += s.gatesMoving[i]||0;
          wiz._accS[i] += s.gatesStationary[i]||0;
        }
        wiz._accN++;
      }
    } else if (wiz.phase === 'gate'){
      const gm = s.gatesMoving[wiz.gate]||0, gs = s.gatesStationary[wiz.gate]||0;
      $('wizLiveM').textContent = gm;
      $('wizLiveS').textContent = gs;
      if (wiz.capturing) wiz.samples.push({m:gm, s:gs});
    }
  }

  $('presenceState').textContent = s.presence ? 'PRESENT' : 'CLEAR';
  $('presenceState').className = 'state ' + (s.presence ? 'present' : 'clear');
  $('presenceDist').textContent = 'detection range: ' + (s.detectionDistance ?? '—') + ' cm';

  $('movDist').innerHTML = (s.moving.detected ? s.moving.distance : '—') + ' <small>cm</small>';
  $('movBar').style.width = (s.moving.detected ? s.moving.energy : 0) + '%';
  $('statDist').innerHTML = (s.stationary.detected ? s.stationary.distance : '—') + ' <small>cm</small>';
  $('statBar').style.width = (s.stationary.detected ? s.stationary.energy : 0) + '%';

  if (!engToggleDirty) $('engToggle').checked = s.engineering;

  const gatesEl = $('gates');
  if (gatesEl.childElementCount !== s.gatesMoving.length) buildGates(s.gatesMoving.length);
  s.gatesMoving.forEach((v,i) => {
    gatesEl.querySelector('.gate[data-i="'+i+'"] .moving i').style.height = v + '%';
  });
  s.gatesStationary.forEach((v,i) => {
    gatesEl.querySelector('.gate[data-i="'+i+'"] .stationary i').style.height = v + '%';
  });
}

function buildGates(n){
  const gatesEl = $('gates');
  gatesEl.innerHTML = '';
  for (let i=0;i<n;i++){
    const g = document.createElement('div');
    g.className = 'gate';
    g.dataset.i = i;
    g.innerHTML = '<div class="gate-bars">'
      + '<div class="gate-bar moving"><i style="height:0%"></i></div>'
      + '<div class="gate-bar stationary"><i style="height:0%"></i></div>'
      + '</div><div class="gate-idx">' + i + '</div>';
    gatesEl.appendChild(g);
  }
}

let sensTableBuilt = false;
function renderConfig(c){
  $('fwVer').textContent = c.firmware || '—';
  if (!maxRangeDirty){
    $('maxMoving').value = c.maxMovingGate;
    $('maxStationary').value = c.maxStationaryGate;
    $('noOneTimeout').value = c.noOneTimeout;
  }
  if (!sensTableBuilt || sensTableBuilt !== c.motionSensitivity.length){
    const tbody = document.querySelector('#sensTable tbody');
    tbody.innerHTML = '';
    c.motionSensitivity.forEach((v,i) => {
      const tr = document.createElement('tr');
      tr.innerHTML = '<td>' + i + '</td>'
        + '<td><input type="number" min="0" max="100" data-gate="'+i+'" data-kind="m" value="'+v+'"></td>'
        + '<td><input type="number" min="0" max="100" data-gate="'+i+'" data-kind="s" value="'+c.stationarySensitivity[i]+'"></td>';
      tbody.appendChild(tr);
    });
    sensTableBuilt = c.motionSensitivity.length;
  } else if (!sensTableDirty) {
    document.querySelectorAll('#sensTable [data-kind="m"]').forEach((el,i)=>el.value=c.motionSensitivity[i]);
    document.querySelectorAll('#sensTable [data-kind="s"]').forEach((el,i)=>el.value=c.stationarySensitivity[i]);
  }
}

function renderInfo(i){
  $('ssid').textContent = i.ssid;
  $('rssi').textContent = i.rssi + ' dBm';
  $('ip').textContent = i.ip;
  $('mac').textContent = i.mac;
  $('uptime').textContent = i.uptime;
  $('heap').textContent = Math.round(i.heap/1024) + ' KB';
  $('appVer').textContent = i.appVersion || '—';
}

function renderSettings(s){
  if (!buzzerDirty) $('buzzerToggle').checked = s.buzzerEnabled;

  $('mqttStatus').textContent = s.mqtt.connected ? 'connected' : (s.mqtt.enabled ? 'connecting…' : 'disabled');
  $('mqttStatus').style.color = s.mqtt.connected ? 'var(--good)' : 'var(--muted)';
  if (!mqttDirty){
    $('mqttEnabled').checked = s.mqtt.enabled;
    $('mqttHost').value = s.mqtt.host;
    $('mqttPort').value = s.mqtt.port;
    $('mqttUser').value = s.mqtt.user;
    $('mqttPass').placeholder = s.mqtt.hasPassword ? '•••••••• (unchanged)' : 'leave blank for none';
  }

  $('authStatus').textContent = s.auth.enabled ? 'login required' : 'login disabled';
  $('authStatus').style.color = s.auth.enabled ? 'var(--good)' : 'var(--muted)';
  if (!authDirty){
    $('authEnabled').checked = s.auth.enabled;
    $('authUser').value = s.auth.user;
  }

  if (!netDirty){
    $('netStatic').checked = s.network.static;
    $('netIp').value = s.network.ip;
    $('netGw').value = s.network.gateway;
    $('netSn').value = s.network.subnet;
    $('netDns').value = s.network.dns;
    updateNetFieldsState();
  }
}

function renderOccupancy(o){
  const el = $('occChart');
  if (el.childElementCount !== o.buckets.length){
    el.innerHTML = '';
    for (let i=0;i<o.buckets.length;i++){
      const b = document.createElement('div');
      b.className = 'occ-bar';
      b.innerHTML = '<i style="height:0%"></i>';
      el.appendChild(b);
    }
  }
  o.buckets.forEach((v,i) => {
    el.children[i].querySelector('i').style.height = Math.max(v,2) + '%';
  });
}

function renderHistory(h){
  const el = $('historyList');
  el.innerHTML = '';
  if (!h.events.length){ el.innerHTML = '<div class="hint">No activity recorded yet.</div>'; return; }
  h.events.forEach(ev => {
    const row = document.createElement('div');
    row.style.display = 'flex';
    row.style.justifyContent = 'space-between';
    row.style.fontSize = '.82rem';
    const time = ev.ts > 1700000000
      ? new Date(ev.ts*1000).toLocaleString([], {hour:'2-digit',minute:'2-digit',second:'2-digit',month:'short',day:'numeric'})
      : 'time unsynced';
    const label = ev.present ? '&#9679; Presence detected' : '&#9675; Area cleared';
    const color = ev.present ? 'var(--good)' : 'var(--muted)';
    row.innerHTML = '<span style="color:'+color+'">'+label+'</span><span style="color:var(--muted)">'+time+'</span>';
    el.appendChild(row);
  });
}

let engToggleDirty = false, maxRangeDirty = false, sensTableDirty = false;
$('engToggle').addEventListener('change', e => {
  send('engineeringMode', {value: e.target.checked});
  engToggleDirty = true;
  setTimeout(()=>engToggleDirty=false, 3000);
});

document.querySelectorAll('#maxMoving,#maxStationary,#noOneTimeout').forEach(el=>{
  el.addEventListener('input', () => { maxRangeDirty = true; });
});
$('applyRange').addEventListener('click', () => {
  send('setMaxGates', {
    moving: parseInt($('maxMoving').value)||0,
    stationary: parseInt($('maxStationary').value)||0,
    timeout: parseInt($('noOneTimeout').value)||0
  });
  toast('Range settings sent');
  setTimeout(()=>maxRangeDirty=false, 1000);
});

document.querySelector('#sensTable tbody').addEventListener('input', () => { sensTableDirty = true; });
$('applySens').addEventListener('click', () => {
  document.querySelectorAll('#sensTable tbody tr').forEach(tr => {
    const m = tr.querySelector('[data-kind="m"]');
    const s = tr.querySelector('[data-kind="s"]');
    send('setSensitivity', {gate: parseInt(m.dataset.gate), moving: parseInt(m.value)||0, stationary: parseInt(s.value)||0});
  });
  toast('Sensitivity sent');
  setTimeout(()=>sensTableDirty=false, 1000);
});

const WIZ_GATE_COUNT = 9;
let wiz = null;

function wizBuildBaselineGrid(){
  const grid = $('wizBaselineGrid');
  grid.innerHTML = '';
  for (let i=0;i<WIZ_GATE_COUNT;i++){
    const c = document.createElement('div');
    c.className = 'wiz-cell';
    c.innerHTML = '<span class="gi">G'+i+'</span><span class="gm">0</span>/<span class="gs">0</span>';
    grid.appendChild(c);
  }
}

function wizDots(){
  const dots = $('wizDots');
  dots.innerHTML = '';
  const totalSteps = 1 + WIZ_GATE_COUNT;
  const doneSteps = wiz.phase === 'baseline' ? 0 : 1 + wiz.gate;
  for (let i=0;i<totalSteps;i++){
    const d = document.createElement('div');
    d.className = 'wiz-dot' + (i<doneSteps?' done':'') + (i===doneSteps?' current':'');
    dots.appendChild(d);
  }
}

$('wizStart').addEventListener('click', () => {
  wiz = {phase:'baseline', gate:0, baseline:null, occupied:null, capturing:false, samples:[], results:[]};
  if (!$('engToggle').checked) send('engineeringMode', {value:true});
  $('wizIdle').style.display = 'none';
  $('wizActive').style.display = 'block';
  $('wizSummary').style.display = 'none';
  $('wizBaselineStep').style.display = 'block';
  $('wizGateStep').style.display = 'none';
  wizBuildBaselineGrid();
  wizDots();
});

function wizCancel(){
  if (!confirm('Cancel calibration? Any gates already applied stay applied; the rest keep their current values.')) return;
  $('wizActive').style.display = 'none';
  $('wizIdle').style.display = 'block';
  wiz = null;
}
$('wizCancel1').addEventListener('click', wizCancel);
$('wizCancel2').addEventListener('click', wizCancel);

$('wizCaptureBaselineAll').addEventListener('click', (e) => {
  if (wiz.capturing) return;
  wiz.capturing = true;
  wiz._accM = new Array(WIZ_GATE_COUNT).fill(0);
  wiz._accS = new Array(WIZ_GATE_COUNT).fill(0);
  wiz._accN = 0;
  const btn = e.target;
  let secs = 3;
  btn.disabled = true;
  btn.textContent = 'Capturing… ' + secs + 's';
  const iv = setInterval(() => { secs--; if (secs>0) btn.textContent = 'Capturing… ' + secs + 's'; }, 1000);
  setTimeout(() => {
    clearInterval(iv);
    wiz.capturing = false;
    const n = Math.max(1, wiz._accN);
    wiz.baseline = [];
    for (let i=0;i<WIZ_GATE_COUNT;i++) wiz.baseline.push({m: wiz._accM[i]/n, s: wiz._accS[i]/n});
    btn.disabled = false;
    btn.textContent = 'Re-capture Empty Room (all gates)';
    toast('Baseline captured');
    wizGoToGate(0);
  }, 3000);
});

function wizGoToGate(g){
  wiz.phase = 'gate';
  wiz.gate = g;
  wiz.occupied = null;
  $('wizBaselineStep').style.display = 'none';
  $('wizGateStep').style.display = 'block';
  $('wizGateLabel').textContent = 'Gate ' + g;
  $('wizGateRange').textContent = (g*0.75).toFixed(2) + 'm – ' + ((g+1)*0.75).toFixed(2) + 'm';
  $('wizCaptureOccupied').disabled = false;
  $('wizCaptureOccupied').textContent = 'Capture Person Here';
  $('wizCaptured').textContent = '';
  $('wizSuggestion').style.display = 'none';
  wizDots();
}

$('wizCaptureOccupied').addEventListener('click', (e) => {
  if (wiz.capturing) return;
  wiz.capturing = true;
  wiz.samples = [];
  const btn = e.target;
  let secs = 2;
  btn.disabled = true;
  btn.textContent = 'Capturing… ' + secs + 's';
  const iv = setInterval(() => { secs--; if (secs>0) btn.textContent = 'Capturing… ' + secs + 's'; }, 1000);
  setTimeout(() => {
    clearInterval(iv);
    wiz.capturing = false;
    const n = wiz.samples.length || 1;
    const m = wiz.samples.reduce((a,s)=>a+s.m,0)/n;
    const s = wiz.samples.reduce((a,x)=>a+x.s,0)/n;
    wiz.occupied = {m: Math.round(m), s: Math.round(s)};
    btn.disabled = false;
    btn.textContent = 'Re-capture Person Here';
    wizSuggest();
  }, 2000);
});

function wizSuggest(){
  const base = wiz.baseline[wiz.gate];
  const gapM = wiz.occupied.m - base.m;
  const gapS = wiz.occupied.s - base.s;
  const suggM = Math.max(0, Math.min(100, Math.round(base.m + gapM*0.35)));
  const suggS = Math.max(0, Math.min(100, Math.round(base.s + gapS*0.35)));
  $('wizSuggM').value = suggM;
  $('wizSuggS').value = suggS;
  $('wizSuggestion').style.display = 'block';
  $('wizCaptured').innerHTML = (gapM < 8 && gapS < 8)
    ? '<span style="color:var(--warn)">Little difference from baseline — this gate may be at the edge of range, or the capture missed the person.</span>'
    : 'Baseline M ' + Math.round(base.m) + '/S ' + Math.round(base.s) + ' &rarr; Occupied M ' + wiz.occupied.m + '/S ' + wiz.occupied.s;
}

$('wizApplyNext').addEventListener('click', () => {
  const m = parseInt($('wizSuggM').value)||0;
  const s = parseInt($('wizSuggS').value)||0;
  send('setSensitivity', {gate: wiz.gate, moving:m, stationary:s});
  const base = wiz.baseline[wiz.gate];
  wiz.results.push({gate: wiz.gate, m, s, gapM: wiz.occupied.m-base.m, gapS: wiz.occupied.s-base.s});
  if (wiz.gate + 1 >= WIZ_GATE_COUNT) wizFinishSteps(); else wizGoToGate(wiz.gate + 1);
});

$('wizSkip').addEventListener('click', () => {
  if (wiz.gate + 1 >= WIZ_GATE_COUNT) wizFinishSteps(); else wizGoToGate(wiz.gate + 1);
});

function wizFinishSteps(){
  $('wizActive').style.display = 'none';
  $('wizSummary').style.display = 'block';
  const tbody = document.querySelector('#wizSummaryTable tbody');
  tbody.innerHTML = '';
  let bestGate = -1;
  wiz.results.forEach(r => {
    const tr = document.createElement('tr');
    tr.innerHTML = '<td>'+r.gate+'</td><td>'+r.m+'</td><td>'+r.s+'</td>';
    tbody.appendChild(tr);
    if (r.gapM > 12 || r.gapS > 12) bestGate = r.gate;
  });
  if (bestGate >= 0){
    $('wizRangeSuggestion').textContent = 'Furthest gate with a clear signal: Gate ' + bestGate + ' (~' + ((bestGate+1)*0.75).toFixed(2) + 'm). Consider applying this as your Max Gate.';
    $('wizApplyRange').style.display = 'block';
    $('wizApplyRange').onclick = () => {
      send('setMaxGates', {moving: bestGate, stationary: bestGate, timeout: parseInt($('noOneTimeout').value)||5});
      toast('Range updated');
    };
  } else {
    $('wizRangeSuggestion').textContent = 'Not enough gates showed a clear signal to suggest a max range — current range setting left as-is.';
    $('wizApplyRange').style.display = 'none';
  }
}

$('wizFinish').addEventListener('click', () => {
  $('wizSummary').style.display = 'none';
  $('wizIdle').style.display = 'block';
  wiz = null;
});

$('btnRestartSensor').addEventListener('click', () => { send('restartSensor'); toast('Restarting sensor…'); });
$('btnRestartDevice').addEventListener('click', () => {
  if (confirm('Restart the ESP32? The dashboard will reconnect automatically.')) { send('restartDevice'); toast('Restarting device…'); }
});
$('btnFactoryReset').addEventListener('click', () => {
  if (confirm('Factory reset the LD2410C sensor? All gate/sensitivity settings will be erased.')) { send('factoryReset'); toast('Factory reset sent'); }
});
$('btnForgetWifi').addEventListener('click', () => {
  if (confirm('Forget saved WiFi credentials and reboot into setup mode? You will need to reconnect via the LD2410-Sensor-Setup access point.')) { send('resetWifi'); toast('Forgetting WiFi…'); }
});

let buzzerDirty = false;
$('buzzerToggle').addEventListener('change', e => {
  send('setBuzzer', {enabled: e.target.checked});
  buzzerDirty = true;
  setTimeout(()=>buzzerDirty=false, 2000);
});

let mqttDirty = false;
document.querySelectorAll('#mqttEnabled,#mqttHost,#mqttPort,#mqttUser,#mqttPass').forEach(el=>{
  el.addEventListener('input', () => { mqttDirty = true; });
});
$('applyMqtt').addEventListener('click', () => {
  send('setMqttConfig', {
    enabled: $('mqttEnabled').checked,
    host: $('mqttHost').value.trim(),
    port: parseInt($('mqttPort').value) || 1883,
    user: $('mqttUser').value.trim(),
    password: $('mqttPass').value
  });
  toast('MQTT settings saved');
  $('mqttPass').value = '';
  setTimeout(()=>mqttDirty=false, 1000);
});

let authDirty = false;
document.querySelectorAll('#authEnabled,#authUser,#authPass').forEach(el=>{
  el.addEventListener('input', () => { authDirty = true; });
});
$('applyAuth').addEventListener('click', () => {
  const enabling = $('authEnabled').checked;
  if (enabling && !$('authPass').value && !confirm('Enable login without setting a new password? This only works if a password was saved previously.')) return;
  send('setAuth', {
    enabled: enabling,
    username: $('authUser').value.trim() || 'admin',
    password: $('authPass').value
  });
  toast('Login settings saved');
  $('authPass').value = '';
  setTimeout(()=>authDirty=false, 1000);
});

let netDirty = false;
function updateNetFieldsState(){
  const on = $('netStatic').checked;
  document.querySelectorAll('#netFields input').forEach(el => el.disabled = !on);
  $('netFields').style.opacity = on ? '1' : '.5';
}
$('netStatic').addEventListener('change', () => { netDirty = true; updateNetFieldsState(); });
document.querySelectorAll('#netIp,#netGw,#netSn,#netDns').forEach(el=>{
  el.addEventListener('input', () => { netDirty = true; });
});
updateNetFieldsState();
$('applyNetwork').addEventListener('click', () => {
  if ($('netStatic').checked && !$('netIp').value){ toast('Enter an IP address first'); return; }
  if (!confirm('Save network settings and reboot the device now?')) return;
  send('setNetwork', {
    staticEnabled: $('netStatic').checked,
    ip: $('netIp').value.trim(),
    gateway: $('netGw').value.trim(),
    subnet: $('netSn').value.trim() || '255.255.255.0',
    dns: $('netDns').value.trim()
  });
  toast('Saved, rebooting…');
  setTimeout(()=>netDirty=false, 1000);
});

$('btnOtaUpload').addEventListener('click', () => {
  const f = $('otaFile').files[0];
  if (!f){ toast('Choose a .bin file first'); return; }
  if (!confirm('Flash new firmware and reboot the device? Do not close this page or power off the device during upload.')) return;
  $('otaStatus').textContent = 'Uploading…';
  $('otaProgress').style.width = '0%';
  const xhr = new XMLHttpRequest();
  const fd = new FormData();
  fd.append('firmware', f);
  xhr.upload.addEventListener('progress', e => {
    if (e.lengthComputable) $('otaProgress').style.width = (e.loaded/e.total*100) + '%';
  });
  xhr.onload = () => {
    $('otaStatus').textContent = xhr.status === 200 ? 'Update successful, rebooting…' : 'Update failed: ' + xhr.responseText;
  };
  xhr.onerror = () => { $('otaStatus').textContent = 'Upload failed (connection lost)'; };
  xhr.open('POST', '/update');
  xhr.send(fd);
});
</script>
</body>
</html>
)HTMLPAGE";
