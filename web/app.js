import {
  ICONS, state, dom, apiJson, showToast,
  updateConnBanner, renderYtStrip, fetchScreenFrame, appActions,
} from "./core.js";
import {
  renderCamerasTab, scaleStyleThumbs, hasPendingLiveSave,
  syncSceneFromLive, updateCameraListDom, updatePreviewOverlayDom,
  updateActivityLogPanelDom, selectCamera,
} from "./inspector.js";
import { renderYouTubeTab } from "./youtube.js";
import {
  renderSettingsTab, renderSettingsCameras, renderSettingsDiagnostics,
} from "./settings.js";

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

dom.connBanner = document.getElementById('connBanner');
dom.connStale = document.getElementById('connStale');
dom.ytStrip = document.getElementById('ytStrip');
dom.content = document.getElementById('content');
dom.modalRoot = document.getElementById('modalRoot');
dom.toastRoot = document.getElementById('toastRoot');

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

// ── Main Content Router ────────────────────────────────────────────────────
function renderMain() {
  if (state.tab === 'cameras') renderCamerasTab();
  else if (state.tab === 'youtube') renderYouTubeTab();
  else renderSettingsTab();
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

Object.assign(appActions, {
  switchTab,
  refreshAll,
  loadState,
  loadYouTubeStatus,
  loadYouTubeConfig,
  loadRtmpConfig,
  loadCamerasConfig,
  loadSettings,
  selectCamera,
  updatePreviewOverlayDom,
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
