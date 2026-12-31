// A very small MQTT 3.1.1 broker: the page publishes, the firmware subscribes.
//
// It keeps the last message of each topic and sends messages with QoS 0. It has no wildcards and
// ignores messages from the firmware.

import {
  CONNACK, CONNECT, decodeText, packet, PacketReader, PINGREQ, PINGRESP, publishPacket, SUBACK, SUBSCRIBE,
} from "./mqtt-packets.js";

const MQTT_PORT = 1883;

/** One connection with the firmware. */
class Client {
  constructor(broker, send) {
    this.broker = broker;
    this.send = send;
    this.topics = new Set();
    this.reader = new PacketReader((type, body) => this.handle(type, body));
  }

  receive(bytes) {
    this.reader.receive(bytes);
  }

  handle(type, body) {
    if (type === CONNECT) this.send(packet(CONNACK, [0, 0]));
    else if (type === PINGREQ) this.send(packet(PINGRESP));
    else if (type === SUBSCRIBE) this.subscribe(body);
  }

  subscribe(body) {
    const topics = [];
    for (let at = 2; at < body.length;) {
      const { text, end } = decodeText(body, at);
      topics.push(text);
      at = end + 1; // The byte after the topic is the requested QoS
    }
    this.send(packet(SUBACK, [body[0], body[1], ...topics.map(() => 0)]));
    for (const topic of topics) {
      this.topics.add(topic);
      if (this.broker.messages.has(topic)) this.send(publishPacket(topic, this.broker.messages.get(topic)));
    }
  }

  close() {
    this.broker.clients.delete(this);
  }
}

export class MqttBroker {
  /** @param {import("./virtual-network.js").VirtualNetwork} network */
  constructor(network) {
    this.messages = new Map();
    this.clients = new Set();
    network.listen(MQTT_PORT, (send) => {
      const client = new Client(this, send);
      this.clients.add(client);
      return client;
    });
  }

  /** Publishes a message and keeps it for new subscribers. */
  publish(topic, payload) {
    this.messages.set(topic, payload);
    for (const client of this.clients) {
      if (client.topics.has(topic)) client.send(publishPacket(topic, payload));
    }
  }
}
