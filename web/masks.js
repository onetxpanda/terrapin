import {
  BASE, ICONS, state, dom, esc, apiJson, showToast, fetchScreenFrame, appActions,
} from "./core.js";

function resolveStreamNameForCamera(cameraKey) {
  const cams = state.live?.cameras || [];
  const c = cams.find(x => x.name === cameraKey || x.streamName === cameraKey);
  if (c && c.streamName) return c.streamName;
  const groups = state.camsCfg?.cameraGroups || [];
  const g = groups.find(x => x.groupKey === cameraKey);
  if (g) {
    const sel = (g.variants || []).find(v => v.selected) || (g.variants || [])[0];
    if (sel && sel.name) return sel.name;
  }
  const all = state.live?.allStreams || [];
  const s = all.find(x => x.name === cameraKey);
  if (s && s.name) return s.name;
  return '';
}

// ── Privacy Mask Modal (edits offline safely — NEVER switches live stream) ─
export async function openMaskModal(cameraKey, title) {
  const streamName = resolveStreamNameForCamera(cameraKey);
  try {
    const data = await apiJson(`/api/masks?camera=${encodeURIComponent(cameraKey)}`);
    // Only send compositor peek when editing a local camera that lacks a raw go2rtc stream.
    if (!streamName) {
      await apiJson('/api/masks', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ cameraKey, peek: true }),
      }).catch(() => {});
    }
    state.maskModal = {
      cameraKey,
      streamName,
      title: title || cameraKey,
      enabled: !!data.enabled,
      inverted: !!data.inverted,
      zones: (data.zones || []).map(z => ({ x: Number(z.x), y: Number(z.y), w: Number(z.w), h: Number(z.h) })),
      selectedIdx: (data.zones || []).length > 0 ? 0 : -1,
    };
    renderMaskModal();
    if (!streamName) fetchScreenFrame();
  } catch (e) {
    showToast(e.message || 'Failed to load mask', false);
  }
}

export async function closeMaskModal() {
  const m = state.maskModal;
  state.maskModal = null;
  dom.modalRoot.innerHTML = '';
  if (m && m.cameraKey && !m.streamName) {
    apiJson('/api/masks', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ cameraKey: m.cameraKey, peek: false }),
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
    appActions.loadState();
    if (state.tab === 'settings') appActions.loadCamerasConfig();
    if (closeAfter) {
      state.maskModal = null;
      dom.modalRoot.innerHTML = '';
    }
  } catch (e) {
    showToast(e.message || 'Failed to save mask', false);
  }
}

function renderMaskModal() {
  const m = state.maskModal;
  if (!m) { dom.modalRoot.innerHTML = ''; return; }
  dom.modalRoot.innerHTML = `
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
          <img id="maskPreviewImg" alt="" ${m.streamName ? `src="${BASE}/api/raw-frame.jpg?src=${encodeURIComponent(m.streamName)}&t=${Date.now()}"` : (state.lastScreenUrl ? `src="${state.lastScreenUrl}"` : '')}>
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
  const maskImg = document.getElementById('maskPreviewImg');
  if (maskImg && m.streamName) {
    maskImg.onerror = () => {
      if (state.lastScreenUrl && maskImg.src !== state.lastScreenUrl) {
        maskImg.src = state.lastScreenUrl;
      }
    };
  }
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
