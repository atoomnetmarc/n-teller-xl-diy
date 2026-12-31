// Runs the ESP32-S2 emulator, the LEDs and the simulated hackerspace, so that the page stays
// responsive.
//
// Receives { firmware: ArrayBuffer, nvs: Uint8Array | null } once, then the actions of the visitor
// (see ACTIONS) and { request, port } for a request of the web page of the firmware.
// Posts { output: string } for serial output, { leds: Uint8Array } when the LEDs change,
// { nvs: Uint8Array } when the settings change, { online: true } when the web server answers and
// { error: string } when the emulator stops.
// Receives { visible: boolean } when the visitor hides or shows the page.
// Also posts { source: string } when the source of the MQTT messages changes: "connecting", "live",
// "fallback" (simulated until the live server answers) or "simulated".

import init, { WasmEmulator } from "./emulator/pkg/esp_emu.js";
import { CosimPump } from "./emulator/cosim.js";
import { Hackerspace, TOPICS } from "./hackerspace.js";
import { LedStrip } from "./led-strip.js";
import { LiveFeed } from "./live-feed.js";
import { MqttBroker } from "./mqtt-broker.js";
import { VirtualNetwork } from "./virtual-network.js";
import { WebBridge } from "./web-ui/web-bridge.js";

const WIFI_SSID = "n-teller-xl-demo"; // Same network as nvs.csv
const CLOCK_INTERVAL_US = 10000;
const BATCH_INSTRUCTIONS = 20000;

// Same partition as in build.sh
const NVS_OFFSET = 0x9000;
const NVS_SIZE = 0x5000;
const NVS_CHECK_INTERVAL_MS = 1000;

let emulator;
let bridge;
let broker;
let hackerspace;
let liveFeed;
let source;
let isPageVisible = true;

const postError = (error) => postMessage({ error: String(error?.message ?? error) });

const ACTIONS = {
  input: (text) => emulator.uart_input(new TextEncoder().encode(text)),
  unlockDoor: () => hackerspace.unlockDoor(),
  open: (open) => hackerspace.setOpen(open),
  source: selectSource,
};

function setSource(newSource) {
  source = newSource;
  if (source === "simulated" || source === "fallback") hackerspace.start();
  else hackerspace.stop();
  postMessage({ source });
}

function publishLive(topic, payload) {
  if (source !== "live") setSource("live");
  broker.publish(topic, payload);
}

/** Takes the messages from the real hackerspace ("live") or from the simulated one ("simulated"). */
function selectSource(choice) {
  liveFeed?.close();
  liveFeed = choice === "live" ? new LiveFeed(TOPICS, publishLive, () => setSource("fallback")) : null;
  liveFeed?.setVisible(isPageVisible);
  setSource(liveFeed ? "connecting" : "simulated");
}

function setPageVisible(isVisible) {
  isPageVisible = isVisible;
  liveFeed?.setVisible(isVisible);
}

const readNvs = () => emulator.flash_state().slice(NVS_OFFSET, NVS_OFFSET + NVS_SIZE);

/** Returns a function that posts the settings when they differ from the last time. */
function nvsWatcher() {
  let last = readNvs();
  let nextCheck = 0;
  return () => {
    if (performance.now() < nextCheck) return;
    nextCheck = performance.now() + NVS_CHECK_INTERVAL_MS;
    const nvs = readNvs();
    if (nvs.every((byte, i) => byte === last[i])) return;
    last = nvs;
    postMessage({ nvs });
  };
}

async function run({ firmware, nvs }) {
  await init();
  const flash = new Uint8Array(firmware);
  if (nvs) flash.set(nvs, NVS_OFFSET);

  emulator = new WasmEmulator("esp32s2");
  emulator.load_default_rom();
  emulator.set_console("usb-cdc");
  emulator.set_wifi_config(WIFI_SSID, "");
  emulator.load_firmware(flash);

  const network = new VirtualNetwork(emulator);
  bridge = new WebBridge(emulator, (type, body) => network.handle(type, body));
  const strip = new LedStrip();
  const pump = new CosimPump(emulator, { strip }, CLOCK_INTERVAL_US);
  strip.attach();
  await pump.waitForDevice();
  if (strip.error) throw new Error(strip.error);
  broker = new MqttBroker(network);
  hackerspace = new Hackerspace(broker);
  selectSource("live");

  const watchNvs = nvsWatcher();
  const onBatch = () => {
    bridge.poll();
    watchNvs();
    if (!strip.changed) return;
    strip.changed = false;
    postMessage({ leds: strip.leds });
  };
  pump.start((output) => postMessage({ output }), postError, { onBatch, batchInstructions: BATCH_INSTRUCTIONS });
  bridge.waitForServer(() => postMessage({ online: true }));
}

function onRequest({ request, port }) {
  const close = bridge.request(request, (message) => port.postMessage(message));
  port.onmessage = close; // The only message is a cancel
}

onmessage = ({ data }) => {
  if (data.firmware) run(data).catch(postError);
  else if (data.request) onRequest(data);
  else if ("visible" in data) setPageVisible(data.visible);
  else if (hackerspace) for (const [action, value] of Object.entries(data)) ACTIONS[action](value);
};
