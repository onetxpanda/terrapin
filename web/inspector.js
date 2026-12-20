import {
  BASE, EMBED, ICONS, state, dom, esc, fmtDuration, apiFetch, apiJson,
  showToast, fetchScreenFrame, appActions,
} from "./core.js";
import { openMaskModal } from "./masks.js";

// ── Constants & Slot Metadata ──────────────────────────────────────────────
const CORNERS_6 = ['top-left', 'top-right', 'mid-left', 'mid-right', 'bottom-left', 'bottom-right'];
const ALL_GRID_8 = ['top-left', 'top-center', 'top-right', 'mid-left', 'mid-right', 'bottom-left', 'bottom-center', 'bottom-right'];
const BANNER_SLOTS = [...ALL_GRID_8, 'top-full', 'bottom-full'];

const SLOT_META = {
  'top-left':      { label: 'Top-Left',      short: 'TL',    kind: 'fixed' },
  'top-center':    { label: 'Top-Center',    short: 'TC',    kind: 'fixed' },
  'top-right':     { label: 'Top-Right',     short: 'TR',    kind: 'fixed' },
  'mid-left':      { label: 'Mid-Left',      short: 'ML',    kind: 'fixed' },
  'mid-right':     { label: 'Mid-Right',     short: 'MR',    kind: 'fixed' },
  'bottom-left':   { label: 'Bottom-Left',   short: 'BL',    kind: 'fixed' },
  'bottom-center': { label: 'Bottom-Center', short: 'BC',    kind: 'fixed' },
  'bottom-right':  { label: 'Bottom-Right',  short: 'BR',    kind: 'fixed' },
  'top-full':      { label: 'Top Row (Full Width)',    short: 'Top Full', kind: 'fixed' },
  'bottom-full':   { label: 'Bottom Row (Full Width)', short: 'Bot Full', kind: 'fixed' },
  'ticker-bar':    { label: 'Bottom Strip',            short: 'Strip',    kind: 'strip' },
  'tortoise-bubble': { label: 'Thought / Speech Bubble', short: 'Bubble', kind: 'dynamic', scope: 'Dynamic · House Cam' },
  'tortoise-tag':    { label: 'Shell Temp Tag',          short: 'Temp',   kind: 'dynamic', scope: 'Dynamic · Tracks Tortoise' },
};

const OVERLAY_META = {
  hud:         { name: 'Habitat HUD',           short: 'HUD',    scope: 'Shared',     slots: CORNERS_6 },
  pip:         { name: 'Picture-in-Picture',    short: 'PiP',    scope: 'Per Camera', slots: ALL_GRID_8 },
  banner:      { name: 'Breaking News Banner',  short: 'Banner', scope: 'Per Camera', slots: BANNER_SLOTS },
  activity:    { name: 'Activity Log',          short: 'Log',    scope: 'Shared',     slots: CORNERS_6 },
  bio:         { name: 'Bio / Facts Card',      short: 'Facts',  scope: 'Shared',     slots: CORNERS_6 },
  countdown:   { name: 'Countdown Timer',       short: 'Timer',  scope: 'Shared',     slots: ALL_GRID_8 },
  watermark:   { name: 'Channel Watermark',     short: 'Logo',   scope: 'Shared',     slots: CORNERS_6 },
  ticker:      { name: 'Scrolling Ticker',      short: 'Ticker', scope: 'Shared',     slots: ['ticker-bar'] },
  bubble:      { name: 'Thought / Speech Bubble', short: 'Bubble', scope: 'Dynamic · House Cam', slots: ['tortoise-bubble'] },
  tortoiseTag: { name: 'Shell Temp Tag',        short: 'Temp Tag', scope: 'Dynamic · Tracks Tortoise', slots: ['tortoise-tag'] },
};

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
    color: '#FB7185', bg: 'rgba(251,113,133,0.16)', border: 'rgba(251,113,133,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><g fill="#FB7185"><ellipse cx="0" cy="-14" rx="9" ry="13"/><ellipse cx="13" cy="-4" rx="9" ry="13" transform="rotate(72 13 -4)"/><ellipse cx="8" cy="12" rx="9" ry="13" transform="rotate(144 8 12)"/><ellipse cx="-8" cy="12" rx="9" ry="13" transform="rotate(216 -8 12)"/><ellipse cx="-13" cy="-4" rx="9" ry="13" transform="rotate(288 -13 -4)"/></g><circle cx="0" cy="0" r="6" fill="#BE123C"/><line x1="0" y1="0" x2="10" y2="-13" stroke="#FDE047" stroke-width="2.6" stroke-linecap="round"/><circle cx="11" cy="-14" r="3" fill="#FEF08A"/></svg>',
  },
  clover: {
    color: '#4ADE80', bg: 'rgba(74,222,128,0.16)', border: 'rgba(74,222,128,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><path d="M0 4 Q3 18 12 26" fill="none" stroke="#22C55E" stroke-width="3.6" stroke-linecap="round"/><g><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#4ADE80" transform="rotate(-135)"/><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#22C55E" transform="rotate(-45)"/><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#4ADE80" transform="rotate(45)"/><path d="M0 0 C-11 -6 -13 -21 -2 -22 C0 -18 0 -18 2 -22 C13 -21 11 -6 0 0Z" fill="#22C55E" transform="rotate(135)"/></g><circle cx="0" cy="0" r="3.2" fill="#BBF7D0"/></svg>',
  },
  lettuce: {
    color: '#86EFAC', bg: 'rgba(134,239,172,0.16)', border: 'rgba(134,239,172,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><path d="M-4 22 C-24 14 -27 -8 -14 -19 C-8 -25 2 -20 4 -10 C6 4 2 16 -4 22Z" fill="#22C55E"/><path d="M4 22 C24 14 27 -6 15 -18 C8 -25 -2 -18 -4 -8 C-6 4 -2 16 4 22Z" fill="#4ADE80"/><path d="M0 24 C-14 16 -14 -14 0 -24 C14 -14 14 16 0 24Z" fill="#86EFAC"/><path d="M0 22 L0 -14" stroke="#ECFDF5" stroke-width="2.6" stroke-linecap="round"/></svg>',
  },
  cactus: {
    color: '#34D399', bg: 'rgba(52,211,153,0.16)', border: 'rgba(52,211,153,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><rect x="-6.5" y="-22" width="13" height="46" rx="6.5" fill="#10B981"/><path d="M-6 2 L-16 2 Q-20 2 -20 -3 L-20 -11" fill="none" stroke="#34D399" stroke-width="7.5" stroke-linecap="round"/><path d="M6 -3 L16 -3 Q20 -3 20 -8 L20 -16" fill="none" stroke="#34D399" stroke-width="7.5" stroke-linecap="round"/><circle cx="0" cy="-23" r="4" fill="#FB7185"/></svg>',
  },
  tortoise: {
    color: '#FBBF24', bg: 'rgba(251,191,36,0.16)', border: 'rgba(251,191,36,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><ellipse cx="-12" cy="14" rx="5" ry="6" fill="#65A30D"/><ellipse cx="10" cy="14" rx="5" ry="6" fill="#65A30D"/><circle cx="21" cy="3" r="7" fill="#84CC16"/><circle cx="23.5" cy="1" r="1.6" fill="#0F172A"/><path d="M-20 10 C-20 -16 14 -16 14 10 Z" fill="#D97706"/><path d="M-14 10 C-14 -9 8 -9 8 10 Z" fill="#FBBF24"/><rect x="-22" y="8" width="38" height="5" rx="2.5" fill="#92400E"/></svg>',
  },
  strawberry: {
    color: '#F87171', bg: 'rgba(248,113,113,0.16)', border: 'rgba(248,113,113,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><path d="M0 24 C-18 14 -21 -8 -10 -14 C-4 -17 4 -17 10 -14 C21 -8 18 14 0 24Z" fill="#EF4444"/><path d="M-12 -14 L0 -10 L12 -14 L6 -21 L0 -16 L-6 -21 Z" fill="#22C55E"/><g fill="#FEF08A"><circle cx="-6" cy="-4" r="1.6"/><circle cx="6" cy="-4" r="1.6"/><circle cx="0" cy="3" r="1.6"/><circle cx="-7" cy="8" r="1.6"/><circle cx="7" cy="8" r="1.6"/><circle cx="0" cy="14" r="1.6"/></g></svg>',
  },
  sun: {
    color: '#FCD34D', bg: 'rgba(252,211,77,0.16)', border: 'rgba(252,211,77,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><g stroke="#FBBF24" stroke-width="3.4" stroke-linecap="round"><line x1="0" y1="-25" x2="0" y2="-19"/><line x1="0" y1="19" x2="0" y2="25"/><line x1="-25" y1="0" x2="-19" y2="0"/><line x1="19" y1="0" x2="25" y2="0"/><line x1="-18" y1="-18" x2="-13.5" y2="-13.5"/><line x1="13.5" y1="13.5" x2="18" y2="18"/><line x1="18" y1="-18" x2="13.5" y2="-13.5"/><line x1="-13.5" y1="13.5" x2="-18" y2="18"/></g><circle cx="0" cy="0" r="13" fill="#FCD34D"/></svg>',
  },
  bath: {
    color: '#38BDF8', bg: 'rgba(56,189,248,0.16)', border: 'rgba(56,189,248,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><path d="M0 -24 C14 -4 18 4 18 11 C18 20 10 25 0 25 C-10 25 -18 20 -18 11 C-18 4 -14 -4 0 -24Z" fill="#38BDF8"/><path d="M-7 10 C-7 15 -3 18 2 18" fill="none" stroke="#E0F2FE" stroke-width="3" stroke-linecap="round"/></svg>',
  },
  moon: {
    color: '#A5B4FC', bg: 'rgba(165,180,252,0.16)', border: 'rgba(165,180,252,0.44)',
    svg: '<svg viewBox="-32 -32 64 64"><path d="M8 -20 C-8 -20 -20 -8 -20 6 C-20 18 -8 24 6 22 C13 21 18 17 21 12 C12 14 2 8 1 -2 C0 -10 4 -16 8 -20Z" fill="#A5B4FC"/><circle cx="14" cy="-12" r="2.6" fill="#E0E7FF"/><circle cx="21" cy="-2" r="1.8" fill="#E0E7FF"/></svg>',
  },
};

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

// ── Camera Helpers (Live On-Air vs. Editing Layout) ───────────────────────
function liveCameraInfo() {
  const cams = state.live?.cameras || [];
  const idx = state.pendingCamIndex ?? state.live?.activeIndex;
  return cams.find(c => c.index === idx) || cams[0] || null;
}

function editCameraInfo() {
  const cams = state.live?.cameras || [];
  if (!cams.length) return null;
  if (state.editCamKey) {
    const found = cams.find(c => c.name === state.editCamKey);
    if (found) return found;
  }
  const liveCam = liveCameraInfo();
  if (liveCam) {
    state.editCamKey = liveCam.name;
    return liveCam;
  }
  state.editCamKey = cams[0].name;
  return cams[0];
}

export function isEditingOffline() {
  const liveCam = liveCameraInfo();
  const editCam = editCameraInfo();
  return !!(liveCam && editCam && liveCam.name !== editCam.name);
}

// ── Stage Image: Live Composited Stream when On Air, Raw Frame when Offline ──
export async function refreshEditRefFrame(force = false) {
  if (EMBED || state.hidden) return;
  const img = document.getElementById('layoutRefImg');
  if (!isEditingOffline()) {
    if (img && state.lastScreenUrl && img.src !== state.lastScreenUrl) {
      img.src = state.lastScreenUrl;
    }
    fetchScreenFrame();
    return;
  }
  if (state.editRefFetching) return;
  const editCam = editCameraInfo();
  if (!editCam) return;
  const stream = editCam.streamName || '';
  if (!stream) {
    fetchScreenFrame();
    return;
  }
  if (!force && state.editRefCam === stream && state.editRefUrl && state.tab !== 'cameras') return;
  state.editRefFetching = true;
  try {
    const r = await apiFetch(`/api/raw-frame.jpg?src=${encodeURIComponent(stream)}&t=${Date.now()}`, { cache: 'no-store' });
    if (r.status === 200) {
      const blob = await r.blob();
      const url = URL.createObjectURL(blob);
      const prev = state.editRefUrl;
      state.editRefUrl = url;
      state.editRefCam = stream;
      const curImg = document.getElementById('layoutRefImg');
      if (curImg && isEditingOffline()) {
        curImg.src = url;
      }
      if (prev) setTimeout(() => URL.revokeObjectURL(prev), 500);
    }
  } catch (_) {
  } finally {
    state.editRefFetching = false;
  }
}

// ── Banner Mini-Card Renderer ─────────────────────────────────────────────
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
    return `<div class="bn-prev-card-occasion"><div class="imed" style="background:${ic.bg};border-color:${ic.border};">${ic.svg}</div><div class="tcol"><div class="klbl" style="color:${ic.color};">${esc(kicker)}</div><div class="hl">${esc(hl)}</div>${sl ? `<div class="sl">${esc(sl)}</div>` : ''}</div></div>`;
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

export function scaleStyleThumbs(rootEl) {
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

function isDefaultKicker(val) {
  const up = (val || '').trim().toUpperCase();
  if (!up) return true;
  return Object.values(BN_DEFAULT_KICKERS).includes(up) || Object.values(BN_ICON_KICKERS).includes(up);
}

// ── Scene Draft Management ────────────────────────────────────────────────
function getSavedBnPos(camKey) {
  const bn = state.live?.breakingNews;
  const map = bn?.cameraPositions || {};
  if (camKey && map[camKey]) {
    const entry = map[camKey];
    return (typeof entry === 'object' && entry.mode) ? entry.mode : String(entry);
  }
  return bn?.defaultPosition || 'bottom-full';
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
    hudCorner: hud.hudCorner || state.live?.hudCorner || 'top-left',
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
  const cam = editCameraInfo();
  const camKey = cam?.name || '';
  if (force || !state.sceneDraft || state.sceneDraftCam !== camKey) {
    state.sceneDraftCam = camKey;
    state.sceneDraft = buildSceneDraftFromLive(cam);
    state.lastLiveDraftSig = JSON.stringify(state.sceneDraft);
    state.bnStyleMenuOpen = false;
  }
  return state.sceneDraft;
}

export function hasPendingLiveSave() {
  return state.liveSaving > 0 || Object.keys(state.liveSaveTimers || {}).length > 0;
}

export function syncSceneFromLive(pollGen) {
  if (EMBED) return;
  if (typeof pollGen === 'number' && pollGen !== state.mutationGen) return;
  const cam = editCameraInfo();
  const camKey = cam?.name || '';
  if (!state.sceneDraft || state.sceneDraftCam !== camKey) {
    ensureSceneDraft(true);
    renderLayoutBody();
    refreshEditRefFrame(true);
    return;
  }
  if (hasPendingLiveSave()) {
    updateOfflineBannerDom();
    updateLiveStatusBar();
    return;
  }
  const nextDraft = buildSceneDraftFromLive(cam);
  const sig = JSON.stringify(nextDraft);
  if (sig === state.lastLiveDraftSig) {
    updateOfflineBannerDom();
    updateLiveStatusBar();
    return;
  }
  const ae = document.activeElement;
  const isTextControl = ae && ae.closest && ae.closest('#slotEditorPanel') && (
    ae.tagName === 'TEXTAREA' ||
    ae.tagName === 'SELECT' ||
    (ae.tagName === 'INPUT' && ae.type !== 'checkbox' && ae.type !== 'radio' && ae.type !== 'button')
  );
  if (isTextControl || state.bnStyleMenuOpen) {
    updateOfflineBannerDom();
    updateLiveStatusBar();
    return;
  }
  state.sceneDraft = nextDraft;
  state.lastLiveDraftSig = sig;
  renderLayoutBody();
}

// ── Slot Occupancy Queries ────────────────────────────────────────────────
function overlaySlot(d, id) {
  if (!d) return null;
  const w = d.widgets || {};
  switch (id) {
    case 'hud':         return d.hud.showEnvironmentalOverlay ? (d.hud.hudCorner || 'top-left') : null;
    case 'pip':         return (d.pip.enabled && d.pip.sourceStream) ? (d.pip.corner || 'top-right') : null;
    case 'banner':      return d.banner.enabled ? (d.banner.position || 'bottom-full') : null;
    case 'activity':    return w.activity?.enabled ? (w.activity.corner || 'bottom-left') : null;
    case 'bio':         return w.bio?.enabled ? (w.bio.corner || 'bottom-right') : null;
    case 'countdown':   return w.countdown?.enabled ? (w.countdown.position || 'top-center') : null;
    case 'watermark':   return w.watermark?.enabled ? (w.watermark.corner || 'top-right') : null;
    case 'ticker':      return w.ticker?.enabled ? 'ticker-bar' : null;
    case 'bubble':      return w.bubble?.enabled ? 'tortoise-bubble' : null;
    case 'tortoiseTag': return d.hud.showTortoiseTag ? 'tortoise-tag' : null;
    default:            return null;
  }
}

function occupantOfSlot(d, slotId) {
  if (!d) return null;
  for (const id of Object.keys(OVERLAY_META)) {
    if (overlaySlot(d, id) === slotId) return id;
  }
  return null;
}

function occupantsInRow(d, rowPrefix) {
  const out = [];
  const slots = rowPrefix === 'top'
    ? ['top-left', 'top-center', 'top-right', 'top-full']
    : ['bottom-left', 'bottom-center', 'bottom-right', 'bottom-full'];
  for (const id of Object.keys(OVERLAY_META)) {
    const s = overlaySlot(d, id);
    if (s && slots.includes(s)) out.push(id);
  }
  return out;
}

function overlaySummary(d, id) {
  const w = d.widgets || {};
  if (id === 'hud') {
    const parts = [];
    if (d.hud.showHudHeader) parts.push('Header');
    if (d.hud.showTimeOverlay) parts.push('Clock');
    if (d.hud.showYardForecast) parts.push('Weather');
    return parts.length ? parts.join(' · ') : 'Compact';
  }
  if (id === 'pip') {
    const src = (state.live?.allStreams || []).find(s => s.name === d.pip.sourceStream);
    const lbl = d.pip.label || src?.title || d.pip.sourceStream || 'Stream';
    return `${lbl} · ${d.pip.sizePercent}%`;
  }
  if (id === 'banner') {
    const st = BN_STYLES.find(s => s.id === d.banner.style)?.name || d.banner.style;
    return d.banner.headline ? `${st} · ${d.banner.headline}` : st;
  }
  if (id === 'activity') {
    const n = (state.live?.activityLog || []).filter(e => e.display !== false).length;
    return `${d.widgets.activity.maxItems} rows · ${n} today`;
  }
  if (id === 'bio') {
    const s = (w.bio?.slides || []).length;
    const liveN = (state.live?.statsSlides || []).length;
    return `${s} slide${s === 1 ? '' : 's'}${liveN ? ` + ${liveN} live` : ''}`;
  }
  if (id === 'countdown') {
    return `${w.countdown?.label || 'Event'} · ${w.countdown?.targetTime || '16:30'}`;
  }
  if (id === 'watermark') {
    return `${w.watermark?.title || 'PICKLE CAM'}${w.watermark?.showStatus ? ' · Live' : ''}`;
  }
  if (id === 'ticker') {
    return `${w.ticker?.badge || 'LIVE'} · ${(w.ticker?.items || []).length} lines`;
  }
  if (id === 'bubble') {
    return w.bubble?.text || 'Tracks Pickle';
  }
  if (id === 'tortoiseTag') {
    return d.hud.showTortoiseBox ? 'Temp + Debug Box' : 'Tracks shell temp';
  }
  return '';
}

// ── Live Persistence Helpers ──────────────────────────────────────────────
function updateLiveStatusBar(overrideMsg) {
  const statusEl = document.getElementById('studioApplyStatus');
  if (!statusEl) return;
  const cam = editCameraInfo();
  const camLabel = cam ? (cam.title || cam.name) : 'Camera';
  let nextHtml;
  if (overrideMsg) {
    nextHtml = `<span class="apply-dot edit"></span><span>${esc(overrideMsg)}</span>`;
  } else if (state.liveSaving > 0) {
    nextHtml = `<span class="apply-dot dirty"></span><span>Saving layout for <strong>${esc(camLabel)}</strong>…</span>`;
  } else {
    nextHtml = `<span class="apply-dot live"></span><span>Changes apply immediately · <strong>${esc(camLabel)}</strong></span>`;
  }
  if (statusEl.dataset.sig === nextHtml) return;
  statusEl.dataset.sig = nextHtml;
  statusEl.innerHTML = nextHtml;
}

function scheduleDebouncedSave(key, fn, delayMs = 450) {
  state.mutationGen++;
  if (state.liveSaveTimers[key]) clearTimeout(state.liveSaveTimers[key]);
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
  updateLiveStatusBar();
  try {
    await fn();
    if (state.sceneDraft) {
      state.lastLiveDraftSig = JSON.stringify(state.sceneDraft);
    }
    if (!isEditingOffline()) {
      setTimeout(() => fetchScreenFrame(), 180);
      setTimeout(() => fetchScreenFrame(), 580);
    } else {
      setTimeout(() => refreshEditRefFrame(false), 350);
    }
  } catch (e) {
    showToast(e.message || 'Update failed', false);
    state.mutationGen++;
    await appActions.loadState();
    ensureSceneDraft(true);
    renderLayoutBody();
  } finally {
    state.liveSaving = Math.max(0, state.liveSaving - 1);
    updateLiveStatusBar();
  }
}

async function saveHudApi() {
  const d = state.sceneDraft;
  const cam = editCameraInfo();
  const res = await apiJson('/api/settings', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({
      cameraKey: cam?.name || state.sceneDraftCam || '',
      overlays: Object.assign({}, d.hud),
    }),
  });
  if (state.live && res && res.overlays) {
    state.live.showEnvironmentalOverlay = !!res.overlays.showEnvironmentalOverlay;
    state.live.hudCorner = res.overlays.hudCorner || 'top-left';
    state.live.avoidTortoiseOverlays = !!res.overlays.avoidTortoiseOverlays;
    state.live.hud = Object.assign({}, state.live.hud || {}, res.overlays);
  }
}

async function savePipApi() {
  const d = state.sceneDraft;
  const cam = editCameraInfo();
  const camKey = cam?.name || state.sceneDraftCam;
  if (!camKey) return;
  cancelDebouncedSave('pip');
  const res = await apiJson('/api/pip', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({
      cameraKey: camKey,
      enabled: !!d.pip.enabled,
      sourceStream: d.pip.sourceStream || '',
      corner: d.pip.corner || 'top-right',
      sizePercent: d.pip.sizePercent || 24,
      label: d.pip.label || '',
    }),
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
}

async function saveBannerApi() {
  const d = state.sceneDraft;
  const b = d.banner;
  const cam = editCameraInfo();
  const camKey = cam?.name || state.sceneDraftCam;
  cancelDebouncedSave('banner');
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
  const bn = await apiJson('/api/breaking-news', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(payload),
  });
  if (state.live) state.live.breakingNews = bn;
}

async function saveWidgetApi(sectionKey) {
  const d = state.sceneDraft;
  const cam = editCameraInfo();
  cancelDebouncedSave(`widget:${sectionKey}`);
  const patch = {};
  if (cam?.name) patch.cameraKey = cam.name;
  patch[sectionKey] = JSON.parse(JSON.stringify(d.widgets[sectionKey]));
  const res = await apiJson('/api/channel-overlays', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(patch),
  });
  if (state.live) state.live.channelOverlays = res;
}

function commitHudLive() { runLiveSave(saveHudApi); }
function commitPipLive() { runLiveSave(savePipApi); }
function commitBannerLive() {
  const b = state.sceneDraft?.banner;
  if (!b) return;
  if (b.enabled && !(b.headline || '').trim()) return;
  runLiveSave(saveBannerApi);
}
function commitWidgetLive(sectionKey) { runLiveSave(() => saveWidgetApi(sectionKey)); }

async function disableOverlayRaw(d, id) {
  if (id === 'hud') { d.hud.showEnvironmentalOverlay = false; await saveHudApi(); }
  else if (id === 'tortoiseTag') { d.hud.showTortoiseTag = false; await saveHudApi(); }
  else if (id === 'pip') { d.pip.enabled = false; await savePipApi(); }
  else if (id === 'banner') { d.banner.enabled = false; await saveBannerApi(); }
  else if (d.widgets && d.widgets[id]) { d.widgets[id].enabled = false; await saveWidgetApi(id); }
}

async function assignOverlayToSlot(slotId, nextId) {
  const d = state.sceneDraft;
  if (!d) return;
  const cam = editCameraInfo();
  const prevId = occupantOfSlot(d, slotId);

  if (prevId === nextId) return;
  if (nextId === 'none' && !prevId) return;

  // Validate PiP source availability before mutating
  if (nextId === 'pip' && !d.pip.sourceStream) {
    const streams = state.live?.allStreams || [];
    const thermal = streams.find(s => /thermal/i.test(s.name || ''));
    const other = streams.find(s => s.name !== (cam?.streamName || cam?.name));
    const pick = thermal || other || streams[0];
    if (pick && pick.name) {
      d.pip.sourceStream = pick.name;
    } else {
      showToast('No secondary camera stream available for PiP', false);
      renderSlotEditor();
      return;
    }
  }

  // Seed default headline for Banner so 1-click placement succeeds immediately
  let focusBannerHeadline = false;
  if (nextId === 'banner' && !(d.banner.headline || '').trim()) {
    const hist = state.live?.breakingNews?.history || [];
    const firstHist = hist[0];
    d.banner.headline = (typeof firstHist === 'string' ? firstHist : firstHist?.headline) || 'Pickle Update';
    focusBannerHeadline = true;
  }

  await runLiveSave(async () => {
    // Clear existing occupant first so backend conflict checks never return 409
    if (prevId && prevId !== nextId) {
      await disableOverlayRaw(d, prevId);
    }

    if (nextId === 'none') {
      if (slotId === 'top-full') state.selectedSlot = 'top-center';
      else if (slotId === 'bottom-full') state.selectedSlot = 'bottom-center';
      return;
    }

    if (nextId === 'hud') {
      d.hud.hudCorner = slotId;
      d.hud.showEnvironmentalOverlay = true;
      await saveHudApi();
    } else if (nextId === 'tortoiseTag') {
      d.hud.showTortoiseTag = true;
      await saveHudApi();
    } else if (nextId === 'pip') {
      d.pip.corner = slotId;
      d.pip.enabled = true;
      await savePipApi();
    } else if (nextId === 'banner') {
      d.banner.position = slotId;
      d.banner.enabled = true;
      await saveBannerApi();
    } else if (nextId === 'activity') {
      d.widgets.activity.corner = slotId;
      d.widgets.activity.enabled = true;
      await saveWidgetApi('activity');
    } else if (nextId === 'bio') {
      d.widgets.bio.corner = slotId;
      d.widgets.bio.enabled = true;
      await saveWidgetApi('bio');
    } else if (nextId === 'countdown') {
      d.widgets.countdown.position = slotId;
      d.widgets.countdown.enabled = true;
      await saveWidgetApi('countdown');
    } else if (nextId === 'watermark') {
      d.widgets.watermark.corner = slotId;
      d.widgets.watermark.enabled = true;
      await saveWidgetApi('watermark');
    } else if (nextId === 'ticker') {
      d.widgets.ticker.enabled = true;
      await saveWidgetApi('ticker');
    } else if (nextId === 'bubble') {
      d.widgets.bubble.enabled = true;
      await saveWidgetApi('bubble');
    }
  });

  renderLayoutBody();
  if (focusBannerHeadline) {
    const inH = document.getElementById('inSceneBnHeadline');
    if (inH) { inH.focus(); inH.select(); }
  }
}

async function toggleBannerFullWidth(wantFull) {
  const d = state.sceneDraft;
  if (!d) return;
  const curPos = d.banner.position || 'bottom-center';
  const isTop = curPos.startsWith('top-');
  const targetPos = wantFull
    ? (isTop ? 'top-full' : 'bottom-full')
    : (isTop ? 'top-center' : 'bottom-center');

  await runLiveSave(async () => {
    if (wantFull) {
      const others = occupantsInRow(d, isTop ? 'top' : 'bottom').filter(id => id !== 'banner');
      for (const otherId of others) {
        await disableOverlayRaw(d, otherId);
      }
    }
    d.banner.position = targetPos;
    d.banner.enabled = true;
    await saveBannerApi();
  });

  state.selectedSlot = targetPos;
  renderLayoutBody();
}

// ── Activity Log Live List Renderer ───────────────────────────────────────
function activityIconHtml(kind) {
  const def = ACTIVITY_ICONS[kind];
  if (def) return `<span class="act-ev-icon" style="color:${def.color};">${def.svg}</span>`;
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
          ? `<span class="act-ev-badge ${widgetOn ? 'on-air' : 'shown'}" title="${widgetOn ? 'Currently displayed in the overlay widget' : 'Will display when Activity Log overlay is placed'}">${widgetOn ? 'On Air' : 'Display'}</span>`
          : (!isDispFlag
              ? '<span class="act-ev-badge hidden" title="display: false — skipped by the overlay widget">Hidden</span>'
              : `<span class="act-ev-badge aged" title="Older than the ${maxItems}-row widget cap">Older</span>`);
        return `
          <div class="act-ev-row ${cls}">
            ${activityIconHtml(ev.kind || 'info')}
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

export function updateActivityLogPanelDom() {
  const panel = document.getElementById('actLogPanel');
  if (!panel) return;
  const w = state.sceneDraft?.widgets || {};
  const nextHtml = renderActivityLogPanelHtml(w.activity || {});
  if (panel.dataset.sig === nextHtml) return;
  const prevList = panel.querySelector('.act-log-list');
  const prevScroll = prevList ? prevList.scrollTop : 0;
  panel.dataset.sig = nextHtml;
  panel.innerHTML = nextHtml;
  const nextList = panel.querySelector('.act-log-list');
  if (nextList && prevScroll > 0) nextList.scrollTop = prevScroll;
}

// ── Main Layout Tab (or Compact /embed View) ──────────────────────────────
export function renderCamerasTab() {
  if (EMBED) {
    dom.content.innerHTML = `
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

  dom.content.innerHTML = `
    <div class="layout-shell">
      <div class="edit-cam-bar">
        <div class="edit-cam-left">
          <span class="edit-cam-lbl">Editing Layout:</span>
          <div id="cameraList" class="edit-cam-seg"></div>
          <button type="button" class="btn btn-ghost btn-small" id="btnActiveMask" title="Edit privacy blackout masks for this camera">${ICONS.mask}<span>Privacy Masks…</span></button>
        </div>
        <label class="automove-ctrl" title="Automatically shift corner overlays away from Pickle when detected">
          <span>Auto-Move Around Tortoise</span>
          <span class="toggle"><input type="checkbox" id="chkAutoMove" ${state.sceneDraft?.hud?.avoidTortoiseOverlays ? 'checked' : ''}><span class="toggle-slider"></span></span>
        </label>
      </div>

      <div id="offlineBanner" class="offline-banner" style="display:none;"></div>

      <div class="layout-workspace">
        <div class="layout-stage-col">
          <div class="frame-board">
            <img id="layoutRefImg" class="ref-bg" alt="" ${(!isEditingOffline() && state.lastScreenUrl) ? `src="${state.lastScreenUrl}"` : (state.editRefUrl ? `src="${state.editRefUrl}"` : (state.lastScreenUrl ? `src="${state.lastScreenUrl}"` : ''))}>
            <div id="layoutFrameGrid" class="frame-grid"></div>
          </div>

          <div class="dynamic-section">
            <div class="dynamic-label">Dynamic Overlays · Track Tortoise</div>
            <div id="dynamicGrid" class="dynamic-grid"></div>
          </div>

          <div class="studio-apply-bar">
            <div class="studio-apply-status" id="studioApplyStatus"></div>
          </div>
        </div>

        <aside class="slot-editor-panel card" id="slotEditorPanel"></aside>
      </div>
    </div>
  `;

  const maskBtn = document.getElementById('btnActiveMask');
  if (maskBtn) {
    maskBtn.onclick = () => {
      const cam = editCameraInfo();
      if (cam) openMaskModal(cam.name, cam.title || cam.name);
    };
  }

  const chkAuto = document.getElementById('chkAutoMove');
  if (chkAuto) {
    chkAuto.onchange = () => {
      const d = ensureSceneDraft(false);
      d.hud.avoidTortoiseOverlays = chkAuto.checked;
      commitHudLive();
    };
  }

  renderLayoutBody();
  refreshEditRefFrame(true);
}

function renderLayoutBody() {
  if (EMBED) return;
  const d = ensureSceneDraft(false);
  // Keep selectedSlot valid if top-full/bottom-full banner was turned off remotely
  if (state.selectedSlot === 'top-full' && !(d.banner.enabled && d.banner.position === 'top-full')) {
    state.selectedSlot = 'top-center';
  }
  if (state.selectedSlot === 'bottom-full' && !(d.banner.enabled && d.banner.position === 'bottom-full')) {
    state.selectedSlot = 'bottom-center';
  }
  const chkAuto = document.getElementById('chkAutoMove');
  if (chkAuto) chkAuto.checked = !!d.hud.avoidTortoiseOverlays;
  updateCameraListDom();
  updateOfflineBannerDom();
  renderSlotGrid();
  renderDynamicGrid();
  renderSlotEditor();
  updateLiveStatusBar();
}

function updateOfflineBannerDom() {
  const el = document.getElementById('offlineBanner');
  if (!el) return;
  if (!isEditingOffline()) {
    if (el.style.display !== 'none') {
      el.style.display = 'none';
      el.dataset.sig = '';
    }
    return;
  }
  const editCam = editCameraInfo();
  const liveCam = liveCameraInfo();
  const editName = editCam?.title || editCam?.name || 'Camera';
  const liveName = liveCam?.title || liveCam?.name || 'Live Camera';
  const sig = `${editCam?.index}|${editName}|${liveName}`;
  if (el.style.display === 'flex' && el.dataset.sig === sig) return;
  el.dataset.sig = sig;
  el.style.display = 'flex';
  el.innerHTML = `
    <span>Editing <strong>${esc(editName)}</strong> layout — live stream stays on <strong>${esc(liveName)}</strong></span>
    <button type="button" class="btn btn-primary btn-small" id="btnPutOnAir">Put ${esc(editName)} On Air</button>
  `;
  const btn = document.getElementById('btnPutOnAir');
  if (btn && editCam) {
    btn.onclick = () => selectCamera(editCam.index);
  }
}

// ── 16:9 Dotted-Outline Slot Overlay (Transparent Over Live Video) ────────
function renderSlotTileHtml(d, slotId, extraCls = '') {
  const meta = SLOT_META[slotId];
  const occId = occupantOfSlot(d, slotId);
  const occ = occId ? OVERLAY_META[occId] : null;
  const isSel = state.selectedSlot === slotId;
  const cls = `slot-tile${occ ? ' occupied' : ''}${isSel ? ' selected' : ''}${extraCls ? ' ' + extraCls : ''}`;
  const titleAttr = occ
    ? `${meta.label}: ${occ.name} (${overlaySummary(d, occId)}) — click to configure`
    : `${meta.label}: Empty — click to place an overlay`;

  return `
    <button type="button" class="${cls}" data-slot="${slotId}" title="${esc(titleAttr)}">
      ${occ
        ? `<span class="slot-pill is-occ"><span class="slot-pill-z">${esc(meta.short)}</span><span class="slot-pill-n">${esc(occ.short)}</span></span>`
        : `<span class="slot-pill is-empty">${esc(meta.short)}</span>`}
    </button>
  `;
}

function renderSlotGrid() {
  const grid = document.getElementById('layoutFrameGrid');
  if (!grid) return;
  const d = ensureSceneDraft(false);
  const topFull = d.banner.enabled && d.banner.position === 'top-full';
  const botFull = d.banner.enabled && d.banner.position === 'bottom-full';

  const topRow = topFull
    ? renderSlotTileHtml(d, 'top-full', 'full-row')
    : renderSlotTileHtml(d, 'top-left') + renderSlotTileHtml(d, 'top-center') + renderSlotTileHtml(d, 'top-right');

  const midRow =
    renderSlotTileHtml(d, 'mid-left') +
    `<div class="slot-center-open" aria-hidden="true"></div>` +
    renderSlotTileHtml(d, 'mid-right');

  const botRow = botFull
    ? renderSlotTileHtml(d, 'bottom-full', 'full-row')
    : renderSlotTileHtml(d, 'bottom-left') + renderSlotTileHtml(d, 'bottom-center') + renderSlotTileHtml(d, 'bottom-right');

  const stripRow = renderSlotTileHtml(d, 'ticker-bar', 'ticker-row');

  grid.innerHTML = topRow + midRow + botRow + stripRow;
  grid.querySelectorAll('[data-slot]').forEach(btn => {
    btn.onclick = () => {
      state.selectedSlot = btn.dataset.slot;
      state.bnStyleMenuOpen = false;
      renderSlotGrid();
      renderDynamicGrid();
      renderSlotEditor();
    };
  });
}

function renderDynamicGrid() {
  const el = document.getElementById('dynamicGrid');
  if (!el) return;
  const d = ensureSceneDraft(false);
  const bubOn = !!d.widgets?.bubble?.enabled;
  const tagOn = !!d.hud?.showTortoiseTag;
  const boxOn = !!d.hud?.showTortoiseBox;

  const cards = [
    {
      slotId: 'tortoise-bubble',
      title: 'Thought / Speech Bubble',
      sub: bubOn ? (d.widgets.bubble.text || 'Tracks Pickle') : 'Off · tracks Pickle on House cam',
      on: bubOn,
      badge: bubOn ? 'On' : 'Off',
    },
    {
      slotId: 'tortoise-tag',
      title: 'Shell Temp Tag',
      sub: tagOn ? (boxOn ? 'Temp tag + Debug box' : 'Tracks shell temp') : (boxOn ? 'Debug box only' : 'Off · tracks Pickle'),
      on: tagOn || boxOn,
      badge: tagOn ? 'On' : (boxOn ? 'Box' : 'Off'),
    },
  ];

  el.innerHTML = cards.map(c => `
    <button type="button" class="dynamic-row${c.on ? ' occupied' : ''}${state.selectedSlot === c.slotId ? ' selected' : ''}" data-dyn-slot="${c.slotId}">
      <div class="dynamic-meta">
        <div class="slot-name">${c.title}</div>
        <div class="slot-sub">${esc(c.sub)}</div>
      </div>
      <span class="slot-tag${c.on ? ' on' : ''}">${c.badge}</span>
    </button>
  `).join('');

  el.querySelectorAll('[data-dyn-slot]').forEach(btn => {
    btn.onclick = () => {
      state.selectedSlot = btn.dataset.dynSlot;
      state.bnStyleMenuOpen = false;
      renderSlotGrid();
      renderDynamicGrid();
      renderSlotEditor();
    };
  });
}

// ── Single Unified Slot Editor Panel ──────────────────────────────────────
function renderSlotEditor() {
  const panel = document.getElementById('slotEditorPanel');
  if (!panel) return;
  const d = ensureSceneDraft(false);
  const cam = editCameraInfo();
  const camTitle = cam ? (cam.title || cam.name) : 'Camera';
  const slotId = state.selectedSlot || 'top-left';
  const slotMeta = SLOT_META[slotId] || SLOT_META['top-left'];
  const occId = occupantOfSlot(d, slotId);

  // Eligible overlays for this slot
  const eligible = Object.entries(OVERLAY_META)
    .filter(([, m]) => m.slots.includes(slotId))
    .map(([id, m]) => {
      const curSlot = overlaySlot(d, id);
      let label = m.name;
      if (curSlot && curSlot !== slotId) {
        label += ` (move from ${SLOT_META[curSlot]?.label || curSlot})`;
      }
      return { id, label };
    });

  const scopeText = occId
    ? OVERLAY_META[occId].scope
    : (slotMeta.scope || (slotId === 'ticker-bar' ? 'Shared' : 'Empty Slot'));
  const scopeCls = scopeText === 'Per Camera' ? 'per-cam' : (occId ? 'on' : '');

  panel.innerHTML = `
    <div class="slot-picker-box">
      <div class="slot-picker-top">
        <h3>${esc(slotMeta.label)}</h3>
        <span class="slot-tag ${scopeCls}">${esc(scopeText)}</span>
      </div>
      <label class="insp-label" for="selSlotOverlay">${slotMeta.kind === 'dynamic' ? 'Overlay State' : 'Overlay in this slot'}</label>
      <select id="selSlotOverlay" style="margin-top:5px;">
        <option value="none" ${!occId ? 'selected' : ''}>${slotMeta.kind === 'dynamic' ? 'None (Off)' : 'None (Empty)'}</option>
        ${eligible.map(o => `<option value="${o.id}" ${occId === o.id ? 'selected' : ''}>${esc(o.label)}</option>`).join('')}
      </select>
    </div>
    <div id="slotOverlayBody" class="insp-body-inner"></div>
  `;

  const sel = document.getElementById('selSlotOverlay');
  sel.onchange = () => assignOverlayToSlot(slotId, sel.value);

  const body = document.getElementById('slotOverlayBody');
  if (!occId) {
    if (slotId === 'tortoise-tag') {
      renderTortoiseTagSettings(body, d, false);
    } else if (slotId === 'tortoise-bubble') {
      body.innerHTML = `<div class="insp-empty-hint">Pick <strong>Thought / Speech Bubble</strong> above to place a live caption that follows Pickle on the House camera.</div>`;
    } else {
      body.innerHTML = `<div class="insp-empty-hint">This slot is empty on <strong>${esc(camTitle)}</strong>. Pick an overlay above to place and configure it here.</div>`;
    }
    return;
  }

  if (occId === 'hud') renderHudSettings(body, d);
  else if (occId === 'pip') renderPipSettings(body, d, cam);
  else if (occId === 'banner') renderBannerSettings(body, d, camTitle, slotId);
  else if (occId === 'activity') renderActivitySettings(body, d);
  else if (occId === 'bio') renderBioSettings(body, d);
  else if (occId === 'countdown') renderCountdownSettings(body, d);
  else if (occId === 'watermark') renderWatermarkSettings(body, d);
  else if (occId === 'ticker') renderTickerSettings(body, d);
  else if (occId === 'bubble') renderBubbleSettings(body, d);
  else if (occId === 'tortoiseTag') renderTortoiseTagSettings(body, d, true);
}

// ── Individual Overlay Settings Forms (100% Feature Parity, Zero Redundant Position Pickers) ──
function renderHudSettings(body, d) {
  const h = d.hud;
  const rows = [
    { key: 'showHudHeader', title: 'HUD Title Row', sub: 'Location label, mode & clock at top of HUD' },
    { key: 'showTimeOverlay', title: 'Clock', sub: 'Current time inside the HUD header' },
    { key: 'showYardTitleWeather', title: 'Yard Title Weather', sub: 'Condition text next to YARD PEN in title bar' },
    { key: 'showYardForecast', title: 'Yard Weather Icons', sub: 'NOW, +3H & +6H forecast tiles in Yard HUD' },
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
    <div class="insp-hint">Habitat HUD is shared across cameras and can be placed in any corner or side slot.</div>
  `;
  body.querySelectorAll('[data-hud-key]').forEach(inp => {
    inp.onchange = () => {
      h[inp.dataset.hudKey] = inp.checked;
      commitHudLive();
      renderSlotGrid();
    };
  });
}

function renderTortoiseTagSettings(body, d, tagEnabled) {
  const h = d.hud;
  const hudTel = state.live?.hud || {};
  const houseDet = hudTel.hasHouseBox;
  const yardDet = hudTel.hasYardBox;
  const detStatus = houseDet
    ? 'Tracked on House camera'
    : (yardDet ? 'Tracked on Yard camera' : 'Waiting for tortoise detection');

  body.innerHTML = `
    <div class="insp-toggle-list">
      <label class="toggle-row insp-toggle-item">
        <span>
          <span style="font-size:13px;font-weight:600;display:block;">Debug Bounding Box</span>
          <span style="font-size:11px;color:var(--muted);">Corner brackets around detected tortoise box</span>
        </span>
        <span class="toggle"><input type="checkbox" id="chkTortoiseBox" ${h.showTortoiseBox ? 'checked' : ''}><span class="toggle-slider"></span></span>
      </label>
    </div>
    <div class="insp-hint">${tagEnabled ? 'Shell temperature callout dynamically follows Pickle.' : 'Shell Temp Tag is off; Debug Bounding Box can still be toggled independently.'} (${esc(detStatus)})</div>
  `;
  const chk = document.getElementById('chkTortoiseBox');
  if (chk) {
    chk.onchange = () => {
      h.showTortoiseBox = chk.checked;
      commitHudLive();
      renderDynamicGrid();
    };
  }
}

function renderPipSettings(body, d, cam) {
  const p = d.pip;
  const streams = state.live?.allStreams || [];
  const isDirectUrl = /^rtsps?:\/\//i.test(p.sourceStream || '');
  const camTitle = cam ? (cam.title || cam.name) : 'this camera';
  const presets = [
    { v: 22, label: 'S · 420px' },
    { v: 28, label: 'M · 545px' },
    { v: 40, label: 'L · 760px' },
    { v: 48, label: 'XL · 48%' },
  ];

  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label">Second Camera Source (on ${esc(camTitle)})</div>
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

  const selSrc = document.getElementById('selScenePipSrc');
  const inUrl = document.getElementById('inScenePipUrl');
  selSrc.onchange = () => {
    if (selSrc.value) {
      inUrl.value = '';
      p.sourceStream = selSrc.value;
      p.enabled = true;
      commitPipLive();
      renderSlotGrid();
    }
  };
  inUrl.oninput = () => {
    const v = inUrl.value.trim();
    if (v) { selSrc.value = ''; p.sourceStream = v; }
    else { p.sourceStream = selSrc.value; }
    if (p.enabled) scheduleDebouncedSave('pip', commitPipLive, 600);
  };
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
      renderSlotGrid();
    };
  });
  document.getElementById('inScenePipLbl').oninput = (e) => {
    p.label = e.target.value;
    scheduleDebouncedSave('pip', commitPipLive, 450);
  };
}

function renderBannerSettings(body, d, camTitle, slotId) {
  const b = d.banner;
  const bnLive = state.live?.breakingNews || {};
  const hist = bnLive.history || [];
  const isFullBar = b.position === 'top-full' || b.position === 'bottom-full';
  const canSpanFull = slotId.startsWith('top-') || slotId.startsWith('bottom-');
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
      <span class="insp-label" style="margin:0;">Auto-hide Timer</span>
      <select id="selSceneBnDur" class="insp-mini-select" aria-label="Auto-hide duration">
        <option value="0" ${b.durationMinutes === 0 ? 'selected' : ''}>Stay on</option>
        <option value="15" ${b.durationMinutes === 15 ? 'selected' : ''}>15 min</option>
        <option value="30" ${b.durationMinutes === 30 ? 'selected' : ''}>30 min</option>
        <option value="60" ${b.durationMinutes === 60 ? 'selected' : ''}>1 hour</option>
        <option value="120" ${b.durationMinutes === 120 ? 'selected' : ''}>2 hours</option>
      </select>
    </div>

    ${canSpanFull ? `
      <label class="toggle-row insp-toggle-item">
        <span>
          <span style="font-size:13px;font-weight:600;display:block;">Span Full Row Width</span>
          <span style="font-size:11px;color:var(--muted);">Stretch across the entire ${slotId.startsWith('top-') ? 'top' : 'bottom'} row on ${esc(camTitle)}</span>
        </span>
        <span class="toggle"><input type="checkbox" id="chkBnFullWidth" ${isFullBar ? 'checked' : ''}><span class="toggle-slider"></span></span>
      </label>
    ` : ''}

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
      <div class="insp-label">Card Size</div>
      <div class="chip-strip">
        <button type="button" class="chip-btn${!isFullBar && b.size === 'small' ? ' active' : ''}" data-bn-size="small" title="420px card">Small</button>
        <button type="button" class="chip-btn${!isFullBar && b.size === 'normal' ? ' active' : ''}" data-bn-size="normal" title="545px (matches HUD)">Medium</button>
        <button type="button" class="chip-btn${!isFullBar && b.size === 'large' ? ' active' : ''}" data-bn-size="large" title="760px wide card">Large</button>
      </div>
    </div>
  `;

  document.getElementById('selSceneBnDur').onchange = (e) => {
    b.durationMinutes = parseInt(e.target.value, 10) || 0;
    commitBannerLive();
  };

  const chkFull = document.getElementById('chkBnFullWidth');
  if (chkFull) {
    chkFull.onchange = () => toggleBannerFullWidth(chkFull.checked);
  }

  // Visual style preview dropdown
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
        commitBannerLive();
        renderSlotGrid();
        renderSlotEditor();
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
      if (isDefaultKicker(b.kicker)) b.kicker = BN_ICON_KICKERS[b.icon] || 'SNACK TIME';
      commitBannerLive();
      renderSlotEditor();
    };
  });

  body.querySelectorAll('[data-bn-size]').forEach(btn => {
    btn.onclick = () => {
      b.size = btn.dataset.bnSize;
      if (b.position === 'top-full' || b.position === 'bottom-full') {
        toggleBannerFullWidth(false);
        return;
      }
      commitBannerLive();
      renderSlotEditor();
    };
  });

  const inH = document.getElementById('inSceneBnHeadline');
  const inK = document.getElementById('inSceneBnKicker');
  const inS = document.getElementById('inSceneBnSubline');
  if (inH) {
    inH.oninput = () => {
      b.headline = inH.value;
      if (b.headline.trim()) scheduleDebouncedSave('banner', commitBannerLive, 500);
    };
    inH.onkeydown = (e) => {
      if (e.key === 'Enter') { e.preventDefault(); commitBannerLive(); }
    };
  }
  if (inK) inK.oninput = () => { b.kicker = inK.value; scheduleDebouncedSave('banner', commitBannerLive, 500); };
  if (inS) inS.oninput = () => { b.subline = inS.value; scheduleDebouncedSave('banner', commitBannerLive, 500); };

  const selHist = document.getElementById('selSceneBnHist');
  const btnDelHist = document.getElementById('btnSceneBnDelHist');
  if (selHist) {
    selHist.onchange = () => {
      const val = selHist.value;
      if (btnDelHist) btnDelHist.disabled = !val;
      if (!val) return;
      const match = hist.find(h => (typeof h === 'string' ? h : h.headline) === val);
      b.headline = val;
      if (match && typeof match === 'object') {
        if (match.style) b.style = match.style;
        if (match.icon) b.icon = match.icon;
        if (match.kicker !== undefined) b.kicker = match.kicker;
        b.subline = match.subline || '';
      }
      commitBannerLive();
      renderSlotGrid();
      renderSlotEditor();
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
        renderSlotEditor();
        showToast('Removed from history', true);
      } catch (e) {
        showToast(e.message || 'Failed to remove headline', false);
      }
    };
  }
}

function renderActivitySettings(body, d) {
  const act = d.widgets.activity;
  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label">Visible Rows</div>
      <div class="chip-strip">
        ${[3, 4, 5, 6].map(n => `<button type="button" class="chip-btn${Number(act.maxItems) === n ? ' active' : ''}" data-act-max="${n}">${n} rows</button>`).join('')}
      </div>
    </div>

    <label class="toggle-row insp-toggle-item">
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

  body.querySelectorAll('[data-act-max]').forEach(btn => {
    btn.onclick = () => {
      act.maxItems = parseInt(btn.dataset.actMax, 10) || 4;
      commitWidgetLive('activity');
      renderSlotGrid();
      renderSlotEditor();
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

function renderBioSettings(body, d) {
  const bio = d.widgets.bio;
  const bioSlides = (bio.slides && bio.slides.length) ? bio.slides : [{ kicker: 'SULCATA FACT', title: 'Pickle the Sulcata', body: '' }];
  if (state.bioSlideEditIdx >= bioSlides.length) state.bioSlideEditIdx = Math.max(0, bioSlides.length - 1);
  const curSlide = bioSlides[state.bioSlideEditIdx];
  const liveStatsCount = (state.live?.statsSlides || []).length;

  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label">Repeat Cadence</div>
      <div class="chip-strip">
        ${[0, 5, 10, 15].map(m => `<button type="button" class="chip-btn${Number(bio.cadenceMinutes) === m ? ' active' : ''}" data-w-bio-cad="${m}">${m === 0 ? 'Always' : `${m}m`}</button>`).join('')}
      </div>
    </div>

    <div class="insp-section">
      <div class="insp-label">Show Duration</div>
      <div class="chip-strip">
        ${[15, 20, 30].map(s => `<button type="button" class="chip-btn${Number(bio.showSeconds) === s ? ' active' : ''}" data-w-bio-dur="${s}">${s}s</button>`).join('')}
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
  `;

  body.querySelectorAll('[data-w-bio-cad]').forEach(btn => {
    btn.onclick = () => { bio.cadenceMinutes = parseInt(btn.dataset.wBioCad, 10) || 0; commitWidgetLive('bio'); renderSlotEditor(); };
  });
  body.querySelectorAll('[data-w-bio-dur]').forEach(btn => {
    btn.onclick = () => { bio.showSeconds = parseInt(btn.dataset.wBioDur, 10) || 20; commitWidgetLive('bio'); renderSlotEditor(); };
  });
  body.querySelectorAll('[data-w-bio-slide]').forEach(btn => {
    btn.onclick = () => { state.bioSlideEditIdx = parseInt(btn.dataset.wBioSlide, 10) || 0; renderSlotEditor(); };
  });
  const btnAdd = document.getElementById('btnWBioAddSlide');
  if (btnAdd) {
    btnAdd.onclick = () => {
      bio.slides = bioSlides.concat([{ kicker: 'SULCATA FACT', title: 'New Fact', body: '' }]);
      state.bioSlideEditIdx = bio.slides.length - 1;
      commitWidgetLive('bio');
      renderSlotGrid();
      renderSlotEditor();
    };
  }
  const btnDel = document.getElementById('btnWBioDelSlide');
  if (btnDel) {
    btnDel.onclick = () => {
      if (bioSlides.length <= 1) return;
      bio.slides = bioSlides.filter((_, i) => i !== state.bioSlideEditIdx);
      state.bioSlideEditIdx = Math.max(0, state.bioSlideEditIdx - 1);
      commitWidgetLive('bio');
      renderSlotGrid();
      renderSlotEditor();
    };
  }
  const inK = document.getElementById('inWBioKicker');
  const inT = document.getElementById('inWBioTitle');
  const inBd = document.getElementById('inWBioBody');
  if (inK) inK.oninput = () => { curSlide.kicker = inK.value; scheduleDebouncedSave('widget:bio', () => commitWidgetLive('bio'), 500); };
  if (inT) inT.oninput = () => { curSlide.title = inT.value; scheduleDebouncedSave('widget:bio', () => commitWidgetLive('bio'), 500); };
  if (inBd) inBd.oninput = () => { curSlide.body = inBd.value; scheduleDebouncedSave('widget:bio', () => commitWidgetLive('bio'), 550); };
}

function renderCountdownSettings(body, d) {
  const cd = d.widgets.countdown;
  const iconIds = ['hibiscus', 'clover', 'lettuce', 'cactus', 'tortoise', 'strawberry', 'sun', 'bath', 'moon'];
  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label-row">
        <span class="insp-label">Event Label</span>
        <span class="insp-label">Daily Time</span>
      </div>
      <div class="w-inline-2">
        <input id="inWCdLabel" type="text" maxlength="40" value="${esc(cd.label || 'Next Feeding')}" placeholder="Next Feeding" autocomplete="off">
        <input id="inWCdTime" type="time" value="${esc(cd.targetTime || '16:30')}">
      </div>
    </div>
    <div class="insp-section">
      <div class="insp-label">Icon</div>
      <div class="icon-picker-strip">
        ${iconIds.map(id => {
          const def = OCCASION_ICONS[id];
          return `<button type="button" class="icon-pick-btn${cd.icon === id ? ' active' : ''}" data-w-cd-icon="${id}" title="${id}" style="${cd.icon === id ? `border-color:${def.color};background:${def.bg};` : ''}">${def.svg}</button>`;
        }).join('')}
      </div>
    </div>
  `;
  const inL = document.getElementById('inWCdLabel');
  const inTm = document.getElementById('inWCdTime');
  if (inL) inL.oninput = () => { cd.label = inL.value; scheduleDebouncedSave('widget:countdown', () => commitWidgetLive('countdown'), 450); };
  if (inTm) inTm.onchange = () => { cd.targetTime = inTm.value || '16:30'; commitWidgetLive('countdown'); renderSlotGrid(); };
  body.querySelectorAll('[data-w-cd-icon]').forEach(btn => {
    btn.onclick = () => { cd.icon = btn.dataset.wCdIcon; commitWidgetLive('countdown'); renderSlotEditor(); };
  });
}

function renderWatermarkSettings(body, d) {
  const wm = d.widgets.watermark;
  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label">Typography (boxless)</div>
      <div class="msg-stack">
        <input id="inWWmTitle" class="msg-in-headline" type="text" maxlength="36" value="${esc(wm.title || 'PICKLE CAM')}" placeholder="PICKLE CAM" autocomplete="off">
        <input id="inWWmSub" class="msg-in-subline" type="text" maxlength="48" value="${esc(wm.subtitle || '')}" placeholder="Optional subtitle…" autocomplete="off">
      </div>
    </div>
    <label class="toggle-row insp-toggle-item">
      <span>
        <span style="font-size:12px;font-weight:600;display:block;">Live Habitat Status</span>
        <span style="font-size:11px;color:var(--muted);">Shows dot + LIVE / BASKING / OUTSIDE / NIGHT</span>
      </span>
      <span class="toggle"><input type="checkbox" id="chkWWmStatus" ${wm.showStatus ? 'checked' : ''}><span class="toggle-slider"></span></span>
    </label>
  `;
  const inT = document.getElementById('inWWmTitle');
  const inS = document.getElementById('inWWmSub');
  if (inT) inT.oninput = () => { wm.title = inT.value; scheduleDebouncedSave('widget:watermark', () => commitWidgetLive('watermark'), 450); };
  if (inS) inS.oninput = () => { wm.subtitle = inS.value; scheduleDebouncedSave('widget:watermark', () => commitWidgetLive('watermark'), 450); };
  const chkS = document.getElementById('chkWWmStatus');
  if (chkS) chkS.onchange = () => { wm.showStatus = chkS.checked; commitWidgetLive('watermark'); renderSlotGrid(); };
}

function renderTickerSettings(body, d) {
  const tk = d.widgets.ticker;
  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label-row">
        <span class="insp-label">Lead Badge</span>
        <span class="insp-label">Speed</span>
      </div>
      <div class="w-inline-2">
        <input id="inWTkBadge" type="text" maxlength="28" value="${esc(tk.badge || 'PICKLE LIVE')}" placeholder="PICKLE LIVE" autocomplete="off">
        <div class="chip-strip">
          <button type="button" class="chip-btn${tk.speed === 'slow' ? ' active' : ''}" data-w-tk-speed="slow">Slow</button>
          <button type="button" class="chip-btn${tk.speed === 'normal' ? ' active' : ''}" data-w-tk-speed="normal">Normal</button>
          <button type="button" class="chip-btn${tk.speed === 'fast' ? ' active' : ''}" data-w-tk-speed="fast">Fast</button>
        </div>
      </div>
    </div>
    <div class="insp-section">
      <div class="insp-label">Ticker Messages (one per line)</div>
      <textarea id="inWTkItems" rows="4" class="w-textarea" placeholder="One message per line…">${esc((tk.items || []).join('\n'))}</textarea>
      <div class="insp-hint">Bottom overlays automatically lift above the ticker when enabled.</div>
    </div>
  `;
  const inB = document.getElementById('inWTkBadge');
  if (inB) inB.oninput = () => { tk.badge = inB.value; scheduleDebouncedSave('widget:ticker', () => commitWidgetLive('ticker'), 450); };
  body.querySelectorAll('[data-w-tk-speed]').forEach(btn => {
    btn.onclick = () => { tk.speed = btn.dataset.wTkSpeed; commitWidgetLive('ticker'); renderSlotEditor(); };
  });
  const inI = document.getElementById('inWTkItems');
  if (inI) {
    inI.oninput = () => {
      tk.items = inI.value.split('\n').map(s => s.trim()).filter(Boolean);
      scheduleDebouncedSave('widget:ticker', () => commitWidgetLive('ticker'), 550);
    };
  }
}

function renderBubbleSettings(body, d) {
  const bub = d.widgets.bubble;
  body.innerHTML = `
    <div class="insp-section">
      <div class="insp-label">Style</div>
      <div class="chip-strip">
        <button type="button" class="chip-btn${bub.mode !== 'speech' ? ' active' : ''}" data-w-bub-mode="thought">Thought Cloud</button>
        <button type="button" class="chip-btn${bub.mode === 'speech' ? ' active' : ''}" data-w-bub-mode="speech">Speech Bubble</button>
      </div>
    </div>
    <div class="insp-section">
      <div class="insp-label">Caption</div>
      <input id="inWBubText" type="text" maxlength="140" value="${esc(bub.text || '')}" placeholder="What's Pickle thinking?…" autocomplete="off">
      <div class="w-preset-chips">
        ${(bub.presets || []).map((pr, idx) => `<button type="button" class="w-preset-chip" data-w-bub-preset="${idx}">${esc(pr)}</button>`).join('')}
      </div>
      <div class="insp-hint">Automatically tracks Pickle on the house camera and hides when out of view.</div>
    </div>
  `;
  body.querySelectorAll('[data-w-bub-mode]').forEach(btn => {
    btn.onclick = () => { bub.mode = btn.dataset.wBubMode; commitWidgetLive('bubble'); renderSlotEditor(); };
  });
  const inTxt = document.getElementById('inWBubText');
  if (inTxt) {
    inTxt.oninput = () => { bub.text = inTxt.value; scheduleDebouncedSave('widget:bubble', () => commitWidgetLive('bubble'), 450); };
    inTxt.onkeydown = (e) => { if (e.key === 'Enter') { e.preventDefault(); commitWidgetLive('bubble'); } };
  }
  body.querySelectorAll('[data-w-bub-preset]').forEach(btn => {
    btn.onclick = () => {
      const pr = (bub.presets || [])[parseInt(btn.dataset.wBubPreset, 10)];
      if (pr) {
        bub.text = pr;
        bub.enabled = true;
        commitWidgetLive('bubble');
        renderDynamicGrid();
        renderSlotEditor();
      }
    };
  });
}

// ── Camera List DOM (Editing Segmented Bar on Desktop/Phone; Switcher in /embed) ──
export function updateCameraListDom() {
  const listEl = document.getElementById('cameraList');
  if (!listEl) return;
  if (!state.live) {
    listEl.innerHTML = '<div class="loading-msg" style="padding:4px 8px;">Loading cameras…</div>';
    return;
  }
  const cams = state.live.cameras || [];
  const activeIdx = state.pendingCamIndex ?? state.live.activeIndex;
  if (!cams.length) {
    listEl.innerHTML = '<div class="loading-msg" style="padding:4px 8px;">No cameras enabled.</div>';
    return;
  }

  if (EMBED) {
    const sig = `embed|${activeIdx}|${state.pendingCamIndex}|` + cams.map(c => `${c.index}:${c.title || c.name}:${c.detail || ''}`).join(',');
    if (listEl.dataset.sig === sig) return;
    listEl.dataset.sig = sig;
    listEl.innerHTML = cams.map(c => {
      const isPending = state.pendingCamIndex !== null && state.pendingCamIndex === c.index;
      const isActive = state.pendingCamIndex === null && c.index === state.live.activeIndex;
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

  const editCam = editCameraInfo();
  const sig = `edit|${activeIdx}|${editCam?.name || ''}|` + cams.map(c => `${c.index}:${c.name}:${c.title || ''}:${c.pipEnabled ? 1 : 0}`).join(',');
  if (listEl.dataset.sig === sig) return;
  listEl.dataset.sig = sig;
  listEl.innerHTML = cams.map(c => {
    const isOnAir = c.index === activeIdx;
    const isEditing = editCam && editCam.name === c.name;
    return `
      <button type="button" class="edit-cam-btn${isEditing ? ' active' : ''}" data-edit-cam="${esc(c.name)}" title="${isOnAir ? 'Currently On Air · ' : ''}Click to edit this camera's layout without switching the live stream">
        ${isOnAir ? '<span class="live-pip-dot" title="On Air"></span>' : ''}
        <span>${esc(c.title || c.name)}</span>
        ${c.pipEnabled ? '<span class="cam-pill-tag">PiP</span>' : ''}
      </button>
    `;
  }).join('');

  listEl.querySelectorAll('[data-edit-cam]').forEach(btn => {
    btn.onclick = () => {
      const nextKey = btn.dataset.editCam;
      if (state.editCamKey === nextKey) return;
      state.editCamKey = nextKey;
      state.sceneDraft = null;
      ensureSceneDraft(true);
      renderLayoutBody();
      refreshEditRefFrame(true);
    };
  });
}

export function updatePreviewOverlayDom() {
  if (!EMBED) return;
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

// ── Explicit Live Camera Switcher (On Air dropdown / Put On Air / Embed) ──
export async function selectCamera(index) {
  if (state.live && state.live.activeIndex === index && state.pendingCamIndex === null) return;
  state.pendingCamIndex = index;
  if (dom.liveCamSelect) dom.liveCamSelect.value = String(index);
  updateCameraListDom();
  updateOfflineBannerDom();
  try {
    await apiJson('/api/camera', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ index }),
    });
    setTimeout(() => {
      appActions.loadState();
      if (EMBED || !isEditingOffline()) fetchScreenFrame();
    }, 250);
    setTimeout(() => {
      if (EMBED || !isEditingOffline()) fetchScreenFrame();
    }, 700);
  } catch (e) {
    state.pendingCamIndex = null;
    updateCameraListDom();
    updateOfflineBannerDom();
    showToast(e.message || 'Switch failed', false);
  }
}

// ── Jump from Settings → Cameras directly to that camera's Layout (NO live switch!) ──
export function editCameraLayout(cameraKey) {
  if (cameraKey) state.editCamKey = cameraKey;
  state.sceneDraft = null;
  ensureSceneDraft(true);
  if (state.tab !== 'cameras') {
    appActions.switchTab('cameras');
  } else {
    renderLayoutBody();
    refreshEditRefFrame(true);
  }
}

export async function openPipModal(cameraKey) {
  if (cameraKey) state.editCamKey = cameraKey;
  state.sceneDraft = null;
  const d = ensureSceneDraft(true);
  if (d.pip.enabled && d.pip.corner) {
    state.selectedSlot = d.pip.corner;
  } else {
    const free = ['top-right', 'bottom-left', 'bottom-right', 'top-left', 'mid-right', 'mid-left']
      .find(z => !occupantOfSlot(d, z));
    state.selectedSlot = free || 'top-right';
  }
  if (state.tab !== 'cameras') {
    appActions.switchTab('cameras');
  } else {
    renderLayoutBody();
    refreshEditRefFrame(true);
  }
}
