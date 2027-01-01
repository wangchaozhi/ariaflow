const DEFAULT_CONFIG = {
  mode: "bridge", // "bridge" | "rpc"
  bridgeUrl: "http://127.0.0.1:16800",
  bridgeToken: "",
  rpcUrl: "http://127.0.0.1:6800/jsonrpc",
  rpcSecret: "",
  autoIntercept: false,
  minSizeMB: 10,
  split: 16
};

const MENU_ID_LINK = "ariaflow-send-link";

async function loadConfig() {
  const stored = await chrome.storage.local.get(DEFAULT_CONFIG);
  return { ...DEFAULT_CONFIG, ...stored };
}

function notify(title, message) {
  try {
    chrome.notifications.create({
      type: "basic",
      iconUrl: "icons/icon128.png",
      title,
      message
    });
  } catch (_) {
    // Notifications may be disabled by browser policy
  }
}

async function sendToAriaFlow(url, extra = {}) {
  const cfg = await loadConfig();
  const trimmed = (url || "").trim();
  if (!trimmed) {
    throw new Error("Empty download URL");
  }

  if (cfg.mode === "bridge") {
    const base = cfg.bridgeUrl.replace(/\/+$/, "");
    const resp = await fetch(`${base}/api/add`, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        "X-AriaFlow-Token": (cfg.bridgeToken || "").trim()
      },
      body: JSON.stringify({
        url: trimmed,
        filename: extra.filename || "",
        dir: extra.dir || "",
        split: Number(cfg.split) || 16
      })
    });
    const data = await resp.json().catch(() => ({}));
    if (!resp.ok || !data.ok) {
      throw new Error(data.error || `Bridge HTTP ${resp.status}`);
    }
    return { mode: "bridge", data };
  }

  // Direct aria2 JSON-RPC mode
  const params = [];
  if (cfg.rpcSecret && cfg.rpcSecret.trim()) {
    params.push(`token:${cfg.rpcSecret.trim()}`);
  }
  params.push([trimmed]);
  const options = {
    split: String(Number(cfg.split) || 16),
    "max-connection-per-server": String(Math.min(Number(cfg.split) || 16, 16))
  };
  if (extra.filename) {
    options.out = extra.filename;
  }
  params.push(options);

  const resp = await fetch(cfg.rpcUrl.trim(), {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      jsonrpc: "2.0",
      id: `af-${Date.now()}`,
      method: "aria2.addUri",
      params
    })
  });
  const data = await resp.json().catch(() => ({}));
  if (!resp.ok || data.error) {
    throw new Error((data.error && data.error.message) || `RPC HTTP ${resp.status}`);
  }
  return { mode: "rpc", data };
}

chrome.runtime.onInstalled.addListener(() => {
  chrome.contextMenus.removeAll(() => {
    chrome.contextMenus.create({
      id: MENU_ID_LINK,
      title: "使用 AriaFlow 下载",
      contexts: ["link"]
    });
  });
});

chrome.contextMenus.onClicked.addListener(async (info) => {
  if (info.menuItemId !== MENU_ID_LINK || !info.linkUrl) {
    return;
  }
  try {
    await sendToAriaFlow(info.linkUrl);
    notify("AriaFlow", "已发送链接至 AriaFlow 开始下载");
  } catch (err) {
    notify("AriaFlow 发送失败", String(err.message || err));
  }
});

chrome.downloads.onCreated.addListener(async (item) => {
  const cfg = await loadConfig();
  if (!cfg.autoIntercept) {
    return;
  }
  const url = (item.finalUrl || item.url || "").trim();
  if (!/^https?:\/\//i.test(url)) {
    return;
  }
  const minBytes = Math.max(0, Number(cfg.minSizeMB) || 0) * 1024 * 1024;
  if (minBytes > 0 && item.fileSize > 0 && item.fileSize < minBytes) {
    return;
  }
  if (cfg.mode === "bridge" && !cfg.bridgeToken.trim()) {
    return;
  }

  try {
    const baseName = item.filename ? item.filename.split(/[\\/]/).pop() : "";
    await sendToAriaFlow(url, { filename: baseName });
    await chrome.downloads.cancel(item.id);
    await chrome.downloads.erase({ id: item.id });
    notify("AriaFlow 已接管下载", baseName || url);
  } catch (_) {
    // Let browser continue native download if AriaFlow isn't reachable
  }
});

chrome.runtime.onMessage.addListener((msg, _sender, sendResponse) => {
  if (!msg || !msg.type) {
    return false;
  }
  if (msg.type === "SEND_URL") {
    sendToAriaFlow(msg.url, msg.extra || {})
      .then((res) => sendResponse({ ok: true, res }))
      .catch((err) => sendResponse({ ok: false, error: String(err.message || err) }));
    return true;
  }
  if (msg.type === "CHECK_HEALTH") {
    loadConfig().then(async (cfg) => {
      try {
        if (cfg.mode === "bridge") {
          const base = cfg.bridgeUrl.replace(/\/+$/, "");
          const r = await fetch(`${base}/health`);
          const data = await r.json();
          sendResponse({ ok: Boolean(r.ok && data.ok), detail: data });
        } else {
          const params = cfg.rpcSecret ? [`token:${cfg.rpcSecret}`] : [];
          const r = await fetch(cfg.rpcUrl.trim(), {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ jsonrpc: "2.0", id: "ping", method: "aria2.getVersion", params })
          });
          const data = await r.json();
          sendResponse({ ok: Boolean(r.ok && data.result), detail: data.result || data.error });
        }
      } catch (err) {
        sendResponse({ ok: false, error: String(err.message || err) });
      }
    });
    return true;
  }
  return false;
});
