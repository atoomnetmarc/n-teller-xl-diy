# n-teller-xl-diy browser demo

This demo runs the n-teller-xl-diy firmware on an emulated ESP32-S2 in the browser. The page shows the device with its LEDs, the serial console and the web page of the device. The visitor installs nothing.

`www/demo.css` gives the page the look of [DevicePortal](https://github.com/atoomnetmarc/DevicePortal).

# Build and run

You need PlatformIO, Python 3 and curl.

```
./build.sh
python3 -m http.server -d dist
```

Open <http://localhost:8000>. The folder `dist` is a static site. The web page of the device needs a service worker, so use HTTPS or localhost.

# How it works

| File | Purpose |
| ---- | ------- |
| `build.sh` | Builds the firmware, downloads the emulator and puts the site in `dist` |
| `nvs.csv` | Settings in the firmware image: hostname and the emulated WiFi network |
| `www/main.js` | Connects the page and the emulator |
| `www/emulator-worker.js` | Runs the emulator in a web worker |
| `www/led-strip.js` | Decodes the signal on the data pin of the LEDs |
| `www/device.js` | Draws the lit segments on the picture of the device |
| `www/device.webp` | KiCad render of the circuit board with the 3D printed parts |
| `www/hackerspace.js` | Simulates the hackerspace: the number of checked-in people and the space state |
| `www/mqtt-broker.js` | A very small MQTT broker |
| `www/mqtt-packets.js`| Encodes and decodes MQTT packets |
| `www/live-feed.js`   | Reads the live messages of RevSpace |
| `www/virtual-network.js` | Leads the network connections of the firmware to the page |
| `www/settings-store.js` | Keeps the settings in the browser |
| `www/web-ui/` | Shows the web page of the firmware in a browser window |

The emulator is [esp-emu](https://github.com/espressif/esp-emulator) by Espressif (Apache-2.0). The firmware is the same as for the real device, from the PlatformIO environment `lolin_s2_mini-serial`.

The WiFi network, the time server and the MQTT server are simulated. The emulated network has no internet access.

The hackerspace data is live or simulated. With "Live", the page reads the messages of RevSpace from the public server test.mosquitto.org over a secure websocket, and passes them on to the broker in the page. The server often refuses a connection. The page then simulates the hackerspace and keeps trying, with longer and longer pauses of up to about one minute. A hidden page does not try. With simulated data, the visitor unlocks the door and opens or closes the space.

The device has no password, so its web page is unlocked. The browser keeps the settings partition (NVS) of the firmware in `localStorage`, so settings survive a page reload. The button "Reset the demo" restores the settings from `nvs.csv`.

The drawing of the Lolin S2 Mini is simplified. A segment with its LEDs off is slightly visible on the page. On the real device, the white tape hides it.
