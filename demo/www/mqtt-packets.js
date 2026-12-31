// Packets of MQTT 3.1.1, for the broker in the page and for the connection with the live server.

export const CONNECT = 1;
export const CONNACK = 2;
export const PUBLISH = 3;
export const SUBSCRIBE = 8;
export const SUBACK = 9;
export const PINGREQ = 12;
export const PINGRESP = 13;

const encoder = new TextEncoder();
const decoder = new TextDecoder();

/** Encodes a length as in the MQTT standard: 7 bits per byte, the lowest bits first. */
function encodeLength(length) {
  const bytes = [];
  do {
    bytes.push((length % 128) | (length >= 128 ? 128 : 0));
    length = Math.floor(length / 128);
  } while (length);
  return bytes;
}

/** A text with its length in front. */
export function encodeText(text) {
  const bytes = encoder.encode(text);
  return [bytes.length >> 8, bytes.length & 255, ...bytes];
}

/** Reads a text with its length in front. Returns the text and the position after it. */
export function decodeText(body, at) {
  const end = at + 2 + ((body[at] << 8) | body[at + 1]);
  return { text: decoder.decode(body.subarray(at + 2, end)), end };
}

export const packet = (type, body = [], flags = 0) =>
  Uint8Array.from([(type << 4) | flags, ...encodeLength(body.length), ...body]);

export const publishPacket = (topic, payload) =>
  packet(PUBLISH, [...encodeText(topic), ...encoder.encode(payload)]);

/** Reads a message with QoS 0. */
export function decodePublish(body) {
  const { text: topic, end } = decodeText(body, 0);
  return { topic, payload: decoder.decode(body.subarray(end)) };
}

/** Puts packets together, because a packet can arrive in pieces. */
export class PacketReader {
  /** @param {(type: number, body: Uint8Array) => void} onPacket */
  constructor(onPacket) {
    this.onPacket = onPacket;
    this.received = [];
  }

  receive(bytes) {
    this.received.push(...bytes);
    for (;;) {
      let length = 0;
      let start = 1;
      do {
        if (start >= this.received.length) return;
        length += (this.received[start] & 127) << (7 * (start - 1));
      } while (this.received[start++] & 128);
      if (this.received.length < start + length) return;
      const [firstByte] = this.received;
      const body = this.received.splice(0, start + length).slice(start);
      this.onPacket(firstByte >> 4, Uint8Array.from(body));
    }
  }
}
