// Demo page: connects the emulated ESP32-S2 to the device on the page and to the controls.

import { Device } from "./device.js";
import { clearSettings, loadSettings, saveSettings } from "./settings-store.js";
import { drawBrowserWindow, openWebUi } from "./web-ui/browser-window.js";

const CONSOLE_LINES = 500;

const SOURCE_NOTES = {
  connecting: "Connecting to the live data of RevSpace...",
  live: "Live data of RevSpace, from test.mosquitto.org.",
  fallback: "The server with the live data does not answer. The hackerspace is simulated until it does.",
  simulated: "The hackerspace is simulated.",
};

const statusElement = document.getElementById("status");
const sourceSelect = document.getElementById("source");
const sourceNote = document.getElementById("source-note");
const unlockButton = document.getElementById("unlock");
const openCheckbox = document.getElementById("open");
const browserElement = document.getElementById("browser");
const consoleElement = document.getElementById("console");
const commandForm = document.getElementById("command-form");
const commandInput = document.getElementById("command");
const resetButton = document.getElementById("reset");

function showError(text) {
  statusElement.textContent = `The demo stopped: ${text}`;
  statusElement.className = "error";
}

function showOutput(text) {
  consoleElement.textContent = (consoleElement.textContent + text).split("\n").slice(-CONSOLE_LINES).join("\n");
  consoleElement.scrollTop = consoleElement.scrollHeight;
}

function showSource(source) {
  const isSimulated = source === "simulated" || source === "fallback";
  sourceSelect.value = source === "simulated" ? "simulated" : "live";
  sourceSelect.disabled = false;
  sourceNote.textContent = SOURCE_NOTES[source];
  unlockButton.hidden = !isSimulated;
  openCheckbox.parentElement.hidden = !isSimulated;
}

async function start() {
  const device = await Device.load(document.getElementById("device"));
  drawBrowserWindow(browserElement, "http://ntellerxl.local", "Waiting for the web server of the device...");
  const response = await fetch("firmware.bin");
  if (!response.ok) throw new Error(`cannot load the firmware (HTTP ${response.status})`);
  const firmware = await response.arrayBuffer();

  const worker = new Worker("emulator-worker.js", { type: "module" });
  worker.onmessage = ({ data }) => {
    if (data.error) showError(data.error);
    else if (data.nvs) saveSettings(data.nvs);
    else if (data.source) showSource(data.source);
    else if (data.leds) {
      statusElement.textContent = "Running";
      device.show(data.leds);
    }
    else if (data.online) {
      openWebUi(browserElement, (request, port) => worker.postMessage({ request, port }, [port]))
        .catch((error) => showError(error.message));
    }
    else showOutput(data.output);
  };
  worker.onerror = (event) => showError(event.message);
  worker.postMessage({ firmware, nvs: loadSettings() }, [firmware]);

  const postVisible = () => worker.postMessage({ visible: !document.hidden });
  document.addEventListener("visibilitychange", postVisible);
  postVisible();
  sourceSelect.onchange = () => worker.postMessage({ source: sourceSelect.value });
  unlockButton.onclick = () => worker.postMessage({ unlockDoor: true });
  openCheckbox.onchange = () => worker.postMessage({ open: openCheckbox.checked });
  commandForm.onsubmit = (event) => {
    event.preventDefault();
    worker.postMessage({ input: `${commandInput.value}\r` });
    commandInput.value = "";
  };
  resetButton.onclick = () => {
    worker.terminate(); // So that it does not save the settings again
    clearSettings();
    location.reload();
  };
  statusElement.textContent = "Starting...";
}

start().catch((error) => showError(error.message));
