// The servers behind the emulated WiFi: DNS, time and the TCP services of the page.
//
// The emulator ends the network connections of the firmware and gives them to the page as events
// (docs/guides/BROWSER.md in the esp-emulator repository). Nothing leaves the browser.

import { answerTimeRequest } from "./web-ui/time-server.js";

const EVENT = { tcpOpen: 1, tcpData: 2, tcpClose: 3, udp: 4 };

export class VirtualNetwork {
  /** @param {import("./emulator/pkg/esp_emu.js").WasmEmulator} emulator */
  constructor(emulator) {
    this.emulator = emulator;
    this.services = new Map();
    this.connections = new Map();
  }

  /**
   * Starts a TCP service on every host name.
   *
   * @param {number} port
   * @param {(send: (bytes: Uint8Array) => void) => { receive: (bytes: Uint8Array) => void, close: () => void }} accept
   *   called for each new connection
   */
  listen(port, accept) {
    this.services.set(port, accept);
  }

  /**
   * Handles a network event of the firmware.
   *
   * @param {number} type
   * @param {Uint8Array} body
   */
  handle(type, body) {
    if (type === EVENT.udp) {
      answerTimeRequest(this.emulator, body);
      return;
    }
    const view = new DataView(body.buffer);
    const id = view.getUint32(0, true);
    if (type === EVENT.tcpOpen) this.open(id, view.getUint16(8, true));
    else if (type === EVENT.tcpData) this.connections.get(id)?.receive(body.subarray(4));
    else if (type === EVENT.tcpClose) this.close(id);
  }

  open(id, port) {
    const accept = this.services.get(port);
    this.emulator.net_tcp_opened(id, Boolean(accept));
    if (accept) this.connections.set(id, accept((bytes) => this.emulator.net_tcp_send(id, bytes)));
  }

  close(id) {
    if (!this.connections.has(id)) return;
    this.connections.get(id).close();
    this.connections.delete(id);
    this.emulator.net_tcp_close(id, false);
  }
}
