// The SK6812 LEDs on the data pin of the ESP32-S2.
//
// The emulator sends the edges of the pin with the co-simulation messages of esp-emu
// (proto/esp_cosim.proto in the esp-emulator repository). The strip runs in the same thread as the
// emulator and has the interface of a MessagePort.

import protobuf from "./emulator/vendor/esp_cosim_pb.js";
import { unpackFrame } from "./emulator/cosim.js";

const { EmulatorMessage, ProtoVersion } = protobuf.esp_cosim.v1;

const DATA_PIN = 16; // Same as firmware/include/Pins.h
export const LED_COUNT = 60;

const BIT_COUNT = LED_COUNT * 24;
const ONE_NS = 600; // A longer pulse is a 1, a shorter pulse is a 0
const RESET_NS = 50000; // A longer pause starts a new picture

export class LedStrip {
  constructor() {
    this.onmessage = null;
    this.error = null;
    this.changed = false;
    this.leds = new Uint8Array(LED_COUNT * 3); // Green, red and blue of each LED
    this.clear();
  }

  /** Registers the strip. Call this when the emulator listens. */
  attach() {
    const message = {
      register: {
        protoVersion: ProtoVersion.PROTO_VERSION_CURRENT,
        name: "n-teller-xl-diy-leds",
        claims: [{ gpio: { edgePins: 1 << DATA_PIN } }],
      },
    };
    const bytes = Uint8Array.from(EmulatorMessage.encode(EmulatorMessage.create(message)).finish());
    this.onmessage({ data: bytes.buffer });
  }

  /** Receives a message of the emulator; the name comes from the MessagePort interface. */
  postMessage(frame) {
    const message = EmulatorMessage.decode(unpackFrame(new Uint8Array(frame)).payload);
    if (message.gpioEdges) this.onEdges(Number(message.simTimeNs), message.gpioEdges);
    else if (message.chipReset) this.clear();
    else if (message.registerAck?.accepted === false) this.error = message.registerAck.rejectReason;
  }

  close() {}

  /** Emulated time starts at zero on each chip reset. The LEDs keep their color. */
  clear() {
    this.received = new Uint8Array(LED_COUNT * 3);
    this.bits = 0;
    this.lastEdgeNs = 0;
  }

  onEdges(timeNs, { firstLevel, widthsNs }) {
    let level = firstLevel;
    this.onEdge(timeNs, level);
    for (const width of widthsNs) {
      timeNs += width;
      level = !level;
      this.onEdge(timeNs, level);
    }
  }

  onEdge(timeNs, level) {
    const duration = timeNs - this.lastEdgeNs;
    this.lastEdgeNs = timeNs;
    if (!level) this.onBit(duration > ONE_NS);
    else if (duration > RESET_NS) this.bits = 0;
  }

  onBit(one) {
    if (this.bits === BIT_COUNT) return;
    const mask = 0x80 >> (this.bits & 7);
    if (one) this.received[this.bits >> 3] |= mask;
    else this.received[this.bits >> 3] &= ~mask;
    if (++this.bits < BIT_COUNT) return;
    this.leds.set(this.received);
    this.changed = true;
  }
}
