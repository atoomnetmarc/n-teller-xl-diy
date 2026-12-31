// The simulated hackerspace: publishes the number of checked-in people and the space state with MQTT.
//
// While the space is open, a visitor unlocks the door and checks in now and then.

const TOPIC_CHECKED_IN = "revspace/doorduino/checked-in";
const TOPIC_STATE = "revspace/state";
const START_COUNT = 2;
const MIN_PAUSE_MS = 8000;
const MAX_PAUSE_MS = 25000;

export const TOPICS = [TOPIC_CHECKED_IN, TOPIC_STATE];

export class Hackerspace {
  /** @param {import("./mqtt-broker.js").MqttBroker} broker */
  constructor(broker) {
    this.broker = broker;
    this.count = START_COUNT;
    this.open = true;
    this.isRunning = false;
    this.awaitVisitor();
  }

  start() {
    this.isRunning = true;
    this.publish();
  }

  stop() {
    this.isRunning = false;
  }

  publish() {
    this.broker.publish(TOPIC_CHECKED_IN, String(this.count));
    this.broker.publish(TOPIC_STATE, this.open ? "open" : "closed");
  }

  unlockDoor() {
    this.count++;
    this.publish();
  }

  /** @param {boolean} open */
  setOpen(open) {
    this.open = open;
    this.publish();
  }

  awaitVisitor() {
    setTimeout(() => {
      if (this.isRunning && this.open) this.unlockDoor();
      this.awaitVisitor();
    }, MIN_PAUSE_MS + Math.random() * (MAX_PAUSE_MS - MIN_PAUSE_MS));
  }
}
