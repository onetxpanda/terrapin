(() => {
  'use strict';

  const BASE = (window.INGRESS_PATH || '').replace(/\/$/, '');
  const EMBED = !!window.EMBED_MODE;
  const SECRET_PLACEHOLDER = 'Saved — type to replace';

  const YT_RESOLUTIONS = [
    { label: '720p30',  width: 1280, height: 720,  fps: 30 },
    { label: '720p60',  width: 1280, height: 720,  fps: 60 },
    { label: '1080p30', width: 1920, height: 1080, fps: 30 },
    { label: '1080p60', width: 1920, height: 1080, fps: 60 },
    { label: '1440p30', width: 2560, height: 1440, fps: 30 },
    { label: '1440p60', width: 2560, height: 1440, fps: 60 },
    { label: '4K30',    width: 3840, height: 2160, fps: 30 },
  ];
  const YT_BITRATES = [
    { label: '2 Mbps',  kbps: 2000 },
    { label: '4 Mbps',  kbps: 4000 },
    { label: '6 Mbps',  kbps: 6000 },
    { label: '8 Mbps',  kbps: 8000 },
    { label: '10 Mbps', kbps: 10000 },
    { label: '12 Mbps', kbps: 12000 },
    { label: '13.5 Mbps', kbps: 13500 },
    { label: '15 Mbps', kbps: 15000 },
    { label: '20 Mbps', kbps: 20000 },
  ];

  // ── SVG Icons ──────────────────────────────────────────────────────────────
  const ICONS = {
    camera: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M14.5 4h-5L7 7H4a2 2 0 0 0-2 2v9a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2V9a2 2 0 0 0-2-2h-3l-2.5-3z"/><circle cx="12" cy="13" r="3"/></svg>',
    youtube: '<svg width="22" height="20" viewBox="0 0 24 24"><path fill="#FF0000" d="M23.5 6.2a3 3 0 0 0-2.1-2.1C19.5 3.6 12 3.6 12 3.6s-7.5 0-9.4.5A3 3 0 0 0 .5 6.2 31.6 31.6 0 0 0 0 12a31.6 31.6 0 0 0 .5 5.8 3 3 0 0 0 2.1 2.1C4.5 20.4 12 20.4 12 20.4s7.5 0 9.4-.5a3 3 0 0 0 2.1-2.1A31.6 31.6 0 0 0 24 12a31.6 31.6 0 0 0-.5-5.8z"/><polygon fill="#fff" points="9.6,15.6 15.8,12 9.6,8.4"/></svg>',
    settings: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg>',
    mask: '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="3" width="18" height="18" rx="2"/><rect x="7" y="7" width="10" height="10" fill="currentColor" opacity="0.35"/></svg>',
    pip: '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="2" y="4" width="20" height="16" rx="2"/><rect x="12" y="7" width="7" height="5" rx="1" fill="currentColor" opacity="0.45"/></svg>',
    broadcast: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M4.9 19.1C1 15.2 1 8.8 4.9 4.9"/><path d="M7.8 16.2c-2.3-2.3-2.3-6.1 0-8.5"/><circle cx="12" cy="12" r="2"/><path d="M16.2 7.8c2.3 2.3 2.3 6.1 0 8.5"/><path d="M19.1 4.9C23 8.8 23 15.1 19.1 19"/></svg>',
    clock: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"/><polyline points="12 6 12 12 16 14"/></svg>',
    thermometer: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/></svg>',
    activity: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><polyline points="22 12 18 12 15 21 9 3 6 12 2 12"/></svg>',
    bell: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M18 8A6 6 0 0 0 6 8c0 7-3 9-3 9h18s-3-2-3-9"/><path d="M13.73 21a2 2 0 0 1-3.46 0"/></svg>',
    volume: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5"/><path d="M15.54 8.46a5 5 0 0 1 0 7.07"/><path d="M19.07 4.93a10 10 0 0 1 0 14.14"/></svg>',
    sun: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="5"/><line x1="12" y1="1" x2="12" y2="3"/><line x1="12" y1="21" x2="12" y2="23"/><line x1="4.22" y1="4.22" x2="5.64" y2="5.64"/><line x1="18.36" y1="18.36" x2="19.78" y2="19.78"/><line x1="1" y1="12" x2="3" y2="12"/><line x1="21" y1="12" x2="23" y2="12"/><line x1="4.22" y1="19.78" x2="5.64" y2="18.36"/><line x1="18.36" y1="5.64" x2="19.78" y2="4.22"/></svg>',
    wifi: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><line x1="12" y1="20" x2="12.01" y2="20"/></svg>',
    home: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M3 9l9-7 9 7v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/><polyline points="9 22 9 12 15 12 15 22"/></svg>',
    warn: '<svg width="13" height="13" viewBox="0 0 24 24" fill="currentColor"><path d="M12 2L1 21h22L12 2zm0 3.5L20.5 19h-17L12 5.5zM11 10v4h2v-4h-2zm0 6v2h2v-2h-2z"/></svg>',
    video: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><polygon points="23 7 16 12 23 17 23 7"/><rect x="1" y="5" width="15" height="14" rx="2" ry="2"/></svg>',
    crosshair: '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="8"/><line x1="22" y1="12" x2="18" y2="12"/><line x1="6" y1="12" x2="2" y2="12"/><line x1="12" y1="6" x2="12" y2="2"/><line x1="12" y1="22" x2="12" y2="18"/></svg>',
  };

  // ── Formatting & Helpers ───────────────────────────────────────────────────
  function esc(s) {
    return String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  }
  function fmtDuration(sec) {
    const diff = Math.max(0, Math.floor(sec));
    if (diff < 60) return `${diff}s`;
    const s = diff % 60;
    if (diff < 3600) return `${Math.floor(diff / 60)}m ${s}s`;
    const h = Math.floor(diff / 3600), m = Math.floor((diff % 3600) / 60);
    if (diff < 86400) return `${h}h ${m}m ${s}s`;
    const d = Math.floor(diff / 86400), rh = Math.floor((diff % 86400) / 3600), rm = Math.floor((diff % 3600) / 60);
    return `${d}d ${rh}h ${rm}m ${s}s`;
  }
  function fmtTime(iso) {
    if (!iso) return '';
    const d = new Date(iso);
    return isNaN(d) ? '' : d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
  }
  function fmtElapsed(iso) {
    if (!iso) return '';
    const d = new Date(iso);
    return isNaN(d) ? '' : fmtDuration((Date.now() - d.getTime()) / 1000);
  }
  function wifiBars(rssi) {
    if (!rssi || rssi < -85) return 0;
    if (rssi < -75) return 1;
    if (rssi < -67) return 2;
    if (rssi < -55) return 3;
    return 4;
  }
  function wifiLabel(bars) {
    return ['No signal', 'Weak', 'Fair', 'Good', 'Excellent'][bars] || 'No signal';
  }
  function luxLabel(lux) {
    if (lux >= 500) return 'Bright';
    if (lux >= 100) return 'Indoor';
    if (lux >= 20) return 'Dim';
    return 'Dark';
  }
  function splitRtmp(url) {
    const u = (url || '').trim();
    const i = u.lastIndexOf('/');
    if (i < 0 || i <= u.indexOf('://') + 2) return { server: u, key: '' };
    return { server: u.slice(0, i), key: u.slice(i + 1) };
  }

  // ── App State ──────────────────────────────────────────────────────────────
  const state = {
    tab: 'cameras',          // 'cameras' | 'youtube' | 'settings'
    settingsSub: 'cameras',  // 'cameras' | 'overlays' | 'alerts' | 'homeassistant' | 'diagnostics'
    hidden: false,
    connFailures: 0,
    lastOkAt: Date.now(),

    live: null,              // /api/state
    yt: null,                // /api/youtube/status
    ytCfg: null,             // /api/youtube/config
    rtmp: null,              // /api/rtmp/config
    camsCfg: null,           // /api/cameras/config
    settings: null,          // /api/settings

    pendingCamIndex: null,
    screenLoaded: false,
    lastScreenAt: 0,
    lastScreenUrl: null,
    screenFetching: false,

    authFlow: null,
    authPollTimer: null,
    restartingBroadcast: false,
    showStreamKey: false,

    maskModal: null,         // { cameraKey, title, enabled, inverted, zones: [], selectedIdx: -1 }
    sceneTool: 'banner',     // 'banner' | 'pip' | 'widgets' | 'hud'
    expandedWidget: 'bubble',
    bioSlideEditIdx: 0,
    sceneDraftCam: '',
    sceneDraft: null,        // { pip, banner, hud, widgets }
    mutationGen: 0,
    liveSaving: 0,
    liveSaveTimers: {},
    bnStyleMenuOpen: false,
    lastLiveDraftSig: '',
    toast: null,
    toastTimer: null,
  };

  // ── API & Connection Tracking (ha-rtsp-switcher pattern) ───────────────────
  function noteConn(ok) {
    if (!ok && state.hidden) return;
    const wasLost = state.connFailures >= 2;
    if (ok) {
      state.connFailures = 0;
      state.lastOkAt = Date.now();
    } else {
      state.connFailures++;
    }
    const isLost = state.connFailures >= 2;
    if (wasLost !== isLost) {
      updateConnBanner();
      if (!isLost) {
        refreshAll();
      }
    }
  }

  async function apiFetch(path, opts) {
    let r;
    try {
      r = await fetch(`${BASE}${path}`, opts);
    } catch (e) {
      noteConn(false);
      throw e;
    }
    noteConn(r.status !== 502 && r.status !== 504);
    return r;
  }

  async function apiJson(path, opts) {
    const r = await apiFetch(path, opts);
    const data = await r.json().catch(() => ({}));
    if (!r.ok) throw new Error(data.error || data.message || `HTTP ${r.status}`);
    return data;
  }

  function showToast(msg, ok = true) {
    state.toast = { msg, ok };
    clearTimeout(state.toastTimer);
    renderToast();
    state.toastTimer = setTimeout(() => {
      state.toast = null;
      renderToast();
    }, 3200);
  }

  // ── YouTube status view logic (exact ha-rtsp-switcher parity) ──────────────
  function ytView(yt) {
    if (!yt || !yt.configured) {
      return { configured: false, badge: { cls: 'idle', label: 'Not set up' }, stripCls: 's-idle', notes: [], showHealth: false };
    }
    const staleSec = 2.5 * (yt.poll_interval_sec || 60);
    const age = yt.checked_at ? Math.floor((Date.now() - new Date(yt.checked_at).getTime()) / 1000) : null;
    if ((age === null || age > staleSec) && !yt.starting) {
      return {
        configured: true, stale: true,
        badge: { cls: 'idle', label: 'Unknown' },
        stripCls: 's-warn',
        showHealth: false,
        notes: [{ id: 'stale', kind: 'info', text: age === null ? 'YouTube status not checked yet' : `Last checked ${fmtElapsed(yt.checked_at)} ago` }],
      };
    }
    const live = !!yt.live;
    const notSending = (live || yt.starting) && yt.rtmp_sending === false;
    const health = yt.stream_health;
    const hasError = notSending || (live && (health === 'bad' || health === 'noData'));
    const hasWarn = !hasError && (yt.starting || (live && health && health !== 'good' && health !== 'ok'));
    const notes = [];
    if (live && yt.started_at) notes.push({ id: 'started', kind: 'info', text: `Stream started ${fmtElapsed(yt.started_at)} ago` });
    if (yt.starting && !notSending) notes.push({ id: 'starting', kind: 'info', text: 'Waiting for YouTube to confirm' });
    if (notSending) notes.push({ id: 'not-sending', kind: 'err', text: 'Not sending video to YouTube' });
    return {
      configured: true,
      stale: false,
      badge: yt.starting ? { cls: 'idle', label: 'Starting…' } : live ? { cls: 'live', label: 'Live' } : { cls: 'idle', label: 'Idle' },
      stripCls: !live && !yt.starting ? 's-idle' : hasError ? 's-error' : hasWarn ? 's-warn' : 's-live',
      notes,
      showHealth: live && !notSending,
    };
  }

  function renderHealthWarn(yt) {
    const health = yt?.stream_health;
    if (!health || health === 'good' || health === 'ok') return '';
    const isErr = health === 'bad' || health === 'noData';
    const cls = isErr ? 'yt-health-err' : 'yt-health-warn';
    const label = health === 'noData' ? 'No stream data' : `Stream ${health}`;
    const issues = yt.stream_issues || [];
    const ec = issues.filter(i => i.severity === 'error').length;
    const wc = issues.filter(i => i.severity === 'warning').length;
    const detail = [ec && `${ec} error${ec > 1 ? 's' : ''}`, wc && `${wc} warning${wc > 1 ? 's' : ''}`].filter(Boolean).join(', ');
    return `<span class="${cls}">${ICONS.warn} ${esc(label)}${detail ? ' · ' + esc(detail) : ''}</span>`;
  }

  // ── Persistent Shell ───────────────────────────────────────────────────────
  const root = document.getElementById('root');
  root.innerHTML = `
    <div id="connBanner" class="conn-banner" style="display:none;"></div>
    <div id="connStale" class="conn-stale">
      <div class="tabbar" role="tablist">
        <button type="button" class="tab active" data-tab="cameras" title="Cameras">${ICONS.camera}<span>Cameras</span></button>
        <button type="button" class="tab" data-tab="youtube" title="YouTube">${ICONS.youtube}<span>YouTube</span></button>
        <button type="button" class="tab" data-tab="settings" title="Settings">${ICONS.settings}<span>Settings</span></button>
      </div>
      <div id="ytStrip" class="yt-strip s-idle"></div>
      <div id="content" class="content"></div>
    </div>
    <div id="modalRoot"></div>
    <div id="toastRoot"></div>
  `;

  const elConnBanner = document.getElementById('connBanner');
  const elConnStale = document.getElementById('connStale');
  const elYtStrip = document.getElementById('ytStrip');
  const elContent = document.getElementById('content');
  const elModalRoot = document.getElementById('modalRoot');
  const elToastRoot = document.getElementById('toastRoot');

  document.querySelectorAll('.tabbar .tab').forEach(btn => {
    btn.addEventListener('click', () => switchTab(btn.dataset.tab));
  });

  function switchTab(tab, sub) {
    state.tab = tab;
    if (sub) state.settingsSub = sub;
    document.querySelectorAll('.tabbar .tab').forEach(b => b.classList.toggle('active', b.dataset.tab === tab));
    renderYtStrip();
    renderMain();
    if (tab === 'youtube') {
      loadYouTubeConfig();
      loadRtmpConfig();
    } else if (tab === 'settings') {
      loadCamerasConfig();
      loadSettings();
      loadRtmpConfig();
    } else {
      loadState();
    }
  }

  function updateConnBanner() {
    const lost = state.connFailures >= 2;
    elConnBanner.style.display = lost ? 'block' : 'none';
    if (lost) {
      elConnBanner.textContent = `Lost connection to Terrapin — retrying… Showing last known state from ${fmtDuration((Date.now() - state.lastOkAt) / 1000)} ago.`;
    }
    elConnStale.classList.toggle('lost', lost);
  }

  function renderToast() {
    if (!state.toast) { elToastRoot.innerHTML = ''; return; }
    elToastRoot.innerHTML = `<div class="toast ${state.toast.ok ? 'toast-ok' : 'toast-err'}">${esc(state.toast.msg)}</div>`;
  }

  function renderYtStrip() {
    const yt = state.yt;
    if (!yt) {
      elYtStrip.className = 'yt-strip s-idle';
      elYtStrip.innerHTML = '';
      return;
    }
    const v = ytView(yt);
    elYtStrip.className = `yt-strip ${v.stripCls}`;
    if (!v.configured) {
      const rtmpBadge = state.live?.rtmpEnabled
        ? `<span class="yt-status-badge ${state.live.rtmpStatus === 'Live' ? 'live' : 'idle'}">RTMP: ${esc(state.live.rtmpStatus)}</span>`
        : '';
      elYtStrip.innerHTML = `
        ${rtmpBadge}
        <span class="yt-strip-note">YouTube not set up</span>
        ${!EMBED && state.tab !== 'youtube' ? '<button type="button" class="btn btn-ghost btn-small" id="btnStripSetup">Set up</button>' : ''}
      `;
      const btn = document.getElementById('btnStripSetup');
      if (btn) btn.onclick = () => switchTab('youtube');
      return;
    }
    elYtStrip.innerHTML = `
      <span class="yt-status-badge ${v.badge.cls}">${esc(v.badge.label)}</span>
      ${v.notes.map(n => `<span class="${n.kind === 'err' ? 'yt-health-err' : 'yt-strip-time'}">${esc(n.text)}</span>`).join('')}
      ${v.showHealth ? renderHealthWarn(yt) : ''}
    `;
  }

  // ── Main Content Router ────────────────────────────────────────────────────
  function renderMain() {
    if (state.tab === 'cameras') renderCamerasTab();
    else if (state.tab === 'youtube') renderYouTubeTab();
    else renderSettingsTab();
  }

  // ── Cameras Tab: Unified Camera Scene Composer ────────────────────────────
  function renderCamerasTab() {
    if (EMBED) {
      elContent.innerHTML = `
        <div class="page-wrap">
          <div class="snapshot-outer" id="previewStage">
            <img id="previewImg" alt="" style="display:${state.screenLoaded ? 'block' : 'none'};" ${state.lastScreenUrl ? `src="${state.lastScreenUrl}"` : ''}>
            <div id="previewWaiting" class="snapshot-loading waiting" style="display:${state.screenLoaded ? 'none' : 'flex'};">
              <div class="snapshot-spinner"></div>
              <span id="previewWaitingText">Waiting for video…</span>
            </div>
            <div id="previewNoSignal" class="snap-overlay" style="display:none;"></div>
            <div id="previewAge" class="snap-age" style="display:none;"></div>
          </div>
          <div class="camera-section">
            <div id="cameraList" class="camera-list"></div>
          </div>
        </div>
      `;
      updateCameraListDom();
      updatePreviewOverlayDom();
      return;
    }

    ensureSceneDraft(false);

    elContent.innerHTML = `
      <div class="studio-wrap">
        <div class="studio-topbar">
          <div id="cameraList" class="cam-pill-strip"></div>
          <div class="studio-topbar-right">
            <button type="button" class="btn btn-ghost btn-small" id="btnActiveMask" title="Edit privacy mask for active camera">${ICONS.mask} Mask</button>
            <button type="button" class="btn btn-ghost btn-small" id="btnManageCameras" title="Manage go2rtc camera sources">+ Sources</button>
          </div>
        </div>

        <div class="studio-grid">
          <div class="studio-stage-col">
            <div class="snapshot-outer studio-stage" id="previewStage">
              <img id="previewImg" alt="" style="display:${state.screenLoaded ? 'block' : 'none'};" ${state.lastScreenUrl ? `src="${state.lastScreenUrl}"` : ''}>
              <div id="previewWaiting" class="snapshot-loading waiting" style="display:${state.screenLoaded ? 'none' : 'flex'};">
                <div class="snapshot-spinner"></div>
                <span id="previewWaitingText">Waiting for video…</span>
              </div>
              <div id="previewNoSignal" class="snap-overlay" style="display:none;"></div>
              <div id="previewAge" class="snap-age" style="display:none;"></div>
            </div>

            <div class="studio-apply-bar" id="studioApplyBar">
              <div class="studio-apply-status" id="studioApplyStatus"></div>
            </div>
          </div>

          <div class="studio-inspector card" id="sceneInspector">
            <div class="insp-tabs" role="tablist">
              <button type="button" class="insp-tab${state.sceneTool === 'banner' ? ' active' : ''}" data-scene-tool="banner">
                <span class="insp-dot" id="dotToolBanner"></span>Banner
              </button>
              <button type="button" class="insp-tab${state.sceneTool === 'pip' ? ' active' : ''}" data-scene-tool="pip">
                <span class="insp-dot" id="dotToolPip"></span>PiP
              </button>
              <button type="button" class="insp-tab${state.sceneTool === 'activity' ? ' active' : ''}" data-scene-tool="activity">
                <span class="insp-dot" id="dotToolActivity"></span>Activity
              </button>
              <button type="button" class="insp-tab${state.sceneTool === 'widgets' ? ' active' : ''}" data-scene-tool="widgets">
                <span class="insp-dot" id="dotToolWidgets"></span>Widgets
              </button>
              <button type="button" class="insp-tab${state.sceneTool === 'hud' ? ' active' : ''}" data-scene-tool="hud">
                <span class="insp-dot" id="dotToolHud"></span>HUD
              </button>
            </div>
            <div class="insp-body" id="sceneInspectorBody"></div>
          </div>
        </div>
      </div>
    `;

    const manageBtn = document.getElementById('btnManageCameras');
    if (manageBtn) manageBtn.onclick = () => switchTab('settings', 'cameras');
    const maskBtn = document.getElementById('btnActiveMask');
    if (maskBtn) {
      maskBtn.onclick = () => {
        const cam = activeCameraInfo();
        if (cam) openMaskModal(cam.name, cam.title || cam.name, cam.index);
      };
    }

    document.querySelectorAll('[data-scene-tool]').forEach(btn => {
      btn.onclick = () => selectSceneTool(btn.dataset.sceneTool);
    });

    updateCameraListDom();
    renderSceneInspector();
    updateLiveStatusBar();
    updatePreviewOverlayDom();
  }

  const BN_DEFAULT_KICKERS = {
    breaking: 'BREAKING NEWS',
    occasion: 'SNACK TIME',
    alert: 'SPECIAL REPORT',
    glass: 'LIVE UPDATE',
    classic: 'BREAKING NEWS',
  };

  const BN_STYLES = [
    { id: 'occasion', name: 'Icon Card', desc: 'Nature & tortoise SVG medallion' },
    { id: 'breaking', name: 'Breaking News', desc: 'Crimson broadcast header glass' },
    { id: 'alert', name: 'Special Alert', desc: 'Warm amber warning glass' },
    { id: 'glass', name: 'Live Glass', desc: 'Frosted teal pill matching HUD' },
    { id: 'classic', name: 'Classic TV', desc: 'Retro red tab over light chyron' },
  ];

  function renderBannerCardHtml(style, icon, rawKicker, headline, subline) {
    const kicker = (rawKicker || '').trim() ||
      (style === 'occasion' ? (BN_ICON_KICKERS[icon] || 'SNACK TIME') : (BN_DEFAULT_KICKERS[style] || 'BREAKING NEWS'));
    const hl = (headline || '').trim() || 'Headline preview…';
    const sl = (subline || '').trim();
    if (style === 'glass') {
      return `<div class="bn-prev-card-glass"><div class="kpill">${esc(kicker)}</div><div class="tcol"><div class="hl">${esc(hl)}</div>${sl ? `<div class="sl">${esc(sl)}</div>` : ''}</div></div>`;
    }
    if (style === 'alert') {
      return `<div class="bn-prev-card-alert"><div class="kbar"><span>▲</span><span>${esc(kicker)}</span></div><div class="bwrap"><div class="hl">${esc(hl)}</div>${sl ? `<div class="sl">${esc(sl)}</div>` : ''}</div></div>`;
    }
    if (style === 'classic') {
      return `<div class="bn-prev-card-classic"><div class="ktab">${esc(kicker)}</div><div class="cbar"><div class="hl">${esc(hl)}</div>${sl ? `<div class="sl">${esc(sl)}</div>` : ''}</div></div>`;
    }
    if (style === 'occasion') {
      const ic = OCCASION_ICONS[icon] || OCCASION_ICONS.hibiscus;
      return `<div class="bn-prev-card-occasion"><div class="imed" style="background:${ic.bg};border-color:${ic.border};">${ic.svg}</div><div class="tcol">${(rawKicker || '').trim() ? `<div class="klbl" style="color:${ic.color};">${esc((rawKicker || '').trim())}</div>` : `<div class="klbl" style="color:${ic.color};">${esc(kicker)}</div>`}<div class="hl">${esc(hl)}</div>${sl ? `<div class="sl">${esc(sl)}</div>` : ''}</div></div>`;
    }
    return `<div class="bn-prev-card-breaking"><div class="kbar"><span class="kdot"></span><span>${esc(kicker)}</span></div><div class="bwrap"><div class="hl">${esc(hl)}</div>${sl ? `<div class="sl">${esc(sl)}</div>` : ''}</div></div>`;
  }

  function renderStyleMiniThumb(styleId, iconId, sampleKicker, sampleHeadline) {
    const k = (sampleKicker || '').trim() ||
      (styleId === 'occasion' ? (BN_ICON_KICKERS[iconId] || 'SNACK TIME') : (BN_DEFAULT_KICKERS[styleId] || 'BREAKING'));
    const h = (sampleHeadline || '').trim() || 'Pickle on Cam';
    const card = renderBannerCardHtml(styleId, iconId, k, h, '');
    return `<div class="style-mini-wrap"><div class="style-mini-canvas bn-compact bn-size-normal">${card}</div></div>`;
  }

  function scaleStyleThumbs(rootEl) {
    const scope = rootEl || document;
    scope.querySelectorAll('.style-mini-wrap').forEach(wrap => {
      const cv = wrap.querySelector('.style-mini-canvas');
      if (!cv) return;
      const w = wrap.clientWidth || 300;
      const sc = Math.min(0.78, Math.max(0.42, (w - 16) / 545));
      cv.style.transform = `translateY(-50%) scale(${sc})`;
      const cardH = cv.scrollHeight || 110;
      wrap.style.height = `${Math.max(66, Math.min(108, Math.round(cardH * sc + 16)))}px`;
    });
  }

  const BN_ICON_KICKERS = {
    hibiscus: 'HIBISCUS TREAT',
    clover: 'GRAZING TIME',
    lettuce: 'SALAD BAR',
    cactus: 'CACTUS TREAT',
    tortoise: 'TORTOISE WATCH',
    strawberry: 'SPECIAL TREAT',
    sun: 'BASKING TIME',
    bath: 'BATH TIME',
    moon: 'NAP TIME',
  };

  const OCCASION_ICONS = {
    hibiscus: {
      color: '#FB7185',
      bg: 'rgba(251,113,133,0.16)',
      border: 'rgba(251,113,133,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><g fill="#FB7185"><ellipse cx="0" cy="-14" rx="9" ry="13"/><ellipse cx="13" cy="-4" rx="9" ry="13" transform="rotate(72 13 -4)"/><ellipse cx="8" cy="12" rx="9" ry="13" transform="rotate(144 8 12)"/><ellipse cx="-8" cy="12" rx="9" ry="13" transform="rotate(216 -8 12)"/><ellipse cx="-13" cy="-4" rx="9" ry="13" transform="rotate(288 -13 -4)"/></g><circle cx="0" cy="0" r="6" fill="#BE123C"/><line x1="0" y1="0" x2="10" y2="-13" stroke="#FDE047" stroke-width="2.6" stroke-linecap="round"/><circle cx="11" cy="-14" r="3" fill="#FEF08A"/></svg>',
    },
    clover: {
      color: '#4ADE80',
      bg: 'rgba(74,222,128,0.16)',
      border: 'rgba(74,222,128,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><path d="M0 4 Q3 18 12 26" fill="none" stroke="#22C55E" stroke-width="3.6" stroke-linecap="round"/><g><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#4ADE80" transform="rotate(-135)"/><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#22C55E" transform="rotate(-45)"/><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#4ADE80" transform="rotate(45)"/><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#22C55E" transform="rotate(135)"/></g><circle cx="0" cy="0" r="3.2" fill="#BBF7D0"/></svg>',
    },
    lettuce: {
      color: '#86EFAC',
      bg: 'rgba(134,239,172,0.16)',
      border: 'rgba(134,239,172,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><path d="M-4 22 C-24 14 -27 -8 -14 -19 C-8 -25 2 -20 4 -10 C6 4 2 16 -4 22Z" fill="#22C55E"/><path d="M4 22 C24 14 27 -6 15 -18 C8 -25 -2 -18 -4 -8 C-6 4 -2 16 4 22Z" fill="#4ADE80"/><path d="M0 24 C-14 16 -14 -14 0 -24 C14 -14 14 16 0 24Z" fill="#86EFAC"/><path d="M0 22 L0 -14" stroke="#ECFDF5" stroke-width="2.6" stroke-linecap="round"/></svg>',
    },
    cactus: {
      color: '#34D399',
      bg: 'rgba(52,211,153,0.16)',
      border: 'rgba(52,211,153,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><rect x="-6.5" y="-22" width="13" height="46" rx="6.5" fill="#10B981"/><path d="M-6 2 L-16 2 Q-20 2 -20 -3 L-20 -11" fill="none" stroke="#34D399" stroke-width="7.5" stroke-linecap="round"/><path d="M6 -3 L16 -3 Q20 -3 20 -8 L20 -16" fill="none" stroke="#34D399" stroke-width="7.5" stroke-linecap="round"/><circle cx="0" cy="-23" r="4" fill="#FB7185"/></svg>',
    },
    tortoise: {
      color: '#FBBF24',
      bg: 'rgba(251,191,36,0.16)',
      border: 'rgba(251,191,36,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><ellipse cx="-12" cy="14" rx="5" ry="6" fill="#65A30D"/><ellipse cx="10" cy="14" rx="5" ry="6" fill="#65A30D"/><circle cx="21" cy="3" r="7" fill="#84CC16"/><circle cx="23.5" cy="1" r="1.6" fill="#0F172A"/><path d="M-20 10 C-20 -16 14 -16 14 10 Z" fill="#D97706"/><path d="M-14 10 C-14 -9 8 -9 8 10 Z" fill="#FBBF24"/><rect x="-22" y="8" width="38" height="5" rx="2.5" fill="#92400E"/></svg>',
    },
    strawberry: {
      color: '#F87171',
      bg: 'rgba(248,113,113,0.16)',
      border: 'rgba(248,113,113,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><path d="M0 24 C-18 14 -21 -8 -10 -14 C-4 -17 4 -17 10 -14 C21 -8 18 14 0 24Z" fill="#EF4444"/><path d="M-12 -14 L0 -10 L12 -14 L6 -21 L0 -16 L-6 -21 Z" fill="#22C55E"/><g fill="#FEF08A"><circle cx="-6" cy="-4" r="1.6"/><circle cx="6" cy="-4" r="1.6"/><circle cx="0" cy="3" r="1.6"/><circle cx="-7" cy="8" r="1.6"/><circle cx="7" cy="8" r="1.6"/><circle cx="0" cy="14" r="1.6"/></g></svg>',
    },
    sun: {
      color: '#FCD34D',
      bg: 'rgba(252,211,77,0.16)',
      border: 'rgba(252,211,77,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><g stroke="#FBBF24" stroke-width="3.4" stroke-linecap="round"><line x1="0" y1="-25" x2="0" y2="-19"/><line x1="0" y1="19" x2="0" y2="25"/><line x1="-25" y1="0" x2="-19" y2="0"/><line x1="19" y1="0" x2="25" y2="0"/><line x1="-18" y1="-18" x2="-13.5" y2="-13.5"/><line x1="13.5" y1="13.5" x2="18" y2="18"/><line x1="18" y1="-18" x2="13.5" y2="-13.5"/><line x1="-13.5" y1="13.5" x2="-18" y2="18"/></g><circle cx="0" cy="0" r="13" fill="#FCD34D"/></svg>',
    },
    bath: {
      color: '#38BDF8',
      bg: 'rgba(56,189,248,0.16)',
      border: 'rgba(56,189,248,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><path d="M0 -24 C14 -4 18 4 18 11 C18 20 10 25 0 25 C-10 25 -18 20 -18 11 C-18 4 -14 -4 0 -24Z" fill="#38BDF8"/><path d="M-7 10 C-7 15 -3 18 2 18" fill="none" stroke="#E0F2FE" stroke-width="3" stroke-linecap="round"/></svg>',
    },
    moon: {
      color: '#A5B4FC',
      bg: 'rgba(165,180,252,0.16)',
      border: 'rgba(165,180,252,0.44)',
      svg: '<svg viewBox="-32 -32 64 64"><path d="M8 -20 C-8 -20 -20 -8 -20 6 C-20 18 -8 24 6 22 C13 21 18 17 21 12 C12 14 2 8 1 -2 C0 -10 4 -16 8 -20Z" fill="#A5B4FC"/><circle cx="14" cy="-12" r="2.6" fill="#E0E7FF"/><circle cx="21" cy="-2" r="1.8" fill="#E0E7FF"/></svg>',
    },
  };

  function isDefaultKicker(val) {
    const up = (val || '').trim().toUpperCase();
    if (!up) return true;
    return Object.values(BN_DEFAULT_KICKERS).includes(up) || Object.values(BN_ICON_KICKERS).includes(up);
  }

  function activeCameraInfo() {
    const cams = state.live?.cameras || [];
    const idx = state.pendingCamIndex ?? state.live?.activeIndex;
    return cams.find(c => c.index === idx) || cams[0] || null;
  }

  function getSavedBnPos(camKey) {
    const bn = state.live?.breakingNews;
    const map = bn?.cameraPositions || {};
    if (camKey && map[camKey]) {
      const entry = map[camKey];
      return (typeof entry === 'object' && entry.mode) ? entry.mode : String(entry);
    }
    return bn?.defaultPosition || 'bottom-full';
  }

  function overlayZonesConflict(a, b) {
    if (!a || !b) return false;
    if (a === b) return true;
    const isTop = (z) => z === 'top-left' || z === 'top-center' || z === 'top-right';
    const isBot = (z) => z === 'bottom-left' || z === 'bottom-center' || z === 'bottom-right';
    if ((a === 'top-full' && isTop(b)) || (b === 'top-full' && isTop(a))) return true;
    if ((a === 'bottom-full' && isBot(b)) || (b === 'bottom-full' && isBot(a))) return true;
    return false;
  }

  function getOccupiedZones(camKey, exclude) {
    const occ = {};
    const markConflicts = (occupiedZone, tag, name) => {
      const allZones = ['top-full', 'top-left', 'top-center', 'top-right', 'mid-left', 'mid-right', 'bottom-left', 'bottom-center', 'bottom-right', 'bottom-full'];
      for (const z of allZones) {
        if (overlayZonesConflict(z, occupiedZone) && !occ[z]) {
          occ[z] = { tag, name };
        }
      }
    };
    const hudOn = state.live?.showEnvironmentalOverlay !== false;
    if (hudOn) {
      markConflicts('top-left', 'HUD', 'Habitat HUD');
    }
    if (exclude !== 'pip' && camKey) {
      const cam = (state.live?.cameras || []).find(c => c.name === camKey);
      if (cam && cam.pipEnabled && cam.pipCorner) {
        markConflicts(cam.pipCorner, 'PiP', 'PiP overlay');
      }
    }
    if (exclude !== 'news' && state.live?.breakingNews?.enabled) {
      const bnPos = getSavedBnPos(camKey || '');
      if (bnPos) {
        markConflicts(bnPos, 'NEWS', 'Breaking News banner');
      }
    }
    return occ;
  }

  function firstFreeCorner(occ, fallback) {
    const prefs = ['bottom-right', 'bottom-left', 'top-right', 'top-left', 'bottom-center', 'top-center', 'mid-right', 'mid-left'];
    for (const z of prefs) {
      if (!occ[z]) return z;
    }
    return fallback || 'bottom-right';
  }

  function prettyZoneName(z) {
    const map = {
      'top-left': 'Top-Left', 'top-center': 'Top-Center', 'top-right': 'Top-Right',
      'mid-left': 'Mid-Left', 'mid-right': 'Mid-Right',
      'bottom-left': 'Bottom-Left', 'bottom-center': 'Bottom-Center', 'bottom-right': 'Bottom-Right',
      'top-full': 'Top Full-Width', 'bottom-full': 'Bottom Full-Width',
    };
    return map[z] || z || 'Bottom-Right';
  }

  function defaultWidgetsDraft() {
    return {
      bubble: {
        enabled: false,
        mode: 'thought',
        text: "Wonder if there's hibiscus today...",
        presets: [
          "Wonder if there's hibiscus today...",
          'Just five more minutes of basking...',
          'Is that fresh lettuce I hear?',
          'Nap time is sacred.',
          'Plotting my next yard adventure...',
        ],
      },
      ticker: {
        enabled: false,
        badge: 'PICKLE LIVE',
        speed: 'normal',
        items: [
          'Sulcata Tortoise · Hatched 2019 · Lives in Texas',
          'Thermal cam tracks basking floor & shell temperature live',
          'Camera switches automatically when Pickle roams outside',
          'Say hi in chat! New viewers welcome',
        ],
      },
      bio: {
        enabled: false,
        corner: 'bottom-right',
        cadenceMinutes: 10,
        showSeconds: 20,
        slides: [
          { kicker: 'MEET THE TORTOISE', title: 'Pickle the Sulcata', body: 'African Spurred Tortoise (Centrochelys sulcata). Lives in a heated & cooled smart house with a backyard roam.' },
          { kicker: 'THERMAL CAMERA', title: 'Reading the Heat Map', body: 'Warm oranges & yellows show basking zones (~85–95°F). Cooler purples show shaded rest spots.' },
          { kicker: 'SULCATA FACT', title: '3rd Largest Tortoise', body: 'Sulcatas can live 70+ years and graze mostly on grasses, weeds, cactus pads, and hibiscus flowers.' },
        ],
      },
      activity: {
        enabled: false,
        corner: 'bottom-left',
        maxItems: 4,
        showHeader: true,
      },
      countdown: {
        enabled: false,
        position: 'top-center',
        icon: 'lettuce',
        label: 'Next Feeding',
        targetTime: '16:30',
      },
      watermark: {
        enabled: false,
        corner: 'top-right',
        title: 'PICKLE CAM',
        subtitle: 'LIVE TORTOISE HABITAT',
        showStatus: true,
      },
    };
  }

  function cloneWidgetsFromLive() {
    const def = defaultWidgetsDraft();
    const raw = state.live?.channelOverlays || {};
    const out = JSON.parse(JSON.stringify(def));
    for (const k of Object.keys(def)) {
      if (raw[k] && typeof raw[k] === 'object') {
        out[k] = Object.assign({}, out[k], JSON.parse(JSON.stringify(raw[k])));
      }
    }
    return out;
  }

  function buildSceneDraftFromLive(cam) {
    const bn = state.live?.breakingNews || {};
    const hud = state.live?.hud || {};
    const camKey = cam?.name || '';
    const pip = {
      enabled: !!(cam && cam.pipEnabled),
      sourceStream: cam?.pipSource || '',
      corner: cam?.pipCorner || 'top-right',
      sizePercent: Number(cam?.pipSizePercent || 24),
      label: cam?.pipLabel || '',
    };
    const banner = {
      enabled: !!bn.enabled,
      style: bn.style || 'breaking',
      icon: bn.icon || 'hibiscus',
      size: bn.size || 'normal',
      kicker: (bn.kicker !== undefined && bn.kicker !== null) ? bn.kicker : (BN_DEFAULT_KICKERS[bn.style || 'breaking'] || 'BREAKING NEWS'),
      headline: bn.headline || '',
      subline: bn.subline || '',
      position: getSavedBnPos(camKey),
      durationMinutes: Number(bn.durationMinutes || 0),
    };
    const hudDraft = {
      showEnvironmentalOverlay: hud.showEnvironmentalOverlay !== undefined ? !!hud.showEnvironmentalOverlay : (state.live?.showEnvironmentalOverlay !== false),
      showHudHeader: hud.showHudHeader !== undefined ? !!hud.showHudHeader : true,
      showTimeOverlay: hud.showTimeOverlay !== undefined ? !!hud.showTimeOverlay : true,
      showYardTitleWeather: hud.showYardTitleWeather !== undefined ? !!hud.showYardTitleWeather : false,
      showYardForecast: hud.showYardForecast !== undefined ? !!hud.showYardForecast : true,
      showTortoiseTag: hud.showTortoiseTag !== undefined ? !!hud.showTortoiseTag : true,
      showTortoiseBox: !!hud.showTortoiseBox,
      avoidTortoiseOverlays: hud.avoidTortoiseOverlays !== undefined ? !!hud.avoidTortoiseOverlays : !!state.live?.avoidTortoiseOverlays,
    };
    return { pip, banner, hud: hudDraft, widgets: cloneWidgetsFromLive() };
  }

  function ensureSceneDraft(force) {
    const cam = activeCameraInfo();
    const camKey = cam?.name || '';
    if (force || !state.sceneDraft || state.sceneDraftCam !== camKey) {
      state.sceneDraftCam = camKey;
      state.sceneDraft = buildSceneDraftFromLive(cam);
      state.lastLiveDraftSig = JSON.stringify(state.sceneDraft);
      state.bnStyleMenuOpen = false;
    }
    return state.sceneDraft;
  }

  function hasPendingLiveSave() {
    return state.liveSaving > 0 || Object.keys(state.liveSaveTimers || {}).length > 0;
  }

  function syncSceneFromLive(pollGen) {
    if (EMBED) return;
    if (typeof pollGen === 'number' && pollGen !== state.mutationGen) {
      return;
    }
    const cam = activeCameraInfo();
    const camKey = cam?.name || '';
    if (!state.sceneDraft || state.sceneDraftCam !== camKey) {
      ensureSceneDraft(true);
      renderSceneInspector();
      updateLiveStatusBar();
      return;
    }
    if (hasPendingLiveSave()) {
      updateInspectorDots();
      updateLiveStatusBar();
      return;
    }
    const nextDraft = buildSceneDraftFromLive(cam);
    const sig = JSON.stringify(nextDraft);
    const changed = sig !== state.lastLiveDraftSig;
    if (!changed) {
      updateInspectorDots();
      updateLiveStatusBar();
      return;
    }
    const ae = document.activeElement;
    const isTextControl = ae && ae.closest && ae.closest('#sceneInspector') && (
      ae.tagName === 'TEXTAREA' ||
      ae.tagName === 'SELECT' ||
      (ae.tagName === 'INPUT' && ae.type !== 'checkbox' && ae.type !== 'radio' && ae.type !== 'button')
    );
    if (isTextControl || state.bnStyleMenuOpen) {
      updateInspectorDots();
      updateLiveStatusBar();
      return;
    }
    state.sceneDraft = nextDraft;
    state.lastLiveDraftSig = sig;
    renderSceneInspector();
    updateLiveStatusBar();
  }

  function getDraftOccupiedZones(exclude) {
    const d = state.sceneDraft;
    const occ = {};
    if (!d) return occ;
    const allZones = ['top-full', 'top-left', 'top-center', 'top-right', 'mid-left', 'mid-right', 'bottom-left', 'bottom-center', 'bottom-right', 'bottom-full'];
    const mark = (zOcc, tag, name) => {
      if (!zOcc) return;
      for (const z of allZones) {
        if (overlayZonesConflict(z, zOcc) && !occ[z]) occ[z] = { tag, name };
      }
    };
    if (exclude !== 'hud' && d.hud.showEnvironmentalOverlay) {
      mark('top-left', 'HUD', 'Habitat HUD');
    }
    if (exclude !== 'pip' && d.pip.enabled && d.pip.sourceStream) {
      mark(d.pip.corner, 'PiP', 'PiP overlay');
    }
    if (exclude !== 'banner' && d.banner.enabled) {
      mark(d.banner.position, 'Banner', 'Banner');
    }
    const w = d.widgets || {};
    if (exclude !== 'bio' && w.bio?.enabled) {
      mark(w.bio.corner, 'Bio', 'Fact Card');
    }
    if (exclude !== 'activity' && w.activity?.enabled) {
      mark(w.activity.corner, 'Log', 'Activity Log');
    }
    if (exclude !== 'countdown' && w.countdown?.enabled) {
      mark(w.countdown.position, 'Timer', 'Countdown');
    }
    if (exclude !== 'watermark' && w.watermark?.enabled) {
      mark(w.watermark.corner, 'Logo', 'Watermark');
    }
    return occ;
  }

  function firstFreeFrom(occ, allowed) {
    for (const z of allowed) {
      if (!occ[z]) return z;
    }
    return null;
  }

  function selectSceneTool(tool) {
    state.sceneTool = tool;
    document.querySelectorAll('[data-scene-tool]').forEach(b => {
      b.classList.toggle('active', b.dataset.sceneTool === tool);
    });
    renderSceneInspector();
  }

  function updateInspectorDots() {
    const d = state.sceneDraft;
    if (!d) return;
    const dotB = document.getElementById('dotToolBanner');
    const dotP = document.getElementById('dotToolPip');
    const dotA = document.getElementById('dotToolActivity');
    const dotW = document.getElementById('dotToolWidgets');
    const dotH = document.getElementById('dotToolHud');
    const w = d.widgets || {};
    const anyWidgetOn = !!(w.bubble?.enabled || w.ticker?.enabled || w.bio?.enabled || w.countdown?.enabled || w.watermark?.enabled);
    if (dotB) dotB.classList.toggle('on', !!d.banner.enabled);
    if (dotP) dotP.classList.toggle('on', !!(d.pip.enabled && d.pip.sourceStream));
    if (dotA) dotA.classList.toggle('on', !!w.activity?.enabled);
    if (dotW) dotW.classList.toggle('on', anyWidgetOn);
    if (dotH) dotH.classList.toggle('on', !!d.hud.showEnvironmentalOverlay);
  }

  function updateLiveStatusBar(overrideMsg) {
    const statusEl = document.getElementById('studioApplyStatus');
    if (!statusEl) return;
    const cam = activeCameraInfo();
    const camLabel = cam ? (cam.title || cam.name) : 'Active Camera';
    if (overrideMsg) {
      statusEl.innerHTML = `<span class="apply-dot edit"></span><span>${esc(overrideMsg)}</span>`;
    } else if (state.liveSaving > 0) {
      statusEl.innerHTML = `<span class="apply-dot dirty"></span><span>Updating <strong>${esc(camLabel)}</strong> live…</span>`;
    } else {
      statusEl.innerHTML = `<span class="apply-dot live"></span><span>Live output · <strong>${esc(camLabel)}</strong> · Changes apply immediately</span>`;
    }
  }

  function scheduleFreshScreenGrabs() {
    setTimeout(() => fetchScreenFrame(), 180);
    setTimeout(() => fetchScreenFrame(), 580);
  }

  function scheduleDebouncedSave(key, fn, delayMs = 450) {
    state.mutationGen++;
    if (state.liveSaveTimers[key]) {
      clearTimeout(state.liveSaveTimers[key]);
    }
    state.liveSaveTimers[key] = setTimeout(() => {
      delete state.liveSaveTimers[key];
      fn();
    }, delayMs);
  }

  function cancelDebouncedSave(key) {
    if (state.liveSaveTimers[key]) {
      clearTimeout(state.liveSaveTimers[key]);
      delete state.liveSaveTimers[key];
    }
  }

  async function runLiveSave(fn) {
    state.mutationGen++;
    state.liveSaving++;
    updateInspectorDots();
    updateLiveStatusBar();
    try {
      await fn();
      if (state.sceneDraft) {
        state.lastLiveDraftSig = JSON.stringify(state.sceneDraft);
      }
      scheduleFreshScreenGrabs();
    } catch (e) {
      showToast(e.message || 'Update failed', false);
      state.mutationGen++;
      await loadState();
      ensureSceneDraft(true);
      renderSceneInspector();
    } finally {
      state.liveSaving = Math.max(0, state.liveSaving - 1);
      updateInspectorDots();
      updateLiveStatusBar();
    }
  }

  function commitHudLive() {
    const d = state.sceneDraft;
    if (!d) return;
    const payload = Object.assign({}, d.hud);
    runLiveSave(async () => {
      const res = await apiJson('/api/settings', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ overlays: payload }),
      });
      if (state.live && res && res.overlays) {
        state.live.showEnvironmentalOverlay = !!res.overlays.showEnvironmentalOverlay;
        state.live.avoidTortoiseOverlays = !!res.overlays.avoidTortoiseOverlays;
        state.live.hud = Object.assign({}, state.live.hud || {}, res.overlays);
      }
    });
  }

  function commitPipLive() {
    const d = state.sceneDraft;
    if (!d) return;
    const cam = activeCameraInfo();
    const camKey = cam?.name || state.sceneDraftCam;
    if (!camKey) return;
    cancelDebouncedSave('pip');
    const payload = {
      cameraKey: camKey,
      enabled: !!d.pip.enabled,
      sourceStream: d.pip.sourceStream || '',
      corner: d.pip.corner || 'top-right',
      sizePercent: d.pip.sizePercent || 24,
      label: d.pip.label || '',
    };
    runLiveSave(async () => {
      const res = await apiJson('/api/pip', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload),
      });
      const liveCam = (state.live?.cameras || []).find(c => c.name === camKey);
      if (liveCam && res) {
        liveCam.pipEnabled = !!(res.enabled && res.sourceStream);
        liveCam.pipSource = res.sourceStream || '';
        liveCam.pipCorner = res.corner || 'top-right';
        liveCam.pipSizePercent = Number(res.sizePercent || 24);
        liveCam.pipLabel = res.label || '';
        liveCam.pipSummary = res.summary || '';
      }
    });
  }

  function commitBannerLive(silentEmpty) {
    const d = state.sceneDraft;
    if (!d) return;
    const b = d.banner;
    const cam = activeCameraInfo();
    const camKey = cam?.name || state.sceneDraftCam;
    cancelDebouncedSave('banner');
    if (b.enabled && !(b.headline || '').trim()) {
      if (!silentEmpty) {
        showToast('Enter a headline to show the banner', false);
        const inH = document.getElementById('inSceneBnHeadline');
        if (inH) inH.focus();
      }
      return;
    }
    const payload = b.enabled ? {
      enabled: true,
      style: b.style,
      icon: b.icon,
      size: b.size,
      kicker: (b.kicker || '').trim(),
      headline: (b.headline || '').trim(),
      subline: (b.subline || '').trim(),
      durationMinutes: b.durationMinutes || 0,
      ...(camKey ? { cameraKey: camKey, position: b.position } : { defaultPosition: b.position }),
    } : { enabled: false };
    runLiveSave(async () => {
      const bn = await apiJson('/api/breaking-news', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload),
      });
      if (state.live) state.live.breakingNews = bn;
    });
  }

  function commitWidgetLive(sectionKey) {
    const d = state.sceneDraft;
    if (!d || !d.widgets || !d.widgets[sectionKey]) return;
    cancelDebouncedSave(`widget:${sectionKey}`);
    const patch = {};
    patch[sectionKey] = JSON.parse(JSON.stringify(d.widgets[sectionKey]));
    runLiveSave(async () => {
      const res = await apiJson('/api/channel-overlays', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(patch),
      });
      if (state.live) state.live.channelOverlays = res;
    });
  }

  function renderZonePickerGrid(currentZone, occ, attrName, includeFullBars) {
    const cells = [
      { id: 'top-left', lbl: 'TL' },
      { id: 'top-center', lbl: 'TC' },
      { id: 'top-right', lbl: 'TR' },
      { id: 'mid-left', lbl: 'ML' },
      { id: '', lbl: '·' },
      { id: 'mid-right', lbl: 'MR' },
      { id: 'bottom-left', lbl: 'BL' },
      { id: 'bottom-center', lbl: 'BC' },
      { id: 'bottom-right', lbl: 'BR' },
    ];
    const renderBtn = (id, lbl, extraCls = '') => {
      const isAct = currentZone === id;
      const blocked = !isAct && occ && occ[id];
      if (blocked) {
        return `<button type="button" class="zone-btn occupied ${extraCls}" disabled title="Occupied by ${esc(blocked.name)}">${lbl}<span class="zone-occ-tag">${esc(blocked.tag)}</span></button>`;
      }
      return `<button type="button" class="zone-btn${isAct ? ' active' : ''} ${extraCls}" ${attrName}="${id}" title="${esc(prettyZoneName(id))}">${lbl}</button>`;
    };
    return `
      ${includeFullBars ? `<div style="margin-bottom:5px;">${renderBtn('top-full', 'Top Full-Width Bar', 'zone-bar')}</div>` : ''}
      <div class="zone-grid">
        ${cells.map(c => c.id ? renderBtn(c.id, c.lbl) : '<div class="zone-center">·</div>').join('')}
      </div>
      ${includeFullBars ? `<div style="margin-top:5px;">${renderBtn('bottom-full', 'Bottom Full-Width Bar', 'zone-bar')}</div>` : ''}
    `;
  }

  function renderSceneInspector() {
    const body = document.getElementById('sceneInspectorBody');
    if (!body) return;
    const d = ensureSceneDraft(false);
    const cam = activeCameraInfo();
    const camTitle = cam ? (cam.title || cam.name) : 'Active Camera';
    updateInspectorDots();

    if (state.sceneTool === 'banner') {
      const b = d.banner;
      const bnLive = state.live?.breakingNews || {};
      const hist = bnLive.history || [];
      const occ = getDraftOccupiedZones('banner');
      const isFullBar = b.position === 'top-full' || b.position === 'bottom-full';
      const curStyleMeta = BN_STYLES.find(s => s.id === b.style) || BN_STYLES[0];
      const iconList = [
        { id: 'hibiscus', title: 'Hibiscus' },
        { id: 'clover', title: 'Clover' },
        { id: 'lettuce', title: 'Lettuce' },
        { id: 'cactus', title: 'Cactus' },
        { id: 'tortoise', title: 'Tortoise' },
        { id: 'strawberry', title: 'Strawberry' },
        { id: 'sun', title: 'Basking Sun' },
        { id: 'bath', title: 'Bath / Soak' },
        { id: 'moon', title: 'Nap / Moon' },
      ];

      body.innerHTML = `
        <div class="insp-row-between">
          <label class="toggle-row" style="margin:0;flex:1;">
            <span style="font-size:14px;font-weight:600;">Show Banner</span>
            <span class="toggle"><input type="checkbox" id="chkSceneBnOn" ${b.enabled ? 'checked' : ''}><span class="toggle-slider"></span></span>
          </label>
          <select id="selSceneBnDur" class="insp-mini-select" aria-label="Auto-hide duration" title="Auto-hide timer">
            <option value="0" ${b.durationMinutes === 0 ? 'selected' : ''}>Stay on</option>
            <option value="15" ${b.durationMinutes === 15 ? 'selected' : ''}>15 min</option>
            <option value="30" ${b.durationMinutes === 30 ? 'selected' : ''}>30 min</option>
            <option value="60" ${b.durationMinutes === 60 ? 'selected' : ''}>1 hour</option>
            <option value="120" ${b.durationMinutes === 120 ? 'selected' : ''}>2 hours</option>
          </select>
        </div>

        <div class="insp-section">
          <div class="insp-label">Style</div>
          <div class="style-dd" id="bnStyleDd">
            <button type="button" class="style-dd-trigger" id="btnBnStyleDd" aria-haspopup="listbox" aria-expanded="false">
              <div class="style-dd-head">
                <div class="style-dd-meta">
                  <span class="style-dd-name">${esc(curStyleMeta.name)}</span>
                  <span class="style-dd-desc">${esc(curStyleMeta.desc)}</span>
                </div>
                <span class="style-dd-chev">▾</span>
              </div>
              ${renderStyleMiniThumb(b.style, b.icon, b.kicker, b.headline)}
            </button>
            <div class="style-dd-menu" id="bnStyleMenu" role="listbox" style="display:none;"></div>
          </div>
        </div>

        ${b.style === 'occasion' ? `
          <div class="insp-section">
            <div class="insp-label">Icon</div>
            <div class="icon-picker-strip">
              ${iconList.map(ic => {
                const def = OCCASION_ICONS[ic.id];
                return `<button type="button" class="icon-pick-btn${b.icon === ic.id ? ' active' : ''}" data-bn-icon="${ic.id}" title="${ic.title}" style="${b.icon === ic.id ? `border-color:${def.color};background:${def.bg};` : ''}">${def.svg}</button>`;
              }).join('')}
            </div>
          </div>
        ` : ''}

        <div class="insp-section">
          <div class="insp-label-row">
            <span class="insp-label">Message</span>
            ${hist.length ? `
              <div class="insp-hist-wrap">
                <select id="selSceneBnHist" class="insp-mini-select" aria-label="Previous headlines">
                  <option value="">↺ History (${hist.length})</option>
                  ${hist.map(h => {
                    const hl = typeof h === 'string' ? h : (h.headline || '');
                    const kk = (typeof h === 'object' && h.kicker) ? h.kicker : '';
                    const lbl = kk && kk.toUpperCase() !== 'BREAKING NEWS' ? `[${kk}] ${hl}` : hl;
                    return `<option value="${esc(hl)}">${esc(lbl)}</option>`;
                  }).join('')}
                </select>
                <button type="button" class="btn btn-ghost btn-small" id="btnSceneBnDelHist" title="Remove selected headline" disabled>×</button>
              </div>
            ` : ''}
          </div>
          <div class="msg-stack">
            <input id="inSceneBnKicker" class="msg-in-kicker" type="text" value="${esc(b.kicker)}" placeholder="TAG / KICKER" autocomplete="off">
            <input id="inSceneBnHeadline" class="msg-in-headline" type="text" value="${esc(b.headline)}" placeholder="Main headline…" autocomplete="off">
            <input id="inSceneBnSubline" class="msg-in-subline" type="text" value="${esc(b.subline)}" placeholder="Optional subline…" autocomplete="off">
          </div>
        </div>

        <div class="insp-section">
          <div class="insp-label-row">
            <span class="insp-label">Card Size</span>
            <span class="insp-pos-tag">${esc(prettyZoneName(b.position))}</span>
          </div>
          <div class="chip-strip">
            <button type="button" class="chip-btn${!isFullBar && b.size === 'small' ? ' active' : ''}" data-bn-size="small" title="420px card">Small</button>
            <button type="button" class="chip-btn${!isFullBar && b.size === 'normal' ? ' active' : ''}" data-bn-size="normal" title="545px (matches HUD)">Medium</button>
            <button type="button" class="chip-btn${!isFullBar && b.size === 'large' ? ' active' : ''}" data-bn-size="large" title="760px wide card">Large</button>
          </div>
        </div>

        <div class="insp-section">
          <div class="insp-label">Position on ${esc(camTitle)}</div>
          ${renderZonePickerGrid(b.position, occ, 'data-bn-pos', true)}
        </div>
      `;

      document.getElementById('chkSceneBnOn').onchange = (e) => {
        b.enabled = e.target.checked;
        if (b.enabled) {
          const curOcc = getDraftOccupiedZones('banner');
          if (curOcc[b.position]) b.position = firstFreeCorner(curOcc, 'bottom-right');
          if (!(b.headline || '').trim()) {
            b.enabled = false;
            e.target.checked = false;
            showToast('Enter a headline first, then turn Show Banner on', false);
            const inH = document.getElementById('inSceneBnHeadline');
            if (inH) inH.focus();
            updateInspectorDots();
            return;
          }
        }
        commitBannerLive(false);
        renderSceneInspector();
      };
      document.getElementById('selSceneBnDur').onchange = (e) => {
        b.durationMinutes = parseInt(e.target.value, 10) || 0;
        if (b.enabled) commitBannerLive(true);
      };
      const ddBtn = document.getElementById('btnBnStyleDd');
      const ddMenu = document.getElementById('bnStyleMenu');
      const closeStyleDd = () => {
        state.bnStyleMenuOpen = false;
        if (ddMenu) ddMenu.style.display = 'none';
        if (ddBtn) ddBtn.setAttribute('aria-expanded', 'false');
      };
      if (state._styleDdDocClick) {
        document.removeEventListener('click', state._styleDdDocClick);
        state._styleDdDocClick = null;
      }
      const wireStyleOpts = () => {
        if (!ddMenu) return;
        ddMenu.querySelectorAll('[data-bn-style]').forEach(btn => {
          btn.onclick = (e) => {
            e.stopPropagation();
            closeStyleDd();
            b.style = btn.dataset.bnStyle;
            if (isDefaultKicker(b.kicker)) {
              b.kicker = (b.style === 'occasion')
                ? (BN_ICON_KICKERS[b.icon] || 'SNACK TIME')
                : (BN_DEFAULT_KICKERS[b.style] || 'BREAKING NEWS');
            }
            if ((b.headline || '').trim()) {
              b.enabled = true;
              const curOcc = getDraftOccupiedZones('banner');
              if (curOcc[b.position]) b.position = firstFreeCorner(curOcc, 'bottom-right');
              commitBannerLive(true);
            }
            renderSceneInspector();
          };
        });
      };
      if (ddBtn && ddMenu) {
        ddBtn.onclick = (e) => {
          e.stopPropagation();
          const open = !state.bnStyleMenuOpen;
          state.bnStyleMenuOpen = open;
          if (open) {
            ddMenu.innerHTML = BN_STYLES.map(s => `
              <button type="button" class="style-dd-opt${b.style === s.id ? ' active' : ''}" data-bn-style="${s.id}" role="option">
                <div class="style-dd-head">
                  <div class="style-dd-meta">
                    <span class="style-dd-name">${esc(s.name)}</span>
                    <span class="style-dd-desc">${esc(s.desc)}</span>
                  </div>
                  ${b.style === s.id ? '<span class="style-dd-check">Selected</span>' : ''}
                </div>
                ${renderStyleMiniThumb(s.id, b.icon, isDefaultKicker(b.kicker) ? '' : b.kicker, b.headline)}
              </button>
            `).join('');
            wireStyleOpts();
            ddMenu.style.display = 'flex';
            ddBtn.setAttribute('aria-expanded', 'true');
            requestAnimationFrame(() => scaleStyleThumbs(ddMenu));
          } else {
            closeStyleDd();
          }
        };
        state._styleDdDocClick = (e) => {
          const wrap = document.getElementById('bnStyleDd');
          if (!wrap) {
            document.removeEventListener('click', state._styleDdDocClick);
            state._styleDdDocClick = null;
            state.bnStyleMenuOpen = false;
            return;
          }
          if (!wrap.contains(e.target)) closeStyleDd();
        };
        document.addEventListener('click', state._styleDdDocClick);
      }
      requestAnimationFrame(() => scaleStyleThumbs(body));
      body.querySelectorAll('[data-bn-icon]').forEach(btn => {
        btn.onclick = () => {
          b.icon = btn.dataset.bnIcon;
          if (isDefaultKicker(b.kicker)) {
            b.kicker = BN_ICON_KICKERS[b.icon] || 'SNACK TIME';
          }
          if (b.enabled && (b.headline || '').trim()) commitBannerLive(true);
          renderSceneInspector();
        };
      });
      body.querySelectorAll('[data-bn-size]').forEach(btn => {
        btn.onclick = () => {
          b.size = btn.dataset.bnSize;
          if (b.position === 'top-full' || b.position === 'bottom-full') {
            b.position = firstFreeCorner(getDraftOccupiedZones('banner'), 'bottom-right');
          }
          if (b.enabled && (b.headline || '').trim()) commitBannerLive(true);
          renderSceneInspector();
        };
      });
      body.querySelectorAll('[data-bn-pos]').forEach(btn => {
        btn.onclick = () => {
          if (btn.disabled) return;
          b.position = btn.dataset.bnPos;
          if (b.enabled && (b.headline || '').trim()) commitBannerLive(true);
          renderSceneInspector();
        };
      });
      const inH = document.getElementById('inSceneBnHeadline');
      const inK = document.getElementById('inSceneBnKicker');
      const inS = document.getElementById('inSceneBnSubline');
      if (inH) {
        inH.oninput = () => {
          b.headline = inH.value;
          if (b.enabled && b.headline.trim().length > 0) {
            scheduleDebouncedSave('banner', () => commitBannerLive(true), 500);
          }
        };
        inH.onkeydown = (e) => {
          if (e.key === 'Enter') {
            e.preventDefault();
            if (b.headline.trim()) {
              b.enabled = true;
              const curOcc = getDraftOccupiedZones('banner');
              if (curOcc[b.position]) b.position = firstFreeCorner(curOcc, 'bottom-right');
              const chk = document.getElementById('chkSceneBnOn');
              if (chk) chk.checked = true;
              commitBannerLive(false);
            }
          }
        };
      }
      if (inK) {
        inK.oninput = () => {
          b.kicker = inK.value;
          if (b.enabled && (b.headline || '').trim()) scheduleDebouncedSave('banner', () => commitBannerLive(true), 500);
        };
      }
      if (inS) {
        inS.oninput = () => {
          b.subline = inS.value;
          if (b.enabled && (b.headline || '').trim()) scheduleDebouncedSave('banner', () => commitBannerLive(true), 500);
        };
      }

      const selHist = document.getElementById('selSceneBnHist');
      const btnDelHist = document.getElementById('btnSceneBnDelHist');
      if (selHist) {
        selHist.onchange = () => {
          const val = selHist.value;
          if (btnDelHist) btnDelHist.disabled = !val;
          if (!val) return;
          const match = hist.find(h => (typeof h === 'string' ? h : h.headline) === val);
          b.headline = val;
          b.enabled = true;
          if (match && typeof match === 'object') {
            if (match.style) b.style = match.style;
            if (match.icon) b.icon = match.icon;
            if (match.kicker !== undefined) b.kicker = match.kicker;
            b.subline = match.subline || '';
          }
          const curOcc = getDraftOccupiedZones('banner');
          if (curOcc[b.position]) b.position = firstFreeCorner(curOcc, 'bottom-right');
          commitBannerLive(false);
          renderSceneInspector();
        };
      }
      if (btnDelHist) {
        btnDelHist.onclick = async () => {
          const val = selHist ? selHist.value : '';
          if (!val) return;
          try {
            const bn = await apiJson('/api/breaking-news', {
              method: 'POST',
              headers: { 'Content-Type': 'application/json' },
              body: JSON.stringify({ deleteHistory: val }),
            });
            if (state.live) state.live.breakingNews = bn;
            renderSceneInspector();
            showToast('Removed from history', true);
          } catch (e) {
            showToast(e.message || 'Failed to remove headline', false);
          }
        };
      }
      return;
    }

    if (state.sceneTool === 'pip') {
      const p = d.pip;
      const streams = state.live?.allStreams || [];
      const isDirectUrl = /^rtsps?:\/\//i.test(p.sourceStream || '');
      const occ = getDraftOccupiedZones('pip');
      const presets = [
        { v: 22, label: 'S · 420px' },
        { v: 28, label: 'M · 545px' },
        { v: 40, label: 'L · 760px' },
        { v: 48, label: 'XL · 48%' },
      ];
      body.innerHTML = `
        <div class="insp-row-between">
          <label class="toggle-row" style="margin:0;flex:1;">
            <span style="font-size:14px;font-weight:600;">PiP on ${esc(camTitle)}</span>
            <span class="toggle"><input type="checkbox" id="chkScenePipOn" ${p.enabled ? 'checked' : ''}><span class="toggle-slider"></span></span>
          </label>
          <span class="insp-pos-tag">${esc(prettyZoneName(p.corner))}</span>
        </div>

        <div class="insp-section">
          <div class="insp-label">Second Camera Source</div>
          <select id="selScenePipSrc">
            <option value="">— Custom RTSP URL below —</option>
            ${streams.map(s => {
              const lbl = `${s.title || s.name}${s.detail ? ' · ' + s.detail : ''}`;
              return `<option value="${esc(s.name)}" ${!isDirectUrl && p.sourceStream === s.name ? 'selected' : ''}>${esc(lbl)}</option>`;
            }).join('')}
          </select>
          <input id="inScenePipUrl" type="text" value="${isDirectUrl ? esc(p.sourceStream) : ''}" placeholder="rtsp://192.168.1.12:8554/thermal_camera" autocomplete="off" spellcheck="false">
        </div>

        <div class="insp-section">
          <div class="insp-label">Position</div>
          ${renderZonePickerGrid(p.corner, occ, 'data-pip-corner', false)}
        </div>

        <div class="insp-section">
          <div class="insp-label-row">
            <span class="insp-label">PiP Width</span>
            <span class="insp-pos-tag" id="valScenePipSize">${p.sizePercent}%</span>
          </div>
          <div class="chip-strip">
            ${presets.map(pr => `<button type="button" class="chip-btn${p.sizePercent === pr.v ? ' active' : ''}" data-pip-sz="${pr.v}">${pr.label}</button>`).join('')}
          </div>
          <input type="range" id="rngScenePipSize" min="12" max="60" value="${p.sizePercent}" style="width:100%;margin-top:4px;">
        </div>

        <div class="insp-section">
          <div class="insp-label">Header Label (optional)</div>
          <input id="inScenePipLbl" type="text" value="${esc(p.label)}" placeholder="Blank for borderless PiP" autocomplete="off">
        </div>
      `;

      document.getElementById('chkScenePipOn').onchange = (e) => {
        p.enabled = e.target.checked;
        if (p.enabled) {
          if (!p.sourceStream) {
            const thermal = streams.find(s => /thermal/i.test(s.name || ''));
            const other = streams.find(s => s.name !== (cam?.streamName || cam?.name));
            const pick = thermal || other || streams[0];
            if (pick && pick.name) {
              p.sourceStream = pick.name;
            } else {
              p.enabled = false;
              e.target.checked = false;
              showToast('Pick a second camera source or enter an RTSP URL first', false);
              return;
            }
          }
          const curOcc = getDraftOccupiedZones('pip');
          if (curOcc[p.corner]) p.corner = firstFreeCorner(curOcc, 'bottom-left');
        }
        commitPipLive();
        renderSceneInspector();
      };
      const selSrc = document.getElementById('selScenePipSrc');
      const inUrl = document.getElementById('inScenePipUrl');
      selSrc.onchange = () => {
        if (selSrc.value) {
          inUrl.value = '';
          p.sourceStream = selSrc.value;
          p.enabled = true;
          const curOcc = getDraftOccupiedZones('pip');
          if (curOcc[p.corner]) p.corner = firstFreeCorner(curOcc, 'bottom-left');
          commitPipLive();
          renderSceneInspector();
        }
      };
      inUrl.oninput = () => {
        const v = inUrl.value.trim();
        if (v) {
          selSrc.value = '';
          p.sourceStream = v;
        } else {
          p.sourceStream = selSrc.value;
        }
        if (p.enabled) scheduleDebouncedSave('pip', commitPipLive, 600);
      };
      body.querySelectorAll('[data-pip-corner]').forEach(btn => {
        btn.onclick = () => {
          if (btn.disabled) return;
          p.corner = btn.dataset.pipCorner;
          commitPipLive();
          renderSceneInspector();
        };
      });
      const rng = document.getElementById('rngScenePipSize');
      const valEl = document.getElementById('valScenePipSize');
      rng.oninput = () => {
        p.sizePercent = parseInt(rng.value, 10) || 24;
        if (valEl) valEl.textContent = `${p.sizePercent}%`;
        body.querySelectorAll('[data-pip-sz]').forEach(b => b.classList.toggle('active', parseInt(b.dataset.pipSz, 10) === p.sizePercent));
        scheduleDebouncedSave('pip', commitPipLive, 300);
      };
      body.querySelectorAll('[data-pip-sz]').forEach(btn => {
        btn.onclick = () => {
          p.sizePercent = parseInt(btn.dataset.pipSz, 10) || 24;
          rng.value = String(p.sizePercent);
          if (valEl) valEl.textContent = `${p.sizePercent}%`;
          body.querySelectorAll('[data-pip-sz]').forEach(b => b.classList.toggle('active', b === btn));
          commitPipLive();
        };
      });
      document.getElementById('inScenePipLbl').oninput = (e) => {
        p.label = e.target.value;
        scheduleDebouncedSave('pip', commitPipLive, 450);
      };
      return;
    }

    if (state.sceneTool === 'activity') {
      renderActivityInspector(body, d);
      return;
    }

    if (state.sceneTool === 'widgets') {
      renderWidgetsInspector(body, d);
      return;
    }

    // HUD & Rules tab
    const h = d.hud;
    const rows = [
      { key: 'showEnvironmentalOverlay', title: 'Habitat HUD', sub: 'Top-Left climate & thermostat card' },
      { key: 'showHudHeader', title: 'HUD Title Row', sub: 'Location label, mode & clock at top of HUD' },
      { key: 'showTimeOverlay', title: 'Clock', sub: 'Current time inside the HUD' },
      { key: 'showYardTitleWeather', title: 'Yard Title Weather', sub: 'Show condition text next to YARD PEN in title bar' },
      { key: 'showYardForecast', title: 'Yard Weather Icons', sub: 'NOW, +3H & +6H weather forecast icons in Yard HUD' },
      { key: 'showTortoiseTag', title: 'Tortoise Temp Tag', sub: 'Shell temperature callout on Pickle' },
      { key: 'showTortoiseBox', title: 'Tortoise Bounding Box', sub: 'Subtle corner brackets around Pickle' },
      { key: 'avoidTortoiseOverlays', title: 'Auto-Move Overlays', sub: 'Temporarily shift PiP, banners & widgets to an empty corner away from Pickle, then return' },
    ];
    body.innerHTML = `
      <div class="insp-toggle-list">
        ${rows.map(r => `
          <label class="toggle-row insp-toggle-item">
            <span>
              <span style="font-size:13px;font-weight:600;display:block;">${r.title}</span>
              <span style="font-size:11px;color:var(--muted);">${r.sub}</span>
            </span>
            <span class="toggle"><input type="checkbox" data-hud-key="${r.key}" ${h[r.key] ? 'checked' : ''}><span class="toggle-slider"></span></span>
          </label>
        `).join('')}
      </div>
    `;
    body.querySelectorAll('[data-hud-key]').forEach(inp => {
      inp.onchange = () => {
        h[inp.dataset.hudKey] = inp.checked;
        commitHudLive();
      };
    });
  }

  const ACTIVITY_ICONS = {
    day: {
      color: '#FDE047',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><line x1="24" y1="168" x2="232" y2="168"/><line x1="64" y1="204" x2="192" y2="204"/><path d="M68,168a60,60,0,0,1,120,0"/><line x1="128" y1="44" x2="128" y2="72"/><line x1="56" y1="88" x2="76" y2="108"/><line x1="200" y1="88" x2="180" y2="108"/></svg>`,
    },
    yard: {
      color: '#BEF264',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><path d="M128,216V128"/><path d="M128,128C128,72,176,40,224,48C224,96,192,136,128,128Z"/><path d="M128,152C128,104,84,76,36,84C36,128,68,160,128,152Z"/></svg>`,
    },
    patrol: {
      color: '#4ADE80',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><ellipse cx="92" cy="112" rx="26" ry="38"/><circle cx="92" cy="184" r="18"/><ellipse cx="164" cy="76" rx="26" ry="38"/><circle cx="164" cy="148" r="18"/></svg>`,
    },
    pool: {
      color: '#38BDF8',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><path d="M32,88c24-18,48-18,72,0s48,18,72,0,48-18,48-18"/><path d="M32,136c24-18,48-18,72,0s48,18,72,0,48-18,48-18"/><path d="M32,184c24-18,48-18,72,0s48,18,72,0,48-18,48-18"/></svg>`,
    },
    house: {
      color: '#34D399',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><path d="M40,116L128,36l88,80"/><path d="M56,104V208a8,8,0,0,0,8,8H192a8,8,0,0,0,8-8V104"/><path d="M104,216V152h48v64"/></svg>`,
    },
    nap: {
      color: '#C4B5FD',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><path d="M96,196H180a40,40,0,0,0,6-79.5A56,56,0,0,0,78,128a36,36,0,0,0,18,68Z"/><path d="M108,84A44,44,0,0,1,152,44a44,44,0,0,0,48,48,44,44,0,0,1-12,18"/></svg>`,
    },
    night: {
      color: '#A5B4FC',
      svg: `<svg viewBox="0 0 256 256" fill="none" stroke="currentColor" stroke-width="24" stroke-linecap="round" stroke-linejoin="round"><path d="M208,148A84,84,0,0,1,108,48a84,84,0,1,0,100,100Z"/><line x1="184" y1="40" x2="184" y2="72"/><line x1="168" y1="56" x2="200" y2="56"/><line x1="216" y1="84" x2="216" y2="104"/><line x1="206" y1="94" x2="226" y2="94"/></svg>`,
    },
  };

  function activityIconHtml(kind) {
    const def = ACTIVITY_ICONS[kind];
    if (def) {
      return `<span class="act-ev-icon" style="color:${def.color};">${def.svg}</span>`;
    }
    return `<span class="act-ev-dot" style="background:#94A3B8;"></span>`;
  }

  function renderActivityLogPanelHtml(actCfg) {
    const events = state.live?.activityLog || [];
    const status = String(state.live?.activityStatus || '').trim();
    const maxItems = Math.max(1, Math.min(6, Number(actCfg?.maxItems || 4)));
    const widgetOn = !!actCfg?.enabled;

    const eligibleIdx = [];
    for (let i = 0; i < events.length; i++) {
      if (events[i] && events[i].display !== false) eligibleIdx.push(i);
    }
    const shownSet = new Set(eligibleIdx.slice(-maxItems));
    const shownCount = shownSet.size;

    const rowsHtml = events.length === 0
      ? `<div class="act-log-empty">${esc(status || "No activity events logged yet today")}</div>`
      : events.map((ev, idx) => {
          const isDispFlag = ev.display !== false;
          const isShown = shownSet.has(idx);
          const cls = isShown ? 'is-shown' : (!isDispFlag ? 'is-hidden' : 'is-aged');
          const badge = isShown
            ? `<span class="act-ev-badge ${widgetOn ? 'on-air' : 'shown'}" title="${widgetOn ? 'Currently displayed in the overlay widget' : 'Will display when Activity Log overlay is turned on'}">${widgetOn ? 'On Air' : 'Display'}</span>`
            : (!isDispFlag
                ? '<span class="act-ev-badge hidden" title="display: false — skipped by the overlay widget">Hidden</span>'
                : `<span class="act-ev-badge aged" title="Older than the ${maxItems}-row widget cap">Older</span>`);
          const glyph = activityIconHtml(ev.kind || 'info');
          return `
            <div class="act-ev-row ${cls}">
              ${glyph}
              <span class="act-ev-time">${esc(ev.time || '')}</span>
              <span class="act-ev-text" title="${esc(ev.text || '')}">${esc(ev.text || '')}</span>
              ${badge}
            </div>
          `;
        }).join('');

    return `
      <div class="act-log-head">
        <span class="insp-label" style="margin:0;">Today's Events</span>
        <div class="act-log-meta">
          ${status ? `<span class="act-status-pill">${esc(status)}</span>` : ''}
          <span>${shownCount} shown · ${events.length} total</span>
        </div>
      </div>
      <div class="act-log-list">${rowsHtml}</div>
    `;
  }

  function updateActivityLogPanelDom() {
    const panel = document.getElementById('actLogPanel');
    if (!panel) return;
    const w = state.sceneDraft?.widgets || {};
    panel.innerHTML = renderActivityLogPanelHtml(w.activity || {});
  }

  function renderActivityInspector(body, d) {
    const w = d.widgets || (d.widgets = defaultWidgetsDraft());
    const act = w.activity || (w.activity = defaultWidgetsDraft().activity);
    const occ = getDraftOccupiedZones('activity');
    const corners6 = [
      { id: 'top-left', lbl: 'TL' },
      { id: 'top-right', lbl: 'TR' },
      { id: 'mid-left', lbl: 'ML' },
      { id: 'mid-right', lbl: 'MR' },
      { id: 'bottom-left', lbl: 'BL' },
      { id: 'bottom-right', lbl: 'BR' },
    ];

    body.innerHTML = `
      <div class="insp-row-between">
        <label class="toggle-row" style="margin:0;flex:1;">
          <span style="font-size:14px;font-weight:600;">Show Activity Log</span>
          <span class="toggle"><input type="checkbox" id="chkSceneActOn" ${act.enabled ? 'checked' : ''}><span class="toggle-slider"></span></span>
        </label>
        <span class="insp-pos-tag">${esc(prettyZoneName(act.corner))}</span>
      </div>

      <div class="insp-section">
        <div class="insp-label">Position</div>
        <div class="zone-grid-2">
          ${corners6.map(c => {
            const isAct = act.corner === c.id;
            const blocked = !isAct && occ[c.id];
            if (blocked) {
              return `<button type="button" class="zone-btn occupied" disabled title="Occupied by ${esc(blocked.name)}">${c.lbl}<span class="zone-occ-tag">${esc(blocked.tag)}</span></button>`;
            }
            return `<button type="button" class="zone-btn${isAct ? ' active' : ''}" data-act-corner="${c.id}" title="${esc(prettyZoneName(c.id))}">${c.lbl}</button>`;
          }).join('')}
        </div>
      </div>

      <div class="insp-section">
        <div class="insp-label">Visible Rows</div>
        <div class="chip-strip">
          ${[3, 4, 5, 6].map(n => `<button type="button" class="chip-btn${Number(act.maxItems) === n ? ' active' : ''}" data-act-max="${n}">${n} rows</button>`).join('')}
        </div>
      </div>

      <label class="toggle-row insp-toggle-item" style="margin-top:2px;">
        <span>
          <span style="font-size:12px;font-weight:600;display:block;">Show Header</span>
          <span style="font-size:11px;color:var(--muted);">Hide "TODAY'S ACTIVITY" title to fit more rows</span>
        </span>
        <span class="toggle"><input type="checkbox" id="chkActHeader" ${act.showHeader !== false ? 'checked' : ''}><span class="toggle-slider"></span></span>
      </label>

      <div class="insp-section" id="actLogPanel" style="margin-top:4px;">
        ${renderActivityLogPanelHtml(act)}
      </div>
    `;

    const chkOn = document.getElementById('chkSceneActOn');
    if (chkOn) {
      chkOn.onchange = () => {
        const wantOn = chkOn.checked;
        if (wantOn) {
          const curOcc = getDraftOccupiedZones('activity');
          if (curOcc[act.corner]) {
            const free = firstFreeFrom(curOcc, ['bottom-left', 'mid-left', 'mid-right', 'bottom-right', 'top-right', 'top-left']);
            if (!free) {
              chkOn.checked = false;
              act.enabled = false;
              showToast('No free position available — move or disable another overlay first', false);
              return;
            }
            act.corner = free;
          }
        }
        act.enabled = wantOn;
        commitWidgetLive('activity');
        renderSceneInspector();
      };
    }
    body.querySelectorAll('[data-act-corner]').forEach(btn => {
      btn.onclick = () => {
        if (btn.disabled) return;
        act.corner = btn.dataset.actCorner;
        commitWidgetLive('activity');
        renderSceneInspector();
      };
    });
    body.querySelectorAll('[data-act-max]').forEach(btn => {
      btn.onclick = () => {
        act.maxItems = parseInt(btn.dataset.actMax, 10) || 4;
        commitWidgetLive('activity');
        renderSceneInspector();
      };
    });
    const chkHdr = document.getElementById('chkActHeader');
    if (chkHdr) {
      chkHdr.onchange = () => {
        act.showHeader = chkHdr.checked;
        commitWidgetLive('activity');
      };
    }
  }

  function renderWidgetsInspector(body, d) {
    const w = d.widgets || (d.widgets = defaultWidgetsDraft());
    const exp = state.expandedWidget || '';

    const corners6 = [
      { id: 'top-left', lbl: 'TL' },
      { id: 'top-right', lbl: 'TR' },
      { id: 'mid-left', lbl: 'ML' },
      { id: 'mid-right', lbl: 'MR' },
      { id: 'bottom-left', lbl: 'BL' },
      { id: 'bottom-right', lbl: 'BR' },
    ];
    const cdPosList = [
      { id: 'top-center', lbl: 'Top-C' },
      { id: 'top-right', lbl: 'Top-R' },
      { id: 'mid-left', lbl: 'Mid-L' },
      { id: 'mid-right', lbl: 'Mid-R' },
      { id: 'bottom-left', lbl: 'Bot-L' },
      { id: 'bottom-center', lbl: 'Bot-C' },
      { id: 'bottom-right', lbl: 'Bot-R' },
    ];
    const iconIds = ['hibiscus', 'clover', 'lettuce', 'cactus', 'tortoise', 'strawberry', 'sun', 'bath', 'moon'];

    const renderCornerChips = (widgetId, attr, cur) => {
      const occ = getDraftOccupiedZones(widgetId);
      return `
        <div class="zone-grid-2">
          ${corners6.map(c => {
            const isAct = cur === c.id;
            const blocked = !isAct && occ[c.id];
            if (blocked) {
              return `<button type="button" class="zone-btn occupied" disabled title="Occupied by ${esc(blocked.name)}">${c.lbl}<span class="zone-occ-tag">${esc(blocked.tag)}</span></button>`;
            }
            return `<button type="button" class="zone-btn${isAct ? ' active' : ''}" ${attr}="${c.id}" title="${esc(prettyZoneName(c.id))}">${c.lbl}</button>`;
          }).join('')}
        </div>
      `;
    };

    const renderCountdownPosChips = (cur) => {
      const occ = getDraftOccupiedZones('countdown');
      return `
        <div class="chip-strip">
          ${cdPosList.map(p => {
            const isAct = cur === p.id;
            const blocked = !isAct && occ[p.id];
            if (blocked) {
              return `<button type="button" class="chip-btn occupied" disabled title="Occupied by ${esc(blocked.name)}">${p.lbl} (${esc(blocked.tag)})</button>`;
            }
            return `<button type="button" class="chip-btn${isAct ? ' active' : ''}" data-w-cd-pos="${p.id}">${p.lbl}</button>`;
          }).join('')}
        </div>
      `;
    };

    const bioSlides = (w.bio.slides && w.bio.slides.length) ? w.bio.slides : [{ kicker: 'MEET THE TORTOISE', title: 'Pickle the Sulcata', body: '' }];
    if (state.bioSlideEditIdx >= bioSlides.length) state.bioSlideEditIdx = Math.max(0, bioSlides.length - 1);
    const curSlide = bioSlides[state.bioSlideEditIdx];
    const liveStatsCount = (state.live?.statsSlides || []).length;

    const widgetMeta = [
      {
        id: 'bubble',
        title: 'Thought / Speech Bubble',
        sub: w.bubble.mode === 'speech' ? 'Speech · tracks Pickle' : 'Thought cloud · tracks Pickle',
        enabled: !!w.bubble.enabled,
        content: () => `
          <div class="insp-section">
            <div class="insp-label">Style</div>
            <div class="chip-strip">
              <button type="button" class="chip-btn${w.bubble.mode !== 'speech' ? ' active' : ''}" data-w-bub-mode="thought">Thought Cloud</button>
              <button type="button" class="chip-btn${w.bubble.mode === 'speech' ? ' active' : ''}" data-w-bub-mode="speech">Speech Bubble</button>
            </div>
          </div>
          <div class="insp-section">
            <div class="insp-label">Caption</div>
            <input id="inWBubText" type="text" maxlength="140" value="${esc(w.bubble.text || '')}" placeholder="What's Pickle thinking?…" autocomplete="off">
            <div class="w-preset-chips">
              ${(w.bubble.presets || []).map((pr, idx) => `<button type="button" class="w-preset-chip" data-w-bub-preset="${idx}">${esc(pr)}</button>`).join('')}
            </div>
            <div class="insp-hint">Automatically tracks Pickle on the house camera and hides when out of view.</div>
          </div>
        `,
      },
      {
        id: 'ticker',
        title: 'Bottom Scrolling Ticker',
        sub: `${(w.ticker.items || []).length} lines · ${w.ticker.speed || 'normal'}`,
        enabled: !!w.ticker.enabled,
        content: () => `
          <div class="insp-section">
            <div class="insp-label-row">
              <span class="insp-label">Lead Badge</span>
              <span class="insp-label">Speed</span>
            </div>
            <div class="w-inline-2">
              <input id="inWTkBadge" type="text" maxlength="28" value="${esc(w.ticker.badge || 'PICKLE LIVE')}" placeholder="PICKLE LIVE" autocomplete="off">
              <div class="chip-strip">
                <button type="button" class="chip-btn${w.ticker.speed === 'slow' ? ' active' : ''}" data-w-tk-speed="slow">Slow</button>
                <button type="button" class="chip-btn${w.ticker.speed === 'normal' ? ' active' : ''}" data-w-tk-speed="normal">Normal</button>
                <button type="button" class="chip-btn${w.ticker.speed === 'fast' ? ' active' : ''}" data-w-tk-speed="fast">Fast</button>
              </div>
            </div>
          </div>
          <div class="insp-section">
            <div class="insp-label">Ticker Messages (one per line)</div>
            <textarea id="inWTkItems" rows="4" class="w-textarea" placeholder="One message per line…">${esc((w.ticker.items || []).join('\n'))}</textarea>
            <div class="insp-hint">Bottom overlays automatically lift above the ticker when enabled.</div>
          </div>
        `,
      },
      {
        id: 'bio',
        title: 'Meet Pickle / Fact Card',
        sub: `${w.bio.cadenceMinutes > 0 ? `Every ${w.bio.cadenceMinutes}m` : 'Always on'} · ${prettyZoneName(w.bio.corner)}`,
        enabled: !!w.bio.enabled,
        content: () => `
          <div class="insp-section">
            <div class="insp-label">Position</div>
            ${renderCornerChips('bio', 'data-w-bio-corner', w.bio.corner)}
          </div>
          <div class="insp-section">
            <div class="insp-label">Repeat Cadence</div>
            <div class="chip-strip">
              ${[0, 5, 10, 15].map(m => `<button type="button" class="chip-btn${Number(w.bio.cadenceMinutes) === m ? ' active' : ''}" data-w-bio-cad="${m}">${m === 0 ? 'Always' : `${m}m`}</button>`).join('')}
            </div>
          </div>
          <div class="insp-section">
            <div class="insp-label">Show Duration</div>
            <div class="chip-strip">
              ${[15, 20, 30].map(s => `<button type="button" class="chip-btn${Number(w.bio.showSeconds) === s ? ' active' : ''}" data-w-bio-dur="${s}">${s}s</button>`).join('')}
            </div>
          </div>
          <div class="insp-section">
            <div class="insp-label-row">
              <span class="insp-label">Slides (${bioSlides.length})</span>
              <div class="w-slide-actions">
                ${bioSlides.length < 100 ? '<button type="button" class="btn btn-ghost btn-small" id="btnWBioAddSlide">+ Slide</button>' : ''}
                ${bioSlides.length > 1 ? '<button type="button" class="btn btn-ghost btn-small" id="btnWBioDelSlide">×</button>' : ''}
              </div>
            </div>
            <div class="chip-strip">
              ${bioSlides.map((_, i) => `<button type="button" class="chip-btn${i === state.bioSlideEditIdx ? ' active' : ''}" data-w-bio-slide="${i}">#${i + 1}</button>`).join('')}
            </div>
            <div class="msg-stack" style="margin-top:4px;">
              <input id="inWBioKicker" class="msg-in-kicker" type="text" maxlength="32" value="${esc(curSlide.kicker || '')}" placeholder="TAG / KICKER" autocomplete="off">
              <input id="inWBioTitle" class="msg-in-headline" type="text" maxlength="60" value="${esc(curSlide.title || '')}" placeholder="Card title…" autocomplete="off">
              <textarea id="inWBioBody" rows="3" maxlength="220" class="w-textarea" placeholder="Short description…">${esc(curSlide.body || '')}</textarea>
            </div>
            ${liveStatsCount > 0 ? `<div class="insp-hint" style="margin-top:6px;">+${liveStatsCount} live Pickle Stats slide${liveStatsCount === 1 ? '' : 's'} from Home Assistant interleaved automatically (1:1).</div>` : ''}
          </div>
        `,
      },
      {
        id: 'countdown',
        title: 'Next-Event Countdown',
        sub: `${w.countdown.label || 'Next Event'} · ${w.countdown.targetTime || '16:30'}`,
        enabled: !!w.countdown.enabled,
        content: () => `
          <div class="insp-section">
            <div class="insp-label-row">
              <span class="insp-label">Event Label</span>
              <span class="insp-label">Daily Time</span>
            </div>
            <div class="w-inline-2">
              <input id="inWCdLabel" type="text" maxlength="40" value="${esc(w.countdown.label || 'Next Feeding')}" placeholder="Next Feeding" autocomplete="off">
              <input id="inWCdTime" type="time" value="${esc(w.countdown.targetTime || '16:30')}">
            </div>
          </div>
          <div class="insp-section">
            <div class="insp-label">Position</div>
            ${renderCountdownPosChips(w.countdown.position)}
          </div>
          <div class="insp-section">
            <div class="insp-label">Icon</div>
            <div class="icon-picker-strip">
              ${iconIds.map(id => {
                const def = OCCASION_ICONS[id];
                return `<button type="button" class="icon-pick-btn${w.countdown.icon === id ? ' active' : ''}" data-w-cd-icon="${id}" title="${id}" style="${w.countdown.icon === id ? `border-color:${def.color};background:${def.bg};` : ''}">${def.svg}</button>`;
              }).join('')}
            </div>
          </div>
        `,
      },
      {
        id: 'watermark',
        title: 'Channel Watermark',
        sub: `${w.watermark.title || 'PICKLE CAM'} · ${prettyZoneName(w.watermark.corner)}`,
        enabled: !!w.watermark.enabled,
        content: () => `
          <div class="insp-section">
            <div class="insp-label">Typography (boxless)</div>
            <div class="msg-stack">
              <input id="inWWmTitle" class="msg-in-headline" type="text" maxlength="36" value="${esc(w.watermark.title || 'PICKLE CAM')}" placeholder="PICKLE CAM" autocomplete="off">
              <input id="inWWmSub" class="msg-in-subline" type="text" maxlength="48" value="${esc(w.watermark.subtitle || '')}" placeholder="Optional subtitle…" autocomplete="off">
            </div>
          </div>
          <div class="insp-section">
            <div class="insp-label">Position</div>
            ${renderCornerChips('watermark', 'data-w-wm-corner', w.watermark.corner)}
          </div>
          <label class="toggle-row insp-toggle-item" style="margin-top:2px;">
            <span>
              <span style="font-size:12px;font-weight:600;display:block;">Live Habitat Status</span>
              <span style="font-size:11px;color:var(--muted);">Shows dot + LIVE / BASKING / OUTSIDE / NIGHT</span>
            </span>
            <span class="toggle"><input type="checkbox" id="chkWWmStatus" ${w.watermark.showStatus ? 'checked' : ''}><span class="toggle-slider"></span></span>
          </label>
        `,
      },
    ];

    body.innerHTML = `
      <div class="w-acc-list">
        ${widgetMeta.map(item => `
          <div class="w-acc-item${exp === item.id ? ' open' : ''}${item.enabled ? ' is-on' : ''}">
            <div class="w-acc-head">
              <button type="button" class="w-acc-expand-btn" data-w-expand="${item.id}" aria-expanded="${exp === item.id ? 'true' : 'false'}">
                <span class="w-acc-chev">${exp === item.id ? '▾' : '▸'}</span>
                <span class="w-acc-meta">
                  <span class="w-acc-title">${item.title}</span>
                  <span class="w-acc-sub">${esc(item.sub)}</span>
                </span>
              </button>
              <label class="toggle" title="Toggle ${item.title} live">
                <input type="checkbox" data-w-toggle="${item.id}" ${item.enabled ? 'checked' : ''}>
                <span class="toggle-slider"></span>
              </label>
            </div>
            ${exp === item.id ? `<div class="w-acc-body">${item.content()}</div>` : ''}
          </div>
        `).join('')}
      </div>
    `;

    body.querySelectorAll('[data-w-expand]').forEach(btn => {
      btn.onclick = () => {
        const id = btn.dataset.wExpand;
        state.expandedWidget = (state.expandedWidget === id) ? '' : id;
        renderSceneInspector();
      };
    });
    body.querySelectorAll('[data-w-toggle]').forEach(inp => {
      inp.onchange = () => {
        const id = inp.dataset.wToggle;
        if (!w[id]) return;
        const wantOn = inp.checked;
        if (wantOn && (id === 'bio' || id === 'activity' || id === 'watermark' || id === 'countdown')) {
          const posKey = id === 'countdown' ? 'position' : 'corner';
          const allowed = id === 'countdown'
            ? ['top-center', 'top-right', 'mid-right', 'mid-left', 'bottom-center', 'bottom-right', 'bottom-left']
            : ['bottom-right', 'bottom-left', 'top-right', 'mid-right', 'mid-left', 'top-left'];
          const occ = getDraftOccupiedZones(id);
          if (occ[w[id][posKey]]) {
            const free = firstFreeFrom(occ, allowed);
            if (!free) {
              inp.checked = false;
              w[id].enabled = false;
              showToast('No free position available — move or disable another overlay first', false);
              return;
            }
            w[id][posKey] = free;
          }
        }
        w[id].enabled = wantOn;
        commitWidgetLive(id);
        renderSceneInspector();
      };
    });

    if (exp === 'bubble') {
      body.querySelectorAll('[data-w-bub-mode]').forEach(btn => {
        btn.onclick = () => {
          w.bubble.mode = btn.dataset.wBubMode;
          commitWidgetLive('bubble');
          renderSceneInspector();
        };
      });
      const inTxt = document.getElementById('inWBubText');
      if (inTxt) {
        inTxt.oninput = () => {
          w.bubble.text = inTxt.value;
          scheduleDebouncedSave('widget:bubble', () => commitWidgetLive('bubble'), 450);
        };
        inTxt.onkeydown = (e) => { if (e.key === 'Enter') { e.preventDefault(); commitWidgetLive('bubble'); } };
      }
      body.querySelectorAll('[data-w-bub-preset]').forEach(btn => {
        btn.onclick = () => {
          const pr = (w.bubble.presets || [])[parseInt(btn.dataset.wBubPreset, 10)];
          if (pr) {
            w.bubble.text = pr;
            w.bubble.enabled = true;
            commitWidgetLive('bubble');
            renderSceneInspector();
          }
        };
      });
    } else if (exp === 'ticker') {
      const inB = document.getElementById('inWTkBadge');
      if (inB) inB.oninput = () => { w.ticker.badge = inB.value; scheduleDebouncedSave('widget:ticker', () => commitWidgetLive('ticker'), 450); };
      body.querySelectorAll('[data-w-tk-speed]').forEach(btn => {
        btn.onclick = () => { w.ticker.speed = btn.dataset.wTkSpeed; commitWidgetLive('ticker'); renderSceneInspector(); };
      });
      const inI = document.getElementById('inWTkItems');
      if (inI) {
        inI.oninput = () => {
          w.ticker.items = inI.value.split('\n').map(s => s.trim()).filter(Boolean);
          scheduleDebouncedSave('widget:ticker', () => commitWidgetLive('ticker'), 550);
        };
      }
    } else if (exp === 'bio') {
      body.querySelectorAll('[data-w-bio-corner]').forEach(btn => {
        btn.onclick = () => { if (btn.disabled) return; w.bio.corner = btn.dataset.wBioCorner; commitWidgetLive('bio'); renderSceneInspector(); };
      });
      body.querySelectorAll('[data-w-bio-cad]').forEach(btn => {
        btn.onclick = () => { w.bio.cadenceMinutes = parseInt(btn.dataset.wBioCad, 10) || 0; commitWidgetLive('bio'); renderSceneInspector(); };
      });
      body.querySelectorAll('[data-w-bio-dur]').forEach(btn => {
        btn.onclick = () => { w.bio.showSeconds = parseInt(btn.dataset.wBioDur, 10) || 20; commitWidgetLive('bio'); renderSceneInspector(); };
      });
      body.querySelectorAll('[data-w-bio-slide]').forEach(btn => {
        btn.onclick = () => { state.bioSlideEditIdx = parseInt(btn.dataset.wBioSlide, 10) || 0; renderSceneInspector(); };
      });
      const btnAdd = document.getElementById('btnWBioAddSlide');
      if (btnAdd) {
        btnAdd.onclick = () => {
          w.bio.slides = bioSlides.concat([{ kicker: 'SULCATA FACT', title: 'New Fact', body: '' }]);
          state.bioSlideEditIdx = w.bio.slides.length - 1;
          commitWidgetLive('bio');
          renderSceneInspector();
        };
      }
      const btnDel = document.getElementById('btnWBioDelSlide');
      if (btnDel) {
        btnDel.onclick = () => {
          if (bioSlides.length <= 1) return;
          w.bio.slides = bioSlides.filter((_, i) => i !== state.bioSlideEditIdx);
          state.bioSlideEditIdx = Math.max(0, state.bioSlideEditIdx - 1);
          commitWidgetLive('bio');
          renderSceneInspector();
        };
      }
      const inK = document.getElementById('inWBioKicker');
      const inT = document.getElementById('inWBioTitle');
      const inBd = document.getElementById('inWBioBody');
      if (inK) inK.oninput = () => { curSlide.kicker = inK.value; scheduleDebouncedSave('widget:bio', () => commitWidgetLive('bio'), 500); };
      if (inT) inT.oninput = () => { curSlide.title = inT.value; scheduleDebouncedSave('widget:bio', () => commitWidgetLive('bio'), 500); };
      if (inBd) inBd.oninput = () => { curSlide.body = inBd.value; scheduleDebouncedSave('widget:bio', () => commitWidgetLive('bio'), 550); };
    } else if (exp === 'countdown') {
      const inL = document.getElementById('inWCdLabel');
      const inTm = document.getElementById('inWCdTime');
      if (inL) inL.oninput = () => { w.countdown.label = inL.value; scheduleDebouncedSave('widget:countdown', () => commitWidgetLive('countdown'), 450); };
      if (inTm) inTm.onchange = () => { w.countdown.targetTime = inTm.value || '16:30'; commitWidgetLive('countdown'); };
      body.querySelectorAll('[data-w-cd-pos]').forEach(btn => {
        btn.onclick = () => { if (btn.disabled) return; w.countdown.position = btn.dataset.wCdPos; commitWidgetLive('countdown'); renderSceneInspector(); };
      });
      body.querySelectorAll('[data-w-cd-icon]').forEach(btn => {
        btn.onclick = () => { w.countdown.icon = btn.dataset.wCdIcon; commitWidgetLive('countdown'); renderSceneInspector(); };
      });
    } else if (exp === 'watermark') {
      const inT = document.getElementById('inWWmTitle');
      const inS = document.getElementById('inWWmSub');
      if (inT) inT.oninput = () => { w.watermark.title = inT.value; scheduleDebouncedSave('widget:watermark', () => commitWidgetLive('watermark'), 450); };
      if (inS) inS.oninput = () => { w.watermark.subtitle = inS.value; scheduleDebouncedSave('widget:watermark', () => commitWidgetLive('watermark'), 450); };
      body.querySelectorAll('[data-w-wm-corner]').forEach(btn => {
        btn.onclick = () => { if (btn.disabled) return; w.watermark.corner = btn.dataset.wWmCorner; commitWidgetLive('watermark'); renderSceneInspector(); };
      });
      const chkS = document.getElementById('chkWWmStatus');
      if (chkS) chkS.onchange = () => { w.watermark.showStatus = chkS.checked; commitWidgetLive('watermark'); };
    }
  }

  function updateCameraListDom() {
    const listEl = document.getElementById('cameraList');
    if (!listEl) return;
    if (!state.live) {
      listEl.innerHTML = '<div class="loading-msg" style="padding:4px 8px;">Loading cameras…</div>';
      return;
    }
    const cams = state.live.cameras || [];
    const activeIdx = state.live.activeIndex;
    if (!cams.length) {
      listEl.innerHTML = '<div class="loading-msg" style="padding:4px 8px;">No cameras enabled.</div>';
      return;
    }

    if (EMBED) {
      listEl.innerHTML = cams.map(c => {
        const isPending = state.pendingCamIndex !== null && state.pendingCamIndex === c.index;
        const isActive = state.pendingCamIndex === null && c.index === activeIdx;
        const cls = isActive ? ' active' : (isPending ? ' selected' : '');
        const statusHtml = isPending ? '<span class="cam-state">Switching…</span>' : (isActive ? '<span class="live-dot">On air</span>' : '');
        return `
          <div class="camera-row${cls}" data-idx="${c.index}" role="button" tabindex="0">
            <div class="cam-icon-box">${ICONS.video}</div>
            <div class="cam-info">
              <span class="camera-name">${esc(c.title || c.name)}</span>
              <div class="cam-sub">${statusHtml}${c.detail ? `<span>${esc(c.detail)}</span>` : ''}</div>
            </div>
          </div>
        `;
      }).join('');
      listEl.querySelectorAll('.camera-row').forEach(row => {
        const idx = parseInt(row.dataset.idx, 10);
        row.addEventListener('click', () => selectCamera(idx));
      });
      return;
    }

    listEl.innerHTML = cams.map(c => {
      const isPending = state.pendingCamIndex !== null && state.pendingCamIndex === c.index;
      const isActive = state.pendingCamIndex === null && c.index === activeIdx;
      const cls = isActive ? ' active' : (isPending ? ' selected' : '');
      return `
        <button type="button" class="cam-pill${cls}" data-idx="${c.index}" title="${esc(c.detail || c.name)}">
          <span class="cam-pill-dot${isActive ? ' on' : ''}"></span>
          <span>${esc(c.title || c.name)}</span>
          ${c.pipEnabled ? '<span class="cam-pill-tag">PiP</span>' : ''}
        </button>
      `;
    }).join('');

    listEl.querySelectorAll('.cam-pill').forEach(btn => {
      btn.onclick = () => selectCamera(parseInt(btn.dataset.idx, 10));
    });
  }

  function updatePreviewOverlayDom() {
    const imgEl = document.getElementById('previewImg');
    const waitEl = document.getElementById('previewWaiting');
    const noSigEl = document.getElementById('previewNoSignal');
    const ageEl = document.getElementById('previewAge');
    if (!imgEl || !waitEl) return;

    const cams = state.live?.cameras || [];
    const activeCam = cams.find(c => c.index === (state.pendingCamIndex ?? state.live?.activeIndex));
    const camName = activeCam ? (activeCam.title || activeCam.name) : '';
    const waitTxt = document.getElementById('previewWaitingText');
    if (waitTxt) waitTxt.textContent = camName ? `Waiting for video from ${camName}…` : 'Waiting for video…';

    const hasImg = state.screenLoaded;
    imgEl.style.display = hasImg ? 'block' : 'none';
    waitEl.style.display = hasImg ? 'none' : 'flex';

    const ageSec = state.lastScreenAt ? (Date.now() - state.lastScreenAt) / 1000 : 0;
    const noSignal = state.screenLoaded && ageSec > 10;
    imgEl.classList.toggle('snap-dim', noSignal);
    if (noSigEl) {
      noSigEl.style.display = noSignal ? 'flex' : 'none';
      if (noSignal) noSigEl.textContent = `No signal — last frame ${fmtDuration(ageSec)} ago`;
    }
    if (ageEl) {
      const showAge = state.screenLoaded && !noSignal && ageSec > 6;
      ageEl.style.display = showAge ? 'block' : 'none';
      if (showAge) ageEl.textContent = `updated ${fmtDuration(ageSec)} ago`;
    }
  }

  async function selectCamera(index) {
    if (state.live && state.live.activeIndex === index && state.pendingCamIndex === null) return;
    state.pendingCamIndex = index;
    state.sceneDraft = null;
    updateCameraListDom();
    ensureSceneDraft(true);
    renderSceneInspector();
    updateLiveStatusBar();
    try {
      await apiJson('/api/camera', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ index }),
      });
      setTimeout(() => {
        loadState();
        fetchScreenFrame();
      }, 250);
    } catch (e) {
      state.pendingCamIndex = null;
      updateCameraListDom();
      showToast(e.message || 'Switch failed', false);
    }
  }

  // ── Screen.jpg preloader ───────────────────────────────────────────────────
  async function fetchScreenFrame() {
    if (state.hidden || state.screenFetching) return;
    const needPreview = state.tab === 'cameras' || !!state.maskModal;
    if (!needPreview) return;
    state.screenFetching = true;
    try {
      const r = await apiFetch(`/api/screen.jpg?t=${Date.now()}`, { cache: 'no-store' });
      if (r.status === 200) {
        const blob = await r.blob();
        const url = URL.createObjectURL(blob);
        const prevUrl = state.lastScreenUrl;
        state.lastScreenUrl = url;
        state.screenLoaded = true;
        state.lastScreenAt = Date.now();
        const imgEl = document.getElementById('previewImg');
        if (imgEl) imgEl.src = url;
        const maskImg = document.getElementById('maskPreviewImg');
        if (maskImg) maskImg.src = url;
        if (prevUrl) setTimeout(() => URL.revokeObjectURL(prevUrl), 500);
        updatePreviewOverlayDom();
      }
    } catch (_) {
    } finally {
      state.screenFetching = false;
    }
  }

  // ── Privacy Mask Modal (Terrapin MaskEditorOverlay design language) ────────
  async function openMaskModal(cameraKey, title, camIndex) {
    if (typeof camIndex === 'number' && !isNaN(camIndex) && camIndex >= 0) {
      await selectCamera(camIndex);
    }
    try {
      const data = await apiJson(`/api/masks?camera=${encodeURIComponent(cameraKey)}`);
      await apiJson('/api/masks', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ cameraKey, peek: true }),
      }).catch(() => {});
      state.maskModal = {
        cameraKey,
        title: title || cameraKey,
        enabled: !!data.enabled,
        inverted: !!data.inverted,
        zones: (data.zones || []).map(z => ({ x: Number(z.x), y: Number(z.y), w: Number(z.w), h: Number(z.h) })),
        selectedIdx: (data.zones || []).length > 0 ? 0 : -1,
      };
      renderMaskModal();
      fetchScreenFrame();
    } catch (e) {
      showToast(e.message || 'Failed to load mask', false);
    }
  }

  async function closeMaskModal() {
    const key = state.maskModal?.cameraKey;
    state.maskModal = null;
    elModalRoot.innerHTML = '';
    if (key) {
      apiJson('/api/masks', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ cameraKey: key, peek: false }),
      }).catch(() => {});
    }
  }

  async function saveMaskModal(closeAfter = true) {
    const m = state.maskModal;
    if (!m) return;
    try {
      await apiJson('/api/masks', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          cameraKey: m.cameraKey,
          enabled: m.enabled,
          inverted: m.inverted,
          zones: m.zones,
          peek: !closeAfter,
        }),
      });
      showToast('Privacy mask saved', true);
      loadState();
      if (state.tab === 'settings') loadCamerasConfig();
      if (closeAfter) {
        state.maskModal = null;
        elModalRoot.innerHTML = '';
      }
    } catch (e) {
      showToast(e.message || 'Failed to save mask', false);
    }
  }

  function renderMaskModal() {
    const m = state.maskModal;
    if (!m) { elModalRoot.innerHTML = ''; return; }
    elModalRoot.innerHTML = `
      <div class="modal-bg" id="maskModalBg">
        <div class="modal" role="dialog" aria-modal="true">
          <div class="modal-head">
            <div>
              <div class="modal-title">Privacy Mask · ${esc(m.title)}</div>
              <div style="font-size:12px;color:var(--muted);margin-top:2px;">Drag on the preview to draw a blackout zone, or drag/resize existing boxes.</div>
            </div>
            <button type="button" class="btn btn-ghost btn-small" id="btnMaskClose">Close</button>
          </div>

          <div class="tile-grid-2">
            <button type="button" class="toggle-tile${m.enabled ? ' on' : ''}" id="btnMaskEnabled">
              <div class="tile-icon">${ICONS.mask}</div>
              <div class="tile-body">
                <div class="tile-title">Privacy Blackout</div>
                <div class="tile-sub">${m.enabled ? 'Active on live stream' : 'Blackout disabled'}</div>
              </div>
              <span class="pill-badge${m.enabled ? ' on' : ''}">${m.enabled ? 'ON' : 'OFF'}</span>
            </button>
            <button type="button" class="toggle-tile${m.inverted ? ' on' : ''}" id="btnMaskInverted">
              <div class="tile-icon">${ICONS.camera}</div>
              <div class="tile-body">
                <div class="tile-title">${m.inverted ? 'Mask Outside Zones' : 'Mask Inside Zones'}</div>
                <div class="tile-sub">${m.inverted ? 'Only zones stay visible' : 'Selected zones blacked out'}</div>
              </div>
              <span class="pill-badge${m.inverted ? ' on' : ''}">${m.inverted ? 'OUTSIDE' : 'INSIDE'}</span>
            </button>
          </div>

          <div class="mask-stage" id="maskStage">
            <img id="maskPreviewImg" alt="" ${state.lastScreenUrl ? `src="${state.lastScreenUrl}"` : ''}>
            <div id="maskZonesLayer"></div>
          </div>

          <div class="modal-footer">
            <button type="button" class="btn btn-ghost" id="btnMaskAdd">+ Add Zone</button>
            <button type="button" class="btn btn-danger" id="btnMaskDel" ${m.selectedIdx < 0 ? 'disabled' : ''}>Delete Zone</button>
            <button type="button" class="btn btn-ghost" id="btnMaskReset" style="margin-right:auto;">Reset Default</button>
            <button type="button" class="btn btn-ghost" id="btnMaskCancel">Cancel</button>
            <button type="button" class="btn btn-primary" id="btnMaskSave">Save Mask</button>
          </div>
        </div>
      </div>
    `;

    document.getElementById('maskModalBg').addEventListener('click', e => {
      if (e.target.id === 'maskModalBg') closeMaskModal();
    });
    document.getElementById('btnMaskClose').onclick = closeMaskModal;
    document.getElementById('btnMaskCancel').onclick = closeMaskModal;
    document.getElementById('btnMaskSave').onclick = () => saveMaskModal(true);
    document.getElementById('btnMaskEnabled').onclick = () => { m.enabled = !m.enabled; renderMaskModal(); };
    document.getElementById('btnMaskInverted').onclick = () => { m.inverted = !m.inverted; renderMaskModal(); };
    document.getElementById('btnMaskAdd').onclick = () => {
      m.zones.push({ x: 0.25, y: 0.25, w: 0.3, h: 0.25 });
      m.selectedIdx = m.zones.length - 1;
      m.enabled = true;
      renderMaskModal();
    };
    document.getElementById('btnMaskDel').onclick = () => {
      if (m.selectedIdx >= 0 && m.selectedIdx < m.zones.length) {
        m.zones.splice(m.selectedIdx, 1);
        m.selectedIdx = m.zones.length - 1;
        renderMaskModal();
      }
    };
    document.getElementById('btnMaskReset').onclick = async () => {
      try {
        const d = await apiJson('/api/masks', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ cameraKey: m.cameraKey, reset: true, peek: true }),
        });
        m.enabled = !!d.enabled;
        m.inverted = !!d.inverted;
        m.zones = (d.zones || []).map(z => ({ x: Number(z.x), y: Number(z.y), w: Number(z.w), h: Number(z.h) }));
        m.selectedIdx = m.zones.length > 0 ? 0 : -1;
        renderMaskModal();
        showToast('Mask reset to default', true);
      } catch (e) {
        showToast(e.message || 'Reset failed', false);
      }
    };

    renderMaskZones();
    bindMaskStagePointer();
  }

  function renderMaskZones() {
    const layer = document.getElementById('maskZonesLayer');
    const m = state.maskModal;
    if (!layer || !m) return;
    layer.innerHTML = m.zones.map((z, i) => `
      <div class="mask-zone${i === m.selectedIdx ? ' selected' : ''}" data-z="${i}"
           style="left:${(z.x * 100).toFixed(2)}%;top:${(z.y * 100).toFixed(2)}%;width:${(z.w * 100).toFixed(2)}%;height:${(z.h * 100).toFixed(2)}%;">
        <span class="mask-zone-label">Zone ${i + 1}</span>
        <div class="mask-handle" data-resize="${i}"></div>
      </div>
    `).join('');
  }

  function bindMaskStagePointer() {
    const stage = document.getElementById('maskStage');
    const m = state.maskModal;
    if (!stage || !m) return;
    let drag = null;

    const pt = (e) => {
      const r = stage.getBoundingClientRect();
      return {
        x: Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)),
        y: Math.max(0, Math.min(1, (e.clientY - r.top) / r.height)),
      };
    };

    stage.addEventListener('pointerdown', e => {
      const p = pt(e);
      if (e.target.dataset.resize !== undefined) {
        const idx = parseInt(e.target.dataset.resize, 10);
        m.selectedIdx = idx;
        drag = { mode: 'resize', idx, orig: { ...m.zones[idx] }, start: p };
      } else if (e.target.dataset.z !== undefined) {
        const idx = parseInt(e.target.dataset.z, 10);
        m.selectedIdx = idx;
        drag = { mode: 'move', idx, orig: { ...m.zones[idx] }, start: p };
      } else {
        m.zones.push({ x: p.x, y: p.y, w: 0.02, h: 0.02 });
        m.selectedIdx = m.zones.length - 1;
        m.enabled = true;
        drag = { mode: 'draw', idx: m.selectedIdx, start: p };
      }
      stage.setPointerCapture(e.pointerId);
      renderMaskZones();
      const delBtn = document.getElementById('btnMaskDel');
      if (delBtn) delBtn.disabled = m.selectedIdx < 0;
    });

    stage.addEventListener('pointermove', e => {
      if (!drag) return;
      const p = pt(e);
      const z = m.zones[drag.idx];
      if (!z) return;
      if (drag.mode === 'draw') {
        z.x = Math.min(drag.start.x, p.x);
        z.y = Math.min(drag.start.y, p.y);
        z.w = Math.max(0.03, Math.abs(p.x - drag.start.x));
        z.h = Math.max(0.03, Math.abs(p.y - drag.start.y));
      } else if (drag.mode === 'move') {
        const dx = p.x - drag.start.x;
        const dy = p.y - drag.start.y;
        z.x = Math.max(0, Math.min(1 - drag.orig.w, drag.orig.x + dx));
        z.y = Math.max(0, Math.min(1 - drag.orig.h, drag.orig.y + dy));
      } else if (drag.mode === 'resize') {
        z.w = Math.max(0.04, Math.min(1 - drag.orig.x, drag.orig.w + (p.x - drag.start.x)));
        z.h = Math.max(0.04, Math.min(1 - drag.orig.y, drag.orig.h + (p.y - drag.start.y)));
      }
      renderMaskZones();
    });

    const endDrag = () => { drag = null; };
    stage.addEventListener('pointerup', endDrag);
    stage.addEventListener('pointercancel', endDrag);
  }

  // ── Jump straight into the unified Scene Composer with PiP selected ────────
  async function openPipModal(cameraKey, title, camIndex) {
    state.sceneTool = 'pip';
    if (state.tab !== 'cameras') {
      switchTab('cameras');
    }
    if (typeof camIndex === 'number' && !isNaN(camIndex) && camIndex >= 0) {
      await selectCamera(camIndex);
    }
    selectSceneTool('pip');
  }

  // ── YouTube Tab (ha-rtsp-switcher + Terrapin RTMP tiles) ───────────────────
  function renderYouTubeTab() {
    const yt = state.yt || {};
    const v = ytView(yt);
    const rtmp = state.rtmp || {};
    const ytCfg = state.ytCfg || {};
    const noVideo = yt.rtmp_sending === false;
    const statusCls = rtmp.status === 'Live' ? '' : (rtmp.status === 'Connecting' ? 'warn' : (String(rtmp.status || '').startsWith('Error') ? 'err' : 'muted'));

    const curW = rtmp.output_width || 1920;
    const curH = rtmp.output_height || 1080;
    const curFps = rtmp.output_framerate || 30;
    const curResMatch = YT_RESOLUTIONS.find(r => r.width === curW && r.height === curH && r.fps === curFps);
    const curBr = rtmp.bitrate_kbps || 4000;
    const curBrMatch = YT_BITRATES.find(b => b.kbps === curBr);

    const issuesHtml = (v.showHealth && (yt.stream_issues || []).length > 0)
      ? `<div class="issue-list">${yt.stream_issues.map(i => `<div class="issue-row ${esc(i.severity || 'warning')}">${ICONS.warn}<span class="issue-reason">${esc(i.reason || i.type)}</span></div>`).join('')}</div>`
      : '';

    elContent.innerHTML = `
      <div class="page-wrap settings-content">
        <div class="card">
          <div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:10px;">
            <h2 style="margin-bottom:0;">Broadcast Status</h2>
            <span class="yt-status-badge ${v.badge.cls}">${esc(v.badge.label)}</span>
          </div>
          ${v.notes.filter(n => n.id !== 'started').map(n => `<div style="font-size:13px;font-weight:${n.kind === 'err' ? 600 : 400};color:${n.kind === 'err' ? 'var(--danger)' : 'var(--muted)'};margin-bottom:6px;">${esc(n.text)}</div>`).join('')}
          ${v.configured && !v.stale && yt.checked_at ? `<div style="font-size:12px;color:var(--muted);margin-bottom:6px;">Checked with YouTube ${esc(fmtElapsed(yt.checked_at))} ago</div>` : ''}
          ${yt.title ? `<div style="font-size:14px;color:var(--text);margin-bottom:4px;font-weight:600;">${esc(yt.title)}</div>` : ''}
          ${yt.live && !v.stale && yt.started_at ? `<div style="font-size:13px;color:var(--muted);margin-bottom:4px;">Started ${esc(fmtTime(yt.started_at))} · ${esc(fmtElapsed(yt.started_at))}</div>` : ''}
          ${!yt.live && yt.ended_at ? `<div style="font-size:13px;color:var(--muted);margin-bottom:4px;">Ended ${esc(fmtTime(yt.ended_at))}</div>` : ''}
          ${!v.configured ? '<div style="font-size:13px;color:var(--muted);margin-bottom:10px;">Not authorised — complete OAuth setup below.</div>' : ''}
          ${issuesHtml}
          <div style="display:flex;gap:8px;flex-wrap:wrap;margin-top:8px;">
            <button type="button" class="btn btn-primary" id="btnYtRestart" ${state.restartingBroadcast || !v.configured || noVideo ? 'disabled' : ''}>${state.restartingBroadcast ? 'Restarting…' : 'Restart Broadcast'}</button>
            <button type="button" class="btn btn-ghost" id="btnYtPoll">Refresh</button>
          </div>
          ${v.configured && noVideo ? '<div style="font-size:12px;color:var(--muted);margin-top:8px;">Turn on RTMP Streaming below to send video before restarting the broadcast.</div>' : ''}
          ${yt.last_error ? `<div style="font-size:13px;color:var(--danger);margin-top:8px;word-break:break-word;">${esc(yt.last_error)}</div>` : ''}
          ${v.configured && yt.quota_budget > 0 ? `<div style="font-size:12px;color:var(--muted);margin-top:8px;">API quota used today: ~${yt.quota_used} / ${yt.quota_budget} units (resets midnight Pacific)</div>` : ''}
          <label class="toggle-row" style="margin-top:14px;">
            <span style="font-size:14px;">Auto-restart when broadcast stops</span>
            <span class="toggle"><input type="checkbox" id="chkYtAuto" ${yt.auto_restart ? 'checked' : ''} ${!v.configured ? 'disabled' : ''}><span class="toggle-slider"></span></span>
          </label>
        </div>

        <div class="card">
          <h2>Stream Output</h2>
          <div class="tile-grid-2">
            <button type="button" class="toggle-tile${rtmp.enabled ? ' on' : ''}" id="btnRtmpToggle">
              <div class="tile-icon">${ICONS.broadcast}</div>
              <div class="tile-body">
                <div class="tile-title">RTMP Streaming</div>
                <div class="tile-sub">${rtmp.enabled ? 'Broadcasting H.264 stream' : 'Encoder active · RTMP off'}</div>
              </div>
              <span class="pill-badge${rtmp.enabled ? ' on' : ''}">${rtmp.enabled ? 'ON' : 'OFF'}</span>
            </button>
            <div class="status-tile${rtmp.enabled ? ' clickable' : ''}" id="tileRtmpStatus">
              <div class="tile-icon">${ICONS.video}</div>
              <div class="tile-body">
                <div class="tile-title">Stream Status</div>
                <div class="tile-sub">${rtmp.enabled ? 'Click to reconnect' : 'RTMP output off'}</div>
              </div>
              <span class="status-val ${statusCls}">${esc(rtmp.status || 'Off')}</span>
            </div>
          </div>

          <div class="form-grid" style="margin-bottom:12px;">
            <div class="field field-full">
              <label class="flabel" for="inRtmpUrl">RTMP Server URL</label>
              <input id="inRtmpUrl" type="text" value="${esc(rtmp.url || 'rtmp://a.rtmp.youtube.com/live2')}" placeholder="rtmp://a.rtmp.youtube.com/live2" autocomplete="off" spellcheck="false">
            </div>
            <div class="field field-full">
              <label class="flabel" for="inRtmpKey">Stream Key</label>
              <div style="display:flex;gap:8px;">
                <input id="inRtmpKey" type="${state.showStreamKey ? 'text' : 'password'}" placeholder="${rtmp.has_stream_key ? SECRET_PLACEHOLDER : 'xxxx-xxxx-xxxx-xxxx-xxxx'}" autocomplete="new-password" spellcheck="false" style="flex:1;">
                <button type="button" class="btn btn-ghost" id="btnShowKey">${state.showStreamKey ? 'Hide' : 'Show'}</button>
              </div>
            </div>
            <div class="field">
              <label class="flabel" for="selRes">Output Resolution</label>
              <select id="selRes">
                ${!curResMatch ? `<option value="custom" selected>Current: ${curW}×${curH} @ ${curFps}fps</option>` : ''}
                ${YT_RESOLUTIONS.map(r => `<option value="${r.width}x${r.height}@${r.fps}" ${curResMatch && curResMatch.label === r.label ? 'selected' : ''}>${r.label}</option>`).join('')}
              </select>
            </div>
            <div class="field">
              <label class="flabel" for="selBitrate">Video Bitrate</label>
              <select id="selBitrate">
                ${!curBrMatch ? `<option value="${curBr}" selected>Current: ${(curBr / 1000).toFixed(1)} Mbps</option>` : ''}
                ${YT_BITRATES.map(b => `<option value="${b.kbps}" ${curBrMatch && curBrMatch.kbps === b.kbps ? 'selected' : ''}>${b.label}</option>`).join('')}
              </select>
            </div>
            <div class="field field-full">
              <label class="flabel" for="selAudio">Audio Track</label>
              <select id="selAudio">
                <option value="0" ${(rtmp.audio_mode ?? 0) === 0 ? 'selected' : ''}>Silent AAC (Required by YouTube)</option>
                <option value="1" ${rtmp.audio_mode === 1 ? 'selected' : ''}>None (Video Only)</option>
              </select>
            </div>
          </div>
          <button type="button" class="btn btn-primary" id="btnSaveRtmp">Save Stream Settings</button>
        </div>

        <div class="card">
          <h2>OAuth Credentials</h2>
          <div class="form-grid" style="margin-bottom:12px;">
            <div class="field field-full">
              <label class="flabel" for="inYtClientId">Client ID</label>
              <input id="inYtClientId" type="text" value="${esc(ytCfg.client_id || '')}" placeholder="xxxxxx.apps.googleusercontent.com">
            </div>
            <div class="field field-full">
              <label class="flabel" for="inYtClientSecret">Client Secret</label>
              <input id="inYtClientSecret" type="password" placeholder="${ytCfg.has_client_secret ? SECRET_PLACEHOLDER : ''}" autocomplete="new-password">
            </div>
          </div>
          <div style="display:flex;gap:8px;flex-wrap:wrap;">
            <button type="button" class="btn btn-ghost" id="btnSaveYtCreds">Save Credentials</button>
            ${!v.configured
              ? '<button type="button" class="btn btn-primary" id="btnStartAuth">Authorise…</button>'
              : '<button type="button" class="btn btn-danger" id="btnRevokeAuth">Remove Token</button>'}
          </div>
          ${state.authFlow ? `
            <div class="yt-auth-box">
              <div style="font-size:13px;color:var(--muted);margin-bottom:4px;">Open this URL on any device and enter the code:</div>
              <div class="yt-auth-url"><a href="${esc(state.authFlow.verification_url)}" target="_blank" rel="noopener" style="color:var(--accent);">${esc(state.authFlow.verification_url)}</a></div>
              <div class="yt-auth-code">${esc(state.authFlow.user_code)}</div>
              <div style="font-size:12px;color:var(--muted);margin-top:6px;">Waiting for Google approval…</div>
            </div>
          ` : ''}
        </div>

        <div class="card">
          <h2>Setup Instructions</h2>
          <ol style="font-size:13px;color:var(--muted);line-height:1.7;padding-left:18px;">
            <li>Open Google Cloud Console and create a project</li>
            <li>Enable <strong style="color:var(--text);">YouTube Data API v3</strong></li>
            <li>Create OAuth 2.0 credentials — type: <strong style="color:var(--text);">TV and Limited Input</strong></li>
            <li>Enter Client ID and Client Secret above, then click <strong style="color:var(--text);">Save Credentials</strong></li>
            <li>Click <strong style="color:var(--text);">Authorise…</strong> and complete the device flow</li>
          </ol>
        </div>
      </div>
    `;

    // Bind handlers
    document.getElementById('btnYtRestart').onclick = async () => {
      state.restartingBroadcast = true;
      renderYouTubeTab();
      try {
        const d = await apiJson('/api/youtube/restart', { method: 'POST' });
        showToast(d.message || 'Broadcast restart requested', d.ok !== false);
      } catch (e) {
        showToast(e.message || 'Restart failed', false);
      }
      state.restartingBroadcast = false;
      await loadYouTubeStatus();
      renderYouTubeTab();
    };
    document.getElementById('btnYtPoll').onclick = async () => {
      try {
        await apiJson('/api/youtube/poll', { method: 'POST' });
        showToast('Polling YouTube…', true);
        setTimeout(() => loadYouTubeStatus().then(() => { if (state.tab === 'youtube') renderYouTubeTab(); }), 1800);
      } catch (e) { showToast(e.message || 'Poll failed', false); }
    };
    document.getElementById('chkYtAuto').onchange = async (e) => {
      try {
        await apiJson('/api/youtube/auto_restart', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ enabled: e.target.checked }),
        });
        if (state.yt) state.yt.auto_restart = e.target.checked;
        showToast(`Auto-restart ${e.target.checked ? 'enabled' : 'disabled'}`, true);
      } catch (err) {
        showToast(err.message || 'Failed', false);
        renderYouTubeTab();
      }
    };
    document.getElementById('btnRtmpToggle').onclick = async () => {
      const next = !rtmp.enabled;
      try {
        await apiJson('/api/rtmp/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ enabled: next }),
        });
        await loadRtmpConfig();
        await loadState();
        renderYouTubeTab();
        showToast(next ? 'RTMP streaming started' : 'RTMP streaming stopped', true);
      } catch (e) { showToast(e.message || 'Failed', false); }
    };
    if (rtmp.enabled) {
      document.getElementById('tileRtmpStatus').onclick = async () => {
        await apiJson('/api/rtmp/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ restart: true }),
        }).catch(() => {});
        showToast('Reconnecting RTMP…', true);
      };
    }
    document.getElementById('btnShowKey').onclick = () => {
      state.showStreamKey = !state.showStreamKey;
      const inp = document.getElementById('inRtmpKey');
      if (inp) inp.type = state.showStreamKey ? 'text' : 'password';
      document.getElementById('btnShowKey').textContent = state.showStreamKey ? 'Hide' : 'Show';
    };
    document.getElementById('inRtmpKey').addEventListener('input', e => {
      const val = e.target.value.trim();
      if (/^rtmps?:\/\//i.test(val)) {
        const sp = splitRtmp(val);
        document.getElementById('inRtmpUrl').value = sp.server;
        e.target.value = sp.key;
      }
    });
    document.getElementById('btnSaveRtmp').onclick = async () => {
      const body = {
        url: document.getElementById('inRtmpUrl').value.trim(),
        bitrate_kbps: parseInt(document.getElementById('selBitrate').value, 10),
        audio_mode: parseInt(document.getElementById('selAudio').value, 10),
      };
      const key = document.getElementById('inRtmpKey').value.trim();
      if (key) body.stream_key = key;
      const resVal = document.getElementById('selRes').value;
      const m = resVal.match(/^(\d+)x(\d+)@(\d+)$/);
      if (m) {
        body.output_width = parseInt(m[1], 10);
        body.output_height = parseInt(m[2], 10);
        body.output_framerate = parseInt(m[3], 10);
      }
      try {
        await apiJson('/api/rtmp/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(body),
        });
        await loadRtmpConfig();
        renderYouTubeTab();
        showToast('Stream settings saved', true);
      } catch (e) { showToast(e.message || 'Save failed', false); }
    };
    document.getElementById('btnSaveYtCreds').onclick = async () => {
      const body = { client_id: document.getElementById('inYtClientId').value.trim() };
      const sec = document.getElementById('inYtClientSecret').value.trim();
      if (sec) body.client_secret = sec;
      try {
        await apiJson('/api/youtube/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(body),
        });
        await loadYouTubeConfig();
        renderYouTubeTab();
        showToast('OAuth credentials saved', true);
      } catch (e) { showToast(e.message || 'Save failed', false); }
    };
    const btnAuth = document.getElementById('btnStartAuth');
    if (btnAuth) btnAuth.onclick = async () => {
      try {
        const d = await apiJson('/api/youtube/auth/start', { method: 'POST' });
        state.authFlow = d;
        startAuthPoll();
        renderYouTubeTab();
      } catch (e) { showToast(e.message || 'Auth start failed', false); }
    };
    const btnRevoke = document.getElementById('btnRevokeAuth');
    if (btnRevoke) btnRevoke.onclick = async () => {
      if (!confirm('Remove stored YouTube refresh token?')) return;
      try {
        await apiJson('/api/youtube/auth/revoke', { method: 'POST' });
        await loadYouTubeStatus();
        renderYouTubeTab();
        showToast('Token removed', true);
      } catch (e) { showToast(e.message || 'Failed', false); }
    };
  }

  function startAuthPoll() {
    clearInterval(state.authPollTimer);
    state.authPollTimer = setInterval(async () => {
      if (!state.authFlow) { clearInterval(state.authPollTimer); return; }
      try {
        const d = await apiJson('/api/youtube/auth/poll', { method: 'POST' });
        if (d.ok) {
          state.authFlow = null;
          clearInterval(state.authPollTimer);
          showToast('YouTube authorised!', true);
          await loadYouTubeStatus();
          if (state.tab === 'youtube') renderYouTubeTab();
        } else if (!d.pending) {
          state.authFlow = null;
          clearInterval(state.authPollTimer);
          showToast(d.error || 'Authorisation failed', false);
          if (state.tab === 'youtube') renderYouTubeTab();
        }
      } catch (_) {}
    }, 5000);
  }

  // ── Settings Tab (Terrapin on-screen design language migrated to web) ──────
  function renderSettingsTab() {
    const subs = [
      { id: 'cameras', label: 'Cameras & go2rtc', icon: ICONS.camera },
      { id: 'overlays', label: 'Overlays & Display', icon: ICONS.clock },
      { id: 'alerts', label: 'Alerts & Thresholds', icon: ICONS.bell },
      { id: 'homeassistant', label: 'Home Assistant', icon: ICONS.home },
      { id: 'diagnostics', label: 'Diagnostics', icon: ICONS.activity },
    ];
    elContent.innerHTML = `
      <div class="page-wrap settings-content">
        <div class="subnav">
          ${subs.map(s => `<button type="button" class="subnav-btn${state.settingsSub === s.id ? ' active' : ''}" data-sub="${s.id}">${s.icon}<span>${s.label}</span></button>`).join('')}
        </div>
        <div id="settingsBody"></div>
      </div>
    `;
    elContent.querySelectorAll('.subnav-btn').forEach(btn => {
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

  function renderSettingsCameras(container) {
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
          await loadState();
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
          await loadState();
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
          await loadState();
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
        await loadCamerasConfig();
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
        await Promise.all([loadState(), loadCamerasConfig()]);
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

  function renderSettingsDiagnostics(container) {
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
        await Promise.all([loadState(), loadYouTubeStatus(), loadYouTubeConfig(), loadRtmpConfig(), loadCamerasConfig(), loadSettings()]);
      } catch (e) {
        showToast(e.message || 'Import failed', false);
      } finally {
        btnImport.disabled = false;
      }
    };

    const btn = document.getElementById('btnDiagRefresh');
    if (btn) btn.onclick = async () => {
      await Promise.all([loadState(), loadRtmpConfig(), loadCamerasConfig(), loadSettings()]);
      if (state.tab === 'settings' && state.settingsSub === 'diagnostics') {
        renderSettingsDiagnostics(container);
      }
      showToast('Diagnostics refreshed', true);
    };
  }

  // ── Data Loaders ───────────────────────────────────────────────────────────
  async function loadState() {
    const pollGen = state.mutationGen;
    try {
      const d = await apiJson('/api/state');
      if (pollGen !== state.mutationGen || hasPendingLiveSave()) {
        // A user mutation happened while /api/state was in flight; ignore stale overlay fields
        if (state.live) {
          state.live.cameras = (d.cameras || []).map(c => {
            const cur = (state.live.cameras || []).find(x => x.name === c.name);
            return cur ? Object.assign({}, c, {
              pipEnabled: cur.pipEnabled,
              pipSource: cur.pipSource,
              pipCorner: cur.pipCorner,
              pipSizePercent: cur.pipSizePercent,
              pipLabel: cur.pipLabel,
              pipSummary: cur.pipSummary,
            }) : c;
          });
          state.live.activeIndex = d.activeIndex;
          state.live.rtmpEnabled = d.rtmpEnabled;
          state.live.rtmpStatus = d.rtmpStatus;
          state.live.rtmpSending = d.rtmpSending;
          state.live.activityLog = d.activityLog;
          state.live.activityStatus = d.activityStatus;
        } else {
          state.live = d;
        }
        renderYtStrip();
        if (state.tab === 'cameras') {
          updateCameraListDom();
          updatePreviewOverlayDom();
          if (state.sceneTool === 'activity') updateActivityLogPanelDom();
        }
        return;
      }
      state.live = d;
      if (state.pendingCamIndex !== null && d.activeIndex === state.pendingCamIndex) {
        state.pendingCamIndex = null;
      }
      renderYtStrip();
      if (state.tab === 'cameras') {
        updateCameraListDom();
        syncSceneFromLive(pollGen);
        updatePreviewOverlayDom();
        if (state.sceneTool === 'activity') updateActivityLogPanelDom();
      } else if (state.tab === 'settings' && state.settingsSub === 'diagnostics') {
        const ta = document.getElementById('inImportJson');
        const editingImport = ta && (document.activeElement === ta || ta.value.trim().length > 0);
        const b = document.getElementById('settingsBody');
        if (b && !editingImport) renderSettingsDiagnostics(b);
      }
    } catch (_) {}
  }

  async function loadYouTubeStatus() {
    try {
      const prev = state.yt;
      state.yt = await apiJson('/api/youtube/status');
      renderYtStrip();
      if (prev?.starting && !state.yt.starting) {
        if (state.yt.live) showToast('YouTube is live!', true);
        else if (state.yt.last_error) showToast(state.yt.last_error, false);
      }
    } catch (_) {}
  }

  async function loadYouTubeConfig() {
    try {
      state.ytCfg = await apiJson('/api/youtube/config');
      if (state.tab === 'youtube') renderYouTubeTab();
    } catch (_) {}
  }

  async function loadRtmpConfig() {
    try {
      state.rtmp = await apiJson('/api/rtmp/config');
      if (state.tab === 'youtube') renderYouTubeTab();
      else if (state.tab === 'settings' && state.settingsSub === 'diagnostics') {
        const b = document.getElementById('settingsBody');
        if (b) renderSettingsDiagnostics(b);
      }
    } catch (_) {}
  }

  async function loadCamerasConfig() {
    try {
      state.camsCfg = await apiJson('/api/cameras/config');
      if (state.tab === 'settings' && state.settingsSub === 'cameras') {
        const b = document.getElementById('settingsBody');
        if (b) renderSettingsCameras(b);
      }
    } catch (_) {}
  }

  async function loadSettings() {
    try {
      state.settings = await apiJson('/api/settings');
      if (state.tab === 'settings' && state.settingsSub !== 'cameras') {
        renderSettingsTab();
      }
    } catch (_) {}
  }

  function refreshAll() {
    loadState();
    loadYouTubeStatus();
    if (state.tab === 'youtube') { loadYouTubeConfig(); loadRtmpConfig(); }
    if (state.tab === 'settings') { loadCamerasConfig(); loadSettings(); loadRtmpConfig(); }
    fetchScreenFrame();
  }

  // ── Page Visibility & Timers ───────────────────────────────────────────────
  function setHidden(hidden) {
    if (state.hidden === hidden) return;
    state.hidden = hidden;
    if (!hidden) refreshAll();
  }
  document.addEventListener('visibilitychange', () => setHidden(document.hidden));
  for (const ev of ['focus', 'pageshow', 'pointerdown', 'keydown']) {
    window.addEventListener(ev, () => setHidden(false), true);
  }
  window.addEventListener('resize', () => {
    if (state.tab === 'cameras') {
      scaleStyleThumbs(document.getElementById('sceneInspector'));
    }
  });

  renderMain();
  refreshAll();

  setInterval(() => { if (!state.hidden) loadState(); }, 2500);
  setInterval(() => { if (!state.hidden) loadYouTubeStatus(); }, 3000);
  setInterval(() => { if (!state.hidden) fetchScreenFrame(); }, 900);
  setInterval(() => {
    if (!state.hidden) {
      renderYtStrip();
      updateConnBanner();
      if (state.tab === 'cameras') updatePreviewOverlayDom();
    }
  }, 1000);
})();
