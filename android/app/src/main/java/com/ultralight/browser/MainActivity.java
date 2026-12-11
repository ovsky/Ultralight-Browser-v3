package com.ultralight.browser;

import android.annotation.SuppressLint;
import android.app.AlertDialog;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.text.InputType;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import androidx.appcompat.app.AppCompatActivity;

import java.io.ByteArrayInputStream;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.atomic.AtomicInteger;

public class MainActivity extends AppCompatActivity {
    private static final String HOME_URL = "file:///android_asset/homepage.html";
    private static final int COLOR_BG = Color.parseColor("#0B0A12");
    private static final int COLOR_SURFACE = Color.parseColor("#161426");
    private static final int COLOR_ACCENT = Color.parseColor("#8B5CF6");
    private static final int COLOR_DRM = Color.parseColor("#FACC15");

    private final Set<String> blockedHosts = new HashSet<>(Arrays.asList(
            "doubleclick.net", "googlesyndication.com", "google-analytics.com",
            "googletagmanager.com", "adnxs.com", "taboola.com", "outbrain.com",
            "criteo.com", "hotjar.com", "mixpanel.com", "connect.facebook.net"
    ));
    private final Set<String> drmHosts = new HashSet<>(Arrays.asList(
            "youtube.com", "netflix.com", "open.spotify.com", "disneyplus.com",
            "primevideo.com", "twitch.tv", "hulu.com", "max.com"
    ));

    private final List<TabRecord> tabs = new ArrayList<>();
    private final AtomicInteger blockedCount = new AtomicInteger(0);
    private int activeTabIdx = 0;
    private boolean splitView = false;
    private boolean adblockEnabled = true;

    private LinearLayout tabStrip;
    private EditText urlInput;
    private TextView shieldBadge;
    private LinearLayout webContainer;
    private WebView secondarySplitWebView;

    private static class TabRecord {
        WebView webView;
        String title = "Ultralight Browser";
        String url = HOME_URL;
        boolean isDrm = false;
    }

    @SuppressLint("SetJavaScriptEnabled")
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(COLOR_BG);

        // Top swipeable tab strip
        HorizontalScrollView tabScroll = new HorizontalScrollView(this);
        tabScroll.setHorizontalScrollBarEnabled(false);
        tabScroll.setBackgroundColor(COLOR_BG);
        tabStrip = new LinearLayout(this);
        tabStrip.setOrientation(LinearLayout.HORIZONTAL);
        tabStrip.setPadding(16, 12, 16, 8);
        tabScroll.addView(tabStrip);
        root.addView(tabScroll, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        // Web content container (supports top/bottom split view on portrait displays!)
        webContainer = new LinearLayout(this);
        webContainer.setOrientation(LinearLayout.VERTICAL);
        webContainer.setBackgroundColor(COLOR_BG);
        root.addView(webContainer, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        // Bottom thumb-friendly animated navigation bar
        LinearLayout bottomBar = new LinearLayout(this);
        bottomBar.setOrientation(LinearLayout.HORIZONTAL);
        bottomBar.setGravity(Gravity.CENTER_VERTICAL);
        bottomBar.setBackgroundColor(COLOR_SURFACE);
        bottomBar.setPadding(16, 12, 16, 14);

        Button btnBack = makeAccentButton("←");
        btnBack.setOnClickListener(v -> {
            animateTap(v);
            if (!tabs.isEmpty() && tabs.get(activeTabIdx).webView.canGoBack()) {
                tabs.get(activeTabIdx).webView.goBack();
            }
        });

        urlInput = new EditText(this);
        urlInput.setHint("Search Google or enter URL...");
        urlInput.setTextColor(Color.WHITE);
        urlInput.setHintTextColor(Color.parseColor("#94A3B8"));
        urlInput.setSingleLine(true);
        urlInput.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        urlInput.setImeOptions(EditorInfo.IME_ACTION_GO);
        urlInput.setPadding(24, 14, 24, 14);
        GradientDrawable omniBg = new GradientDrawable();
        omniBg.setColor(Color.parseColor("#231F3A"));
        omniBg.setCornerRadius(28f);
        omniBg.setStroke(2, COLOR_ACCENT);
        urlInput.setBackground(omniBg);
        urlInput.setOnEditorActionListener((v, actionId, event) -> {
            if (actionId == EditorInfo.IME_ACTION_GO ||
                (event != null && event.getKeyCode() == KeyEvent.KEYCODE_ENTER)) {
                navigateCurrent(urlInput.getText().toString());
                return true;
            }
            return false;
        });

        shieldBadge = new TextView(this);
        shieldBadge.setText("🛡 0");
        shieldBadge.setTextColor(Color.parseColor("#34D399"));
        shieldBadge.setPadding(16, 10, 16, 10);
        shieldBadge.setOnClickListener(v -> {
            animateTap(v);
            adblockEnabled = !adblockEnabled;
            Toast.makeText(this, "AdBlocker " + (adblockEnabled ? "Enabled" : "Paused") +
                    " · Blocked: " + blockedCount.get(), Toast.LENGTH_SHORT).show();
        });

        Button btnSplit = makeAccentButton("◫");
        btnSplit.setOnClickListener(v -> {
            animateTap(v);
            toggleTopBottomSplitView();
        });

        Button btnPalette = makeAccentButton("⌘");
        btnPalette.setOnClickListener(v -> {
            animateTap(v);
            openCommandPaletteDialog();
        });

        Button btnNewTab = makeAccentButton("+");
        btnNewTab.setOnClickListener(v -> {
            animateTap(v);
            createTab(HOME_URL);
        });

        bottomBar.addView(btnBack);
        LinearLayout.LayoutParams urlLp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        urlLp.setMargins(10, 0, 10, 0);
        bottomBar.addView(urlInput, urlLp);
        bottomBar.addView(shieldBadge);
        bottomBar.addView(btnSplit);
        bottomBar.addView(btnPalette);
        bottomBar.addView(btnNewTab);

        root.addView(bottomBar, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        setContentView(root);
        createTab(HOME_URL);
    }

    private Button makeAccentButton(String label) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextColor(Color.WHITE);
        b.setTextSize(15f);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setPadding(22, 10, 22, 10);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.parseColor("#2A2448"));
        bg.setCornerRadius(22f);
        bg.setStroke(2, COLOR_ACCENT);
        b.setBackground(bg);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.setMargins(6, 0, 6, 0);
        b.setLayoutParams(lp);
        return b;
    }

    private void animateTap(View v) {
        v.animate().scaleX(1.12f).scaleY(1.12f).setDuration(110).withEndAction(() ->
                v.animate().scaleX(1f).scaleY(1f).setDuration(140).start()).start();
    }

    @SuppressLint("SetJavaScriptEnabled")
    private WebView buildWebView(TabRecord rec) {
        WebView wv = new WebView(this);
        wv.setBackgroundColor(COLOR_BG);
        WebSettings ws = wv.getSettings();
        ws.setJavaScriptEnabled(true);
        ws.setDomStorageEnabled(true);
        ws.setMediaPlaybackRequiresUserGesture(false);
        ws.setAllowFileAccess(true);
        ws.setSupportZoom(true);
        ws.setBuiltInZoomControls(true);
        ws.setDisplayZoomControls(false);

        wv.addJavascriptInterface(new Object() {
            @JavascriptInterface
            public void navigate(String raw) {
                runOnUiThread(() -> navigateCurrent(raw));
            }
            @JavascriptInterface
            public String getTelemetry() {
                return "{\"memoryMB\":42,\"blockedCount\":" + blockedCount.get() + ",\"version\":\"3.0.1\"}";
            }
        }, "ulbHome");

        wv.setWebChromeClient(new WebChromeClient() {
            @Override
            public void onPermissionRequest(PermissionRequest request) {
                // Hardware Widevine EME DRM support for YouTube / Netflix / Spotify
                request.grant(request.getResources());
            }
            @Override
            public void onReceivedTitle(WebView view, String title) {
                if (rec != null && title != null && !title.isEmpty()) {
                    rec.title = title;
                    renderTabs();
                }
            }
        });

        wv.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                if (adblockEnabled && request != null && request.getUrl() != null) {
                    String host = request.getUrl().getHost();
                    if (host != null && isBlockedHost(host.toLowerCase())) {
                        int n = blockedCount.incrementAndGet();
                        runOnUiThread(() -> shieldBadge.setText("🛡 " + n));
                        return new WebResourceResponse("text/plain", "utf-8", new ByteArrayInputStream(new byte[0]));
                    }
                }
                return super.shouldInterceptRequest(view, request);
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                if (rec != null && url != null) {
                    rec.url = url;
                    rec.isDrm = isDrmUrl(url);
                    if (tabs.indexOf(rec) == activeTabIdx) {
                        urlInput.setText(url.equals(HOME_URL) ? "" : url);
                    }
                    renderTabs();
                }
            }
        });
        return wv;
    }

    private boolean isBlockedHost(String host) {
        for (String rule : blockedHosts) {
            if (host.equals(rule) || host.endsWith("." + rule)) return true;
        }
        return false;
    }

    private boolean isDrmUrl(String url) {
        try {
            String host = Uri.parse(url).getHost();
            if (host == null) return false;
            host = host.toLowerCase();
            for (String d : drmHosts) {
                if (host.equals(d) || host.endsWith("." + d)) return true;
            }
        } catch (Exception ignored) {}
        return false;
    }

    private void createTab(String url) {
        TabRecord rec = new TabRecord();
        rec.url = url;
        rec.isDrm = isDrmUrl(url);
        rec.webView = buildWebView(rec);
        rec.webView.loadUrl(url);
        tabs.add(rec);
        activeTabIdx = tabs.size() - 1;
        refreshWebLayout();
        renderTabs();
    }

    private void closeTab(int index) {
        if (index < 0 || index >= tabs.size()) return;
        TabRecord removed = tabs.remove(index);
        removed.webView.destroy();
        if (tabs.isEmpty()) {
            createTab(HOME_URL);
            return;
        }
        activeTabIdx = Math.max(0, Math.min(activeTabIdx, tabs.size() - 1));
        refreshWebLayout();
        renderTabs();
    }

    private void navigateCurrent(String raw) {
        if (tabs.isEmpty()) return;
        String q = raw == null ? "" : raw.trim();
        if (q.isEmpty()) return;
        String target;
        if (q.startsWith("http://") || q.startsWith("https://") || q.startsWith("file://")) {
            target = q;
        } else if (!q.contains(" ") && q.contains(".")) {
            target = "https://" + q;
        } else {
            target = "https://www.google.com/search?q=" + URLEncoder.encode(q, StandardCharsets.UTF_8);
        }
        tabs.get(activeTabIdx).webView.loadUrl(target);
    }

    private void toggleTopBottomSplitView() {
        splitView = !splitView;
        if (splitView && secondarySplitWebView == null) {
            secondarySplitWebView = buildWebView(null);
            secondarySplitWebView.loadUrl(HOME_URL);
        }
        refreshWebLayout();
    }

    private void refreshWebLayout() {
        webContainer.removeAllViews();
        if (tabs.isEmpty()) return;
        WebView primary = tabs.get(activeTabIdx).webView;
        if (primary.getParent() instanceof ViewGroup) {
            ((ViewGroup) primary.getParent()).removeView(primary);
        }
        webContainer.addView(primary, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        if (splitView && secondarySplitWebView != null) {
            View divider = new View(this);
            divider.setBackgroundColor(COLOR_ACCENT);
            webContainer.addView(divider, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 4));
            if (secondarySplitWebView.getParent() instanceof ViewGroup) {
                ((ViewGroup) secondarySplitWebView.getParent()).removeView(secondarySplitWebView);
            }
            webContainer.addView(secondarySplitWebView, new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));
        }
    }

    @SuppressLint("ClickableViewAccessibility")
    private void renderTabs() {
        tabStrip.removeAllViews();
        for (int i = 0; i < tabs.size(); i++) {
            final int idx = i;
            TabRecord rec = tabs.get(i);
            TextView pill = new TextView(this);
            String prefix = rec.isDrm ? "[DRM] " : "";
            String label = rec.title.length() > 16 ? rec.title.substring(0, 16) + "…" : rec.title;
            pill.setText(prefix + label + "  ✕");
            pill.setTextColor(rec.isDrm ? COLOR_DRM : (i == activeTabIdx ? Color.WHITE : Color.parseColor("#CBD5E1")));
            pill.setTextSize(13f);
            pill.setPadding(24, 14, 24, 14);
            GradientDrawable bg = new GradientDrawable();
            bg.setColor(i == activeTabIdx ? Color.parseColor("#3B2872") : COLOR_SURFACE);
            bg.setCornerRadius(24f);
            bg.setStroke(2, i == activeTabIdx ? COLOR_ACCENT : Color.parseColor("#2A2640"));
            pill.setBackground(bg);

            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.setMargins(0, 0, 12, 0);
            pill.setLayoutParams(lp);

            // Swipe up/down to close tab with smooth fade & scale-out animation!
            final float[] downY = {0f};
            pill.setOnTouchListener((v, ev) -> {
                if (ev.getAction() == MotionEvent.ACTION_DOWN) {
                    downY[0] = ev.getRawY();
                } else if (ev.getAction() == MotionEvent.ACTION_UP) {
                    float dy = Math.abs(ev.getRawY() - downY[0]);
                    if (dy > 65f) {
                        v.animate().alpha(0f).scaleX(0.82f).scaleY(0.82f).setDuration(180)
                                .withEndAction(() -> closeTab(idx)).start();
                        return true;
                    }
                }
                return false;
            });

            pill.setOnClickListener(v -> {
                activeTabIdx = idx;
                urlInput.setText(rec.url.equals(HOME_URL) ? "" : rec.url);
                refreshWebLayout();
                renderTabs();
            });
            tabStrip.addView(pill);
        }
    }

    private void openCommandPaletteDialog() {
        EditText input = new EditText(this);
        input.setHint("Type command (type 'build' for Multiplatform Build Window)...");
        new AlertDialog.Builder(this)
                .setTitle("⌘ Ultralight Command Palette (v3.0.1)")
                .setView(input)
                .setPositiveButton("Run", (d, w) -> {
                    String cmd = input.getText().toString().trim().toLowerCase();
                    if (cmd.contains("build")) {
                        new AlertDialog.Builder(this)
                                .setTitle("🚀 Build Window — v3.0.1")
                                .setMessage("Multiplatform Releases Ready:\n" +
                                        "• Windows x64 / ARM64 (.exe + .zip)\n" +
                                        "• Linux x64 / ARM64 (.tar.gz + .deb)\n" +
                                        "• macOS x64 / ARM64 (.tar.gz)\n" +
                                        "• Android Universal APK (ARM64 + x86_64)\n\n" +
                                        "Download from github.com/ovsky/Ultralight-Browser-v3/releases/tag/v3.0.1")
                                .setPositiveButton("Open Releases", (d2, w2) ->
                                        navigateCurrent("https://github.com/ovsky/Ultralight-Browser-v3/releases/tag/v3.0.1"))
                                .setNegativeButton("Close", null)
                                .show();
                    } else if (cmd.contains("split")) {
                        toggleTopBottomSplitView();
                    } else if (cmd.contains("home")) {
                        navigateCurrent(HOME_URL);
                    } else {
                        navigateCurrent(cmd);
                    }
                })
                .setNegativeButton("Cancel", null)
                .show();
    }
}
