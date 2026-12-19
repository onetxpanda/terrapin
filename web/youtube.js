import {
  SECRET_PLACEHOLDER, YT_RESOLUTIONS, YT_BITRATES, ICONS,
  state, dom, esc, fmtTime, fmtElapsed, splitRtmp,
  apiJson, showToast, ytView, renderHealthWarn, appActions,
} from "./core.js";

// ── YouTube Tab (ha-rtsp-switcher + Terrapin RTMP tiles) ───────────────────
export function renderYouTubeTab() {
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

  dom.content.innerHTML = `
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
    await appActions.loadYouTubeStatus();
    renderYouTubeTab();
  };
  document.getElementById('btnYtPoll').onclick = async () => {
    try {
      await apiJson('/api/youtube/poll', { method: 'POST' });
      showToast('Polling YouTube…', true);
      setTimeout(() => appActions.loadYouTubeStatus().then(() => { if (state.tab === 'youtube') renderYouTubeTab(); }), 1800);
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
      await appActions.loadRtmpConfig();
      await appActions.loadState();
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
      await appActions.loadRtmpConfig();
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
      await appActions.loadYouTubeConfig();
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
      await appActions.loadYouTubeStatus();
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
        await appActions.loadYouTubeStatus();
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

