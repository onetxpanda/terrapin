// Shared state, formatting helpers, API transport, and shell DOM primitives.
export const dom = {
  connBanner: null,
  connStale: null,
  liveCamSelect: null,
  ytStrip: null,
  content: null,
  modalRoot: null,
  toastRoot: null,
};

// Populated by app.js during boot to avoid circular module imports.
export const appActions = {
  switchTab: () => {},
  refreshAll: () => {},
  loadState: () => Promise.resolve(),
  loadYouTubeStatus: () => Promise.resolve(),
  loadYouTubeConfig: () => Promise.resolve(),
  loadRtmpConfig: () => Promise.resolve(),
  loadCamerasConfig: () => Promise.resolve(),
  loadSettings: () => Promise.resolve(),
  selectCamera: () => Promise.resolve(),
  updatePreviewOverlayDom: () => {},
  isEditingOffline: () => false,
};

export const BASE = (window.INGRESS_PATH || '').replace(/\/$/, '');
export const EMBED = !!window.EMBED_MODE;
export const SECRET_PLACEHOLDER = 'Saved — type to replace';

export const YT_RESOLUTIONS = [
  { label: '720p30',  width: 1280, height: 720,  fps: 30 },
  { label: '720p60',  width: 1280, height: 720,  fps: 60 },
  { label: '1080p30', width: 1920, height: 1080, fps: 30 },
  { label: '1080p60', width: 1920, height: 1080, fps: 60 },
  { label: '1440p30', width: 2560, height: 1440, fps: 30 },
  { label: '1440p60', width: 2560, height: 1440, fps: 60 },
  { label: '4K30',    width: 3840, height: 2160, fps: 30 },
];
export const YT_BITRATES = [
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
export const ICONS = {
  camera: '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M14.5 4h-5L7 7H4a2 2 0 0 0-2 2v9a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2V9a2 2 0 0 0-2-2h-3l-2.5-3z"/><circle cx="12" cy="13" r="3"/></svg>',
  layout: '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="3" width="18" height="18" rx="2"/><line x1="3" y1="9" x2="21" y2="9"/><line x1="9" y1="21" x2="9" y2="9"/></svg>',
  youtube: '<svg width="20" height="18" viewBox="0 0 24 24"><path fill="#FF0000" d="M23.5 6.2a3 3 0 0 0-2.1-2.1C19.5 3.6 12 3.6 12 3.6s-7.5 0-9.4.5A3 3 0 0 0 .5 6.2 31.6 31.6 0 0 0 0 12a31.6 31.6 0 0 0 .5 5.8 3 3 0 0 0 2.1 2.1C4.5 20.4 12 20.4 12 20.4s7.5 0 9.4-.5a3 3 0 0 0 2.1-2.1A31.6 31.6 0 0 0 24 12a31.6 31.6 0 0 0-.5-5.8z"/><polygon fill="#fff" points="9.6,15.6 15.8,12 9.6,8.4"/></svg>',
  settings: '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg>',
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
export function esc(s) {
  return String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
}
export function fmtDuration(sec) {
  const diff = Math.max(0, Math.floor(sec));
  if (diff < 60) return `${diff}s`;
  const s = diff % 60;
  if (diff < 3600) return `${Math.floor(diff / 60)}m ${s}s`;
  const h = Math.floor(diff / 3600), m = Math.floor((diff % 3600) / 60);
  if (diff < 86400) return `${h}h ${m}m ${s}s`;
  const d = Math.floor(diff / 86400), rh = Math.floor((diff % 86400) / 3600), rm = Math.floor((diff % 3600) / 60);
  return `${d}d ${rh}h ${rm}m ${s}s`;
}
export function fmtTime(iso) {
  if (!iso) return '';
  const d = new Date(iso);
  return isNaN(d) ? '' : d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
}
export function fmtElapsed(iso) {
  if (!iso) return '';
  const d = new Date(iso);
  return isNaN(d) ? '' : fmtDuration((Date.now() - d.getTime()) / 1000);
}
export function wifiBars(rssi) {
  if (!rssi || rssi < -85) return 0;
  if (rssi < -75) return 1;
  if (rssi < -67) return 2;
  if (rssi < -55) return 3;
  return 4;
}
export function wifiLabel(bars) {
  return ['No signal', 'Weak', 'Fair', 'Good', 'Excellent'][bars] || 'No signal';
}
export function luxLabel(lux) {
  if (lux >= 500) return 'Bright';
  if (lux >= 100) return 'Indoor';
  if (lux >= 20) return 'Dim';
  return 'Dark';
}
export function splitRtmp(url) {
  const u = (url || '').trim();
  const i = u.lastIndexOf('/');
  if (i < 0 || i <= u.indexOf('://') + 2) return { server: u, key: '' };
  return { server: u.slice(0, i), key: u.slice(i + 1) };
}

// ── App State ──────────────────────────────────────────────────────────────
export const state = {
  tab: 'cameras',          // 'cameras' | 'settings'
  settingsSub: 'cameras',  // 'cameras' | 'stream' | 'homeassistant' | 'diagnostics' | 'hardware'
  settingsGo2rtcOpen: false,
  settingsImportOpen: false,
  settingsOauthOpen: null, // null = auto (open if unconfigured, closed if authorised)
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

  maskModal: null,         // { cameraKey, streamName, title, enabled, inverted, zones: [], selectedIdx: -1 }
  editCamKey: '',          // camera.name currently selected for layout editing (NEVER switches live stream)
  selectedSlot: 'top-left',// fixed slot ID or 'ticker-bar' | 'tortoise-bubble' | 'tortoise-tag'
  editRefCam: '',
  editRefUrl: null,
  editRefFetching: false,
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
export function noteConn(ok) {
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
      appActions.refreshAll();
    }
  }
}

export async function apiFetch(path, opts) {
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

export async function apiJson(path, opts) {
  const r = await apiFetch(path, opts);
  const data = await r.json().catch(() => ({}));
  if (!r.ok) throw new Error(data.error || data.message || `HTTP ${r.status}`);
  return data;
}

export function showToast(msg, ok = true) {
  state.toast = { msg, ok };
  clearTimeout(state.toastTimer);
  renderToast();
  state.toastTimer = setTimeout(() => {
    state.toast = null;
    renderToast();
  }, 3200);
}

// ── YouTube status view logic (exact ha-rtsp-switcher parity) ──────────────
export function ytView(yt) {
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

export function renderHealthWarn(yt) {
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


export function updateConnBanner() {
  const lost = state.connFailures >= 2;
  dom.connBanner.style.display = lost ? 'block' : 'none';
  if (lost) {
    dom.connBanner.textContent = `Lost connection to Terrapin — retrying… Showing last known state from ${fmtDuration((Date.now() - state.lastOkAt) / 1000)} ago.`;
  }
  dom.connStale.classList.toggle('lost', lost);
}

export function renderToast() {
  if (!state.toast) { dom.toastRoot.innerHTML = ''; return; }
  dom.toastRoot.innerHTML = `<div class="toast ${state.toast.ok ? 'toast-ok' : 'toast-err'}">${esc(state.toast.msg)}</div>`;
}

export function renderYtStrip() {
  const yt = state.yt;
  if (!yt) {
    if (dom.ytStrip.dataset.sig !== 'empty') {
      dom.ytStrip.dataset.sig = 'empty';
      dom.ytStrip.className = 'yt-strip s-idle';
      dom.ytStrip.innerHTML = '';
    }
    return;
  }
  const v = ytView(yt);
  dom.ytStrip.className = `yt-strip ${v.stripCls}`;
  const onStreamSettings = state.tab === 'settings' && state.settingsSub === 'stream';
  let leftHtml;
  let btnId = '';
  let btnText = '';
  if (!v.configured) {
    const rtmpBadge = state.live?.rtmpEnabled
      ? `<span class="yt-status-badge ${state.live.rtmpStatus === 'Live' ? 'live' : 'idle'}">RTMP: ${esc(state.live.rtmpStatus)}</span>`
      : '';
    leftHtml = `${rtmpBadge}<span class="yt-strip-note">YouTube not set up</span>`;
    if (!EMBED && !onStreamSettings) { btnId = 'btnStripSetup'; btnText = 'Set up →'; }
  } else {
    leftHtml = `
      <span class="yt-status-badge ${v.badge.cls}">${esc(v.badge.label)}</span>
      ${v.notes.map(n => `<span class="${n.kind === 'err' ? 'yt-health-err' : 'yt-strip-time'}">${esc(n.text)}</span>`).join('')}
      ${v.showHealth ? renderHealthWarn(yt) : ''}
    `;
    if (!EMBED && !onStreamSettings) { btnId = 'btnStripStream'; btnText = 'Stream Settings →'; }
  }
  const btnSig = `${btnId}:${btnText}`;
  if (dom.ytStrip.dataset.btnSig !== btnSig) {
    dom.ytStrip.dataset.btnSig = btnSig;
    dom.ytStrip.innerHTML = `
      <div class="yt-strip-left" id="ytStripLeft"></div>
      ${btnId ? `<button type="button" class="btn btn-link btn-small" id="${btnId}">${btnText}</button>` : ''}
    `;
    if (btnId) {
      const btn = document.getElementById(btnId);
      if (btn) btn.onclick = () => appActions.switchTab('settings', 'stream');
    }
  }
  const leftEl = document.getElementById('ytStripLeft');
  if (leftEl && leftEl.dataset.sig !== leftHtml) {
    leftEl.dataset.sig = leftHtml;
    leftEl.innerHTML = leftHtml;
  }
}


// ── Screen.jpg preloader ───────────────────────────────────────────────────
export async function fetchScreenFrame() {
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
      const refImg = document.getElementById('layoutRefImg');
      if (refImg && !appActions.isEditingOffline()) refImg.src = url;
      const maskImg = document.getElementById('maskPreviewImg');
      if (maskImg && state.maskModal && !state.maskModal.streamName) maskImg.src = url;
      if (prevUrl) setTimeout(() => URL.revokeObjectURL(prevUrl), 500);
      appActions.updatePreviewOverlayDom();
    }
  } catch (_) {
  } finally {
    state.screenFetching = false;
  }
}

