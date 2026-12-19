import {
  BASE, EMBED, ICONS, state, dom, esc, fmtDuration, apiJson, showToast, fetchScreenFrame, appActions,
} from "./core.js";
import { openMaskModal } from "./masks.js";

// ── Cameras Tab: Unified Camera Scene Composer ────────────────────────────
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
  if (manageBtn) manageBtn.onclick = () => appActions.switchTab('settings', 'cameras');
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

export function hasPendingLiveSave() {
  return state.liveSaving > 0 || Object.keys(state.liveSaveTimers || {}).length > 0;
}

export function syncSceneFromLive(pollGen) {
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
    await appActions.loadState();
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

export function updateActivityLogPanelDom() {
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

export function updateCameraListDom() {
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

export function updatePreviewOverlayDom() {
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

export async function selectCamera(index) {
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
      appActions.loadState();
      fetchScreenFrame();
    }, 250);
  } catch (e) {
    state.pendingCamIndex = null;
    updateCameraListDom();
    showToast(e.message || 'Switch failed', false);
  }
}


export async function openPipModal(cameraKey, title, camIndex) {
  state.sceneTool = 'pip';
  if (state.tab !== 'cameras') {
    appActions.switchTab('cameras');
  }
  if (typeof camIndex === 'number' && !isNaN(camIndex) && camIndex >= 0) {
    await selectCamera(camIndex);
  }
  selectSceneTool('pip');
}

