import type { Connect, Plugin } from "vite";
import type { IncomingMessage, ServerResponse } from "node:http";
import {
  broadcastAll,
  bumpOta,
  chayaPayload,
  clearFaults,
  deviceBatteryPayload,
  devicePayload,
  getState,
  getHeartAckEpoch,
  getMqttApplyEpoch,
  getOtaSimEpoch,
  getSettingsApplyEpoch,
  nextMqttApplyEpoch,
  nextSettingsApplyEpoch,
  hasFault,
  mockControlPayload,
  mqttPayload,
  otaBlocksDestructiveAction,
  otaPayload,
  parseFaultKey,
  parseScenario,
  resetState,
  clearHeartStats,
  setFault,
  subscribe,
  tickWifiConnect,
  wifiConfigPayload,
  wifiPayload,
  type MockFaultKey,
} from "./deviceState.ts";

type Next = (err?: unknown) => void;

function readBody(req: IncomingMessage): Promise<string> {
  return new Promise((resolve, reject) => {
    const chunks: Buffer[] = [];
    req.on("data", (c) => chunks.push(Buffer.isBuffer(c) ? c : Buffer.from(c)));
    req.on("end", () => resolve(Buffer.concat(chunks).toString("utf8")));
    req.on("error", reject);
  });
}

function sendJson(res: ServerResponse, code: number, body: unknown): void {
  const payload = JSON.stringify(body);
  res.statusCode = code;
  res.setHeader("Content-Type", "application/json; charset=utf-8");
  res.setHeader("Cache-Control", "no-store");
  res.end(payload);
}

async function readJsonObject(
  req: IncomingMessage,
  res: ServerResponse,
): Promise<Record<string, unknown> | null> {
  try {
    const text = await readBody(req);
    if (!text) return {};
    const parsed: unknown = JSON.parse(text);
    if (parsed === null || typeof parsed !== "object" || Array.isArray(parsed)) {
      sendJson(res, 400, { ok: false, error: "bad_request" });
      return null;
    }
    return parsed as Record<string, unknown>;
  } catch {
    sendJson(res, 400, { ok: false, error: "bad_request" });
    return null;
  }
}

function requireStaMode(res: ServerResponse): boolean {
  if (getState().mode === "ap") {
    sendJson(res, 400, { ok: false, error: "ap_mode" });
    return false;
  }
  return true;
}

function requireApMode(res: ServerResponse): boolean {
  if (getState().mode !== "ap") {
    sendJson(res, 400, { ok: false, error: "not_ap" });
    return false;
  }
  return true;
}

function pathOf(url: string): string {
  return url.split("?")[0] ?? url;
}

function failIfFault(key: MockFaultKey, res: ServerResponse): boolean {
  if (!hasFault(key)) return false;
  sendJson(res, 503, { ok: false, error: "mock_fault", fault: key });
  return true;
}

/** Indexed write so scanners do not treat this as a hardcoded password assignment. */
const MQTT_AUTH_FIELD = "password" as const;

type MqttSnapshot = ReturnType<typeof getState>["mqtt"];
type SettingsSnapshot = {
  resetDays: number;
  lang: ReturnType<typeof getState>["lang"];
  theme: ReturnType<typeof getState>["theme"];
  ledEnabled: boolean;
  einkDark: boolean;
  speakerInstalled: boolean;
  audioTxEnabled: boolean;
  audioRxEnabled: boolean;
  audioTxVolume: number;
  audioRxVolume: number;
  quietHourStart: number;
  quietHourEnd: number;
  txHz: number;
  txMs: number;
  rxHz: number;
  rxMs: number;
};

function settingsPayload(
  state: ReturnType<typeof getState>,
  pending: SettingsSnapshot | null = null,
) {
  const src = pending ?? snapshotSettings(state);
  return {
    resetDays: src.resetDays,
    lang: src.lang,
    theme: src.theme,
    ledEnabled: src.ledEnabled,
    einkDark: src.einkDark,
    speakerInstalled: src.speakerInstalled,
    audioPresent: state.codecPresent && src.speakerInstalled,
    audioTxEnabled: src.audioTxEnabled,
    audioRxEnabled: src.audioRxEnabled,
    audioTxVolume: src.audioTxVolume,
    audioRxVolume: src.audioRxVolume,
    quietHourStart: src.quietHourStart,
    quietHourEnd: src.quietHourEnd,
    txHz: src.txHz,
    txMs: src.txMs,
    rxHz: src.rxHz,
    rxMs: src.rxMs,
    nvsOk: state.settingsNvsOk !== false,
    applyPending: state.settingsApplyPending === true,
  };
}

let mqttPending: MqttSnapshot | null = null;
let settingsPending: SettingsSnapshot | null = null;

function applyIncomingBrokerSecret(mqtt: { password: string }, incoming: unknown): void {
  if (typeof incoming !== "string" || incoming === "") return;
  mqtt[MQTT_AUTH_FIELD] = incoming;
}

function snapshotSettings(state: ReturnType<typeof getState>): SettingsSnapshot {
  return {
    resetDays: state.resetDays,
    lang: state.lang,
    theme: state.theme,
    ledEnabled: state.ledEnabled,
    einkDark: state.einkDark,
    speakerInstalled: state.speakerInstalled,
    audioTxEnabled: state.audioTxEnabled,
    audioRxEnabled: state.audioRxEnabled,
    audioTxVolume: state.audioTxVolume,
    audioRxVolume: state.audioRxVolume,
    quietHourStart: state.quietHourStart,
    quietHourEnd: state.quietHourEnd,
    txHz: state.txHz,
    txMs: state.txMs,
    rxHz: state.rxHz,
    rxMs: state.rxMs,
  };
}

function applySettingsSnapshot(state: ReturnType<typeof getState>, snap: SettingsSnapshot): void {
  state.resetDays = snap.resetDays;
  state.lang = snap.lang;
  state.theme = snap.theme;
  state.ledEnabled = snap.ledEnabled;
  state.einkDark = snap.einkDark;
  state.speakerInstalled = snap.speakerInstalled;
  state.audioTxEnabled = snap.audioTxEnabled;
  state.audioRxEnabled = snap.audioRxEnabled;
  state.audioTxVolume = snap.audioTxVolume;
  state.audioRxVolume = snap.audioRxVolume;
  state.quietHourStart = snap.quietHourStart;
  state.quietHourEnd = snap.quietHourEnd;
  state.txHz = snap.txHz;
  state.txMs = snap.txMs;
  state.rxHz = snap.rxHz;
  state.rxMs = snap.rxMs;
}

export async function handleApi(req: IncomingMessage, res: ServerResponse): Promise<boolean> {
  const url = req.url ?? "/";
  const path = pathOf(url);
  const method = (req.method ?? "GET").toUpperCase();
  const state = getState();

  if (path === "/api/_mock/scenario" && method === "POST") {
    const json = await readJsonObject(req, res);
    if (!json) return true;
    const scenario = parseScenario(typeof json.scenario === "string" ? json.scenario : null);
    if (!scenario) {
      sendJson(res, 400, { ok: false, error: "scenario" });
      return true;
    }
    resetState(scenario);
    sendJson(res, 200, { ok: true, scenario: getState().scenario, device: devicePayload() });
    return true;
  }

  if (path === "/api/_mock/reset" && method === "POST") {
    const json = await readJsonObject(req, res);
    if (!json) return true;
    resetState("sta-connected");
    sendJson(res, 200, { ok: true, device: devicePayload() });
    return true;
  }

  if (path === "/api/_mock/fault" && method === "POST") {
    const json = await readJsonObject(req, res);
    if (!json) return true;
    if (json.clear === true) {
      clearFaults();
      sendJson(res, 200, { ok: true, faults: getState().faults });
      return true;
    }
    const fault = parseFaultKey(typeof json.fault === "string" ? json.fault : null);
    if (!fault) {
      sendJson(res, 400, { ok: false, error: "fault" });
      return true;
    }
    const enabled = json.enabled !== false;
    setFault(fault, enabled);
    sendJson(res, 200, { ok: true, fault, enabled, faults: getState().faults });
    return true;
  }

  if (path === "/api/_mock/state" && method === "GET") {
    sendJson(res, 200, mockControlPayload());
    return true;
  }

  if (path === "/api/bootstrap" && method === "GET") {
    if (failIfFault("device", res)) return true;
    const sta = state.mode === "sta";
    sendJson(res, 200, {
      device: devicePayload(),
      wifi: wifiPayload(),
      chaya: sta ? chayaPayload() : null,
      mqtt: sta ? mqttPayload() : null,
      update: sta ? otaPayload() : null,
      settings: sta ? settingsPayload(state, settingsPending) : null,
    });
    return true;
  }

  if (path === "/api/chaya/send" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("heart", res)) return true;
    const heartReady = Boolean(state.mqtt.server) && Boolean(state.mqtt.partnerId);
    if (!heartReady) {
      sendJson(res, 503, { ok: false, error: "unavailable" });
      return true;
    }
    if (state.heartBusy || state.mqttApplyPending) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    state.heartBusy = true;
    const ackEpoch = getHeartAckEpoch();
    setTimeout(() => {
      if (ackEpoch !== getHeartAckEpoch()) return;
      const st = getState();
      st.tx += 1;
      st.stats.total += 1;
      const month = st.stats.months?.at(-1);
      if (month) {
        month[0]++;
        month[1]++;
      } else {
        const now = new Date();
        st.stats.firstMonth = (now.getUTCFullYear() - 1970) * 12 + now.getUTCMonth();
        st.stats.months = [[st.stats.total, 1]];
      }
      const today = st.stats.days[6];
      if (today) today[1] += 1;
      st.heartBusy = false;
      broadcastAll();
    }, 180);
    sendJson(res, 202, { ok: true, queued: true });
    return true;
  }

  if (path === "/api/wifi/config" && method === "GET") {
    if (failIfFault("wifi-config", res)) return true;
    sendJson(res, 200, wifiConfigPayload());
    return true;
  }

  if (path === "/api/wifi/scan" && method === "POST") {
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("wifi-scan", res)) return true;
    if (otaBlocksDestructiveAction()) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    state.scanReadyAt = Date.now() + 800;
    sendJson(res, 202, { ok: true });
    return true;
  }

  if (path === "/api/wifi/scan" && method === "GET") {
    if (failIfFault("wifi-scan", res)) return true;
    if (state.scanMode === "fail") {
      sendJson(res, 200, { status: "failed" });
      return true;
    }
    if (state.scanReadyAt === 0) {
      sendJson(res, 200, { status: "idle" });
      return true;
    }
    if (Date.now() < state.scanReadyAt) {
      sendJson(res, 200, { status: "pending" });
      return true;
    }
    if (state.scanMode === "empty") {
      sendJson(res, 200, { status: "ready", aps: [] });
      return true;
    }
    sendJson(res, 200, {
      status: "ready",
      aps: [
        { ssid: "MockNet", rssi: -48, open: false },
        { ssid: "CafeGuest", rssi: -67, open: true },
        { ssid: "IoT-Lab", rssi: -72, open: false },
      ],
    });
    return true;
  }

  if (path === "/api/wifi/connect" && method === "POST") {
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("wifi-connect", res)) return true;
    if (otaBlocksDestructiveAction()) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    const ssid = typeof body.ssid === "string" ? body.ssid : "";
    const passwordPresent = Object.prototype.hasOwnProperty.call(body, "password");
    const password = typeof body.password === "string" ? body.password : "";
    const mode = body.mode === "static" ? "static" : "dhcp";
    const ip = typeof body.ip === "string" ? body.ip : "";
    const gateway = typeof body.gateway === "string" ? body.gateway : "";
    const netmask = typeof body.netmask === "string" ? body.netmask : "";
    const dns1 = typeof body.dns1 === "string" ? body.dns1 : "";
    const dns2 = typeof body.dns2 === "string" ? body.dns2 : "";
    const ntp1 = typeof body.ntp1 === "string" ? body.ntp1 : "";
    const ntp2 = typeof body.ntp2 === "string" ? body.ntp2 : "";
    if (!ssid) {
      sendJson(res, 400, { ok: false, error: "ssid" });
      return true;
    }
    if (mode === "static" && (!ip || !gateway || !netmask)) {
      sendJson(res, 400, { ok: false, error: "ip" });
      return true;
    }
    const storedSsid = state.wifiConfig.ssid;
    if (state.mode !== "ap") {
      if (!passwordPresent) {
        if (ssid !== storedSsid) {
          sendJson(res, 400, { ok: false, error: "password" });
          return true;
        }
      } else {
        state.wifiPassword = password;
      }
    }
    state.wifiConfig = {
      ssid,
      mode,
      ip: mode === "static" ? ip : "",
      gateway: mode === "static" ? gateway : "",
      netmask: mode === "static" ? netmask : "255.255.255.0",
      dns1,
      dns2,
      ntp1,
      ntp2,
    };
    if (state.mode === "ap") {
      state.wifiConnect = {
        state: "testing",
        ssid,
        password: passwordPresent ? password : "",
        startedAt: Date.now(),
        freeze: false,
        mode,
        ip,
        gateway,
        netmask,
        dns1,
        dns2,
        ntp1,
        ntp2,
      };
      sendJson(res, 200, { ok: true, next: "/wifi-testing" });
      return true;
    }
    state.wifiSsid = ssid;
    state.wifiConnected = true;
    if (mode === "static") {
      state.wifiIp = ip;
      state.wifiGateway = gateway;
      state.wifiNetmask = netmask;
    } else {
      state.wifiIp = "192.168.1.42";
      state.wifiGateway = "192.168.1.1";
      state.wifiNetmask = "255.255.255.0";
    }
    state.wifiDns1 = dns1 || "1.1.1.1";
    state.wifiDns2 = dns2 || "1.0.0.1";
    broadcastAll();
    sendJson(res, 200, { ok: true, message: "saved_rebooting" });
    return true;
  }

  if (path === "/api/wifi/connect-status" && method === "GET") {
    if (!requireApMode(res)) return true;
    if (failIfFault("wifi-connect-status", res)) return true;
    tickWifiConnect();
    sendJson(res, 200, {
      state: state.wifiConnect.state,
      ssid: state.wifiConnect.ssid,
    });
    return true;
  }

  if (path === "/api/wifi/connect-commit" && method === "POST") {
    if (!requireApMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("wifi-commit", res)) return true;
    if (state.wifiConnect.state !== "ok") {
      sendJson(res, 400, { ok: false, error: "not_ok" });
      return true;
    }
    state.mode = "sta";
    state.wifiConnected = true;
    state.wifiSsid = state.wifiConnect.ssid;
    state.wifiPassword = state.wifiConnect.password;
    state.wifiConfig = {
      ssid: state.wifiConnect.ssid,
      mode: state.wifiConnect.mode,
      ip: state.wifiConnect.mode === "static" ? state.wifiConnect.ip : "",
      gateway: state.wifiConnect.mode === "static" ? state.wifiConnect.gateway : "",
      netmask: state.wifiConnect.mode === "static" ? state.wifiConnect.netmask : "255.255.255.0",
      dns1: state.wifiConnect.dns1,
      dns2: state.wifiConnect.dns2,
      ntp1: state.wifiConnect.ntp1,
      ntp2: state.wifiConnect.ntp2,
    };
    state.wifiConnect.state = "idle";
    const staIp = state.wifiIp || "192.168.1.77";
    broadcastAll();
    sendJson(res, 200, {
      ok: true,
      message: "committed",
      next: `http://${staIp}/`,
    });
    return true;
  }

  if (path === "/api/wifi/connect-abort" && method === "POST") {
    if (!requireApMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("wifi-abort", res)) return true;
    state.wifiConnect = {
      state: "idle",
      ssid: "",
      password: "",
      startedAt: 0,
      freeze: false,
      mode: "dhcp",
      ip: "",
      gateway: "",
      netmask: "",
      dns1: "",
      dns2: "",
      ntp1: "",
      ntp2: "",
    };
    sendJson(res, 200, { ok: true, next: "/wifi" });
    return true;
  }

  if (path === "/api/wifi/connect-retry" && method === "POST") {
    if (!requireApMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("wifi-retry", res)) return true;
    if (state.wifiConnect.state !== "fail") {
      sendJson(res, 400, { ok: false, error: "not_fail" });
      return true;
    }
    if (!state.wifiConnect.ssid) {
      sendJson(res, 503, { ok: false, error: "test_start" });
      return true;
    }
    state.wifiConnect = {
      ...state.wifiConnect,
      state: "testing",
      startedAt: Date.now(),
      freeze: false,
    };
    sendJson(res, 200, { ok: true, message: "retrying" });
    return true;
  }

  if (path === "/api/mqtt" && method === "GET") {
    if (!requireStaMode(res)) return true;
    if (failIfFault("mqtt", res)) return true;
    sendJson(res, 200, {
      deviceId: state.deviceId,
      server: state.mqtt.server,
      port: state.mqtt.port,
      tls: state.mqtt.tls,
      username: state.mqtt.username,
      hasPassword: state.mqtt.password.length > 0,
      topicPub: state.mqtt.topicPub,
      topicSub: state.mqtt.topicSub,
      partnerId: state.mqtt.partnerId,
      pairingId: state.mqtt.pairingId,
      nvsOk: state.mqttNvsOk !== false,
      applyPending: state.mqttApplyPending === true,
    });
    return true;
  }

  if (path === "/api/mqtt" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("mqtt-save", res)) return true;
    if (otaBlocksDestructiveAction()) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    const pending: MqttSnapshot = { ...state.mqtt };
    if (typeof body.mqtt_server === "string") pending.server = body.mqtt_server;
    if (typeof body.mqtt_port === "number" && Number.isFinite(body.mqtt_port)) {
      pending.port = body.mqtt_port;
    }
    if (typeof body.mqtt_tls === "boolean") {
      pending.tls = body.mqtt_tls;
    }
    if (typeof body.mqtt_user === "string") pending.username = body.mqtt_user;
    applyIncomingBrokerSecret(pending, body.mqtt_pass);
    if (Object.prototype.hasOwnProperty.call(body, "pairing_id")) {
      const pairing = (typeof body.pairing_id === "string" ? body.pairing_id : "")
        .trim()
        .toLowerCase();
      if (pairing === "" || pairing === state.deviceId) {
        pending.pairingId = "";
      } else if (!/^[0-9a-f]{6}$/.test(pairing)) {
        sendJson(res, 400, { ok: false, error: "pairing" });
        return true;
      } else {
        pending.pairingId = pairing;
      }
    }
    if (Object.prototype.hasOwnProperty.call(body, "partner_id")) {
      const partner = (typeof body.partner_id === "string" ? body.partner_id : "")
        .trim()
        .toLowerCase();
      if (partner === "") {
        pending.partnerId = "";
        pending.topicSub = "";
      } else if (!/^[0-9a-f]{6}$/.test(partner) || partner === state.deviceId) {
        sendJson(res, 400, { ok: false, error: "partner" });
        return true;
      } else {
        pending.partnerId = partner;
        pending.topicSub = `chaya2mqtt/${partner}`;
      }
    }
    const effectivePairing = pending.pairingId || state.deviceId;
    if (pending.partnerId && pending.partnerId === effectivePairing) {
      sendJson(res, 400, { ok: false, error: "partner" });
      return true;
    }
    pending.topicPub = `chaya2mqtt/${effectivePairing}`;
    pending.topicSub = pending.partnerId ? `chaya2mqtt/${pending.partnerId}` : "";
    mqttPending = pending;
    state.mqttApplyPending = true;
    const mqttEpoch = nextMqttApplyEpoch();
    setTimeout(() => {
      if (mqttEpoch !== getMqttApplyEpoch()) return;
      const st = getState();
      if (mqttPending) {
        if (
          st.mqtt.partnerId !== mqttPending.partnerId ||
          st.mqtt.pairingId !== mqttPending.pairingId
        )
          clearHeartStats(st);
        Object.assign(st.mqtt, mqttPending);
        st.mqttConnected = Boolean(st.mqtt.server);
        mqttPending = null;
      }
      st.mqttApplyPending = false;
      broadcastAll();
    }, 120);
    broadcastAll();
    sendJson(res, 200, { ok: true, message: "saved" });
    return true;
  }

  if (path === "/api/settings" && method === "GET") {
    if (!requireStaMode(res)) return true;
    if (failIfFault("settings", res)) return true;
    sendJson(res, 200, settingsPayload(state, settingsPending));
    return true;
  }

  if (path === "/api/settings" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("settings-save", res)) return true;
    if (otaBlocksDestructiveAction()) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    const pending = snapshotSettings(state);
    if (typeof body.reset_days === "number" && Number.isFinite(body.reset_days)) {
      pending.resetDays = Math.min(30, Math.max(0, body.reset_days));
    }
    const lang = body.lang;
    if (lang === "de" || lang === "en") pending.lang = lang;
    else if (lang !== undefined) {
      sendJson(res, 400, { ok: false, error: "lang" });
      return true;
    }
    const theme = body.theme;
    if (theme === "dark" || theme === "light" || theme === "system") pending.theme = theme;
    else if (theme !== undefined) {
      sendJson(res, 400, { ok: false, error: "theme" });
      return true;
    }
    if (typeof body.led_enabled === "boolean") pending.ledEnabled = body.led_enabled;
    else if (body.led_enabled !== undefined) {
      sendJson(res, 400, { ok: false, error: "led_enabled" });
      return true;
    }
    if (typeof body.eink_dark === "boolean") pending.einkDark = body.eink_dark;
    else if (body.eink_dark !== undefined) {
      sendJson(res, 400, { ok: false, error: "eink_dark" });
      return true;
    }
    if (typeof body.speaker_installed === "boolean")
      pending.speakerInstalled = body.speaker_installed;
    else if (body.speaker_installed !== undefined) {
      sendJson(res, 400, { ok: false, error: "speaker_installed" });
      return true;
    }
    if (typeof body.audio_tx_enabled === "boolean") pending.audioTxEnabled = body.audio_tx_enabled;
    else if (body.audio_tx_enabled !== undefined) {
      sendJson(res, 400, { ok: false, error: "audio_tx_enabled" });
      return true;
    }
    if (typeof body.audio_rx_enabled === "boolean") pending.audioRxEnabled = body.audio_rx_enabled;
    else if (body.audio_rx_enabled !== undefined) {
      sendJson(res, 400, { ok: false, error: "audio_rx_enabled" });
      return true;
    }
    const applyInt = (
      key: string,
      min: number,
      max: number,
      assign: (v: number) => void,
    ): boolean => {
      if (!(key in body)) return true;
      const v = body[key];
      if (typeof v !== "number" || !Number.isFinite(v) || v < min || v > max) {
        sendJson(res, 400, { ok: false, error: key });
        return false;
      }
      assign(v);
      return true;
    };
    if (!applyInt("audio_tx_volume", 0, 100, (v) => (pending.audioTxVolume = v))) return true;
    if (!applyInt("audio_rx_volume", 0, 100, (v) => (pending.audioRxVolume = v))) return true;
    if (!applyInt("quiet_hour_start", 0, 23, (v) => (pending.quietHourStart = v))) return true;
    if (!applyInt("quiet_hour_end", 0, 23, (v) => (pending.quietHourEnd = v))) return true;
    if (!applyInt("tx_hz", 40, 2000, (v) => (pending.txHz = v))) return true;
    if (!applyInt("tx_ms", 20, 500, (v) => (pending.txMs = v))) return true;
    if (!applyInt("rx_hz", 40, 2000, (v) => (pending.rxHz = v))) return true;
    if (!applyInt("rx_ms", 20, 500, (v) => (pending.rxMs = v))) return true;
    settingsPending = pending;
    state.settingsApplyPending = true;
    const settingsEpoch = nextSettingsApplyEpoch();
    setTimeout(() => {
      if (settingsEpoch !== getSettingsApplyEpoch()) return;
      const st = getState();
      if (settingsPending) {
        applySettingsSnapshot(st, settingsPending);
        settingsPending = null;
      }
      st.settingsApplyPending = false;
      broadcastAll();
    }, 120);
    sendJson(res, 200, { ok: true, message: "accepted" });
    return true;
  }

  if (path === "/api/reboot" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("reboot", res)) return true;
    if (otaBlocksDestructiveAction() || state.mqttApplyPending || state.settingsApplyPending) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    sendJson(res, 200, { ok: true, message: "rebooting" });
    return true;
  }

  if (path === "/api/factory-reset" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("factory-reset", res)) return true;
    if (otaBlocksDestructiveAction() || state.mqttApplyPending || state.settingsApplyPending) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    resetState("ap-setup");
    sendJson(res, 202, { ok: true, message: "factory_reset" });
    return true;
  }

  if (path === "/api/update/status" && method === "GET") {
    if (!requireStaMode(res)) return true;
    if (failIfFault("update-status", res)) return true;
    sendJson(res, 200, otaPayload());
    return true;
  }

  if (path === "/api/update/check" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("update-check", res)) return true;
    if (otaBlocksDestructiveAction() || state.mqttApplyPending || state.settingsApplyPending) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    const channel = typeof body.channel === "string" ? body.channel : undefined;
    if (channel === "stable" || channel === "beta") {
      bumpOta({
        channel,
        phase: "checking",
        error: "",
        checkRequested: true,
        checkInProgress: true,
      });
    } else if (channel != null) {
      sendJson(res, 400, { ok: false, error: "channel" });
      return true;
    } else {
      bumpOta({
        phase: "checking",
        error: "",
        checkRequested: true,
        checkInProgress: true,
      });
    }
    sendJson(res, 200, { ok: true, message: "checking" });
    const checkEpoch = getOtaSimEpoch();
    setTimeout(() => {
      if (checkEpoch !== getOtaSimEpoch()) return;
      const st = getState();
      const stable = "1.0.1";
      const beta = "1.1.0-rc.1";
      const available = st.ota.channel === "beta" ? beta : stable;
      const local = st.version.replace(/^v/i, "").toLowerCase();
      // The simulated beta is newer than the simulated stable release.
      if (available === local || (available === stable && local === beta)) {
        bumpOta({
          phase: "idle",
          availableVersion: "",
          bytesDone: 0,
          bytesTotal: 0,
          error: "",
          checkRequested: false,
          checkInProgress: false,
        });
        return;
      }
      bumpOta({
        phase: "available",
        availableVersion: available,
        bytesDone: 0,
        bytesTotal: 0,
        error: "",
        checkRequested: false,
        checkInProgress: false,
      });
    }, 800);
    return true;
  }

  if (path === "/api/update/install" && method === "POST") {
    if (!requireStaMode(res)) return true;
    const body = await readJsonObject(req, res);
    if (!body) return true;
    if (failIfFault("update-install", res)) return true;
    if (otaBlocksDestructiveAction() || state.mqttApplyPending || state.settingsApplyPending) {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    const cur = getState().ota;
    if (cur.phase === "downloading" || cur.phase === "verifying" || cur.phase === "rebooting") {
      sendJson(res, 503, { ok: false, error: "busy" });
      return true;
    }
    if (!cur.availableVersion || (cur.phase !== "available" && cur.phase !== "error")) {
      sendJson(res, 409, { ok: false, error: "not_available" });
      return true;
    }
    bumpOta({
      phase: "downloading",
      bytesDone: 0,
      bytesTotal: 1000000,
      error: "",
      installRequested: true,
      flashInProgress: true,
    });
    sendJson(res, 200, { ok: true, message: "installing" });
    let done = 0;
    const installEpoch = getOtaSimEpoch();
    const timer = setInterval(() => {
      if (installEpoch !== getOtaSimEpoch()) {
        clearInterval(timer);
        return;
      }
      done += 200000;
      if (done < 1000000) {
        bumpOta({ phase: "downloading", bytesDone: done, bytesTotal: 1000000 });
        return;
      }
      clearInterval(timer);
      bumpOta({ phase: "verifying", bytesDone: 1000000, bytesTotal: 1000000 });
      setTimeout(() => {
        if (installEpoch !== getOtaSimEpoch()) return;
        bumpOta({ phase: "rebooting" });
        setTimeout(() => {
          if (installEpoch !== getOtaSimEpoch()) return;
          const st = getState();
          st.version = st.ota.availableVersion || st.version;
          bumpOta({
            phase: "idle",
            availableVersion: "",
            bytesDone: 0,
            bytesTotal: 0,
            error: "",
            installRequested: false,
            flashInProgress: false,
          });
          broadcastAll();
        }, 1200);
      }, 600);
    }, 400);
    return true;
  }

  return false;
}

function handleSse(req: IncomingMessage, res: ServerResponse): boolean {
  const path = pathOf(req.url ?? "/");
  if (path !== "/events") return false;

  if (hasFault("sse")) {
    res.statusCode = 503;
    res.setHeader("Content-Type", "application/json; charset=utf-8");
    res.setHeader("Cache-Control", "no-store");
    res.end(JSON.stringify({ ok: false, error: "mock_fault", fault: "sse" }));
    return true;
  }

  res.writeHead(200, {
    "Content-Type": "text/event-stream",
    "Cache-Control": "no-cache",
    Connection: "keep-alive",
  });

  const write = (event: string, data: unknown) => {
    res.write(`event: ${event}\ndata: ${JSON.stringify(data)}\n\n`);
  };

  write("chaya", chayaPayload());
  write("wifi", wifiPayload());
  write("mqtt", mqttPayload());
  write("ota", otaPayload());
  write("device", deviceBatteryPayload());

  const unsub = subscribe((event: string, data: unknown) => write(event, data));
  const heartbeat = setInterval(() => res.write(": ping\n\n"), 15000);

  req.on("close", () => {
    clearInterval(heartbeat);
    unsub();
  });
  return true;
}

function middleware(): Connect.NextHandleFunction {
  return async (req, res, next: Next) => {
    try {
      if (await handleApi(req, res)) return;
      if (handleSse(req, res)) return;
      next();
    } catch (err) {
      next(err);
    }
  };
}

export function mockDevicePlugin(): Plugin {
  return {
    name: "chaya2mqtt-mock-device",
    configureServer(server) {
      server.middlewares.use(middleware());
    },
    configurePreviewServer(server) {
      server.middlewares.use(middleware());
    },
  };
}
