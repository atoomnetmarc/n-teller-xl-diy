// Reads the messages of the real hackerspace from a public MQTT server.

import {
  CONNACK, CONNECT, decodePublish, encodeText, packet, PacketReader, PINGREQ, PUBLISH, SUBSCRIBE,
} from "./mqtt-packets.js";

const SERVER = "wss://test.mosquitto.org:8081/mqtt";
const KEEP_ALIVE_S = 60;
// The server often refuses a connection. Each pause is twice as long as the one before, as RFC 6455 advises
const FIRST_PAUSE_MS = 2000;
const LONGEST_PAUSE_MS = 60000;
const MAX_EXTRA_PAUSE = 0.25; // A random part, so that the visitors do not all try at the same time
const PATIENCE_MS = 6000;

const PROTOCOL_LEVEL = 4; // MQTT 3.1.1
const CLEAN_SESSION = 2;
const ACCEPTED = 0;
const SUBSCRIBE_FLAGS = 2;
const PACKET_ID = [0, 1];
const QOS_0 = 0;

const VALID_PAYLOAD = /^\w{1,16}$/; // Everybody can publish on this server

export class LiveFeed {
  /**
   * @param {string[]} topics
   * @param {(topic: string, payload: string) => void} onMessage
   * @param {() => void} onLost called when there is no connection for some time. The feed keeps trying
   *   while the page is visible
   */
  constructor(topics, onMessage, onLost) {
    this.topics = topics;
    this.onMessage = onMessage;
    this.onLost = onLost;
    this.pause = FIRST_PAUSE_MS;
    this.isVisible = true;
    this.connect();
  }

  connect() {
    // The server keeps the last message of each topic, so a good connection gives a message at once
    this.patienceTimer ??= setTimeout(this.onLost, PATIENCE_MS);
    const reader = new PacketReader((type, body) => this.handle(type, body));
    this.socket = new WebSocket(SERVER, "mqtt");
    this.socket.binaryType = "arraybuffer";
    this.socket.onopen = () => {
      const header = [...encodeText("MQTT"), PROTOCOL_LEVEL, CLEAN_SESSION, 0, KEEP_ALIVE_S];
      this.socket.send(packet(CONNECT, [...header, ...encodeText("")])); // The server makes a client name
      this.pingTimer = setInterval(() => this.socket.send(packet(PINGREQ)), KEEP_ALIVE_S * 500);
    };
    this.socket.onmessage = ({ data }) => reader.receive(new Uint8Array(data));
    this.socket.onclose = () => {
      clearInterval(this.pingTimer);
      this.socket = null;
      if (this.isVisible) this.retryLater();
    };
  }

  retryLater() {
    this.retryTimer = setTimeout(() => this.connect(), this.pause * (1 + Math.random() * MAX_EXTRA_PAUSE));
    this.pause = Math.min(this.pause * 2, LONGEST_PAUSE_MS);
  }

  /** Without a connection, a hidden page does not try again and a page that comes back tries at once. */
  setVisible(isVisible) {
    if (isVisible === this.isVisible) return;
    this.isVisible = isVisible;
    if (this.socket) return;
    clearTimeout(this.retryTimer);
    if (isVisible) this.connect();
  }

  handle(type, body) {
    if (type === CONNACK && body[1] === ACCEPTED) {
      const topics = this.topics.flatMap((topic) => [...encodeText(topic), QOS_0]);
      this.socket.send(packet(SUBSCRIBE, [...PACKET_ID, ...topics], SUBSCRIBE_FLAGS));
    } else if (type === PUBLISH) {
      const { topic, payload } = decodePublish(body);
      if (!this.topics.includes(topic) || !VALID_PAYLOAD.test(payload)) return;
      clearTimeout(this.patienceTimer);
      this.patienceTimer = null;
      this.pause = FIRST_PAUSE_MS;
      this.onMessage(topic, payload);
    }
  }

  close() {
    clearTimeout(this.patienceTimer);
    clearTimeout(this.retryTimer);
    clearInterval(this.pingTimer);
    if (!this.socket) return;
    this.socket.onclose = null;
    this.socket.close();
  }
}
