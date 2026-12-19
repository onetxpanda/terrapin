import {
  SECRET_PLACEHOLDER, ICONS, state, dom, esc, fmtDuration,
  wifiBars, wifiLabel, luxLabel, apiJson, showToast, appActions,
} from "./core.js";
import { openMaskModal } from "./masks.js";
import { openPipModal } from "./inspector.js";

// ── Settings Tab (Terrapin on-screen design language migrated to web) ──────
export function renderSettingsTab() {
  const subs = [
    { id: 'cameras', label: 'Cameras & go2rtc', icon: ICONS.camera },
    { id: 'overlays', label: 'Overlays & Display', icon: ICONS.clock },
    { id: 'alerts', label: 'Alerts & Thresholds', icon: ICONS.bell },
    { id: 'homeassistant', label: 'Home Assistant', icon: ICONS.home },
    { id: 'diagnostics', label: 'Diagnostics', icon: ICONS.activity },
  ];
  dom.content.innerHTML = `
    <div class="page-wrap settings-content">
      <div class="subnav">
        ${subs.map(s => `<button type="button" class="subnav-btn${state.settingsSub === s.id ? ' active' : ''}" data-sub="${s.id}">${s.icon}<span>${s.label}</span></button>`).join('')}
      </div>
      <div id="settingsBody"></div>
    </div>
  `;
  dom.content.querySelectorAll('.subnav-btn').forEach(btn => {
    btn.onclick = () => {
      state.settingsSub = btn.dataset.sub;
      renderSettingsTab();
    };
  });

  const body = document.getElementById('settingsBody');
  if (state.settingsSub === 'cameras') renderSettingsCameras(body);
  else if (state.settingsSub === 'overlays') renderSettingsOverlays(body);
  else if (state.settingsSub === 'alerts') renderSettingsAlerts(body);
  else if (state.settingsSub === 'homeassistant') renderSettingsHA(body);
  else renderSettingsDiagnostics(body);
}

export function renderSettingsCameras(container) {
  const cfg = state.camsCfg;
  if (!cfg) {
    container.innerHTML = '<div class="loading-msg">Loading camera configuration…</div>';
    return;
  }
  const groups = cfg.cameraGroups || [];
  const locals = cfg.localCameras || [];

  container.innerHTML = `
    <div class="section-label">go2rtc Server</div>
    <div class="status-tile clickable" id="tileGo2rtc" style="margin-bottom:12px;">
      <div class="tile-icon">${ICONS.broadcast}</div>
      <div class="tile-body">
        <div class="tile-title">go2rtc Server (${esc(cfg.host)}:${cfg.apiPort})</div>
        <div class="tile-sub">${cfg.probing ? 'Probing streams…' : (cfg.online ? 'Online · Click to refresh' : 'Offline · Click to retry')}</div>
      </div>
      <span class="status-val ${cfg.online ? '' : 'err'}">${cfg.online ? `${groups.length} cams` : 'Offline'}</span>
    </div>

    <div class="card">
      <h2>Connection &amp; Stream Filtering</h2>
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
      <button type="button" class="btn btn-primary" id="btnSaveGo2rtc">Apply Server &amp; Filters</button>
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

    <div class="section-label">Remote Cameras (${groups.length})</div>
    <div id="camGroupList">
      ${groups.length === 0 ? '<div class="loading-msg">No remote cameras matched the current resolution/decode filter.</div>' : groups.map(g => `
        <div class="cam-group-card${g.enabled ? ' on' : ''}">
          <div class="cam-group-head">
            <div class="tile-icon" style="${g.enabled ? 'background:var(--accent-dim);color:var(--accent);' : ''}">${ICONS.video}</div>
            <div class="tile-body">
              <div class="tile-title">${esc(g.title)}</div>
              <div class="tile-sub">${esc(g.selectedDetail || '')}${g.maskEnabled ? ` · ${esc(g.maskSummary || 'Mask On')}` : ''}</div>
            </div>
            <button type="button" class="btn btn-ghost btn-small" data-rename-group="${esc(g.groupKey)}" data-rename-cur="${esc(g.title)}" title="Rename camera">Rename</button>
            <button type="button" class="btn ${g.enabled ? 'btn-primary' : 'btn-ghost'} btn-small" data-toggle-group="${esc(g.groupKey)}" data-en="${g.enabled ? '1' : '0'}">${g.enabled ? 'ON' : 'OFF'}</button>
          </div>
          ${(g.variants || []).length > 1 ? `
            <div class="variant-row">
              ${g.variants.map(vr => `
                <button type="button" class="variant-chip${vr.selected ? ' selected' : ''}" data-var-group="${esc(g.groupKey)}" data-var-stream="${esc(vr.name)}">${esc(vr.label || vr.name)}</button>
              `).join('')}
            </div>
          ` : ''}
          <div class="cam-group-footer">
            <span style="font-size:12px;color:var(--muted);">Privacy Blackout: <strong style="color:${g.maskEnabled ? 'var(--accent)' : 'var(--muted)'};">${esc(g.maskSummary || 'Off')}</strong></span>
            <div style="display:flex;gap:6px;">
              <button type="button" class="btn btn-ghost btn-small" data-mask-toggle="${esc(g.groupKey)}" data-mask-en="${g.maskEnabled ? '1' : '0'}">${g.maskEnabled ? 'Disable Mask' : 'Enable Mask'}</button>
              <button type="button" class="btn btn-ghost btn-small" data-edit-mask="${esc(g.groupKey)}" data-edit-title="${esc(g.title)}" data-edit-idx="${g.activeIndex ?? -1}">${ICONS.mask} Edit Mask</button>
            </div>
          </div>
          <div class="cam-group-footer" style="border-top:none;padding-top:4px;margin-top:0;">
            <span style="font-size:12px;color:var(--muted);">PiP Overlay: <strong style="color:${g.pip && g.pip.enabled && g.pip.sourceStream ? 'var(--accent)' : 'var(--muted)'};">${esc((g.pip && g.pip.summary) || 'Off')}</strong></span>
            <div style="display:flex;gap:6px;">
              ${g.pip && g.pip.enabled && g.pip.sourceStream
                ? `<button type="button" class="btn btn-ghost btn-small" data-pip-off="${esc(g.groupKey)}">Disable PiP</button>`
                : ''}
              <button type="button" class="btn btn-ghost btn-small" data-edit-pip="${esc(g.groupKey)}" data-edit-title="${esc(g.title)}" data-edit-idx="${g.activeIndex ?? -1}">${ICONS.pip} Configure PiP</button>
            </div>
          </div>
        </div>
      `).join('')}
    </div>
  `;

  document.getElementById('tileGo2rtc').onclick = async () => {
    try {
      state.camsCfg = await apiJson('/api/cameras/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ refresh: true }),
      });
      renderSettingsCameras(container);
      showToast('Refreshing go2rtc streams…', true);
    } catch (e) { showToast(e.message || 'Refresh failed', false); }
  };

  document.getElementById('btnSaveGo2rtc').onclick = async () => {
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
      renderSettingsCameras(container);
      showToast('Camera filters updated', true);
    } catch (e) { showToast(e.message || 'Save failed', false); }
  };

  container.querySelectorAll('[data-local-idx]').forEach(btn => {
    btn.onclick = async () => {
      const idx = parseInt(btn.dataset.localIdx, 10);
      const en = btn.dataset.localEn !== '1';
      state.camsCfg = await apiJson('/api/cameras/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ setLocalCameraEnabled: { index: idx, enabled: en } }),
      });
      renderSettingsCameras(container);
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
        renderSettingsCameras(container);
        showToast('Camera name updated', true);
      } catch (e) { showToast(e.message || 'Rename failed', false); }
    };
  });

  container.querySelectorAll('[data-toggle-group]').forEach(btn => {
    btn.onclick = async () => {
      const groupKey = btn.dataset.toggleGroup;
      const enabled = btn.dataset.en !== '1';
      try {
        state.camsCfg = await apiJson('/api/cameras/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ setCameraEnabled: { groupKey, enabled } }),
        });
        await appActions.loadState();
        renderSettingsCameras(container);
      } catch (e) { showToast(e.message || 'Failed', false); }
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

  container.querySelectorAll('[data-mask-toggle]').forEach(btn => {
    btn.onclick = async () => {
      const cameraKey = btn.dataset.maskToggle;
      const enabled = btn.dataset.maskEn !== '1';
      await apiJson('/api/masks', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ cameraKey, enabled }),
      });
      await appActions.loadCamerasConfig();
      renderSettingsCameras(container);
    };
  });

  container.querySelectorAll('[data-edit-mask]').forEach(btn => {
    btn.onclick = () => openMaskModal(btn.dataset.editMask, btn.dataset.editTitle, parseInt(btn.dataset.editIdx, 10));
  });

  container.querySelectorAll('[data-pip-off]').forEach(btn => {
    btn.onclick = async () => {
      await apiJson('/api/pip', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ cameraKey: btn.dataset.pipOff, enabled: false }),
      });
      await Promise.all([appActions.loadState(), appActions.loadCamerasConfig()]);
      renderSettingsCameras(container);
    };
  });

  container.querySelectorAll('[data-edit-pip]').forEach(btn => {
    btn.onclick = () => openPipModal(btn.dataset.editPip, btn.dataset.editTitle, parseInt(btn.dataset.editIdx, 10));
  });
}

function renderSettingsOverlays(container) {
  const s = state.settings;
  if (!s) { container.innerHTML = '<div class="loading-msg">Loading settings…</div>'; return; }
  const ov = s.overlays || {};
  const disp = s.display || {};
  const bars = wifiBars(disp.wifiRSSI);
  const barCls = bars >= 3 ? '' : (bars === 2 ? 'warn' : 'err');

  container.innerHTML = `
    <div class="section-label">Live Stream HUD Overlays</div>
    <div class="tile-grid-3">
      <button type="button" class="toggle-tile${ov.showTimeOverlay ? ' on' : ''}" data-ov="showTimeOverlay">
        <div class="tile-icon">${ICONS.clock}</div>
        <div class="tile-body">
          <div class="tile-title">Clock</div>
          <div class="tile-sub">Time in HUD header</div>
        </div>
        <span class="pill-badge${ov.showTimeOverlay ? ' on' : ''}">${ov.showTimeOverlay ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showEnvironmentalOverlay ? ' on' : ''}" data-ov="showEnvironmentalOverlay">
        <div class="tile-icon">${ICONS.thermometer}</div>
        <div class="tile-body">
          <div class="tile-title">Habitat HUD</div>
          <div class="tile-sub">PLC corner thermostat card</div>
        </div>
        <span class="pill-badge${ov.showEnvironmentalOverlay ? ' on' : ''}">${ov.showEnvironmentalOverlay ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showHudHeader !== false ? ' on' : ''}" data-ov="showHudHeader">
        <div class="tile-icon">${ICONS.news}</div>
        <div class="tile-body">
          <div class="tile-title">HUD Title Row</div>
          <div class="tile-sub">Location, mode &amp; clock header</div>
        </div>
        <span class="pill-badge${ov.showHudHeader !== false ? ' on' : ''}">${ov.showHudHeader !== false ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showYardTitleWeather ? ' on' : ''}" data-ov="showYardTitleWeather">
        <div class="tile-icon">${ICONS.thermometer}</div>
        <div class="tile-body">
          <div class="tile-title">Yard Title Weather</div>
          <div class="tile-sub">Condition text in Yard HUD title bar</div>
        </div>
        <span class="pill-badge${ov.showYardTitleWeather ? ' on' : ''}">${ov.showYardTitleWeather ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showYardForecast !== false ? ' on' : ''}" data-ov="showYardForecast">
        <div class="tile-icon">${ICONS.activity}</div>
        <div class="tile-body">
          <div class="tile-title">Yard Weather Icons</div>
          <div class="tile-sub">NOW, +3H &amp; +6H forecast tiles in Yard HUD</div>
        </div>
        <span class="pill-badge${ov.showYardForecast !== false ? ' on' : ''}">${ov.showYardForecast !== false ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showTortoiseTag ? ' on' : ''}" data-ov="showTortoiseTag">
        <div class="tile-icon">${ICONS.crosshair}</div>
        <div class="tile-body">
          <div class="tile-title">Tortoise Temp Tag</div>
          <div class="tile-sub">Shell temp callout on house camera</div>
        </div>
        <span class="pill-badge${ov.showTortoiseTag ? ' on' : ''}">${ov.showTortoiseTag ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showTortoiseBox ? ' on' : ''}" data-ov="showTortoiseBox">
        <div class="tile-icon">${ICONS.mask}</div>
        <div class="tile-body">
          <div class="tile-title">Tortoise Bounding Box</div>
          <div class="tile-sub">Corner brackets around house bbox</div>
        </div>
        <span class="pill-badge${ov.showTortoiseBox ? ' on' : ''}">${ov.showTortoiseBox ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.avoidTortoiseOverlays ? ' on' : ''}" data-ov="avoidTortoiseOverlays">
        <div class="tile-icon">${ICONS.pip}</div>
        <div class="tile-body">
          <div class="tile-title">Auto-Move Overlays</div>
          <div class="tile-sub">Move PiP, banners &amp; widgets to an empty corner away from Pickle</div>
        </div>
        <span class="pill-badge${ov.avoidTortoiseOverlays ? ' on' : ''}">${ov.avoidTortoiseOverlays ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${ov.showStatsOverlay ? ' on' : ''}" data-ov="showStatsOverlay">
        <div class="tile-icon">${ICONS.activity}</div>
        <div class="tile-body">
          <div class="tile-title">Stats</div>
          <div class="tile-sub">Camera FPS HUD</div>
        </div>
        <span class="pill-badge${ov.showStatsOverlay ? ' on' : ''}">${ov.showStatsOverlay ? 'ON' : 'OFF'}</span>
      </button>
    </div>

    ${!disp.headless ? `
      <div class="section-label">Display Hardware (reTerminal)</div>
      <div class="slider-card" style="margin-bottom:12px;">
        <div class="slider-head">
          <span class="slider-title">Backlight</span>
          <span class="slider-val" id="valBacklight">${disp.backlightLevel || 20}</span>
        </div>
        <input type="range" id="rngBacklight" min="1" max="255" step="1" value="${disp.backlightLevel || 20}">
      </div>
      <div class="tile-grid-2">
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
    ` : '<div style="font-size:13px;color:var(--muted);margin-top:8px;">Running in headless compositor mode — overlays apply directly to the live stream.</div>'}
  `;

  container.querySelectorAll('[data-ov]').forEach(btn => {
    btn.onclick = async () => {
      const key = btn.dataset.ov;
      const next = !ov[key];
      try {
        state.settings = await apiJson('/api/settings', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ overlays: { [key]: next } }),
        });
        renderSettingsOverlays(container);
      } catch (e) { showToast(e.message || 'Update failed', false); }
    };
  });

  const rng = document.getElementById('rngBacklight');
  if (rng) {
    rng.oninput = () => { document.getElementById('valBacklight').textContent = rng.value; };
    rng.onchange = async () => {
      await apiJson('/api/settings', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ display: { backlightLevel: parseInt(rng.value, 10) } }),
      }).catch(() => {});
    };
  }
}

function renderSettingsAlerts(container) {
  const s = state.settings;
  if (!s) { container.innerHTML = '<div class="loading-msg">Loading alerts…</div>'; return; }
  const al = s.alerts || {};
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
    <div class="section-label">Safety Alarms</div>
    <div class="tile-grid-2">
      <button type="button" class="toggle-tile${al.notificationsEnabled ? ' on' : ''}" id="btnAlertsEn">
        <div class="tile-icon">${ICONS.bell}</div>
        <div class="tile-body">
          <div class="tile-title">Safety Alerts</div>
          <div class="tile-sub">Enable habitat monitoring</div>
        </div>
        <span class="pill-badge${al.notificationsEnabled ? ' on' : ''}">${al.notificationsEnabled ? 'ON' : 'OFF'}</span>
      </button>

      <button type="button" class="toggle-tile${al.buzzerEnabled ? ' on' : ''}" id="btnBuzzerEn" ${!al.notificationsEnabled ? 'disabled' : ''}>
        <div class="tile-icon">${ICONS.volume}</div>
        <div class="tile-body">
          <div class="tile-title">Safety Buzzer</div>
          <div class="tile-sub">Audible alarm on fault</div>
        </div>
        <span class="pill-badge${al.buzzerEnabled ? ' on' : ''}">${al.buzzerEnabled ? 'ON' : 'OFF'}</span>
      </button>
    </div>

    <div class="section-label">Habitat Thresholds</div>
    <div class="tile-grid-2">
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
  `;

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
    renderSettingsAlerts(container);
  };
  document.getElementById('btnBuzzerEn').onclick = async () => {
    await patchAlert({ buzzerEnabled: !al.buzzerEnabled });
    renderSettingsAlerts(container);
  };
  container.querySelectorAll('[data-alert-key]').forEach(inp => {
    inp.oninput = () => {
      document.getElementById(`val_${inp.dataset.alertKey}`).textContent = `${inp.value}${inp.dataset.unit}`;
    };
    inp.onchange = () => patchAlert({ [inp.dataset.alertKey]: parseInt(inp.value, 10) });
  });
}

function renderSettingsHA(container) {
  const s = state.settings;
  if (!s) { container.innerHTML = '<div class="loading-msg">Loading Home Assistant settings…</div>'; return; }
  const ha = s.homeassistant || {};
  const mp = ha.mapping || {};
  const entities = ha.entities || [];

  const mapFields = [
    { key: 'houseTempEntity', label: 'House Air Temp', ph: 'sensor.tortoise_plc_effective_temperature' },
    { key: 'houseHumidityEntity', label: 'House Humidity', ph: 'sensor.tortoise_plc_humidity' },
    { key: 'thermostatEntity', label: 'PLC Thermostat (climate)', ph: 'climate.tortoise_plc_tortoise_thermostat' },
    { key: 'uvSwitchEntity', label: 'UV Light Switch', ph: 'switch.tortoise_plc_uv_light' },
    { key: 'floorTempEntity', label: 'Floor Temp (Thermal)', ph: 'sensor.p1_center_temperature' },
    { key: 'houseBoxEntity', label: 'Tortoise House BBox', ph: 'sensor.tortoise_house_box' },
    { key: 'yardBoxEntity', label: 'Tortoise Yard BBox', ph: 'sensor.tortoise_yard_box' },
    { key: 'shellTempEntity', label: 'Tortoise Shell Temp', ph: 'sensor.tortoise_shell_temperature' },
    { key: 'shellValidEntity', label: 'Tortoise Shell Valid', ph: 'binary_sensor.tortoise_shell_valid' },
    { key: 'thermalPositionEntity', label: 'Thermal Position', ph: 'sensor.tortoise_thermal_position' },
    { key: 'thermalCameraInUseEntity', label: 'Thermal Sensor In Use', ph: 'sensor.esp32_p4_dev_kit_thermal_camera_in_use' },
    { key: 'yardTempEntity', label: 'Yard Temp', ph: 'sensor.back_porch_sensor_temperature' },
    { key: 'yardHumidityEntity', label: 'Yard Humidity', ph: 'sensor.back_porch_sensor_humidity' },
    { key: 'weatherEntity', label: 'Yard Weather', ph: 'weather.home' },
    { key: 'fanEntity', label: 'Cooling Fan (optional)', ph: 'Auto from thermostat cooling' },
  ];

  container.innerHTML = `
    <datalist id="haEntityDatalist">
      ${entities.map(e => `<option value="${esc(e)}"></option>`).join('')}
    </datalist>

    <div class="card">
      <h2>Home Assistant Connection</h2>
      ${ha.viaSupervisor ? `
        <div style="font-size:13px;color:var(--muted);margin-bottom:12px;">
          Connected automatically via Home Assistant Supervisor (${entities.length} entities available). No URL or token needed.
        </div>
      ` : `
        <div class="tile-grid-2">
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
      <div class="form-grid">
        <div class="field field-full">
          <label class="flabel" for="inHaCamEntity">Camera Switcher Entity (input_select)</label>
          <input id="inHaCamEntity" type="text" list="haEntityDatalist" value="${esc(ha.cameraSelectEntity || '')}" placeholder="input_select.tortoise_camera_view">
        </div>
      </div>
    </div>

    <div class="card">
      <h2>PLC Corner HUD Entity Mapping</h2>
      <div class="form-grid" style="margin-bottom:14px;">
        ${mapFields.map(f => `
          <div class="field">
            <label class="flabel" for="mp_${f.key}">${f.label}</label>
            <input id="mp_${f.key}" type="text" list="haEntityDatalist" value="${esc(mp[f.key] || '')}" placeholder="${esc(f.ph || 'Search entity…')}">
          </div>
        `).join('')}
      </div>
      <button type="button" class="btn btn-primary" id="btnSaveHa">Save Home Assistant Settings</button>
    </div>
  `;

  const btnHaEn = document.getElementById('btnHaEn');
  if (btnHaEn) btnHaEn.onclick = async () => {
    state.settings = await apiJson('/api/settings', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ homeassistant: { enabled: !ha.enabled } }),
    });
    renderSettingsHA(container);
  };
  const btnHaMdns = document.getElementById('btnHaMdns');
  if (btnHaMdns) btnHaMdns.onclick = async () => {
    state.settings = await apiJson('/api/settings', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ homeassistant: { mdns: !ha.mdns } }),
    });
    renderSettingsHA(container);
  };

  document.getElementById('btnSaveHa').onclick = async () => {
    const mapping = {};
    mapFields.forEach(f => { mapping[f.key] = document.getElementById(`mp_${f.key}`).value.trim(); });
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
    } catch (e) { showToast(e.message || 'Save failed', false); }
  };
}

export function renderSettingsDiagnostics(container) {
  const live = state.live || {};
  const rtmp = state.rtmp || {};
  const cfg = state.camsCfg || {};
  const s = state.settings || {};
  const disp = s.display || {};
  const ha = s.homeassistant || {};
  const tel = s.telemetry || {};
  const cams = live.cameras || [];
  const activeCam = cams.find(c => c.index === live.activeIndex) || null;
  const enc = live.encoderBackend || rtmp.encoder_backend || 'Unknown';
  const isHwEnc = /va|v4l2|nv/i.test(enc);
  const outW = rtmp.output_width || 0;
  const outH = rtmp.output_height || 0;
  const outFps = rtmp.output_framerate || 0;
  const outBr = rtmp.bitrate_kbps ? `${(rtmp.bitrate_kbps / 1000).toFixed(1)} Mbps` : '';
  const outFmt = (outW && outH) ? `${outW}×${outH} @ ${outFps} fps${outBr ? ' · ' + outBr : ''}` : 'Loading…';
  const frameAge = state.lastScreenAt ? `${fmtDuration((Date.now() - state.lastScreenAt) / 1000)} ago` : 'Waiting…';

  container.innerHTML = `
    <div class="card">
      <div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:12px;">
        <h2 style="margin-bottom:0;">Video Pipeline</h2>
        <button type="button" class="btn btn-ghost btn-small" id="btnDiagRefresh">Refresh</button>
      </div>
      <div class="diag-list">
        <div class="diag-row">
          <span class="diag-label">Encoder Backend</span>
          <span class="diag-val ${isHwEnc ? 'ok' : 'warn'}">${esc(enc)}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Compositor Output</span>
          <span class="diag-val">${esc(outFmt)}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Live FPS (Cam / Render / Encode)</span>
          <span class="diag-val ${(Number(live.encodeFps || 0) >= Math.max(15, (outFps || 30) * 0.75)) ? 'ok' : 'warn'}">${Number(live.cameraFps || 0).toFixed(1)} / ${Number(live.renderFps || 0).toFixed(1)} / ${Number(live.encodeFps || 0).toFixed(1)} fps · Max gap: ${Number(live.maxFrameGapMs || 0)} ms · Dropped: ${Number(live.droppedBusyFrames || 0)} · ${live.nativeFenceActive === false ? 'glFinish' : 'Native fence'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">RTMP Output</span>
          <span class="diag-val ${rtmp.status === 'Live' ? 'ok' : (rtmp.enabled ? 'warn' : '')}">${esc(rtmp.status || (live.rtmpStatus || 'Off'))}${(rtmp.audio_mode ?? 0) === 0 ? ' · Silent AAC' : ' · Video only'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Hardware Decoders</span>
          <span class="diag-val">${esc(cfg.hwDecodeSummary || 'Detecting…')}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Active Camera</span>
          <span class="diag-val">${activeCam ? esc(`${activeCam.title || activeCam.name}${activeCam.detail ? ' (' + activeCam.detail + ')' : ''}`) : 'None'}</span>
        </div>
      </div>
    </div>

    <div class="card">
      <h2>System &amp; Connectivity</h2>
      <div class="diag-list">
        <div class="diag-row">
          <span class="diag-label">Display Mode</span>
          <span class="diag-val">${disp.headless ? 'Headless (Wayland / Weston)' : 'Local Display (reTerminal)'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">go2rtc Server</span>
          <span class="diag-val ${cfg.online ? 'ok' : 'err'}">${cfg.host ? esc(`${cfg.host}:${cfg.apiPort} (RTSP :${cfg.rtspPort}) · ${cfg.online ? 'Online' : 'Offline'}`) : 'Loading…'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Home Assistant</span>
          <span class="diag-val ${ha.viaSupervisor || ha.enabled ? 'ok' : ''}">${ha.viaSupervisor ? `Supervisor API · ${(ha.entities || []).length} entities` : (ha.enabled ? `WebSocket · ${(ha.entities || []).length} entities` : 'Disabled')}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Last Preview Frame</span>
          <span class="diag-val">${esc(frameAge)}</span>
        </div>
      </div>
    </div>

    <div class="card">
      <h2>Live Habitat Telemetry (Variant A HUD)</h2>
      <div class="diag-list">
        <div class="diag-row">
          <span class="diag-label">House Air / RH</span>
          <span class="diag-val ${tel.hasHouseTemp ? 'ok' : ''}">${tel.hasHouseTemp ? `${Number(tel.houseTemp).toFixed(1)}°F` : '--'} · ${tel.hasHouseHumidity ? `${Math.round(tel.houseHumidity)}% RH` : '--'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Thermostat</span>
          <span class="diag-val">${esc((tel.thermostatAction || 'idle').toUpperCase())}${tel.thermostatPreset ? ` · ${esc(tel.thermostatPreset)}` : ''} · ${Math.round(tel.targetTempLow ?? 80)}–${Math.round(tel.targetTempHigh ?? 85)}°F</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Fan / UV Lamp</span>
          <span class="diag-val">Fan: ${tel.fanOn ? 'ON' : 'OFF'} · UV: ${tel.uvOn ? 'ON' : 'OFF'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Floor Temp</span>
          <span class="diag-val ${tel.hasFloorTemp ? 'ok' : ''}">${tel.hasFloorTemp ? `${Number(tel.floorTemp).toFixed(1)}°F` : '--'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">House Detection (BBox)</span>
          <span class="diag-val ${tel.hasHouseBox ? 'ok' : ''}">${tel.hasHouseBox ? `${Number(tel.houseBoxCx).toFixed(1)}%, ${Number(tel.houseBoxCy).toFixed(1)}% · ${Number(tel.houseBoxW).toFixed(0)}×${Number(tel.houseBoxH).toFixed(0)}%${tel.houseBoxScore > 0 ? ` (${Math.round(tel.houseBoxScore * 100)}%)` : ''}` : 'Not detected / stale'}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Tortoise Shell</span>
          <span class="diag-val ${tel.hasShellTemp ? 'ok' : ''}">${tel.hasShellTemp ? `${Number(tel.shellTemp).toFixed(1)}°F · Valid` : (tel.shellValid ? 'Valid · Waiting for numeric' : 'Not in thermal view')}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Thermal Tracking</span>
          <span class="diag-val ${tel.hasThermalPosition ? 'ok' : ''}">${tel.hasThermalPosition ? `${Number(tel.thermalPosX).toFixed(1)}%, ${Number(tel.thermalPosY).toFixed(1)}%${tel.thermalScore > 0 ? ` (${Math.round(tel.thermalScore * 100)}%)` : ''}` : 'None'}${tel.thermalCameraInUse ? ` · ${esc(tel.thermalCameraInUse)}` : ''}</span>
        </div>
        <div class="diag-row">
          <span class="diag-label">Yard / Weather</span>
          <span class="diag-val ${tel.hasYardTemp ? 'ok' : ''}">${tel.hasYardTemp ? `${Number(tel.yardTemp).toFixed(1)}°F` : '--'} · ${tel.hasYardHumidity ? `${Math.round(tel.yardHumidity)}% RH` : '--'}${tel.weatherCondition ? ` · ${esc(tel.weatherCondition)}` : ''}</span>
        </div>
      </div>
    </div>

    <div class="card">
      <h2>Import from RTSP Switcher</h2>
      <div style="font-size:13px;color:var(--muted);margin-bottom:10px;">
        Paste the JSON export from <code>ha-rtsp-switcher</code> to import your YouTube OAuth credentials + refresh token, RTMP key, output settings, and HA camera entity (leaves RTMP streaming off until you enable it on the YouTube tab).
      </div>
      <textarea id="inImportJson" rows="6" placeholder='{ "rtmp": { ... }, "youtube": { ... } }' style="width:100%;background:var(--surface2);color:var(--text);border:1px solid var(--border);border-radius:10px;padding:10px;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:12px;resize:vertical;margin-bottom:10px;"></textarea>
      <label class="toggle-row" style="margin:0 0 12px;">
        <span style="font-size:13px;color:var(--muted);">Also import enabled camera list &amp; HA switching names from <code>streams[]</code></span>
        <span class="toggle"><input type="checkbox" id="chkImportStreams"><span class="toggle-slider"></span></span>
      </label>
      <div style="display:flex;align-items:center;gap:10px;">
        <button type="button" class="btn btn-primary" id="btnRunImport">Import Configuration</button>
        <span id="importResult" style="font-size:12px;color:var(--muted);"></span>
      </div>
    </div>
  `;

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

