// Draws the device on a canvas: a picture of the device with the lit segments on top.
//
// device.webp is a KiCad render of hardware/n-teller-xl-diy.kicad_pcb with the printed parts from
// the folder 3d. White tape covers the digits, so a segment is only a shade until its LEDs light up.

const WIDTH = 1280;
const HEIGHT = 630;

// Perspective of the picture: maps millimetres on the front of the digits to pixels.
const VIEW = [5.67548, 1.29166, 601.788, -0.253068, 5.56089, 291.079, 0.000481534, 0.00152647];

// Millimetres from the center of the device, from the circuit board and its 7-segment footprint
const DIGIT_CENTERS = [72.39, 24.13, -24.13, -72.39]; // The LED chain starts at the right digit
const DIGIT_HALF = { width: 23.8, height: 34.8 };

/** A segment, with the positions of its LEDs in the order of the LED chain of one digit. */
const SEGMENTS = [
  { // c
    outline: [[15.57, 3.6], [11.99, 23.86], [11.47, 25.41], [10.51, 26.74], [6.7, 22.2], [9.96, 3.74], [13.32, 0.92]],
    leds: [[12.26, 6.94], [10.14, 18.98]],
  },
  { // Decimal point
    outline: Array.from({ length: 24 }, (_, i) => [17.25 + 2.75 * Math.cos((i * Math.PI) / 12), 25.15 + 2.75 * Math.sin((i * Math.PI) / 12)]),
    leds: [[17.24, 25.16]],
  },
  { // d
    outline: [[-13.79, 22.9], [5.72, 22.9], [9.58, 27.51], [8.15, 28.17], [6.58, 28.4], [-14.65, 28.4], [-16.72, 28], [-18.49, 26.84]],
    leds: [[1.76, 25.65], [-10.8, 25.65]],
  },
  { // e
    outline: [[-13.47, 0.77], [-11.22, 3.45], [-14.48, 21.91], [-19.25, 25.91], [-20.04, 24.01], [-20.07, 21.94], [-16.83, 3.6]],
    leds: [[-16.61, 18.6], [-14.52, 6.72]],
  },
  { // g
    outline: [[-12.55, 0], [-9.27, -2.75], [10.24, -2.75], [12.55, 0], [9.27, 2.75], [-10.24, 2.75]],
    leds: [[-6.27, 0], [6.27, 0]],
  },
  { // b
    outline: [[13.47, -0.77], [11.22, -3.45], [14.49, -21.98], [19.23, -25.95], [20.04, -24.03], [20.07, -21.94], [16.83, -3.6]],
    leds: [[14.52, -6.75], [16.63, -18.69]],
  },
  { // a
    outline: [[-5.79, -22.9], [-9.63, -27.47], [-8.17, -28.16], [-6.58, -28.4], [14.65, -28.4], [16.7, -28], [18.46, -26.87], [13.72, -22.9]],
    leds: [[10.72, -25.65], [-1.84, -25.65]],
  },
  { // f
    outline: [[-15.57, -3.6], [-11.99, -23.86], [-11.48, -25.39], [-10.55, -26.7], [-6.71, -22.13], [-9.96, -3.74], [-13.32, -0.92]],
    leds: [[-10.14, -18.95], [-12.26, -6.93]],
  },
];

const HALO_BLUR = 34; // Pixels

/** Maps a point on the front of the digits to the picture. */
function project([x, y]) {
  const [a, b, c, d, e, f, g, h] = VIEW;
  const w = g * x + h * y + 1;
  return [(a * x + b * y + c) / w, (d * x + e * y + f) / w];
}

function outlinePath(points) {
  const path = new Path2D();
  points.forEach((point) => path.lineTo(...point));
  path.closePath();
  return path;
}

/** The segments of the whole device, in the order of the LED chain. */
function placeSegments() {
  return DIGIT_CENTERS.flatMap((center) => {
    const place = ([x, y]) => project([center + x, y]);
    const { width, height } = DIGIT_HALF;
    const front = outlinePath([[-width, -height], [width, -height], [width, height], [-width, height]].map(place));
    return SEGMENTS.map(({ outline, leds }) => ({ front, path: outlinePath(outline.map(place)), leds: leds.map(place) }));
  });
}

/**
 * Color of one LED behind the white tape, as the eye sees it: the LED looks bright at a low level,
 * its red is strong, and bright colors look almost white.
 */
function tapeColors(green, red, blue) {
  const top = Math.max(green, red, blue);
  if (!top) return null;
  const pure = [Math.min(1, (1.9 * red) / top), green / top, blue / top].map((level) => level ** 0.45);
  const white = 0.08 + 0.48 * pure[1];
  const css = (channels, alpha) => `rgb(${channels.map((level) => Math.round(255 * level)).join(" ")} / ${alpha})`;
  const alpha = Math.min(1, 0.45 + (top / 255) ** 0.5);
  return { core: css(pure.map((level) => level + (1 - level) * white), alpha), halo: css(pure, 0.75 * alpha) };
}

export class Device {
  /** @param {HTMLCanvasElement} canvas */
  static async load(canvas) {
    const picture = new Image();
    picture.src = "device.webp";
    await picture.decode();
    return new Device(canvas, picture);
  }

  constructor(canvas, picture) {
    canvas.width = WIDTH;
    canvas.height = HEIGHT;
    this.context = canvas.getContext("2d");
    this.picture = picture;
    this.segments = placeSegments();
    this.show(new Uint8Array(180));
  }

  /** @param {Uint8Array} leds green, red and blue of each LED, in the order of the chain */
  show(leds) {
    const { context } = this;
    context.clearRect(0, 0, WIDTH, HEIGHT);
    context.drawImage(this.picture, 0, 0);
    let led = 0;
    for (const segment of this.segments) {
      const colors = segment.leds.map(() => tapeColors(...leds.subarray(3 * led, 3 * ++led)));
      this.drawSegment(segment, colors);
    }
  }

  drawSegment({ front, path, leds }, colors) {
    const { context } = this;
    context.save();
    context.clip(front);
    context.fillStyle = "rgb(60 45 45 / 0.03)";
    context.fill(path);
    if (colors.every(Boolean)) {
      const [first, last] = [colors[0], colors.at(-1)];
      context.shadowColor = first.halo;
      context.shadowBlur = HALO_BLUR;
      const fill = context.createLinearGradient(...leds[0], ...leds.at(-1));
      fill.addColorStop(0, first.core);
      fill.addColorStop(1, last.core);
      context.fillStyle = leds.length > 1 ? fill : first.core;
      context.fill(path);
      context.shadowBlur = HALO_BLUR / 4;
      context.fill(path);
    }
    context.restore();
  }
}
