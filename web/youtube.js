import {
  SECRET_PLACEHOLDER, YT_RESOLUTIONS, YT_BITRATES, ICONS,
  state, esc, fmtTime, fmtElapsed, splitRtmp,
  apiJson, showToast, ytView, appActions,
} from "./core.js";

function buildBroadcastInfoHtml(yt, v, noVideo) {
  const issuesHtml = (v.showHealth && (yt.stream_issues || []).length > 0)
    ? `<div class="issue-list">${yt.stream_issues.map(i => `<div class="issue-row ${esc(i.severity || 'warning')}">${ICONS.warn}<span class="issue-reason">${esc(i.reason || i.type)}</span></div>`).join('')}</div>`
    : '';
  return `
    <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin-bottom:5px;">
      <span class="yt-status-badge ${v.badge.cls}">${esc(v.badge.label)}</span>
      ${v.configured && !v.stale && yt.checked_at ? `<span style="font-size:11.5px;color:var(--muted);">Checked ${esc(fmtElapsed(yt.checked_at))} ago</span>` : ''}
      ${v.configured && yt.quota_budget > 0 ? `<span style="font-size:11.5px;color:var(--muted);">· Quota ~${yt.quota_used} / ${yt.quota_budget}</span>` : ''}
    </div>
    <div class="bcast-title">${yt.title ? esc(yt.title) : (v.configured ? 'YouTube Broadcast' : 'YouTube OAuth not authorised')}</div>
    ${yt.live && !v.stale && yt.started_at ? `<div class="bcast-meta">Started ${esc(fmtTime(yt.started_at))} · running ${esc(fmtElapsed(yt.started_at))}</div>` : ''}
    ${!yt.live && yt.ended_at ? `<div class="bcast-meta">Ended ${esc(fmtTime(yt.ended_at))}</div>` : ''}
    ${!v.configured ? '<div class="bcast-meta">Complete one-time OAuth setup below to enable live status &amp; auto-restart.</div>' : ''}
    ${v.notes.filter(n => n.id !== 'started').map(n => `<div style="font-size:12px;font-weight:${n.kind === 'err' ? 600 : 400};color:${n.kind === 'err' ? 'var(--danger)' : 'var(--muted)'};margin-top:4px;">${esc(n.text)}</div>`).join('')}
    ${v.configured && noVideo ? '<div style="font-size:12px;color:var(--muted);margin-top:4px;">Enable RTMP Streaming below before restarting the broadcast.</div>' : ''}
    ${yt.last_error ? `<div style="font-size:12.5px;color:var(--danger);margin-top:5px;word-break:break-word;">${esc(yt.last_error)}</div>` : ''}
    ${issuesHtml}
  `;
}

export function updateStreamStatusDom() {
  const infoEl = document.getElementById('streamBcastInfo');
  if (!infoEl) return;
  const yt = state.yt || {};
  const v = ytView(yt);
  const noVideo = yt.rtmp_sending === false;
  const nextHtml = buildBroadcastInfoHtml(yt, v, noVideo);
  if (infoEl.dataset.sig !== nextHtml) {
    infoEl.dataset.sig = nextHtml;
    infoEl.innerHTML = nextHtml;
  }
  const btnRestart = document.getElementById('btnYtRestart');
  if (btnRestart) btnRestart.disabled = !!(state.restartingBroadcast || noVideo);
}

// ── Settings → Streaming & YouTube ────────────────────────────────────────
export function renderSettingsStream(container) {
  if (!container) return;
  const yt = state.yt || {};
  const v = ytView(yt);
  const rtmp = state.rtmp || {};
  const ytCfg = state.ytCfg || {};
  const noVideo = yt.rtmp_sending === false;

  const curW = rtmp.output_width || 1920;
  const curH = rtmp.output_height || 1080;
  const curFps = rtmp.output_framerate || 30;
  const curResMatch = YT_RESOLUTIONS.find(r => r.width === curW && r.height === curH && r.fps === curFps);
  const curBr = rtmp.bitrate_kbps || 4000;
  const curBrMatch = YT_BITRATES.find(b => b.kbps === curBr);

  const oauthOpen = state.authFlow ? true : (state.settingsOauthOpen !== null ? state.settingsOauthOpen : !v.configured);
  const rtmpStatusText = rtmp.enabled
    ? `${rtmp.status || 'Connecting'} · ${(rtmp.audio_mode ?? 0) === 0 ? 'H.264 + Silent AAC' : 'H.264 video only'}`
    : 'Encoder idle — RTMP output off';

  container.innerHTML = `
    <div class="pane-head">
      <div>
        <div class="pane-title">Streaming &amp; YouTube</div>
        <div class="pane-sub">Broadcast controls, RTMP encoder output, and YouTube OAuth credentials.</div>
      </div>
      <button type="button" class="btn btn-ghost btn-small" id="btnYtPoll">Refresh</button>
    </div>

    <div class="card">
      <div class="bcast-head">
        <div id="streamBcastInfo" style="min-width:0;flex:1;">
          ${buildBroadcastInfoHtml(yt, v, noVideo)}
        </div>
        ${v.configured ? `
          <button type="button" class="btn btn-primary btn-small" id="btnYtRestart" ${state.restartingBroadcast || noVideo ? 'disabled' : ''}>${state.restartingBroadcast ? 'Restarting…' : 'Restart Broadcast'}</button>
        ` : ''}
      </div>

      <div class="toggle-line" style="margin-bottom:8px;">
        <div>
          <strong>RTMP Streaming</strong>
          <span>${esc(rtmpStatusText)}</span>
        </div>
        <div style="display:flex;align-items:center;gap:8px;flex-shrink:0;">
          ${rtmp.enabled ? '<button type="button" class="btn btn-ghost btn-small" id="btnRtmpReconnect">Reconnect</button>' : ''}
          <label class="toggle" title="Toggle RTMP Streaming">
            <input type="checkbox" id="chkRtmpEn" ${rtmp.enabled ? 'checked' : ''}>
            <span class="toggle-slider"></span>
          </label>
        </div>
      </div>

      <label class="toggle-row toggle-line">
        <span>
          <strong style="font-size:13px;display:block;">Auto-Restart Broadcast</strong>
          <span style="font-size:11.5px;color:var(--muted);">Automatically start a fresh YouTube broadcast if the stream stops</span>
        </span>
        <span class="toggle"><input type="checkbox" id="chkYtAuto" ${yt.auto_restart ? 'checked' : ''} ${!v.configured ? 'disabled' : ''}><span class="toggle-slider"></span></span>
      </label>
    </div>

    <div class="card">
      <h2>Encoder &amp; RTMP Output</h2>
      <div class="form-grid" style="margin-bottom:12px;">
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
        <div class="field field-full">
          <label class="flabel" for="inRtmpUrl">RTMP Server URL</label>
          <input id="inRtmpUrl" type="text" value="${esc(rtmp.url || 'rtmp://a.rtmp.youtube.com/live2')}" placeholder="rtmp://a.rtmp.youtube.com/live2" autocomplete="off" spellcheck="false">
        </div>
        <div class="field field-full">
          <label class="flabel" for="inRtmpKey">Stream Key</label>
          <div style="display:flex;gap:8px;">
            <input id="inRtmpKey" type="${state.showStreamKey ? 'text' : 'password'}" placeholder="${rtmp.has_stream_key ? SECRET_PLACEHOLDER : 'xxxx-xxxx-xxxx-xxxx-xxxx'}" autocomplete="new-password" spellcheck="false" style="flex:1;">
            <button type="button" class="btn btn-ghost btn-small" id="btnShowKey">${state.showStreamKey ? 'Hide' : 'Show'}</button>
          </div>
        </div>
      </div>
      <button type="button" class="btn btn-primary btn-small" id="btnSaveRtmp">Save Output Settings</button>
    </div>

    <details class="fold" id="foldYtOauth" ${oauthOpen ? 'open' : ''}>
      <summary>
        <span>YouTube API &amp; OAuth Credentials</span>
        <span style="font-size:11.5px;color:${v.configured ? 'var(--accent)' : 'var(--warn)'};">${v.configured ? 'Authorised · Configure ▾' : 'Setup required ▾'}</span>
      </summary>
      <div class="fold-body">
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
          <button type="button" class="btn btn-ghost btn-small" id="btnSaveYtCreds">Save Credentials</button>
          ${!v.configured
            ? '<button type="button" class="btn btn-primary btn-small" id="btnStartAuth">Authorise…</button>'
            : '<button type="button" class="btn btn-danger btn-small" id="btnRevokeAuth">Remove Token</button>'}
        </div>
        ${state.authFlow ? `
          <div class="yt-auth-box">
            <div style="font-size:13px;color:var(--muted);margin-bottom:4px;">Open this URL on any device and enter the code:</div>
            <div class="yt-auth-url"><a href="${esc(state.authFlow.verification_url)}" target="_blank" rel="noopener" style="color:var(--accent);">${esc(state.authFlow.verification_url)}</a></div>
            <div class="yt-auth-code">${esc(state.authFlow.user_code)}</div>
            <div style="font-size:12px;color:var(--muted);margin-top:6px;">Waiting for Google approval…</div>
          </div>
        ` : ''}
        <ol class="setup-steps">
          <li>Open Google Cloud Console and enable <strong>YouTube Data API v3</strong></li>
          <li>Create OAuth 2.0 credentials — type: <strong>TV and Limited Input</strong></li>
          <li>Enter Client ID &amp; Secret above, click <strong>Save Credentials</strong>, then <strong>Authorise…</strong></li>
        </ol>
      </div>
    </details>
  `;

  const fold = document.getElementById('foldYtOauth');
  if (fold) fold.ontoggle = () => { state.settingsOauthOpen = fold.open; };

  const btnRestart = document.getElementById('btnYtRestart');
  if (btnRestart) {
    btnRestart.onclick = async () => {
      state.restartingBroadcast = true;
      renderSettingsStream(container);
      try {
        const d = await apiJson('/api/youtube/restart', { method: 'POST' });
        showToast(d.message || 'Broadcast restart requested', d.ok !== false);
      } catch (e) {
        showToast(e.message || 'Restart failed', false);
      }
      state.restartingBroadcast = false;
      await appActions.loadYouTubeStatus();
      renderSettingsStream(container);
    };
  }

  document.getElementById('btnYtPoll').onclick = async () => {
    try {
      await apiJson('/api/youtube/poll', { method: 'POST' });
      showToast('Polling YouTube…', true);
      setTimeout(() => appActions.loadYouTubeStatus(), 1800);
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
      renderSettingsStream(container);
    }
  };

  document.getElementById('chkRtmpEn').onchange = async (e) => {
    const next = e.target.checked;
    try {
      await apiJson('/api/rtmp/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ enabled: next }),
      });
      await Promise.all([appActions.loadRtmpConfig(), appActions.loadState()]);
      renderSettingsStream(container);
      showToast(next ? 'RTMP streaming started' : 'RTMP streaming stopped', true);
    } catch (err) {
      e.target.checked = !next;
      showToast(err.message || 'Failed', false);
    }
  };

  const btnRec = document.getElementById('btnRtmpReconnect');
  if (btnRec) {
    btnRec.onclick = async () => {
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
      await appActions.loadRtmpConfig();
      renderSettingsStream(container);
      showToast('Stream output settings saved', true);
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
      await appActions.loadYouTubeConfig();
      renderSettingsStream(container);
      showToast('OAuth credentials saved', true);
    } catch (e) { showToast(e.message || 'Save failed', false); }
  };

  const btnAuth = document.getElementById('btnStartAuth');
  if (btnAuth) btnAuth.onclick = async () => {
    try {
      const d = await apiJson('/api/youtube/auth/start', { method: 'POST' });
      state.authFlow = d;
      state.settingsOauthOpen = true;
      startAuthPoll();
      renderSettingsStream(container);
    } catch (e) { showToast(e.message || 'Auth start failed', false); }
  };

  const btnRevoke = document.getElementById('btnRevokeAuth');
  if (btnRevoke) btnRevoke.onclick = async () => {
    if (!confirm('Remove stored YouTube refresh token?')) return;
    try {
      await apiJson('/api/youtube/auth/revoke', { method: 'POST' });
      state.settingsOauthOpen = null;
      await appActions.loadYouTubeStatus();
      renderSettingsStream(container);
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
        state.settingsOauthOpen = false;
        clearInterval(state.authPollTimer);
        showToast('YouTube authorised!', true);
        await appActions.loadYouTubeStatus();
        if (state.tab === 'settings' && state.settingsSub === 'stream') {
          renderSettingsStream(document.getElementById('settingsBody'));
        }
      } else if (!d.pending) {
        state.authFlow = null;
        clearInterval(state.authPollTimer);
        showToast(d.error || 'Authorisation failed', false);
        if (state.tab === 'settings' && state.settingsSub === 'stream') {
          renderSettingsStream(document.getElementById('settingsBody'));
        }
      }
    } catch (_) {}
  }, 5000);
}
