import {
  EMBED, ICONS, state, dom, esc, apiJson, showToast,
  updateConnBanner, renderYtStrip, fetchScreenFrame, appActions,
} from "./core.js";
import {
  renderCamerasTab, scaleStyleThumbs, hasPendingLiveSave,
  syncSceneFromLive, updateCameraListDom, updatePreviewOverlayDom,
  updateActivityLogPanelDom, refreshEditRefFrame, isEditingOffline, selectCamera,
} from "./inspector.js";
import { renderSettingsStream, updateStreamStatusDom } from "./youtube.js";
import {
  renderSettingsTab, renderSettingsCameras, updateDiagnosticsLiveDom,
} from "./settings.js";

// ── Persistent Shell ───────────────────────────────────────────────────────
const root = document.getElementById('root');
root.innerHTML = `
  <div id="connBanner" class="conn-banner" style="display:none;"></div>
  <div id="connStale" class="conn-stale">
    <div class="tabbar" role="tablist">
      <div class="tabbar-nav">
        <button type="button" class="tab active" data-tab="cameras" title="Layout">${ICONS.layout}<span>Layout</span></button>
        <button type="button" class="tab" data-tab="settings" title="Settings">${ICONS.settings}<span>Settings</span></button>
      </div>
      ${!EMBED ? `
        <div class="onair-control" title="Switches the live YouTube broadcast camera">
          <span class="onair-dot"></span>
          <span class="onair-label">On Air</span>
          <select id="liveCamSelect" class="onair-select" aria-label="On Air live camera">
            <option value="">Loading…</option>
          </select>
        </div>
      ` : ''}
    </div>
    <div id="ytStrip" class="yt-strip s-idle"></div>
    <div id="content" class="content"></div>
  </div>
  <div id="modalRoot"></div>
  <div id="toastRoot"></div>
`;

dom.connBanner = document.getElementById('connBanner');
dom.connStale = document.getElementById('connStale');
dom.liveCamSelect = document.getElementById('liveCamSelect');
dom.ytStrip = document.getElementById('ytStrip');
dom.content = document.getElementById('content');
dom.modalRoot = document.getElementById('modalRoot');
dom.toastRoot = document.getElementById('toastRoot');

if (dom.liveCamSelect) {
  dom.liveCamSelect.addEventListener('change', () => {
    const idx = parseInt(dom.liveCamSelect.value, 10);
    if (!isNaN(idx)) selectCamera(idx);
  });
}

function updateLiveCamSelectDom() {
  const sel = dom.liveCamSelect;
  if (!sel) return;
  const cams = state.live?.cameras || [];
  if (!cams.length) {
    sel.innerHTML = '<option value="">No cameras</option>';
    sel.disabled = true;
    return;
  }
  sel.disabled = false;
  const liveIdx = state.pendingCamIndex ?? state.live?.activeIndex;
  const sig = cams.map(c => `${c.index}:${c.title || c.name}`).join('|');
  if (sel.dataset.sig !== sig) {
    sel.dataset.sig = sig;
    sel.innerHTML = cams.map(c => `<option value="${c.index}">${esc(c.title || c.name)}</option>`).join('');
  }
  if (document.activeElement !== sel && liveIdx !== undefined && liveIdx !== null) {
    sel.value = String(liveIdx);
  }
}

document.querySelectorAll('.tabbar .tab').forEach(btn => {
  btn.addEventListener('click', () => switchTab(btn.dataset.tab));
});

function switchTab(tab, sub) {
  if (tab === 'youtube') {
    tab = 'settings';
    sub = 'stream';
  }
  state.tab = tab;
  if (sub) state.settingsSub = sub;
  document.querySelectorAll('.tabbar .tab').forEach(b => b.classList.toggle('active', b.dataset.tab === tab));
  renderYtStrip();
  renderMain();
  if (tab === 'settings') {
    loadCamerasConfig();
    loadSettings();
    loadYouTubeConfig();
    loadRtmpConfig();
  } else {
    loadState();
  }
}

// ── Main Content Router ────────────────────────────────────────────────────
function renderMain() {
  if (state.tab === 'cameras') renderCamerasTab();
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
      updateLiveCamSelectDom();
      if (state.tab === 'cameras') {
        updateCameraListDom();
        updatePreviewOverlayDom();
        updateActivityLogPanelDom();
      }
      return;
    }
    state.live = d;
    if (state.pendingCamIndex !== null && d.activeIndex === state.pendingCamIndex) {
      state.pendingCamIndex = null;
    }
    renderYtStrip();
    updateLiveCamSelectDom();
    if (state.tab === 'cameras') {
      updateCameraListDom();
      syncSceneFromLive(pollGen);
      updatePreviewOverlayDom();
      updateActivityLogPanelDom();
    } else if (state.tab === 'settings' && state.settingsSub === 'diagnostics') {
      updateDiagnosticsLiveDom();
    }
  } catch (_) {}
}

function isEditingSettingsField() {
  const ae = document.activeElement;
  return !!(ae && ae.closest && ae.closest('#settingsBody') &&
    (ae.tagName === 'INPUT' || ae.tagName === 'TEXTAREA' || ae.tagName === 'SELECT'));
}

async function loadYouTubeStatus() {
  try {
    const prev = state.yt;
    const prevCfg = !!prev?.configured;
    state.yt = await apiJson('/api/youtube/status');
    renderYtStrip();
    if (prev?.starting && !state.yt.starting) {
      if (state.yt.live) showToast('YouTube is live!', true);
      else if (state.yt.last_error) showToast(state.yt.last_error, false);
    }
    if (state.tab === 'settings' && state.settingsSub === 'stream') {
      if (prev && prevCfg !== !!state.yt.configured && !isEditingSettingsField()) {
        const b = document.getElementById('settingsBody');
        if (b) renderSettingsStream(b);
      } else {
        updateStreamStatusDom();
      }
    }
  } catch (_) {}
}

async function loadYouTubeConfig() {
  try {
    const prevSig = JSON.stringify(state.ytCfg || null);
    state.ytCfg = await apiJson('/api/youtube/config');
    if (JSON.stringify(state.ytCfg) === prevSig) return;
    if (state.tab === 'settings' && state.settingsSub === 'stream' && !isEditingSettingsField()) {
      const b = document.getElementById('settingsBody');
      if (b) renderSettingsStream(b);
    }
  } catch (_) {}
}

async function loadRtmpConfig() {
  try {
    const prevSig = JSON.stringify(state.rtmp || null);
    state.rtmp = await apiJson('/api/rtmp/config');
    if (JSON.stringify(state.rtmp) === prevSig) return;
    if (state.tab === 'settings' && state.settingsSub === 'stream' && !isEditingSettingsField()) {
      const b = document.getElementById('settingsBody');
      if (b) renderSettingsStream(b);
    } else if (state.tab === 'settings' && state.settingsSub === 'diagnostics') {
      updateDiagnosticsLiveDom();
    }
  } catch (_) {}
}

async function loadCamerasConfig() {
  try {
    const prevSig = JSON.stringify(state.camsCfg || null);
    state.camsCfg = await apiJson('/api/cameras/config');
    if (JSON.stringify(state.camsCfg) === prevSig) return;
    if (state.tab === 'settings' && state.settingsSub === 'cameras') {
      const ae = document.activeElement;
      const editingServer = state.settingsGo2rtcOpen && ae && ae.closest && ae.closest('.conn-bar-body');
      const b = document.getElementById('settingsBody');
      if (b && !editingServer) renderSettingsCameras(b);
    }
  } catch (_) {}
}

async function loadSettings() {
  try {
    const prevSig = JSON.stringify(state.settings || null);
    state.settings = await apiJson('/api/settings');
    if (JSON.stringify(state.settings) === prevSig) return;
    if (state.tab === 'settings' && state.settingsSub !== 'cameras' && state.settingsSub !== 'stream') {
      if (!isEditingSettingsField()) renderSettingsTab();
    }
  } catch (_) {}
}

function refreshAll() {
  loadState();
  loadYouTubeStatus();
  if (state.tab === 'settings') {
    loadCamerasConfig();
    loadSettings();
    loadYouTubeConfig();
    loadRtmpConfig();
  }
  if (EMBED || !isEditingOffline()) fetchScreenFrame();
  else refreshEditRefFrame(true);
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
    scaleStyleThumbs(document.getElementById('slotEditorPanel'));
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
  isEditingOffline,
});

renderMain();
refreshAll();

setInterval(() => { if (!state.hidden) loadState(); }, 2500);
setInterval(() => { if (!state.hidden) loadYouTubeStatus(); }, 3000);
setInterval(() => {
  if (state.hidden) return;
  if (EMBED || (state.tab === 'cameras' && !isEditingOffline()) || (state.maskModal && !state.maskModal.streamName)) {
    fetchScreenFrame();
  }
}, 900);
setInterval(() => {
  if (!state.hidden && !EMBED && state.tab === 'cameras' && isEditingOffline()) {
    refreshEditRefFrame(false);
  }
}, 3000);
setInterval(() => {
  if (!state.hidden) {
    renderYtStrip();
    updateConnBanner();
    if (state.tab === 'cameras') updatePreviewOverlayDom();
  }
}, 1000);
