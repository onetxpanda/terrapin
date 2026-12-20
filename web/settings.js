import {
  SECRET_PLACEHOLDER, ICONS, state, dom, esc, fmtDuration,
  wifiBars, wifiLabel, luxLabel, apiJson, showToast, renderYtStrip, appActions,
} from "./core.js";
import { editCameraLayout } from "./inspector.js";
import { renderSettingsStream } from "./youtube.js";

function isHeadlessMode() {
  if (state.settings?.display?.headless !== undefined) return !!state.settings.display.headless;
  if (state.live?.headless !== undefined) return !!state.live.headless;
  return true;
}

function getSettingsSections() {
  const cfg = state.camsCfg;
  const groups = cfg?.cameraGroups || [];
  const enabledCams = groups.filter(g => g.enabled).length;
  const ha = state.settings?.homeassistant || {};
  const live = state.live || {};
  const enc = live.encoderBackend || state.rtmp?.encoder_backend || 'Encoder';
  const encFps = Number(live.encodeFps || 0);

  const yt = state.yt || {};
  const rtmp = state.rtmp || {};
  const streamSub = yt.live
    ? `Live${rtmp.output_height ? ` · ${rtmp.output_height}p${rtmp.output_framerate || 30}` : ''}`
    : (yt.configured ? (rtmp.enabled ? `RTMP ${rtmp.status || 'On'}` : 'Idle') : 'Not authorised');

  const subs = [
    {
      id: 'cameras',
      label: 'Cameras',
      sub: cfg ? `${enabledCams} enabled · ${cfg.online ? 'go2rtc online' : 'go2rtc offline'}` : 'Streams & go2rtc',
      ok: cfg ? !!cfg.online : true,
    },
    {
      id: 'stream',
      label: 'Streaming & YouTube',
      sub: streamSub,
      ok: !!(yt.live || (yt.configured && rtmp.enabled)),
    },
    {
      id: 'homeassistant',
      label: 'Home Assistant',
      sub: ha.viaSupervisor ? `Supervisor · ${(ha.entities || []).length} entities` : (ha.enabled ? `WebSocket · ${(ha.entities || []).length} entities` : 'Entity mappings'),
      ok: !!(ha.viaSupervisor || ha.connected || ha.enabled),
    },
    {
      id: 'diagnostics',
      label: 'System & Diagnostics',
      sub: encFps > 0 ? `${enc} · ${encFps.toFixed(0)} fps` : enc,
      ok: true,
    },
  ];
  if (!isHeadlessMode()) {
    subs.push({
      id: 'hardware',
      label: 'Hardware & Alerts',
      sub: 'reTerminal display & buzzer',
      ok: true,
    });
  }
  return subs;
}

export function renderSettingsTab() {
  const subs = getSettingsSections();
  if (!subs.some(s => s.id === state.settingsSub)) {
    state.settingsSub = 'cameras';
  }

  dom.content.innerHTML = `
    <div class="settings-wrap">
      <div class="settings-shell">
        <nav class="settings-rail" aria-label="Settings sections">
          ${subs.map(s => `
            <button type="button" class="rail-item${state.settingsSub === s.id ? ' active' : ''}" data-sub="${s.id}">
              <span class="rail-meta">
                <span class="rail-lbl">${esc(s.label)}</span>
                <span class="rail-sub">${esc(s.sub)}</span>
              </span>
              <span class="rail-dot${s.ok ? '' : ' warn'}"></span>
            </button>
          `).join('')}
        </nav>
        <section class="settings-pane" id="settingsBody"></section>
      </div>
    </div>
  `;

  dom.content.querySelectorAll('[data-sub]').forEach(btn => {
    btn.onclick = () => {
      state.settingsSub = btn.dataset.sub;
      renderYtStrip();
      renderSettingsTab();
    };
  });

  const body = document.getElementById('settingsBody');
  if (state.settingsSub === 'cameras') renderSettingsCameras(body);
  else if (state.settingsSub === 'stream') renderSettingsStream(body);
  else if (state.settingsSub === 'homeassistant') renderSettingsHA(body);
  else if (state.settingsSub === 'hardware') renderSettingsHardware(body);
  else renderSettingsDiagnostics(body);
}

// ── 1. Cameras (go2rtc collapsible bar + compact scannable rows) ──────────
export function renderSettingsCameras(container) {
  const cfg = state.camsCfg;
  if (!cfg) {
    container.innerHTML = '<div class="loading-msg">Loading camera configuration…</div>';
    return;
  }
  const groups = cfg.cameraGroups || [];
  const locals = cfg.localCameras || [];
  const enabledCount = groups.filter(g => g.enabled).length;

  const minResLabel = cfg.minResolutionHeight === 0 ? 'All res' : `≥${cfg.minResolutionHeight}p`;
  const decLabel = cfg.decodePolicy === 0 ? 'HW only' : (cfg.decodePolicy === 1 ? 'HW + ≤1440p SW' : 'HW + SW');

  container.innerHTML = `
    <div class="pane-head">
      <div>
        <div class="pane-title">Cameras</div>
        <div class="pane-sub">Enable streams, pick resolution variants, and set HA switching names. Masks &amp; PiP live in Layout.</div>
      </div>
    </div>

    <div class="conn-bar">
      <div class="conn-bar-head">
        <div class="conn-bar-left">
          <span class="conn-dot${cfg.online ? ' ok' : ' err'}"></span>
          <div style="min-width:0;">
            <div class="conn-bar-title">go2rtc · ${esc(cfg.host || 'not set')}:${cfg.apiPort || 1984}</div>
            <div class="conn-bar-sub">${cfg.probing ? 'Probing streams…' : (cfg.online ? `Online · ${groups.length} camera${groups.length === 1 ? '' : 's'} · ${minResLabel} · ${decLabel}` : 'Offline — check server settings')}</div>
          </div>
        </div>
        <div class="conn-bar-actions">
          <button type="button" class="btn btn-ghost btn-small" id="btnGoRefresh">Refresh</button>
          <button type="button" class="btn btn-ghost btn-small" id="btnToggleGoCfg">${state.settingsGo2rtcOpen ? 'Hide Server ▴' : 'Server & Filters ▾'}</button>
        </div>
      </div>
      ${state.settingsGo2rtcOpen ? `
        <div class="conn-bar-body">
          <div class="form-grid" style="margin-bottom:12px;">
            <div class="field">
              <label class="flabel" for="inGoHost">go2rtc Host</label>
              <input id="inGoHost" type="text" value="${esc(cfg.host || '')}">
            </div>
            <div class="field">
              <label class="flabel" for="inGoApi">API Port</label>
              <input id="inGoApi" type="number" value="${cfg.apiPort || 1984}">
            </div>
            <div class="field">
              <label class="flabel" for="inGoRtsp">RTSP Port</label>
              <input id="inGoRtsp" type="number" value="${cfg.rtspPort || 8554}">
            </div>
            <div class="field">
              <label class="flabel" for="selMinRes">Minimum Resolution</label>
              <select id="selMinRes">
                <option value="0" ${cfg.minResolutionHeight === 0 ? 'selected' : ''}>All Streams</option>
                <option value="720" ${cfg.minResolutionHeight === 720 ? 'selected' : ''}>720p (HD)</option>
                <option value="1080" ${cfg.minResolutionHeight === 1080 ? 'selected' : ''}>1080p (Full HD)</option>
                <option value="1440" ${cfg.minResolutionHeight === 1440 ? 'selected' : ''}>1440p (2K / 4K)</option>
              </select>
            </div>
            <div class="field field-full">
              <label class="flabel" for="selDecPolicy">Decode Policy</label>
              <select id="selDecPolicy">
                <option value="0" ${cfg.decodePolicy === 0 ? 'selected' : ''}>Hardware Decode Only</option>
                <option value="1" ${cfg.decodePolicy === 1 ? 'selected' : ''}>HW Preferred + ≤1440p SW</option>
                <option value="2" ${cfg.decodePolicy === 2 ? 'selected' : ''}>HW Preferred + Unlimited SW</option>
              </select>
            </div>
          </div>
          <button type="button" class="btn btn-primary btn-small" id="btnSaveGo2rtc">Apply Server &amp; Filters</button>
        </div>
      ` : ''}
    </div>

    ${locals.length ? `
      <div class="section-label">Local Cameras</div>
      <div class="tile-grid-2">
        ${locals.map(l => `
          <button type="button" class="toggle-tile${l.enabled ? ' on' : ''}" data-local-idx="${l.index}" data-local-en="${l.enabled ? '1' : '0'}">
            <div class="tile-icon">${ICONS.camera}</div>
            <div class="tile-body">
              <div class="tile-title">${esc(l.title)}</div>
              <div class="tile-sub">${esc(l.description || 'Local')}</div>
            </div>
            <span class="pill-badge${l.enabled ? ' on' : ''}">${l.enabled ? 'ON' : 'OFF'}</span>
          </button>
        `).join('')}
      </div>
    ` : ''}

    <div class="sec-row-head">
      <span class="section-label" style="margin:0;">Discovered Cameras (${groups.length})</span>
      <span class="sec-row-note">${enabledCount} active in switcher</span>
    </div>

    <div id="camGroupList">
      ${groups.length === 0 ? '<div class="loading-msg">No remote cameras matched the current resolution/decode filter.</div>' : groups.map(g => {
        const pipOn = !!(g.pip && g.pip.enabled && g.pip.sourceStream);
        const showFooter = (g.variants || []).length > 1 || g.enabled;
        return `
          <div class="cam-row${g.enabled ? ' on' : ''}">
            <div class="cam-row-top">
              <div class="cam-row-id">
                <div class="cam-row-name">
                  <span>${esc(g.title)}</span>
                  ${g.maskEnabled ? `<span class="set-pill ok">Mask · ${esc(g.maskSummary || 'On')}</span>` : ''}
                  ${pipOn ? `<span class="set-pill sky">PiP · ${esc(g.pip.summary || 'On')}</span>` : ''}
                </div>
                <div class="cam-row-meta">${esc(g.groupKey)}${g.selectedDetail ? ` · ${esc(g.selectedDetail)}` : ''}</div>
              </div>
              <div class="cam-row-actions">
                <button type="button" class="btn btn-ghost btn-small" data-rename-group="${esc(g.groupKey)}" data-rename-cur="${esc(g.title)}">Rename</button>
                <label class="toggle" title="${g.enabled ? 'Disable' : 'Enable'} ${esc(g.title)}">
                  <input type="checkbox" data-toggle-group="${esc(g.groupKey)}" ${g.enabled ? 'checked' : ''}>
                  <span class="toggle-slider"></span>
                </label>
              </div>
            </div>
            ${showFooter ? `
              <div class="cam-row-bottom">
                <div class="variant-row">
                  ${(g.variants || []).length > 1 ? g.variants.map(vr => `
                    <button type="button" class="variant-chip${vr.selected ? ' selected' : ''}" data-var-group="${esc(g.groupKey)}" data-var-stream="${esc(vr.name)}">${esc(vr.label || vr.name)}</button>
                  `).join('') : ''}
                </div>
                ${g.enabled ? `<button type="button" class="btn btn-link btn-small" data-edit-layout="${esc(g.groupKey)}">Edit Layout &amp; Masks →</button>` : ''}
              </div>
            ` : ''}
          </div>
        `;
      }).join('')}
    </div>
  `;

  document.getElementById('btnGoRefresh').onclick = async () => {
    try {
      state.camsCfg = await apiJson('/api/cameras/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ refresh: true }),
      });
      renderSettingsTab();
      showToast('Refreshing go2rtc streams…', true);
    } catch (e) { showToast(e.message || 'Refresh failed', false); }
  };

  document.getElementById('btnToggleGoCfg').onclick = () => {
    state.settingsGo2rtcOpen = !state.settingsGo2rtcOpen;
    renderSettingsCameras(container);
  };

  const btnSaveGo = document.getElementById('btnSaveGo2rtc');
  if (btnSaveGo) {
    btnSaveGo.onclick = async () => {
      try {
        state.camsCfg = await apiJson('/api/cameras/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({
            host: document.getElementById('inGoHost').value.trim(),
            apiPort: parseInt(document.getElementById('inGoApi').value, 10) || 1984,
            rtspPort: parseInt(document.getElementById('inGoRtsp').value, 10) || 8554,
            minResolutionHeight: parseInt(document.getElementById('selMinRes').value, 10),
            decodePolicy: parseInt(document.getElementById('selDecPolicy').value, 10),
            refresh: true,
          }),
        });
        renderSettingsTab();
        showToast('Camera filters updated', true);
      } catch (e) { showToast(e.message || 'Save failed', false); }
    };
  }

  container.querySelectorAll('[data-local-idx]').forEach(btn => {
    btn.onclick = async () => {
      const idx = parseInt(btn.dataset.localIdx, 10);
      const en = btn.dataset.localEn !== '1';
      state.camsCfg = await apiJson('/api/cameras/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ setLocalCameraEnabled: { index: idx, enabled: en } }),
      });
      renderSettingsTab();
    };
  });

  container.querySelectorAll('[data-rename-group]').forEach(btn => {
    btn.onclick = async () => {
      const groupKey = btn.dataset.renameGroup;
      const cur = btn.dataset.renameCur || '';
      const next = prompt(`HA switching name for ${groupKey} (used in input_select & UI switcher; leave blank to reset; does not change HUD header):`, cur);
      if (next === null) return;
      try {
        state.camsCfg = await apiJson('/api/cameras/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ setCameraTitle: { groupKey, title: next.trim() } }),
        });
        await appActions.loadState();
        renderSettingsTab();
        showToast('Camera name updated', true);
      } catch (e) { showToast(e.message || 'Rename failed', false); }
    };
  });

  container.querySelectorAll('[data-toggle-group]').forEach(inp => {
    inp.onchange = async () => {
      const groupKey = inp.dataset.toggleGroup;
      const enabled = inp.checked;
      try {
        state.camsCfg = await apiJson('/api/cameras/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ setCameraEnabled: { groupKey, enabled } }),
        });
        await appActions.loadState();
        renderSettingsTab();
      } catch (e) {
        inp.checked = !enabled;
        showToast(e.message || 'Failed', false);
      }
    };
  });

  container.querySelectorAll('[data-var-group]').forEach(btn => {
    btn.onclick = async () => {
      try {
        state.camsCfg = await apiJson('/api/cameras/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ selectVariant: { groupKey: btn.dataset.varGroup, streamName: btn.dataset.varStream } }),
        });
        await appActions.loadState();
        renderSettingsCameras(container);
        showToast('Stream resolution updated', true);
      } catch (e) { showToast(e.message || 'Failed', false); }
    };
  });

  container.querySelectorAll('[data-edit-layout]').forEach(btn => {
    btn.onclick = () => editCameraLayout(btn.dataset.editLayout);
  });
}

// ── 2. Home Assistant (Grouped Entity Mappings + Inline Live Sensor Values) ──
function haLiveReadback(key, tel) {
  switch (key) {
    case 'houseTempEntity':
      return tel.hasHouseTemp ? { text: `${Number(tel.houseTemp).toFixed(1)}°F`, ok: true } : { text: '--', ok: false };
    case 'houseHumidityEntity':
      return tel.hasHouseHumidity ? { text: `${Math.round(tel.houseHumidity)}% RH`, ok: true } : { text: '--', ok: false };
    case 'thermostatEntity': {
      const act = (tel.thermostatAction || 'idle').toUpperCase();
      const pre = tel.thermostatPreset ? ` · ${tel.thermostatPreset}` : '';
      const rng = ` · ${Math.round(tel.targetTempLow ?? 80)}–${Math.round(tel.targetTempHigh ?? 85)}°F`;
      return { text: `${act}${pre}${rng}`, ok: !!tel.thermostatAction };
    }
    case 'uvSwitchEntity':
      return { text: tel.uvOn ? 'ON' : 'OFF', ok: !!tel.uvOn };
    case 'floorTempEntity':
      return tel.hasFloorTemp ? { text: `${Number(tel.floorTemp).toFixed(1)}°F`, ok: true } : { text: '--', ok: false };
    case 'fanEntity':
      return { text: tel.fanOn ? 'ON' : 'OFF', ok: !!tel.fanOn };
    case 'yardTempEntity':
      return tel.hasYardTemp ? { text: `${Number(tel.yardTemp).toFixed(1)}°F`, ok: true } : { text: '--', ok: false };
    case 'yardHumidityEntity':
      return tel.hasYardHumidity ? { text: `${Math.round(tel.yardHumidity)}% RH`, ok: true } : { text: '--', ok: false };
    case 'weatherEntity':
      return tel.weatherCondition ? { text: String(tel.weatherCondition), ok: true } : { text: '--', ok: false };
    case 'houseBoxEntity':
      return tel.hasHouseBox
        ? { text: `${Number(tel.houseBoxCx).toFixed(0)}%, ${Number(tel.houseBoxCy).toFixed(0)}% · ${Number(tel.houseBoxW).toFixed(0)}×${Number(tel.houseBoxH).toFixed(0)}%`, ok: true }
        : { text: 'Not detected', ok: false };
    case 'yardBoxEntity':
      return tel.hasYardBox
        ? { text: `${Number(tel.yardBoxCx).toFixed(0)}%, ${Number(tel.yardBoxCy).toFixed(0)}% · ${Number(tel.yardBoxW).toFixed(0)}×${Number(tel.yardBoxH).toFixed(0)}%`, ok: true }
        : { text: 'Not in yard', ok: false };
    case 'shellTempEntity':
      return tel.hasShellTemp ? { text: `${Number(tel.shellTemp).toFixed(1)}°F`, ok: true } : { text: '--', ok: false };
    case 'shellValidEntity':
      return { text: tel.shellValid ? 'Valid' : 'Not in view', ok: !!tel.shellValid };
    case 'thermalPositionEntity':
      return tel.hasThermalPosition
        ? { text: `${Number(tel.thermalPosX).toFixed(0)}%, ${Number(tel.thermalPosY).toFixed(0)}%${tel.thermalScore > 0 ? ` (${Math.round(tel.thermalScore * 100)}%)` : ''}`, ok: true }
        : { text: 'None', ok: false };
    case 'thermalCameraInUseEntity':
      return tel.thermalCameraInUse ? { text: String(tel.thermalCameraInUse), ok: true } : { text: '--', ok: false };
    default:
      return { text: '', ok: false };
  }
}

function renderSettingsHA(container) {
  const s = state.settings;
  if (!s) { container.innerHTML = '<div class="loading-msg">Loading Home Assistant settings…</div>'; return; }
  const ha = s.homeassistant || {};
  const mp = ha.mapping || {};
  const tel = s.telemetry || {};
  const entities = ha.entities || [];
  const activeCam = (state.live?.cameras || []).find(c => c.index === state.live?.activeIndex);

  const groups = [
    {
      title: 'House Climate HUD',
      sub: 'Drives indoor habitat temperature, humidity, thermostat status, and basking floor temp',
      fields: [
        { key: 'houseTempEntity', label: 'House Air Temp', ph: 'sensor.tortoise_plc_effective_temperature' },
        { key: 'houseHumidityEntity', label: 'House Humidity', ph: 'sensor.tortoise_plc_humidity' },
        { key: 'thermostatEntity', label: 'PLC Thermostat (climate)', ph: 'climate.tortoise_plc_tortoise_thermostat' },
        { key: 'uvSwitchEntity', label: 'UV Light Switch', ph: 'switch.tortoise_plc_uv_light' },
        { key: 'floorTempEntity', label: 'Floor Temp (Thermal)', ph: 'sensor.p1_center_temperature' },
        { key: 'fanEntity', label: 'Cooling Fan (optional)', ph: 'Auto from thermostat cooling' },
      ],
    },
    {
      title: 'Yard Weather HUD',
      sub: 'Drives outdoor temperature, humidity, and NOW / +3H / +6H forecast icons',
      fields: [
        { key: 'yardTempEntity', label: 'Yard Temp', ph: 'sensor.back_porch_sensor_temperature' },
        { key: 'yardHumidityEntity', label: 'Yard Humidity', ph: 'sensor.back_porch_sensor_humidity' },
        { key: 'weatherEntity', label: 'Weather Forecast', ph: 'weather.home' },
      ],
    },
    {
      title: 'Tortoise & Thermal Tracking',
      sub: 'Drives Auto-Move avoidance, Shell Temp Tag, Debug Bounding Box, and Thought Bubble',
      fields: [
        { key: 'houseBoxEntity', label: 'House Detection Box', ph: 'sensor.tortoise_house_box' },
        { key: 'yardBoxEntity', label: 'Yard Detection Box', ph: 'sensor.tortoise_yard_box' },
        { key: 'shellTempEntity', label: 'Shell Temp', ph: 'sensor.tortoise_shell_temperature' },
        { key: 'shellValidEntity', label: 'Shell Temp Valid', ph: 'binary_sensor.tortoise_shell_valid' },
        { key: 'thermalPositionEntity', label: 'Thermal Position', ph: 'sensor.tortoise_thermal_position' },
        { key: 'thermalCameraInUseEntity', label: 'Thermal Sensor In Use', ph: 'sensor.esp32_p4_dev_kit_thermal_camera_in_use' },
      ],
    },
  ];

  const allMapFields = groups.flatMap(g => g.fields);

  container.innerHTML = `
    <datalist id="haEntityDatalist">
      ${entities.map(e => `<option value="${esc(e)}"></option>`).join('')}
    </datalist>

    <div class="pane-head">
      <div>
        <div class="pane-title">Home Assistant</div>
        <div class="pane-sub">Live sensor readbacks appear next to each entity so you can verify mappings inline.</div>
      </div>
      <button type="button" class="btn btn-primary btn-small" id="btnSaveHaTop">Save Mappings</button>
    </div>

    <div class="card">
      ${ha.viaSupervisor ? `
        <div class="ha-conn-row">
          <div style="display:flex;align-items:center;gap:9px;">
            <span class="conn-dot ok"></span>
            <strong style="font-size:13px;">Connected via Home Assistant Supervisor</strong>
          </div>
          <span class="set-pill ok">${entities.length} entities</span>
        </div>
      ` : `
        <div class="tile-grid-2" style="margin-bottom:12px;">
          <button type="button" class="toggle-tile${ha.enabled ? ' on' : ''}" id="btnHaEn">
            <div class="tile-icon">${ICONS.home}</div>
            <div class="tile-body"><div class="tile-title">Home Assistant</div><div class="tile-sub">WebSocket telemetry</div></div>
            <span class="pill-badge${ha.enabled ? ' on' : ''}">${ha.enabled ? 'ON' : 'OFF'}</span>
          </button>
          <button type="button" class="toggle-tile${ha.mdns ? ' on' : ''}" id="btnHaMdns" ${!ha.enabled ? 'disabled' : ''}>
            <div class="tile-icon">${ICONS.broadcast}</div>
            <div class="tile-body"><div class="tile-title">mDNS Discovery</div><div class="tile-sub">Auto-locate server</div></div>
            <span class="pill-badge${ha.mdns ? ' on' : ''}">${ha.mdns ? 'ON' : 'OFF'}</span>
          </button>
        </div>
        <div class="form-grid" style="margin-bottom:12px;">
          <div class="field field-full">
            <label class="flabel" for="inHaUrl">WebSocket URL</label>
            <input id="inHaUrl" type="text" value="${esc(ha.url || '')}" placeholder="ws://homeassistant.local:8123/api/websocket">
          </div>
          <div class="field field-full">
            <label class="flabel" for="inHaToken">Long-Lived Access Token</label>
            <input id="inHaToken" type="password" placeholder="${ha.hasToken ? SECRET_PLACEHOLDER : ''}" autocomplete="new-password">
          </div>
        </div>
      `}
      <div class="field">
        <label class="flabel flabel-live" for="inHaCamEntity">
          <span>Camera Switcher Entity (input_select)</span>
          <span class="live-val${activeCam ? '' : ' muted'}">${activeCam ? esc(activeCam.title || activeCam.name) : '--'}</span>
        </label>
        <input id="inHaCamEntity" type="text" list="haEntityDatalist" value="${esc(ha.cameraSelectEntity || '')}" placeholder="input_select.tortoise_camera_view">
      </div>
    </div>

    ${groups.map(g => `
      <div class="card">
        <div class="ha-group-head">
          <div class="ha-group-title">${g.title}</div>
          <div class="ha-group-sub">${g.sub}</div>
        </div>
        <div class="form-grid">
          ${g.fields.map(f => {
            const rb = haLiveReadback(f.key, tel);
            return `
              <div class="field">
                <label class="flabel flabel-live" for="mp_${f.key}">
                  <span>${f.label}</span>
                  ${rb.text ? `<span class="live-val${rb.ok ? '' : ' muted'}">${esc(rb.text)}</span>` : ''}
                </label>
                <input id="mp_${f.key}" type="text" list="haEntityDatalist" value="${esc(mp[f.key] || '')}" placeholder="${esc(f.ph || 'Search entity…')}">
              </div>
            `;
          }).join('')}
        </div>
      </div>
    `).join('')}

    <div style="display:flex;justify-content:flex-end;">
      <button type="button" class="btn btn-primary" id="btnSaveHa">Save Home Assistant Settings</button>
    </div>
  `;

  const btnHaEn = document.getElementById('btnHaEn');
  if (btnHaEn) btnHaEn.onclick = async () => {
    state.settings = await apiJson('/api/settings', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ homeassistant: { enabled: !ha.enabled } }),
    });
    renderSettingsTab();
  };
  const btnHaMdns = document.getElementById('btnHaMdns');
  if (btnHaMdns) btnHaMdns.onclick = async () => {
    state.settings = await apiJson('/api/settings', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ homeassistant: { mdns: !ha.mdns } }),
    });
    renderSettingsTab();
  };

  const saveHa = async () => {
    const mapping = {};
    allMapFields.forEach(f => { mapping[f.key] = document.getElementById(`mp_${f.key}`).value.trim(); });
    const payload = {
      cameraSelectEntity: document.getElementById('inHaCamEntity').value.trim(),
      mapping,
    };
    const urlEl = document.getElementById('inHaUrl');
    if (urlEl) payload.url = urlEl.value.trim();
    const tokEl = document.getElementById('inHaToken');
    if (tokEl && tokEl.value.trim()) payload.token = tokEl.value.trim();
    try {
      state.settings = await apiJson('/api/settings', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ homeassistant: payload }),
      });
      showToast('Home Assistant settings saved', true);
      renderSettingsHA(container);
    } catch (e) { showToast(e.message || 'Save failed', false); }
  };

  document.getElementById('btnSaveHaTop').onclick = saveHa;
  document.getElementById('btnSaveHa').onclick = saveHa;
}

// ── 3. System & Diagnostics (Compact Pipeline Grid + Debug + Folded Importer) ──
function buildDiagnosticsPipelineHtml() {
  const live = state.live || {};
  const rtmp = state.rtmp || {};
  const cfg = state.camsCfg || {};
  const s = state.settings || {};
  const disp = s.display || {};
  const ha = s.homeassistant || {};
  const cams = live.cameras || [];
  const activeCam = cams.find(c => c.index === live.activeIndex) || null;
  const enc = live.encoderBackend || rtmp.encoder_backend || 'Unknown';
  const isHwEnc = /va|v4l2|nv/i.test(enc);
  const outW = rtmp.output_width || 0;
  const outH = rtmp.output_height || 0;
  const outFps = rtmp.output_framerate || 0;
  const outBr = rtmp.bitrate_kbps ? `${(rtmp.bitrate_kbps / 1000).toFixed(1)} Mbps` : '';
  const outFmt = (outW && outH) ? `${outW}×${outH} @ ${outFps} fps${outBr ? ' · ' + outBr : ''}` : 'Loading…';
  const fpsOk = Number(live.encodeFps || 0) >= Math.max(15, (outFps || 30) * 0.75);
  const frameAge = state.lastScreenAt ? `${fmtDuration((Date.now() - state.lastScreenAt) / 1000)} ago` : 'On demand';

  return `
    <div class="kv-box">
      <span class="kv-k">Encoder Backend</span>
      <span class="kv-v ${isHwEnc ? 'ok' : 'warn'}">${esc(enc)}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Compositor Output</span>
      <span class="kv-v">${esc(outFmt)}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Live FPS (Cam / Render / Encode)</span>
      <span class="kv-v ${fpsOk ? 'ok' : 'warn'}">${Number(live.cameraFps || 0).toFixed(1)} / ${Number(live.renderFps || 0).toFixed(1)} / ${Number(live.encodeFps || 0).toFixed(1)} fps</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Frame Timing &amp; Sync</span>
      <span class="kv-v">Max gap ${Number(live.maxFrameGapMs || 0)} ms · ${Number(live.droppedBusyFrames || 0)} dropped · ${live.nativeFenceActive === false ? 'glFinish' : 'Native fence'}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">RTMP Output</span>
      <span class="kv-v ${rtmp.status === 'Live' ? 'ok' : (rtmp.enabled ? 'warn' : '')}">${esc(rtmp.status || (live.rtmpStatus || 'Off'))}${(rtmp.audio_mode ?? 0) === 0 ? ' · Silent AAC' : ' · Video only'}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Hardware Decoders</span>
      <span class="kv-v">${esc(cfg.hwDecodeSummary || 'Detecting…')}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Active Camera</span>
      <span class="kv-v">${activeCam ? esc(`${activeCam.title || activeCam.name}${activeCam.detail ? ' (' + activeCam.detail + ')' : ''}`) : 'None'}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Display Mode</span>
      <span class="kv-v">${disp.headless ? 'Headless (Wayland / Weston)' : 'Local Display (reTerminal)'}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">go2rtc Server</span>
      <span class="kv-v ${cfg.online ? 'ok' : 'err'}">${cfg.host ? esc(`${cfg.host}:${cfg.apiPort} (RTSP :${cfg.rtspPort}) · ${cfg.online ? 'Online' : 'Offline'}`) : 'Loading…'}</span>
    </div>
    <div class="kv-box">
      <span class="kv-k">Home Assistant · Preview</span>
      <span class="kv-v ${ha.viaSupervisor || ha.enabled ? 'ok' : ''}">${ha.viaSupervisor ? `Supervisor (${(ha.entities || []).length})` : (ha.enabled ? `WS (${(ha.entities || []).length})` : 'Disabled')} · ${esc(frameAge)}</span>
    </div>
  `;
}

export function updateDiagnosticsLiveDom() {
  const grid = document.getElementById('diagPipelineGrid');
  if (!grid) return;
  const nextHtml = buildDiagnosticsPipelineHtml();
  if (grid.dataset.sig === nextHtml) return;
  grid.dataset.sig = nextHtml;
  grid.innerHTML = nextHtml;
}

export function renderSettingsDiagnostics(container) {
  const s = state.settings || {};
  const ov = s.overlays || {};

  container.innerHTML = `
    <div class="pane-head">
      <div>
        <div class="pane-title">System &amp; Diagnostics</div>
        <div class="pane-sub">Video pipeline health, debug overlay, and one-time migration tools.</div>
      </div>
      <button type="button" class="btn btn-ghost btn-small" id="btnDiagRefresh">Refresh</button>
    </div>

    <div class="card">
      <h2>Video Pipeline</h2>
      <div class="kv-grid" id="diagPipelineGrid">
        ${buildDiagnosticsPipelineHtml()}
      </div>
    </div>

    <div class="card">
      <h2>Debug</h2>
      <label class="toggle-row toggle-line">
        <span>
          <strong style="font-size:13px;display:block;">Camera FPS Stats Overlay</strong>
          <span style="font-size:11.5px;color:var(--muted);">Show live camera/render/encode FPS readout on the composited stream</span>
        </span>
        <span class="toggle"><input type="checkbox" id="chkDiagStatsOv" ${ov.showStatsOverlay ? 'checked' : ''}><span class="toggle-slider"></span></span>
      </label>
    </div>

    <details class="fold" id="foldImport" ${state.settingsImportOpen ? 'open' : ''}>
      <summary>
        <span>Import from ha-rtsp-switcher (One-Time Migration)</span>
        <span class="fold-chev">▾</span>
      </summary>
      <div class="fold-body">
        <div style="font-size:12.5px;color:var(--muted);margin-bottom:10px;">
          Paste the JSON export from <code>ha-rtsp-switcher</code> to import your YouTube OAuth credentials + refresh token, RTMP key, output settings, and HA camera entity (leaves RTMP streaming off until you enable it on the Stream tab).
        </div>
        <textarea id="inImportJson" rows="5" placeholder='{ "rtmp": { ... }, "youtube": { ... } }' class="w-textarea" style="font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;margin-bottom:10px;"></textarea>
        <label class="toggle-row" style="margin:0 0 12px;">
          <span style="font-size:12.5px;color:var(--muted);">Also import enabled camera list &amp; HA switching names from <code>streams[]</code></span>
          <span class="toggle"><input type="checkbox" id="chkImportStreams"><span class="toggle-slider"></span></span>
        </label>
        <div style="display:flex;align-items:center;gap:10px;">
          <button type="button" class="btn btn-primary btn-small" id="btnRunImport">Import Configuration</button>
          <span id="importResult" style="font-size:12px;color:var(--muted);"></span>
        </div>
      </div>
    </details>
  `;

  const fold = document.getElementById('foldImport');
  if (fold) {
    fold.ontoggle = () => { state.settingsImportOpen = fold.open; };
  }

  const chkStats = document.getElementById('chkDiagStatsOv');
  if (chkStats) {
    chkStats.onchange = async () => {
      try {
        state.settings = await apiJson('/api/settings', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ overlays: { showStatsOverlay: chkStats.checked } }),
        });
      } catch (e) {
        chkStats.checked = !chkStats.checked;
        showToast(e.message || 'Update failed', false);
      }
    };
  }

  const btnImport = document.getElementById('btnRunImport');
  if (btnImport) btnImport.onclick = async () => {
    const ta = document.getElementById('inImportJson');
    const resEl = document.getElementById('importResult');
    const raw = (ta?.value || '').trim();
    if (!raw) { showToast('Paste the JSON export first', false); return; }
    let parsed;
    try {
      parsed = JSON.parse(raw);
    } catch (e) {
      showToast('Invalid JSON: ' + e.message, false);
      return;
    }
    parsed.importStreams = !!document.getElementById('chkImportStreams')?.checked;
    btnImport.disabled = true;
    try {
      const d = await apiJson('/api/import', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(parsed),
      });
      ta.value = '';
      if (resEl) resEl.textContent = d.imported ? `Imported: ${d.imported}` : 'Imported successfully';
      showToast('Configuration imported!', true);
      await Promise.all([appActions.loadState(), appActions.loadYouTubeStatus(), appActions.loadYouTubeConfig(), appActions.loadRtmpConfig(), appActions.loadCamerasConfig(), appActions.loadSettings()]);
    } catch (e) {
      showToast(e.message || 'Import failed', false);
    } finally {
      btnImport.disabled = false;
    }
  };

  const btn = document.getElementById('btnDiagRefresh');
  if (btn) btn.onclick = async () => {
    await Promise.all([appActions.loadState(), appActions.loadRtmpConfig(), appActions.loadCamerasConfig(), appActions.loadSettings()]);
    if (state.tab === 'settings' && state.settingsSub === 'diagnostics') {
      renderSettingsDiagnostics(container);
    }
    showToast('Diagnostics refreshed', true);
  };
}

// ── 4. Physical reTerminal Hardware & Local Safety Alerts (non-headless only) ──
function renderSettingsHardware(container) {
  const s = state.settings;
  if (!s) { container.innerHTML = '<div class="loading-msg">Loading hardware settings…</div>'; return; }
  const disp = s.display || {};
  const al = s.alerts || {};
  const bars = wifiBars(disp.wifiRSSI);
  const barCls = bars >= 3 ? '' : (bars === 2 ? 'warn' : 'err');

  const sliders = [
    { key: 'temperatureMin', title: 'Temp Min', min: 40, max: 110, step: 1, unit: '°F' },
    { key: 'temperatureMax', title: 'Temp Max', min: 40, max: 110, step: 1, unit: '°F' },
    { key: 'humidityMin', title: 'Humidity Min', min: 10, max: 100, step: 1, unit: '%' },
    { key: 'humidityMax', title: 'Humidity Max', min: 10, max: 100, step: 1, unit: '%' },
    { key: 'heaterPowerMin', title: 'Heater Min', min: 0, max: 300, step: 5, unit: 'W' },
    { key: 'heaterPowerMax', title: 'Heater Max', min: 0, max: 300, step: 5, unit: 'W' },
    { key: 'lightPowerMin', title: 'Light Min', min: 0, max: 200, step: 5, unit: 'W' },
    { key: 'lightPowerMax', title: 'Light Max', min: 0, max: 200, step: 5, unit: 'W' },
  ];

  container.innerHTML = `
    <div class="pane-head">
      <div>
        <div class="pane-title">Hardware &amp; Alerts</div>
        <div class="pane-sub">Physical reTerminal display brightness, ambient sensor, WiFi, and local piezo buzzer alarms.</div>
      </div>
    </div>

    <div class="card">
      <h2>reTerminal Display</h2>
      <div class="slider-card" style="margin-bottom:12px;">
        <div class="slider-head">
          <span class="slider-title">Backlight</span>
          <span class="slider-val" id="valBacklight">${disp.backlightLevel || 20}</span>
        </div>
        <input type="range" id="rngBacklight" min="1" max="255" step="1" value="${disp.backlightLevel || 20}">
      </div>
      <div class="tile-grid-2" style="margin-bottom:0;">
        <div class="status-tile">
          <div class="tile-icon" style="color:var(--warn);">${ICONS.sun}</div>
          <div class="tile-body">
            <div class="tile-title">Ambient Light</div>
            <div class="tile-sub">${luxLabel(disp.lux || 0)}</div>
          </div>
          <span class="status-val warn">${disp.lux || 0} lux</span>
        </div>
        <div class="status-tile">
          <div class="tile-icon">${ICONS.wifi}</div>
          <div class="tile-body">
            <div class="tile-title">WiFi Signal</div>
            <div class="tile-sub">${disp.wifiRSSI || 0} dBm · ${wifiLabel(bars)}</div>
          </div>
          <div class="wifi-bars ${barCls}">
            ${[1, 2, 3, 4].map(n => `<span class="${n <= bars ? 'lit' : ''}"></span>`).join('')}
          </div>
        </div>
      </div>
    </div>

    <div class="card">
      <h2>Local Safety Alarms</h2>
      <div class="tile-grid-2">
        <button type="button" class="toggle-tile${al.notificationsEnabled ? ' on' : ''}" id="btnAlertsEn">
          <div class="tile-icon">${ICONS.bell}</div>
          <div class="tile-body">
            <div class="tile-title">Safety Alerts</div>
            <div class="tile-sub">On-screen habitat alarms</div>
          </div>
          <span class="pill-badge${al.notificationsEnabled ? ' on' : ''}">${al.notificationsEnabled ? 'ON' : 'OFF'}</span>
        </button>

        <button type="button" class="toggle-tile${al.buzzerEnabled ? ' on' : ''}" id="btnBuzzerEn" ${!al.notificationsEnabled ? 'disabled' : ''}>
          <div class="tile-icon">${ICONS.volume}</div>
          <div class="tile-body">
            <div class="tile-title">Safety Buzzer</div>
            <div class="tile-sub">Audible piezo alarm on fault</div>
          </div>
          <span class="pill-badge${al.buzzerEnabled ? ' on' : ''}">${al.buzzerEnabled ? 'ON' : 'OFF'}</span>
        </button>
      </div>

      <div class="section-label">Habitat Thresholds</div>
      <div class="tile-grid-2" style="margin-bottom:0;">
        ${sliders.map(sl => `
          <div class="slider-card${!al.notificationsEnabled ? ' disabled' : ''}">
            <div class="slider-head">
              <span class="slider-title">${sl.title}</span>
              <span class="slider-val" id="val_${sl.key}">${al[sl.key] ?? sl.min}${sl.unit}</span>
            </div>
            <input type="range" data-alert-key="${sl.key}" data-unit="${sl.unit}" min="${sl.min}" max="${sl.max}" step="${sl.step}" value="${al[sl.key] ?? sl.min}">
          </div>
        `).join('')}
      </div>
    </div>
  `;

  const rngBl = document.getElementById('rngBacklight');
  if (rngBl) {
    rngBl.oninput = () => { document.getElementById('valBacklight').textContent = rngBl.value; };
    rngBl.onchange = async () => {
      await apiJson('/api/settings', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ display: { backlightLevel: parseInt(rngBl.value, 10) } }),
      }).catch(() => {});
    };
  }

  const patchAlert = async (patch) => {
    try {
      state.settings = await apiJson('/api/settings', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ alerts: patch }),
      });
    } catch (e) { showToast(e.message || 'Save failed', false); }
  };

  document.getElementById('btnAlertsEn').onclick = async () => {
    await patchAlert({ notificationsEnabled: !al.notificationsEnabled });
    renderSettingsHardware(container);
  };
  document.getElementById('btnBuzzerEn').onclick = async () => {
    await patchAlert({ buzzerEnabled: !al.buzzerEnabled });
    renderSettingsHardware(container);
  };
  container.querySelectorAll('[data-alert-key]').forEach(inp => {
    inp.oninput = () => {
      document.getElementById(`val_${inp.dataset.alertKey}`).textContent = `${inp.value}${inp.dataset.unit}`;
    };
    inp.onchange = () => patchAlert({ [inp.dataset.alertKey]: parseInt(inp.value, 10) });
  });
}
