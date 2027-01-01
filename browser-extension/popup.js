const DEFAULT_CONFIG = {
  mode: "bridge",
  bridgeUrl: "http://127.0.0.1:16800",
  bridgeToken: "",
  rpcUrl: "http://127.0.0.1:6800/jsonrpc",
  rpcSecret: "",
  autoIntercept: false,
  minSizeMB: 10,
  split: 16
};

let currentMode = "bridge";

const $ = (id) => document.getElementById(id);

function setModeUI(mode) {
  currentMode = mode === "rpc" ? "rpc" : "bridge";
  $("modeBridge").classList.toggle("active", currentMode === "bridge");
  $("modeRpc").classList.toggle("active", currentMode === "rpc");
  $("bridgeFields").classList.toggle("hidden", currentMode !== "bridge");
  $("rpcFields").classList.toggle("hidden", currentMode !== "rpc");
}

function setFeedback(text, kind = "") {
  const el = $("sendFeedback");
  el.textContent = text;
  el.className = "hint" + (kind ? ` ${kind}` : "");
}

function setStatusPill(ok, text) {
  const el = $("statusPill");
  el.textContent = text;
  el.className = `pill ${ok === true ? "ok" : ok === false ? "err" : "pending"}`;
}

async function saveCurrentConfig() {
  const payload = {
    mode: currentMode,
    bridgeUrl: $("bridgeUrl").value.trim() || DEFAULT_CONFIG.bridgeUrl,
    bridgeToken: $("bridgeToken").value.trim(),
    rpcUrl: $("rpcUrl").value.trim() || DEFAULT_CONFIG.rpcUrl,
    rpcSecret: $("rpcSecret").value.trim(),
    autoIntercept: $("autoIntercept").checked,
    minSizeMB: Math.max(0, Number($("minSizeMB").value) || 0)
  };
  await chrome.storage.local.set(payload);
  return payload;
}

function checkHealth() {
  setStatusPill(null, "检测中...");
  chrome.runtime.sendMessage({ type: "CHECK_HEALTH" }, (resp) => {
    if (chrome.runtime.lastError || !resp || !resp.ok) {
      setStatusPill(false, "未连接");
      return;
    }
    const label = resp.detail && resp.detail.activeNode
      ? `已连接 · ${resp.detail.activeNode}`
      : "已连接";
    setStatusPill(true, label.slice(0, 18));
  });
}

document.addEventListener("DOMContentLoaded", async () => {
  const cfg = await chrome.storage.local.get(DEFAULT_CONFIG);
  setModeUI(cfg.mode);
  $("bridgeUrl").value = cfg.bridgeUrl;
  $("bridgeToken").value = cfg.bridgeToken;
  $("rpcUrl").value = cfg.rpcUrl;
  $("rpcSecret").value = cfg.rpcSecret;
  $("autoIntercept").checked = Boolean(cfg.autoIntercept);
  $("minSizeMB").value = cfg.minSizeMB;

  checkHealth();

  $("modeBridge").addEventListener("click", () => setModeUI("bridge"));
  $("modeRpc").addEventListener("click", () => setModeUI("rpc"));

  $("saveBtn").addEventListener("click", async () => {
    await saveCurrentConfig();
    setFeedback("设置已保存", "ok");
    checkHealth();
  });

  $("testBtn").addEventListener("click", async () => {
    await saveCurrentConfig();
    checkHealth();
  });

  $("sendBtn").addEventListener("click", async () => {
    const url = $("quickUrl").value.trim();
    if (!url) {
      setFeedback("请先输入或粘贴下载链接", "err");
      return;
    }
    await saveCurrentConfig();
    setFeedback("正在推送...");
    chrome.runtime.sendMessage({ type: "SEND_URL", url }, (resp) => {
      if (chrome.runtime.lastError || !resp || !resp.ok) {
        setFeedback(`推送失败: ${(resp && resp.error) || "请确认 AriaFlow 已启动"}`, "err");
      } else {
        $("quickUrl").value = "";
        setFeedback("已提交至 AriaFlow 开始下载", "ok");
      }
    });
  });
});
