/* Ultralight Browser v3.0.2 — Crisp Chrome Controller (Zero AI/Copilot, Interactive Previews, Chrome Importer) */
(() => {
  let state = {
    activeTabId: 0,
    splitViewActive: false,
    version: '3.0.2',
    tabs: [],
    workspaces: { active: 'ws-focus', workspaces: [] },
    telemetry: { memoryMB: 0, blockedCount: 0, vpnConnected: false },
    settings: { theme: 'obsidian', accent_color: '#8b5cf6', shortcut_preset: 'vscode', mobile_layout_forced: false }
  };

  let activeOverlay = null;
  let hoverShowTimer = null;
  let hoverHideTimer = null;
  let previewTabId = 0;

  const $ = (id) => document.getElementById(id);
  const esc = (s) => String(s || '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

  const SVG_GLOBE = '<svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9"><circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3a14 14 0 0 1 0 18M12 3a14 14 0 0 0 0 18"/></svg>';
  const SVG_BOLT  = '<svg width="13" height="13" viewBox="0 0 24 24" fill="currentColor"><path d="M13 2L4 14h7l-1 8 10-12h-7l0-8z"/></svg>';
  const SVG_PLAY  = '<svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"><polygon points="6 4 20 12 6 20 6 4"/></svg>';
  const SVG_CLOSE = '<svg width="10" height="10" viewBox="0 0 12 12"><line x1="2" y1="2" x2="10" y2="10" stroke="currentColor" stroke-width="1.4"/><line x1="10" y1="2" x2="2" y2="10" stroke="currentColor" stroke-width="1.4"/></svg>';

  function setExpanded(flag) {
    if (window.ulb && window.ulb.setChromeExpanded) window.ulb.setChromeExpanded(!!flag);
  }

  function closeAllOverlays() {
    activeOverlay = null;
    $('overlay-stage').classList.remove('open');
    document.querySelectorAll('.floating-panel, .center-modal, #omnibox-dropdown, #panel-terminal').forEach(el => el.classList.remove('open'));
    hideTabPreviewNow();
    setExpanded(false);
  }
  window.closeAllOverlays = closeAllOverlays;

  function openOverlay(elId) {
    hideTabPreviewNow();
    document.querySelectorAll('.floating-panel, .center-modal, #omnibox-dropdown, #panel-terminal').forEach(el => el.classList.remove('open'));
    $('overlay-stage').classList.add('open');
    const target = $(elId);
    if (target) target.classList.add('open');
    activeOverlay = elId;
    setExpanded(true);
  }

  $('overlay-stage').addEventListener('click', (e) => {
    if (e.target.id === 'overlay-stage') closeAllOverlays();
  });

  // --- Interactive Tab Hover Preview Card (Screenshot 3 Design — Never Blanks Page!) ---
  const previewCard = $('tab-preview-card');

  function showTabPreview(tab, anchorRect) {
    if (activeOverlay) return;
    if (state.settings && state.settings.enable_tab_previews === false) return;
    clearTimeout(hoverHideTimer);
    previewTabId = tab.id;

    const isDrm = !!tab.isDrm;
    previewCard.classList.toggle('is-drm', isDrm);
    $('pv-drm-top').style.display = isDrm ? 'inline' : 'none';
    $('pv-url').textContent = tab.url && tab.url.includes('homepage.html') ? 'https://ultralig.ht/' : (tab.url || 'New Tab');
    $('pv-mem').textContent = tab.hibernated ? 'Sleeping' : `${Math.max(18, Math.round(((state.telemetry && state.telemetry.memoryMB) || 120) / Math.max(1, state.tabs.length)))} MB`;
    $('pv-stage-badge').textContent = isDrm ? '[DRM] 4K HDR · DirectComposition' : 'Pure-GPU Ultralight Surface';
    $('pv-stage-fps').textContent = isDrm ? '60 FPS · PlayReady' : '60 FPS';
    $('pv-play-orb').style.display = isDrm ? 'flex' : 'none';
    $('pv-bars').style.display = isDrm ? 'none' : 'flex';
    $('pv-foot-l').textContent = isDrm ? 'Isolated Media Foundation Surface' : 'Zero-Copy D3D11 Surface';
    $('pv-foot-r').textContent = tab.hibernated ? 'Hibernated' : (tab.id === state.activeTabId ? 'Active Tab' : 'Background');
    $('pv-title').textContent = (isDrm ? '[DRM] ' : '') + (tab.title || 'New Tab');
    $('pv-desc').textContent = tab.previewSummary || (isDrm ? 'Hardware-protected media playback surface.' : 'Fast native Ultralight page.');

    const left = Math.max(10, Math.min(window.innerWidth - 328, anchorRect.left));
    previewCard.style.left = left + 'px';
    setExpanded(true);
    previewCard.classList.add('visible');
  }

  function scheduleHidePreview() {
    clearTimeout(hoverShowTimer);
    clearTimeout(hoverHideTimer);
    hoverHideTimer = setTimeout(() => {
      hideTabPreviewNow();
    }, 180);
  }

  function hideTabPreviewNow() {
    clearTimeout(hoverShowTimer);
    clearTimeout(hoverHideTimer);
    if (previewCard.classList.contains('visible')) {
      previewCard.classList.remove('visible');
      if (!activeOverlay) setExpanded(false);
    }
  }

  previewCard.addEventListener('mouseenter', () => clearTimeout(hoverHideTimer));
  previewCard.addEventListener('mouseleave', () => scheduleHidePreview());

  $('pv-switch').onclick = () => {
    const id = previewTabId;
    hideTabPreviewNow();
    if (id && window.ulb) ulb.activateTab(id);
  };
  $('pv-split').onclick = () => {
    const id = previewTabId;
    hideTabPreviewNow();
    if (window.ulb) ulb.toggleSplitView(id);
  };
  $('pv-sleep').onclick = () => {
    const id = previewTabId;
    hideTabPreviewNow();
    if (id && window.ulb && ulb.hibernateTab) ulb.hibernateTab(id);
  };
  $('pv-close').onclick = () => {
    const id = previewTabId;
    hideTabPreviewNow();
    if (id && window.ulb) ulb.closeTab(id);
  };

  // --- Render Full-Width Legible Tab Bar & Chrome State ---
  function renderState() {
    document.body.classList.toggle('theme-light', state.settings.theme === 'light');
    document.body.classList.toggle('theme-midnight', state.settings.theme === 'midnight');
    document.body.classList.toggle('mobile-mode', !!state.settings.mobile_layout_forced);
    if (state.settings.accent_color) {
      document.documentElement.style.setProperty('--accent', state.settings.accent_color);
    }

    const strip = $('tabs-strip');
    strip.innerHTML = '';
    const activeTab = state.tabs.find(t => t.id === state.activeTabId);

    state.tabs.forEach(tab => {
      const isHome = tab.url && tab.url.includes('homepage.html');
      const el = document.createElement('div');
      el.className = 'tab-item'
        + (tab.id === state.activeTabId ? ' active' : '')
        + (tab.isDrm ? ' drm-tab' : '')
        + (tab.hibernated ? ' hibernated' : '');

      const iconHtml = tab.isLoading
        ? '<span class="tab-spinner"></span>'
        : `<span class="tab-icon">${tab.isDrm ? SVG_PLAY : (isHome ? SVG_BOLT : SVG_GLOBE)}</span>`;

      el.innerHTML = `
        ${iconHtml}
        ${tab.isDrm ? '<span class="tab-drm-badge">[DRM]</span>' : ''}
        <span class="tab-title">${esc(tab.title || 'New Tab')}</span>
        <button class="tab-close" title="Close Tab">${SVG_CLOSE}</button>
      `;

      el.querySelector('.tab-close').onclick = (e) => {
        e.stopPropagation();
        hideTabPreviewNow();
        el.classList.add('closing');
        setTimeout(() => window.ulb && ulb.closeTab(tab.id), 160);
      };

      el.onclick = () => {
        hideTabPreviewNow();
        window.ulb && ulb.activateTab(tab.id);
      };

      // Touch/pointer swipe up/down to close tab (Mobile/Portrait gesture)
      let startY = 0;
      el.addEventListener('pointerdown', (e) => { startY = e.clientY; });
      el.addEventListener('pointerup', (e) => {
        if (Math.abs(e.clientY - startY) > 38) {
          el.classList.add('closing');
          setTimeout(() => window.ulb && ulb.closeTab(tab.id), 160);
        }
      });

      el.addEventListener('mouseenter', () => {
        clearTimeout(hoverHideTimer);
        clearTimeout(hoverShowTimer);
        const rect = el.getBoundingClientRect();
        hoverShowTimer = setTimeout(() => showTabPreview(tab, rect), 180);
      });
      el.addEventListener('mouseleave', () => scheduleHidePreview());

      strip.appendChild(el);
    });

    if (activeTab) {
      const addr = $('address-input');
      if (document.activeElement !== addr) {
        addr.value = activeTab.url && activeTab.url.includes('homepage.html') ? 'https://ultralig.ht/' : (activeTab.url || '');
      }
      $('btn-back').classList.toggle('disabled', !activeTab.canGoBack);
      $('btn-fwd').classList.toggle('disabled', !activeTab.canGoForward);
      $('btn-bookmark').classList.toggle('saved', !!activeTab.bookmarked);
    }

    $('btn-split').classList.toggle('active', !!state.splitViewActive);
    $('blocked-badge').textContent = (state.telemetry && state.telemetry.blockedCount) || 0;
    $('perf-pill').textContent = `${(state.telemetry && state.telemetry.memoryMB) || 0} MB RAM`;
    const vpnOn = state.telemetry && state.telemetry.vpnConnected;
    $('btn-vpn').classList.toggle('active', !!vpnOn);
    $('vpn-label').textContent = vpnOn ? 'VPN ON' : 'VPN';
    $('preset-badge').textContent = (state.settings.shortcut_preset || 'vscode').toUpperCase();
  }

  window.__onNativeState = (next) => {
    state = next;
    renderState();
  };

  // --- Omnibox Suggestions ---
  const addrInput = $('address-input');
  addrInput.addEventListener('focus', () => {
    addrInput.select();
    renderOmniboxSuggestions(addrInput.value === 'https://ultralig.ht/' ? '' : addrInput.value);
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
            <div style="font-size:13px;font-weight:600;display:flex;align-items:center;gap:6px">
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

  // --- VS Code Command Palette (Zero AI/Copilot items; 'build' opens Build Window) ---
  const baseCommands = [
    { id: 'new-tab', label: 'Tab: New Tab', kbd: 'Ctrl+T', run: () => ulb.newTab('file:///pages/homepage.html') },
    { id: 'import', label: 'Import: Import Data from Google Chrome & Chromium Browsers', kbd: 'Ctrl+Shift+O', run: () => openImportModal() },
    { id: 'split', label: 'View: Toggle Split View (Side-by-Side / Top-Bottom)', kbd: 'Ctrl+\\', run: () => ulb.toggleSplitView(0) },
    { id: 'workspaces', label: 'Workspaces: Open Workspaces & Auto-Group Tabs', kbd: 'Ctrl+Shift+G', run: () => openWorkspacesPanel() },
    { id: 'hibernate', label: 'Memory: Hibernate Inactive Tabs Now', kbd: 'Ctrl+Shift+H', run: () => ulb.hibernateInactive() },
    { id: 'terminal', label: 'Panel: Toggle Integrated Native Terminal', kbd: 'Ctrl+~', run: () => openTerminalPanel() },
    { id: 'privacy', label: 'Privacy: Open Privacy Dashboard & Ad Blocker', kbd: 'Alt+P', run: () => openPrivacyPanel() },
    { id: 'vpn', label: 'Network: Open Built-In VPN Tunnel', kbd: 'Alt+V', run: () => openVpnPanel() },
    { id: 'extensions', label: 'Extensions: Open Sandboxed Plugin Marketplace', kbd: 'Ctrl+Shift+X', run: () => openExtensionsPanel() },
    { id: 'downloads', label: 'Downloads: Show Downloads Manager', kbd: 'Ctrl+J', run: () => openDownloadsPanel() },
    { id: 'mobile', label: 'View: Toggle Mobile / Portrait Layout', kbd: 'Alt+M', run: () => ulb.updateSetting('mobile_layout_forced', String(!state.settings.mobile_layout_forced)) },
    { id: 'sync', label: 'Sync: Export Local-First Workspace Sync Bundle', kbd: 'Alt+S', run: () => { const r = JSON.parse(ulb.exportSyncBundle()); alert('Exported sync bundle: ' + r.path); } },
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

    // Exclusive rule: Build Window appears ONLY when typing 'build' in Command Palette
    if (q.includes('build')) {
      list.unshift({
        id: 'open-build-window',
        label: 'Build Window: Multiplatform Build & Package Downloader (v3.0.2)',
        kbd: 'BUILD',
        run: () => openBuildWindow()
      });
    }

    const container = $('palette-list');
    container.innerHTML = list.map((c, idx) => `
      <div class="cmd-item ${idx === 0 ? 'selected' : ''}" data-idx="${idx}">
        <span style="font-size:13px;font-weight:500">${esc(c.label)}</span>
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
      if (list.length) { closeAllOverlays(); list[0].run(); }
    } else if (e.key === 'Escape') {
      closeAllOverlays();
    }
  });

  // --- Import from Google Chrome & Chromium Browsers Modal ---
  function openImportModal() {
    openOverlay('modal-import');
    refreshImportModal();
  }
  window.openImportModal = openImportModal;

  function refreshImportModal() {
    if (!window.ulb || !ulb.detectChromiumBrowsers) return;
    const list = JSON.parse(ulb.detectChromiumBrowsers());
    const status = $('import-status');
    const container = $('import-browsers-list');
    if (!list.length) {
      status.textContent = 'No Chrome or Chromium-based browser profiles were detected on this system.';
      container.innerHTML = '<div class="list-card" style="justify-content:center;color:var(--muted)">Supported: Google Chrome, Microsoft Edge, Brave, Opera, Opera GX, Vivaldi, Arc, Chromium</div>';
      return;
    }
    status.textContent = `Detected ${list.length} Chromium browser profile(s) ready for one-click import:`;
    container.innerHTML = list.map(b => `
      <div class="list-card">
        <div>
          <div style="font-size:13.5px;font-weight:700">${esc(b.name)} <span class="badge-pill">${esc(b.profile)}</span></div>
          <div style="font-size:11.5px;color:var(--muted);margin-top:3px">
            ${b.hasBookmarks ? 'Bookmarks · ' : ''}${b.hasHistory ? 'History · ' : ''}${b.hasExtensions ? (b.extensionCount + ' Extensions · ') : ''}${b.hasPreferences ? 'Preferences' : ''}
          </div>
        </div>
        <button class="btn-accent" onclick="runChromiumImport('${esc(b.id)}')">Import</button>
      </div>
    `).join('');
  }
  window.refreshImportModal = refreshImportModal;

  window.runChromiumImport = (browserId) => {
    if (!window.ulb || !ulb.importChromiumData) return;
    const bm = $('imp-bookmarks').checked;
    const hi = $('imp-history').checked;
    const ex = $('imp-extensions').checked;
    const pr = $('imp-prefs').checked;
    const res = JSON.parse(ulb.importChromiumData(browserId, bm, hi, ex, pr));
    $('import-status').innerHTML = res.ok
      ? `<span style="color:var(--ok);font-weight:600">✓ ${esc(res.message)}</span>`
      : `<span style="color:#f87171">${esc(res.message)}</span>`;
  };

  // --- Build Window (v3.0.2) ---
  function openBuildWindow() {
    openOverlay('modal-build');
    if (!window.ulb || !ulb.getBuildMatrix) return;
    const data = JSON.parse(ulb.getBuildMatrix());
    $('build-ver-badge').textContent = 'v' + data.version;
    $('build-targets-list').innerHTML = data.targets.map(t => {
      const sizeStr = t.sizeBytes > 0 ? `${(t.sizeBytes / (1024 * 1024)).toFixed(2)} MB` : 'CI Release Artifact';
      const isReady = t.status === 'ready';
      return `
        <div class="list-card">
          <div>
            <div style="font-size:13px;font-weight:700">${esc(t.label)}
              <span class="badge-pill ${isReady ? 'ok' : ''}" style="margin-left:6px">${isReady ? 'BUILT' : 'RELEASE'}</span>
            </div>
            <div style="font-size:11.5px;color:var(--muted);margin-top:2px">${esc(t.artifact)} · ${esc(sizeStr)}</div>
          </div>
          <div style="display:flex;gap:6px">
            <button class="btn-accent" onclick="downloadBuildTarget('${esc(t.id)}','${esc(t.downloadUrl)}',${isReady})">${isReady ? 'Open / Download' : 'Download'}</button>
            <button class="btn-ghost" onclick="startBuildTarget('${esc(t.id)}')">Build</button>
          </div>
        </div>
      `;
    }).join('');
  }
  window.downloadBuildTarget = (id, url, isLocal) => {
    if (isLocal && window.ulb) {
      ulb.buildAction('reveal', id);
      $('build-status-banner').innerHTML = `<span style="color:var(--ok)">✓ Revealed local package for <strong>${esc(id)}</strong>.</span>`;
    } else if (url && window.ulb) {
      closeAllOverlays();
      ulb.newTab(url);
    }
  };
  window.startBuildTarget = (id) => {
    const res = JSON.parse(ulb.buildAction('build', id));
    $('build-status-banner').innerHTML = `<span style="color:var(--accent-text)">${esc(res.message)}</span>`;
  };
  $('btn-final-build').onclick = () => startBuildTarget('all');

  // --- Workspaces Drawer ---
  function openWorkspacesPanel() {
    openOverlay('panel-workspaces');
    const wsList = (state.workspaces && state.workspaces.workspaces) || [];
    $('workspaces-body').innerHTML = `
      <div style="margin-bottom:10px">
        <button class="btn-accent" style="width:100%" onclick="ulb.aiAutoGroupTabs();openWorkspacesPanel()">Smart Group Open Tabs</button>
      </div>
      ${wsList.map(w => `
        <div class="list-card" style="cursor:pointer;${w.id === state.workspaces.active ? 'border-color:var(--accent)' : ''}" onclick="ulb.setWorkspace('${esc(w.id)}');closeAllOverlays()">
          <div>
            <div style="font-size:13px;font-weight:600">${esc(w.name)}</div>
            <div style="font-size:11.5px;color:var(--muted)">${(w.tabs || []).length} tab(s)</div>
          </div>
          <span class="badge-pill" style="color:${esc(w.color)}">●</span>
        </div>
      `).join('')}
    `;
  }
  window.openWorkspacesPanel = openWorkspacesPanel;

  // --- Privacy Dashboard ---
  function openPrivacyPanel() {
    openOverlay('panel-privacy');
    const stats = JSON.parse(ulb.getPrivacyStats());
    const drm = JSON.parse(ulb.getDrmStatus());
    $('privacy-body').innerHTML = `
      <div class="stat-grid">
        <div class="stat-box"><div class="stat-num">${stats.totalBlocked || 0}</div><div class="stat-lbl">Blocked</div></div>
        <div class="stat-box"><div class="stat-num">${stats.trackersBlocked || 0}</div><div class="stat-lbl">Trackers</div></div>
        <div class="stat-box"><div class="stat-num">${stats.bandwidthSavedKB || 0} KB</div><div class="stat-lbl">Saved</div></div>
      </div>
      <div class="list-card">
        <div>
          <div style="font-weight:600;font-size:13px">Ad &amp; Tracker Shield</div>
          <div style="font-size:11.5px;color:var(--muted)">${stats.ruleCount || 0} active rules</div>
        </div>
        <button class="btn-accent" onclick="ulb.toggleAdblock();openPrivacyPanel()">${stats.enabled ? 'Enabled' : 'Paused'}</button>
      </div>
      <div class="list-card">
        <div>
          <div style="font-weight:600;font-size:13px">Isolated DRM Engine <span class="tab-drm-badge">[DRM]</span></div>
          <div style="font-size:11.5px;color:var(--muted)">${esc(drm.backend)}</div>
        </div>
        <span class="badge-pill ok">${drm.runtimeAvailable ? 'READY' : 'FALLBACK'}</span>
      </div>
      <div style="margin-top:8px">
        <button class="btn-ghost" style="width:100%" onclick="openVpnPanel()">Configure Built-In WireGuard VPN →</button>
      </div>
    `;
  }
  window.openPrivacyPanel = openPrivacyPanel;

  // --- Built-In VPN Tunnel ---
  function openVpnPanel() {
    openOverlay('panel-vpn');
    const vpn = JSON.parse(ulb.getVpnStatus());
    $('vpn-body').innerHTML = `
      <div class="list-card">
        <div>
          <div style="font-size:13.5px;font-weight:700">${vpn.connected ? 'Tunnel Connected' : 'Tunnel Disconnected'}</div>
          <div style="font-size:11.5px;color:var(--muted)">${esc(vpn.activeNode.country)} · ${esc(vpn.activeNode.ip)} · ${vpn.activeNode.latencyMs}ms</div>
        </div>
        <button class="btn-accent" onclick="ulb.vpnAction('toggle','');openVpnPanel()">${vpn.connected ? 'Disconnect' : 'Connect'}</button>
      </div>
      <div style="display:flex;gap:6px;margin-bottom:10px;flex-wrap:wrap">
        <button class="btn-ghost" onclick="ulb.vpnAction('killswitch','${!vpn.killSwitch}');openVpnPanel()">Kill Switch: ${vpn.killSwitch ? 'ON' : 'OFF'}</button>
        <button class="btn-ghost" onclick="ulb.vpnAction('doh','${!vpn.doh}');openVpnPanel()">DoH: ${vpn.doh ? 'ON' : 'OFF'}</button>
        <button class="btn-ghost" onclick="ulb.vpnAction('webrtc','${!vpn.webrtcGuard}');openVpnPanel()">WebRTC Guard: ${vpn.webrtcGuard ? 'ON' : 'OFF'}</button>
      </div>
      ${vpn.nodes.map(n => `
        <div class="list-card" style="cursor:pointer;${n.id === vpn.activeNode.id ? 'border-color:var(--accent)' : ''}" onclick="ulb.vpnAction('connect','${esc(n.id)}');openVpnPanel()">
          <div>
            <div style="font-weight:600;font-size:13px">${esc(n.flag)} · ${esc(n.country)} — ${esc(n.city)}</div>
            <div style="font-size:11.5px;color:var(--muted)">${esc(n.ip)}</div>
          </div>
          <span class="kbd">${n.latencyMs} ms</span>
        </div>
      `).join('')}
    `;
  }
  window.openVpnPanel = openVpnPanel;

  // --- Sandboxed Extensions & Permission Prompt ---
  function openExtensionsPanel() {
    openOverlay('panel-extensions');
    const exts = JSON.parse(ulb.getExtensions());
    $('extensions-body').innerHTML = exts.map(e => `
      <div class="list-card" style="flex-direction:column;align-items:stretch;gap:8px">
        <div style="display:flex;justify-content:space-between;align-items:center">
          <div>
            <div style="font-size:13px;font-weight:700">${esc(e.name)} <span class="kbd">v${esc(e.version)}</span></div>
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
    openOverlay('modal-permission');
    $('perm-body').innerHTML = `
      <p style="font-size:13px;margin-bottom:10px"><strong>${esc(ext.name)}</strong> by ${esc(ext.author)} requests sandboxed permissions:</p>
      <div style="margin-bottom:14px">
        ${ext.permissions.map(p => `<div class="list-card" style="padding:8px 10px"><span><strong>${esc(p)}</strong></span><span class="kbd">Sandboxed</span></div>`).join('')}
      </div>
      <div style="display:flex;justify-content:flex-end;gap:8px">
        <button class="btn-ghost" onclick="openExtensionsPanel()">Deny</button>
        <button class="btn-accent" onclick="ulb.extensionAction('install','${esc(ext.id)}');openExtensionsPanel()">Approve &amp; Install</button>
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
            <div style="font-weight:600;font-size:13px;overflow:hidden;text-overflow:ellipsis">${esc(d.filename || 'download')}</div>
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

  // --- Terminal ---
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

  // --- Settings & Keymaps ---
  function openSettingsModal() {
    openOverlay('modal-settings');
    const s = JSON.parse(ulb.getSettings());
    $('settings-body').innerHTML = `
      <div class="list-card">
        <div><div style="font-weight:600">Accent Color (Default: Purple)</div><div style="font-size:11.5px;color:var(--muted)">Applies crisp highlights across the UI</div></div>
        <div style="display:flex;gap:6px">
          ${['#8b5cf6','#ec4899','#06b6d4','#10b981','#f59e0b'].map(c =>
            `<button style="width:22px;height:22px;border-radius:999px;border:2px solid #fff;background:${c};cursor:pointer" onclick="ulb.updateSetting('accent_color','${c}');openSettingsModal()"></button>`
          ).join('')}
        </div>
      </div>
      <div class="list-card">
        <div><div style="font-weight:600">Theme</div><div style="font-size:11.5px;color:var(--muted)">Obsidian, Midnight, or Light</div></div>
        <div style="display:flex;gap:6px">
          ${['obsidian','midnight','light'].map(th =>
            `<button class="${s.theme === th ? 'btn-accent' : 'btn-ghost'}" onclick="ulb.updateSetting('theme','${th}');openSettingsModal()">${th}</button>`
          ).join('')}
        </div>
      </div>
      <div class="list-card">
        <div><div style="font-weight:600">Keyboard Shortcut Preset</div><div style="font-size:11.5px;color:var(--muted)">VS Code Hybrid, Chrome, Opera, or Arc</div></div>
        <div style="display:flex;gap:6px">
          ${['vscode','chrome','opera','arc'].map(p =>
            `<button class="${s.shortcut_preset === p ? 'btn-accent' : 'btn-ghost'}" onclick="ulb.updateSetting('shortcut_preset','${p}');openSettingsModal()">${p.toUpperCase()}</button>`
          ).join('')}
        </div>
      </div>
      <div class="list-card">
        <div><div style="font-weight:600">Import from Google Chrome / Chromium</div><div style="font-size:11.5px;color:var(--muted)">Bookmarks, History, Extensions &amp; Search Engine</div></div>
        <button class="btn-accent" onclick="openImportModal()">Open Importer</button>
      </div>
      <div class="list-card">
        <div><div style="font-weight:600">Mobile / Portrait Adaptive Layout</div><div style="font-size:11.5px;color:var(--muted)">Top/bottom split view &amp; touch drawers</div></div>
        <button class="btn-accent" onclick="ulb.updateSetting('mobile_layout_forced','${!s.mobile_layout_forced}');openSettingsModal()">${s.mobile_layout_forced ? 'ON' : 'AUTO'}</button>
      </div>
      <div class="list-card">
        <div><div style="font-weight:600">Hardware DRM Subsystem <span class="tab-drm-badge">[DRM]</span></div><div style="font-size:11.5px;color:var(--muted)">Isolated WebView2 host for YouTube 4K &amp; Netflix HDR</div></div>
        <button class="btn-accent" onclick="ulb.updateSetting('enable_drm_webview','${!s.enable_drm_webview}');openSettingsModal()">${s.enable_drm_webview ? 'ENABLED' : 'OFF'}</button>
      </div>
    `;
  }
  window.openSettingsModal = openSettingsModal;

  // --- Main Menu ---
  function openMainMenu() {
    openOverlay('panel-menu');
    const items = [
      ['New Tab', 'Ctrl+T', () => ulb.newTab('file:///pages/homepage.html')],
      ['Import from Chrome / Chromium', 'Ctrl+Shift+O', () => openImportModal()],
      ['Toggle Split View', 'Ctrl+\\', () => ulb.toggleSplitView(0)],
      ['Workspaces & Tab Groups', 'Ctrl+Shift+G', () => openWorkspacesPanel()],
      ['Privacy Dashboard & Ad Blocker', 'Alt+P', () => openPrivacyPanel()],
      ['Built-In VPN Tunnel', 'Alt+V', () => openVpnPanel()],
      ['Extensions Marketplace', 'Ctrl+Shift+X', () => openExtensionsPanel()],
      ['Downloads', 'Ctrl+J', () => openDownloadsPanel()],
      ['Integrated Terminal', 'Ctrl+~', () => openTerminalPanel()],
      ['Command Palette', 'Ctrl+Shift+P', () => openCommandPalette()],
      ['Settings & Keymaps', 'Ctrl+,', () => openSettingsModal()]
    ];
    $('menu-items').innerHTML = items.map((m, i) => `
      <div class="cmd-item" data-m="${i}">
        <span style="font-size:13px;font-weight:500">${m[0]}</span>
        <span class="kbd">${m[1]}</span>
      </div>
    `).join('');
    $('menu-items').querySelectorAll('.cmd-item').forEach(el => {
      el.onclick = () => { const fn = items[Number(el.dataset.m)][2]; closeAllOverlays(); fn(); };
    });
  }

  window.__openNamedPanel = (name) => {
    if (name === 'privacy') openPrivacyPanel();
    else if (name === 'vpn') openVpnPanel();
    else if (name === 'extensions') openExtensionsPanel();
    else if (name === 'settings') openSettingsModal();
    else if (name === 'import') openImportModal();
    else if (name === 'palette') openCommandPalette();
    else if (name === 'terminal') openTerminalPanel();
    else if (name === 'downloads') openDownloadsPanel();
    else if (name === 'workspaces') openWorkspacesPanel();
  };

  window.__togglePanel = (name) => {
    if (name === 'terminal') activeOverlay === 'panel-terminal' ? closeAllOverlays() : openTerminalPanel();
  };

  // --- Wire Chrome Controls ---
  $('btn-brand').onclick = () => ulb.navigate('file:///pages/homepage.html');
  $('btn-home').onclick = () => ulb.navigate('file:///pages/homepage.html');
  $('btn-new-tab').onclick = () => ulb.newTab('file:///pages/homepage.html');
  $('btn-workspaces').onclick = () => openWorkspacesPanel();
  $('btn-back').onclick = () => ulb.back();
  $('btn-fwd').onclick = () => ulb.forward();
  $('btn-reload').onclick = () => ulb.reload();
  $('btn-split').onclick = () => ulb.toggleSplitView(0);
  $('btn-import').onclick = () => openImportModal();
  $('btn-privacy').onclick = () => openPrivacyPanel();
  $('btn-vpn').onclick = () => openVpnPanel();
  $('btn-downloads').onclick = () => openDownloadsPanel();
  $('btn-extensions').onclick = () => openExtensionsPanel();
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
  ['drag-left', 'drag-right'].forEach(id => {
    $(id).addEventListener('mousedown', (e) => {
      if (e.button === 0 && window.ulb) ulb.windowDrag();
    });
  });

  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && activeOverlay) { closeAllOverlays(); return; }
    if ((e.ctrlKey || e.metaKey) && e.shiftKey && e.key.toLowerCase() === 'p') { e.preventDefault(); openCommandPalette(); }
    else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); openCommandPalette(); }
    else if ((e.ctrlKey || e.metaKey) && e.shiftKey && e.key.toLowerCase() === 'o') { e.preventDefault(); openImportModal(); }
    else if ((e.ctrlKey || e.metaKey) && e.key === '`') { e.preventDefault(); window.__togglePanel('terminal'); }
    else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'l') { e.preventDefault(); addrInput.focus(); }
  });

  if (window.ulb && ulb.getFullState) {
    try { state = JSON.parse(ulb.getFullState()); renderState(); } catch (_) {}
  }
})();
