/* Ultralight Browser v3.0.1 — Chrome Interactive Controller */
(() => {
  let state = {
    activeTabId: 0,
    splitViewActive: false,
    version: '3.0.1',
    tabs: [],
    workspaces: { active: 'ws-focus', workspaces: [] },
    telemetry: { memoryMB: 0, blockedCount: 0, vpnConnected: false },
    settings: { theme: 'obsidian', accent_color: '#8b5cf6', shortcut_preset: 'vscode', mobile_layout_forced: false }
  };

  let activeOverlay = null;
  let hoverTimer = null;
  let pendingExtensionId = null;

  const $ = (id) => document.getElementById(id);
  const esc = (s) => String(s || '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

  function setExpanded(flag) {
    if (window.ulb && window.ulb.setChromeExpanded) window.ulb.setChromeExpanded(!!flag);
  }

  function closeAllOverlays() {
    activeOverlay = null;
    $('overlay-stage').classList.remove('open');
    document.querySelectorAll('.floating-panel, .center-modal, #omnibox-dropdown, #panel-terminal').forEach(el => el.classList.remove('open'));
    hideTabPreview();
    setExpanded(false);
  }
  window.closeAllOverlays = closeAllOverlays;

  function openOverlay(elId) {
    hideTabPreview();
    document.querySelectorAll('.floating-panel, .center-modal, #omnibox-dropdown, #panel-terminal').forEach(el => el.classList.remove('open'));
    $('overlay-stage').classList.add('open');
    const target = $(elId);
    if (target) target.classList.add('open');
    activeOverlay = elId;
    setExpanded(true);
  }

  // Click backdrop to dismiss
  $('overlay-stage').addEventListener('click', (e) => {
    if (e.target.id === 'overlay-stage') closeAllOverlays();
  });

  // --- Tab Hover Miniature Preview (Fluid Spring Animation) ---
  function showTabPreview(tab, anchorRect) {
    if (activeOverlay) return;
    if (state.settings && state.settings.enable_tab_previews === false) return;
    const card = $('tab-preview-card');
    $('preview-title').textContent = tab.title || 'New Tab';
    $('preview-url').textContent = tab.url || '';
    $('preview-host-pill').textContent = tab.host || 'ultralight';
    $('preview-summary').textContent = tab.previewSummary || (tab.hibernated ? 'Tab hibernated to conserve RAM — click to wake instantly.' : 'Pure-GPU rendered tab.');
    $('preview-drm-pill').style.display = tab.isDrm ? 'inline-block' : 'none';
    const bg = $('preview-thumb-bg');
    const col = tab.previewColor || '#8b5cf6';
    bg.style.background = `linear-gradient(135deg, ${col}55 0%, rgba(15,13,28,0.95) 100%)`;
    const img = $('preview-img');
    if (tab.previewImage) {
      img.src = tab.previewImage;
      img.style.display = 'block';
    } else {
      img.style.display = 'none';
    }
    const left = Math.max(10, Math.min(window.innerWidth - 316, anchorRect.left));
    card.style.left = left + 'px';
    setExpanded(true);
    card.classList.add('visible');
  }

  function hideTabPreview() {
    clearTimeout(hoverTimer);
    const card = $('tab-preview-card');
    if (card.classList.contains('visible')) {
      card.classList.remove('visible');
      if (!activeOverlay) setExpanded(false);
    }
  }

  // --- Render Tabs & Workspaces (with Swipe-to-Close for Mobile/Portrait!) ---
  function renderState() {
    // Apply theme & accent color
    document.body.classList.toggle('theme-light', state.settings.theme === 'light');
    document.body.classList.toggle('theme-midnight', state.settings.theme === 'midnight');
    document.body.classList.toggle('mobile-mode', !!state.settings.mobile_layout_forced);
    if (state.settings.accent_color) {
      document.documentElement.style.setProperty('--accent', state.settings.accent_color);
    }

    // Workspaces
    const wsStrip = $('ws-strip');
    const wsList = (state.workspaces && state.workspaces.workspaces) || [];
    wsStrip.innerHTML = wsList.map(w => `
      <button class="ws-pill ${w.id === state.workspaces.active ? 'active' : ''}" data-ws="${esc(w.id)}">
        <span style="color:${esc(w.color)}">${esc(w.icon)}</span>
        <span>${esc(w.name)}</span>
      </button>
    `).join('');
    wsStrip.querySelectorAll('.ws-pill').forEach(btn => {
      btn.onclick = () => window.ulb && ulb.setWorkspace(btn.dataset.ws);
    });

    // Tabs
    const strip = $('tabs-strip');
    strip.innerHTML = '';
    const activeTab = state.tabs.find(t => t.id === state.activeTabId);

    state.tabs.forEach(tab => {
      const el = document.createElement('div');
      el.className = 'tab-item' + (tab.id === state.activeTabId ? ' active' : '') + (tab.hibernated ? ' hibernated' : '');
      el.innerHTML = `
        ${tab.isLoading ? '<span class="tab-spinner"></span>' : ''}
        ${tab.isDrm ? '<span class="tab-drm-badge">[DRM]</span>' : ''}
        <span class="tab-title">${esc(tab.title || 'New Tab')}</span>
        <button class="tab-close" title="Close Tab">✕</button>
      `;

      // Smooth fade + scale-out tab close animation
      el.querySelector('.tab-close').onclick = (e) => {
        e.stopPropagation();
        hideTabPreview();
        el.classList.add('closing');
        setTimeout(() => window.ulb && ulb.closeTab(tab.id), 180);
      };

      el.onclick = () => {
        hideTabPreview();
        window.ulb && ulb.activateTab(tab.id);
      };

      // Swipe up/down to close tab (Mobile/Portrait gesture!)
      let startY = 0;
      el.addEventListener('pointerdown', (e) => { startY = e.clientY; });
      el.addEventListener('pointerup', (e) => {
        if (Math.abs(e.clientY - startY) > 36) {
          el.classList.add('closing');
          setTimeout(() => window.ulb && ulb.closeTab(tab.id), 180);
        }
      });

      // Live hover miniature preview
      el.addEventListener('mouseenter', () => {
        clearTimeout(hoverTimer);
        const rect = el.getBoundingClientRect();
        hoverTimer = setTimeout(() => showTabPreview(tab, rect), 160);
      });
      el.addEventListener('mouseleave', () => hideTabPreview());

      strip.appendChild(el);
    });

    // Sync address bar & nav state
    if (activeTab) {
      const addr = $('address-input');
      if (document.activeElement !== addr) {
        addr.value = activeTab.url && activeTab.url.includes('homepage.html') ? '' : (activeTab.url || '');
      }
      $('btn-back').classList.toggle('disabled', !activeTab.canGoBack);
      $('btn-fwd').classList.toggle('disabled', !activeTab.canGoForward);
      $('btn-bookmark').textContent = activeTab.bookmarked ? '★' : '☆';
      $('btn-bookmark').style.color = activeTab.bookmarked ? '#facc15' : '';
      $('omni-lock').textContent = activeTab.isDrm ? '🎬' : (activeTab.url && activeTab.url.startsWith('https://') ? '🔒' : '⚡');
    }

    $('btn-split').classList.toggle('active', !!state.splitViewActive);
    $('blocked-badge').textContent = (state.telemetry && state.telemetry.blockedCount) || 0;
    $('perf-pill').textContent = `⚡ ${(state.telemetry && state.telemetry.memoryMB) || 36} MB`;
    const vpnOn = state.telemetry && state.telemetry.vpnConnected;
    $('btn-vpn').classList.toggle('active', !!vpnOn);
    $('vpn-label').textContent = vpnOn ? 'VPN ON' : 'VPN';
    $('preset-badge').textContent = `${(state.settings.shortcut_preset || 'vscode').toUpperCase()} Preset`;
  }

  window.__onNativeState = (next) => {
    state = next;
    renderState();
  };

  // --- Omnibox Real-Time Suggestions ---
  const addrInput = $('address-input');
  addrInput.addEventListener('focus', () => {
    addrInput.select();
    renderOmniboxSuggestions(addrInput.value);
  });
  addrInput.addEventListener('input', () => renderOmniboxSuggestions(addrInput.value));
  addrInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      const val = addrInput.value.trim();
      closeAllOverlays();
      if (val && window.ulb) ulb.navigate(val);
      addrInput.blur();
    } else if (e.key === 'Escape') {
      closeAllOverlays();
      addrInput.blur();
    }
  });

  function renderOmniboxSuggestions(query) {
    if (!window.ulb || !ulb.getSuggestions) return;
    try {
      const items = JSON.parse(ulb.getSuggestions(query || ''));
      if (!items.length) return;
      const box = $('omnibox-dropdown');
      box.innerHTML = items.map(it => `
        <div class="cmd-item" data-url="${esc(it.url)}" data-tab="${it.tabId || 0}">
          <div style="min-width:0">
            <div style="font-size:13.5px;font-weight:700;display:flex;align-items:center;gap:6px">
              ${it.isDrm ? '<span class="tab-drm-badge">[DRM]</span>' : ''}
              <span>${esc(it.title)}</span>
            </div>
            <div style="font-size:11.5px;color:var(--muted);overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(it.subtitle || it.url)}</div>
          </div>
          <span class="kbd">${esc(it.kind)}</span>
        </div>
      `).join('');
      box.querySelectorAll('.cmd-item').forEach(el => {
        el.onclick = () => {
          const tid = Number(el.dataset.tab);
          const url = el.dataset.url;
          closeAllOverlays();
          if (tid > 0) ulb.activateTab(tid);
          else ulb.navigate(url);
        };
      });
      openOverlay('omnibox-dropdown');
    } catch (_) {}
  }

  // --- VS Code Command Palette (ONLY typing 'build' reveals the Build Window!) ---
  const baseCommands = [
    { id: 'new-tab', label: 'Tab: New Tab', kbd: 'Ctrl+T', run: () => ulb.newTab('file:///pages/homepage.html') },
    { id: 'split', label: 'View: Toggle Split View (Side / Top-Bottom)', kbd: 'Ctrl+\\', run: () => ulb.toggleSplitView(0) },
    { id: 'ai-group', label: 'Workspaces: AI Auto-Group Open Tabs', kbd: 'Ctrl+Shift+G', run: () => ulb.aiAutoGroupTabs() },
    { id: 'hibernate', label: 'Memory: Hibernate Inactive Tabs Now', kbd: 'Ctrl+Shift+H', run: () => ulb.hibernateInactive() },
    { id: 'terminal', label: 'Panel: Toggle Integrated Native Terminal', kbd: 'Ctrl+~', run: () => openTerminalPanel() },
    { id: 'copilot', label: 'AI: Open Ultralight Copilot Sidebar', kbd: 'Ctrl+Shift+I', run: () => openCopilotPanel() },
    { id: 'privacy', label: 'Privacy: Open Privacy Dashboard & Ad Blocker', kbd: 'Alt+P', run: () => openPrivacyPanel() },
    { id: 'vpn', label: 'Network: Open Built-In VPN Tunnel', kbd: 'Alt+V', run: () => openVpnPanel() },
    { id: 'extensions', label: 'Extensions: Open Sandboxed Plugin Marketplace', kbd: 'Ctrl+Shift+X', run: () => openExtensionsPanel() },
    { id: 'downloads', label: 'Downloads: Show Downloads Manager', kbd: 'Ctrl+J', run: () => openDownloadsPanel() },
    { id: 'mobile', label: 'View: Toggle Mobile / Portrait Adaptive Layout', kbd: 'Alt+M', run: () => ulb.updateSetting('mobile_layout_forced', String(!state.settings.mobile_layout_forced)) },
    { id: 'sync', label: 'Sync: Export Local-First Encrypted Workspace Bundle', kbd: 'Alt+S', run: () => { const r = JSON.parse(ulb.exportSyncBundle()); alert('Synced bundle exported to: ' + r.path); } },
    { id: 'settings', label: 'Preferences: Settings, Accent Color & Shortcut Presets', kbd: 'Ctrl+,', run: () => openSettingsModal() }
  ];

  function openCommandPalette() {
    openOverlay('modal-palette');
    const inp = $('palette-input');
    inp.value = '';
    renderPaletteList('');
    setTimeout(() => inp.focus(), 20);
  }
  window.__openCommandPalette = openCommandPalette;

  function renderPaletteList(rawQuery) {
    const q = (rawQuery || '').trim().toLowerCase();
    let list = baseCommands.filter(c => !q || c.label.toLowerCase().includes(q) || c.id.includes(q));

    // Exclusive rule: Build Window appears ONLY when the user types "build" in Command Palette!
    if (q.includes('build')) {
      list.unshift({
        id: 'open-build-window',
        label: '🚀 Build Window: Open Multiplatform Build & Package Downloader (v3.0.1)',
        kbd: 'BUILD',
        run: () => openBuildWindow()
      });
    }

    const container = $('palette-list');
    container.innerHTML = list.map((c, idx) => `
      <div class="cmd-item ${idx === 0 ? 'selected' : ''}" data-idx="${idx}">
        <span style="font-size:13.5px;font-weight:600">${esc(c.label)}</span>
        <span class="kbd">${esc(c.kbd)}</span>
      </div>
    `).join('') || '<div style="padding:14px;color:var(--muted);text-align:center">No matching commands</div>';

    container.querySelectorAll('.cmd-item').forEach(el => {
      el.onclick = () => {
        const cmd = list[Number(el.dataset.idx)];
        closeAllOverlays();
        if (cmd) cmd.run();
      };
    });
    container._currentList = list;
  }

  $('palette-input').addEventListener('input', (e) => renderPaletteList(e.target.value));
  $('palette-input').addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      const list = $('palette-list')._currentList || [];
      if (list.length) {
        closeAllOverlays();
        list[0].run();
      }
    } else if (e.key === 'Escape') {
      closeAllOverlays();
    }
  });

  // --- BUILD WINDOW (v3.0.1 Multiplatform Packages & Final Build) ---
  function openBuildWindow() {
    openOverlay('modal-build');
    renderBuildWindow();
  }

  function renderBuildWindow() {
    if (!window.ulb || !ulb.getBuildMatrix) return;
    const data = JSON.parse(ulb.getBuildMatrix());
    $('build-ver-badge').textContent = 'v' + data.version;
    const list = $('build-targets-list');
    list.innerHTML = data.targets.map(t => {
      const sizeStr = t.sizeBytes > 0 ? `${(t.sizeBytes / (1024 * 1024)).toFixed(1)} MB` : 'CI Release Artifact';
      const isReady = t.status === 'ready';
      return `
        <div class="list-card">
          <div>
            <div style="font-size:13.5px;font-weight:700">${esc(t.label)}
              <span class="badge-pill ${isReady ? 'ok' : ''}" style="margin-left:6px">${isReady ? 'BUILT LOCALLY' : 'CI / RELEASE'}</span>
            </div>
            <div style="font-size:11.5px;color:var(--muted);margin-top:2px">${esc(t.artifact)} · ${esc(sizeStr)}</div>
          </div>
          <div style="display:flex;gap:6px;flex-shrink:0">
            <button class="btn-accent" onclick="downloadBuildTarget('${esc(t.id)}','${esc(t.downloadUrl)}',${isReady})">${isReady ? 'Open / Download' : 'Download ZIP/APK'}</button>
            <button class="btn-ghost" onclick="startBuildTarget('${esc(t.id)}')">Build</button>
          </div>
        </div>
      `;
    }).join('');
  }

  window.downloadBuildTarget = (id, url, isLocal) => {
    if (isLocal && window.ulb) {
      ulb.buildAction('reveal', id);
      $('build-status-banner').innerHTML = `<span style="color:var(--ok)">✓ Revealed local built package for <strong>${esc(id)}</strong> in file explorer.</span>`;
    } else if (url && window.ulb) {
      closeAllOverlays();
      ulb.newTab(url);
    }
  };

  window.startBuildTarget = (id) => {
    if (!window.ulb) return;
    const res = JSON.parse(ulb.buildAction('build', id));
    $('build-status-banner').innerHTML = `<span style="color:var(--accent-bright)">⚡ ${esc(res.message)}</span>`;
  };

  $('btn-final-build').onclick = () => startBuildTarget('all');

  // --- Privacy Dashboard ---
  function openPrivacyPanel() {
    openOverlay('panel-privacy');
    const stats = JSON.parse(ulb.getPrivacyStats());
    const drm = JSON.parse(ulb.getDrmStatus());
    $('privacy-body').innerHTML = `
      <div class="stat-grid">
        <div class="stat-box"><div class="stat-num">${stats.totalBlocked || 0}</div><div class="stat-lbl">Blocked Total</div></div>
        <div class="stat-box"><div class="stat-num">${stats.trackersBlocked || 0}</div><div class="stat-lbl">Trackers</div></div>
        <div class="stat-box"><div class="stat-num">${stats.bandwidthSavedKB || 0} KB</div><div class="stat-lbl">Saved</div></div>
      </div>
      <div class="list-card">
        <div>
          <div style="font-weight:700;font-size:13px">Ad & Tracker Shield</div>
          <div style="font-size:11.5px;color:var(--muted)">${stats.ruleCount || 0} active zero-latency rules</div>
        </div>
        <button class="btn-accent" onclick="ulb.toggleAdblock();openPrivacyPanel()">${stats.enabled ? 'Enabled ✓' : 'Disabled'}</button>
      </div>
      <div class="list-card">
        <div>
          <div style="font-weight:700;font-size:13px">DRM Hardware Engine <span class="tab-drm-badge">[DRM]</span></div>
          <div style="font-size:11.5px;color:var(--muted)">${esc(drm.backend)} · Active: ${drm.activeDrmTabs}</div>
        </div>
        <span class="badge-pill ok">${drm.runtimeAvailable ? 'READY' : 'FALLBACK'}</span>
      </div>
      <div style="font-size:12px;font-weight:700;margin:10px 0 6px;color:var(--muted)">TOP BLOCKED DOMAINS</div>
      ${(stats.topDomains || []).map(d => `
        <div class="list-card" style="padding:8px 10px">
          <span style="font-size:12.5px">${esc(d.domain)}</span>
          <span class="kbd">${d.count}</span>
        </div>
      `).join('') || '<div style="font-size:12px;color:var(--muted);padding:8px">No trackers encountered yet in this session — browsing clean!</div>'}
    `;
  }
  window.openPrivacyPanel = openPrivacyPanel;

  // --- Built-In VPN Tunnel ---
  function openVpnPanel() {
    openOverlay('panel-vpn');
    const vpn = JSON.parse(ulb.getVpnStatus());
    $('vpn-body').innerHTML = `
      <div class="list-card" style="background:linear-gradient(135deg, rgba(139,92,246,0.22), rgba(16,185,129,0.10))">
        <div>
          <div style="font-size:14.5px;font-weight:800">${vpn.connected ? '🔒 Tunnel Encrypted' : '🔓 Tunnel Disconnected'}</div>
          <div style="font-size:12px;color:var(--muted)">${esc(vpn.activeNode.country)} · ${esc(vpn.activeNode.ip)} · ${vpn.activeNode.latencyMs}ms</div>
        </div>
        <button class="btn-accent" onclick="ulb.vpnAction('toggle','');openVpnPanel()">${vpn.connected ? 'Disconnect' : 'Connect'}</button>
      </div>
      <div style="display:flex;gap:6px;margin-bottom:10px;flex-wrap:wrap">
        <button class="btn-ghost" onclick="ulb.vpnAction('killswitch','${!vpn.killSwitch}');openVpnPanel()">Kill Switch: ${vpn.killSwitch ? 'ON' : 'OFF'}</button>
        <button class="btn-ghost" onclick="ulb.vpnAction('doh','${!vpn.doh}');openVpnPanel()">DoH: ${vpn.doh ? 'ON' : 'OFF'}</button>
        <button class="btn-ghost" onclick="ulb.vpnAction('webrtc','${!vpn.webrtcGuard}');openVpnPanel()">WebRTC Guard: ${vpn.webrtcGuard ? 'ON' : 'OFF'}</button>
      </div>
      <div style="font-size:12px;font-weight:700;margin-bottom:6px;color:var(--muted)">SELECT SECURE NODE</div>
      ${vpn.nodes.map(n => `
        <div class="list-card" style="cursor:pointer;${n.id === vpn.activeNode.id ? 'border-color:var(--accent)' : ''}" onclick="ulb.vpnAction('connect','${esc(n.id)}');openVpnPanel()">
          <div>
            <div style="font-weight:700;font-size:13px">${esc(n.flag)} · ${esc(n.country)} — ${esc(n.city)}</div>
            <div style="font-size:11.5px;color:var(--muted)">${esc(n.ip)}</div>
          </div>
          <span class="kbd">${n.latencyMs} ms</span>
        </div>
      `).join('')}
    `;
  }
  window.openVpnPanel = openVpnPanel;

  // --- Sandboxed Extensions & Automated Permission Prompt ---
  function openExtensionsPanel() {
    openOverlay('panel-extensions');
    const exts = JSON.parse(ulb.getExtensions());
    $('extensions-body').innerHTML = exts.map(e => `
      <div class="list-card" style="flex-direction:column;align-items:stretch;gap:8px">
        <div style="display:flex;justify-content:space-between;align-items:center">
          <div>
            <div style="font-size:13.5px;font-weight:700">${esc(e.name)} <span class="kbd">v${esc(e.version)}</span></div>
            <div style="font-size:11.5px;color:var(--muted)">${esc(e.author)} · ${esc(e.category)}</div>
          </div>
          ${e.installed
            ? `<div style="display:flex;gap:6px">
                <button class="btn-accent" onclick="ulb.extensionAction('${e.enabled ? 'disable' : 'enable'}','${esc(e.id)}');openExtensionsPanel()">${e.enabled ? 'Enabled' : 'Enable'}</button>
                <button class="btn-ghost" onclick="ulb.extensionAction('uninstall','${esc(e.id)}');openExtensionsPanel()">Remove</button>
              </div>`
            : `<button class="btn-accent" onclick="promptExtensionInstall('${esc(e.id)}')">Install</button>`
          }
        </div>
        <div style="font-size:12px;color:var(--muted)">${esc(e.description)}</div>
        <div style="display:flex;gap:5px;flex-wrap:wrap">
          ${(e.permissions || []).map(p => `<span class="kbd">${esc(p)}</span>`).join('')}
        </div>
      </div>
    `).join('');
  }
  window.openExtensionsPanel = openExtensionsPanel;

  window.promptExtensionInstall = (id) => {
    const exts = JSON.parse(ulb.getExtensions());
    const ext = exts.find(x => x.id === id);
    if (!ext) return;
    pendingExtensionId = id;
    openOverlay('modal-permission');
    $('perm-body').innerHTML = `
      <p style="font-size:13.5px;margin-bottom:10px"><strong>${esc(ext.name)}</strong> by ${esc(ext.author)} requests sandboxed access to:</p>
      <div style="margin-bottom:14px">
        ${ext.permissions.map(p => `<div class="list-card" style="padding:8px 10px"><span>🔑 <strong>${esc(p)}</strong></span><span class="kbd">Sandboxed API</span></div>`).join('')}
      </div>
      <div style="display:flex;justify-content:flex-end;gap:8px">
        <button class="btn-ghost" onclick="openExtensionsPanel()">Deny</button>
        <button class="btn-accent" onclick="ulb.extensionAction('install','${esc(ext.id)}');openExtensionsPanel()">Approve & Install</button>
      </div>
    `;
  };

  // --- Downloads ---
  function openDownloadsPanel() {
    openOverlay('panel-downloads');
    const items = JSON.parse(ulb.getDownloads());
    $('downloads-body').innerHTML = `
      <div style="display:flex;justify-content:flex-end;margin-bottom:10px">
        <button class="btn-ghost" onclick="ulb.downloadAction('clear',0);openDownloadsPanel()">Clear Finished</button>
      </div>
      ${items.map(d => `
        <div class="list-card">
          <div style="min-width:0">
            <div style="font-weight:700;font-size:13px;overflow:hidden;text-overflow:ellipsis">${esc(d.filename || 'download')}</div>
            <div style="font-size:11.5px;color:var(--muted)">${esc(d.status)} · ${Math.round((d.received || 0) / 1024)} KB</div>
          </div>
          <div style="display:flex;gap:5px">
            <button class="btn-ghost" onclick="ulb.downloadAction('open',${d.id})">Open</button>
            <button class="btn-ghost" onclick="ulb.downloadAction('reveal',${d.id})">Folder</button>
          </div>
        </div>
      `).join('') || '<div style="text-align:center;color:var(--muted);padding:18px;font-size:13px">No downloads yet.</div>'}
    `;
  }
  window.openDownloadsPanel = openDownloadsPanel;

  // --- AI Copilot ---
  function openCopilotPanel() {
    openOverlay('panel-copilot');
    setTimeout(() => $('copilot-input').focus(), 20);
  }
  window.askCopilotQuick = (mode) => {
    const res = JSON.parse(ulb.askCopilot(mode, mode));
    appendCopilotMsg('Copilot', res.reply);
  };
  function appendCopilotMsg(who, text) {
    const log = $('copilot-log');
    const div = document.createElement('div');
    div.className = 'list-card';
    div.style.cssText = 'flex-direction:column;align-items:flex-start;white-space:pre-wrap';
    div.innerHTML = `<strong style="color:var(--accent-bright);font-size:11.5px">${esc(who)}</strong><div>${esc(text)}</div>`;
    log.appendChild(div);
    log.scrollTop = log.scrollHeight;
  }
  $('copilot-form').addEventListener('submit', (e) => {
    e.preventDefault();
    const q = $('copilot-input').value.trim();
    if (!q) return;
    $('copilot-input').value = '';
    appendCopilotMsg('You', q);
    const res = JSON.parse(ulb.askCopilot(q, 'chat'));
    appendCopilotMsg('Ultralight Copilot', res.reply);
  });

  // --- Integrated Native Terminal ---
  function openTerminalPanel() {
    openOverlay('panel-terminal');
    setTimeout(() => $('term-input').focus(), 20);
  }
  $('term-form').addEventListener('submit', (e) => {
    e.preventDefault();
    const cmd = $('term-input').value.trim();
    if (!cmd) return;
    $('term-input').value = '';
    const out = $('term-output');
    if (cmd.toLowerCase() === 'clear') { out.textContent = ''; return; }
    out.textContent += `\n❯ ${cmd}\n`;
    const res = JSON.parse(ulb.runTerminal(cmd));
    $('term-cwd').textContent = res.cwd || '~';
    out.textContent += (res.output || '') + (res.exitCode !== 0 ? `[exit ${res.exitCode}]\n` : '');
    out.scrollTop = out.scrollHeight;
  });

  // --- Settings & Shortcut Presets ---
  function openSettingsModal() {
    openOverlay('modal-settings');
    const s = JSON.parse(ulb.getSettings());
    $('settings-body').innerHTML = `
      <div class="list-card">
        <div><div style="font-weight:700">Accent Color (Default: Purple)</div><div style="font-size:11.5px;color:var(--muted)">Applies fluid glow & hover animations everywhere</div></div>
        <div style="display:flex;gap:6px">
          ${['#8b5cf6','#ec4899','#06b6d4','#10b981','#f59e0b'].map(c =>
            `<button style="width:24px;height:24px;border-radius:999px;border:2px solid #fff;background:${c};cursor:pointer" onclick="ulb.updateSetting('accent_color','${c}');openSettingsModal()"></button>`
          ).join('')}
        </div>
      </div>
      <div class="list-card">
        <div><div style="font-weight:700">Theme</div><div style="font-size:11.5px;color:var(--muted)">Obsidian, Midnight, or Light</div></div>
        <div style="display:flex;gap:6px">
          ${['obsidian','midnight','light'].map(th =>
            `<button class="${s.theme === th ? 'btn-accent' : 'btn-ghost'}" onclick="ulb.updateSetting('theme','${th}');openSettingsModal()">${th}</button>`
          ).join('')}
        </div>
      </div>
      <div class="list-card">
        <div><div style="font-weight:700">Keyboard Shortcut Preset</div><div style="font-size:11.5px;color:var(--muted)">Switch between VS Code Hybrid, Chrome, Opera, or Arc/Vim</div></div>
        <div style="display:flex;gap:6px">
          ${['vscode','chrome','opera','arc'].map(p =>
            `<button class="${s.shortcut_preset === p ? 'btn-accent' : 'btn-ghost'}" onclick="ulb.updateSetting('shortcut_preset','${p}');openSettingsModal()">${p.toUpperCase()}</button>`
          ).join('')}
        </div>
      </div>
      <div class="list-card">
        <div><div style="font-weight:700">Mobile / Portrait Split Layout</div><div style="font-size:11.5px;color:var(--muted)">Forces top/bottom split view & touch drawers</div></div>
        <button class="btn-accent" onclick="ulb.updateSetting('mobile_layout_forced','${!s.mobile_layout_forced}');openSettingsModal()">${s.mobile_layout_forced ? 'ON' : 'AUTO'}</button>
      </div>
      <div class="list-card">
        <div><div style="font-weight:700">Hardware DRM Subsystem <span class="tab-drm-badge">[DRM]</span></div><div style="font-size:11.5px;color:var(--muted)">Zero-overhead lazy WebView2 for YouTube/Netflix</div></div>
        <button class="btn-accent" onclick="ulb.updateSetting('enable_drm_webview','${!s.enable_drm_webview}');openSettingsModal()">${s.enable_drm_webview ? 'ENABLED' : 'OFF'}</button>
      </div>
    `;
  }
  window.openSettingsModal = openSettingsModal;

  // --- Rolling Menu ---
  function openMainMenu() {
    openOverlay('panel-menu');
    const items = [
      ['⚡ New Tab', 'Ctrl+T', () => ulb.newTab('file:///pages/homepage.html')],
      ['◫ Split View (Top/Bottom on Mobile)', 'Ctrl+\\', () => ulb.toggleSplitView(0)],
      ['📱 Toggle Mobile / Portrait Mode', 'Alt+M', () => ulb.updateSetting('mobile_layout_forced', String(!state.settings.mobile_layout_forced))],
      ['🛡️ Privacy Dashboard', 'Alt+P', () => openPrivacyPanel()],
      ['🌐 Built-In VPN Tunnel', 'Alt+V', () => openVpnPanel()],
      ['🧩 Extensions Marketplace', 'Ctrl+Shift+X', () => openExtensionsPanel()],
      ['⬇ Downloads Manager', 'Ctrl+J', () => openDownloadsPanel()],
      ['>_ Integrated Native Terminal', 'Ctrl+~', () => openTerminalPanel()],
      ['✦ AI Copilot Assistant', 'Ctrl+Shift+I', () => openCopilotPanel()],
      ['⌘ Command Palette', 'Ctrl+Shift+P', () => openCommandPalette()],
      ['⚙️ Settings & Shortcuts', 'Ctrl+,', () => openSettingsModal()]
    ];
    $('menu-items').innerHTML = items.map((m, i) => `
      <div class="cmd-item" data-m="${i}">
        <span style="font-size:13px;font-weight:600">${m[0]}</span>
        <span class="kbd">${m[1]}</span>
      </div>
    `).join('');
    $('menu-items').querySelectorAll('.cmd-item').forEach(el => {
      el.onclick = () => {
        const fn = items[Number(el.dataset.m)][2];
        closeAllOverlays();
        fn();
      };
    });
  }

  window.__togglePanel = (name) => {
    if (name === 'terminal') activeOverlay === 'panel-terminal' ? closeAllOverlays() : openTerminalPanel();
    if (name === 'copilot') activeOverlay === 'panel-copilot' ? closeAllOverlays() : openCopilotPanel();
  };

  // --- Wire Toolbar & Window Controls ---
  $('btn-home').onclick = () => ulb.navigate('file:///pages/homepage.html');
  $('btn-new-tab').onclick = () => ulb.newTab('file:///pages/homepage.html');
  $('btn-ai-group').onclick = () => ulb.aiAutoGroupTabs();
  $('btn-back').onclick = () => ulb.back();
  $('btn-fwd').onclick = () => ulb.forward();
  $('btn-reload').onclick = () => ulb.reload();
  $('btn-split').onclick = () => ulb.toggleSplitView(0);
  $('btn-privacy').onclick = () => openPrivacyPanel();
  $('btn-vpn').onclick = () => openVpnPanel();
  $('btn-downloads').onclick = () => openDownloadsPanel();
  $('btn-extensions').onclick = () => openExtensionsPanel();
  $('btn-copilot').onclick = () => openCopilotPanel();
  $('btn-terminal').onclick = () => openTerminalPanel();
  $('btn-palette').onclick = () => openCommandPalette();
  $('btn-menu').onclick = () => openMainMenu();
  $('perf-pill').onclick = () => ulb.hibernateInactive();
  $('btn-bookmark').onclick = () => {
    const active = state.tabs.find(t => t.id === state.activeTabId);
    if (active) ulb.toggleBookmark(active.url, active.title);
  };

  $('win-min').onclick = () => ulb.windowMinimize();
  $('win-max').onclick = () => ulb.windowMaximize();
  $('win-close').onclick = () => ulb.windowClose();
  $('drag-region').addEventListener('mousedown', (e) => {
    if (e.button === 0 && window.ulb) ulb.windowDrag();
  });

  // Global keyboard shortcuts inside chrome overlay
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && activeOverlay) { closeAllOverlays(); return; }
    if ((e.ctrlKey || e.metaKey) && e.shiftKey && e.key.toLowerCase() === 'p') { e.preventDefault(); openCommandPalette(); }
    else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); openCommandPalette(); }
    else if ((e.ctrlKey || e.metaKey) && e.key === '`') { e.preventDefault(); window.__togglePanel('terminal'); }
    else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'l') { e.preventDefault(); addrInput.focus(); }
  });

  // Initial pull if bridge already ready
  if (window.ulb && ulb.getFullState) {
    try { state = JSON.parse(ulb.getFullState()); renderState(); } catch (_) {}
  }
})();
