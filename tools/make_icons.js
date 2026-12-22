// Uygulama simgelerini (PNG) üretir: web/icons/icon-192.png, icon-512.png, icon-maskable-512.png.
// Çalıştır: node tools/make_icons.js   (Node'un kendi zlib'i dışında bağımlılık yok)
// Simge: mavi zemin, ortada bir ana şekil ve iki dal (haritanın kendisi). Kenar yumuşatma: 4x4 örnekleme.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');

// --- PNG yazıcı (RGBA, süzgeçsiz) ---
const crcTable = new Uint32Array(256).map((_, n) => {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    return c >>> 0;
});
const crc32 = (buffer) => {
    let c = 0xffffffff;
    for (const byte of buffer) c = crcTable[(c ^ byte) & 0xff] ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
};
const chunk = (type, data) => {
    const body = Buffer.concat([Buffer.from(type, 'ascii'), data]);
    const out = Buffer.alloc(8 + data.length + 4);
    out.writeUInt32BE(data.length, 0);
    body.copy(out, 4);
    out.writeUInt32BE(crc32(body), 8 + data.length);
    return out;
};
function encodePng(size, rgba) {
    const header = Buffer.alloc(13);
    header.writeUInt32BE(size, 0);
    header.writeUInt32BE(size, 4);
    header[8] = 8; // 8 bit
    header[9] = 6; // RGBA
    const raw = Buffer.alloc((size * 4 + 1) * size);
    for (let y = 0; y < size; y++) {
        raw[y * (size * 4 + 1)] = 0; // süzgeç yok
        rgba.copy(raw, y * (size * 4 + 1) + 1, y * size * 4, (y + 1) * size * 4);
    }
    return Buffer.concat([
        Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
        chunk('IHDR', header),
        chunk('IDAT', zlib.deflateSync(raw, { level: 9 })),
        chunk('IEND', Buffer.alloc(0)),
    ]);
}

// --- Çizim: birim kare (0..1) üzerinde işaretli uzaklık işlevleri ---
const BLUE = [29, 78, 216];
const WHITE = [255, 255, 255];

const roundedBox = (px, py, cx, cy, hw, hh, r) => {
    const dx = Math.abs(px - cx) - (hw - r);
    const dy = Math.abs(py - cy) - (hh - r);
    return Math.hypot(Math.max(dx, 0), Math.max(dy, 0)) + Math.min(Math.max(dx, dy), 0) - r;
};
const ellipseApprox = (px, py, cx, cy, rx, ry) => (Math.hypot((px - cx) / rx, (py - cy) / ry) - 1) * Math.min(rx, ry);
const segment = (px, py, ax, ay, bx, by, half) => {
    const abx = bx - ax;
    const aby = by - ay;
    const t = Math.max(0, Math.min(1, ((px - ax) * abx + (py - ay) * aby) / (abx * abx + aby * aby)));
    return Math.hypot(px - (ax + t * abx), py - (ay + t * aby)) - half;
};

// scale: simgenin zemine oranı (maskable'da güvenli bölge için küçülür)
function pixelColor(px, py, scale, roundedBackground) {
    // zemin
    let inBackground = true;
    if (roundedBackground) inBackground = roundedBox(px, py, 0.5, 0.5, 0.5, 0.5, 0.22) <= 0;
    if (!inBackground) return [0, 0, 0, 0];

    // glif koordinatları: merkezden ölçeklenir
    const gx = (px - 0.5) / scale + 0.5;
    const gy = (py - 0.5) / scale + 0.5;
    const ink =
        roundedBox(gx, gy, 0.5, 0.5, 0.17, 0.11, 0.05) <= 0 || // ana şekil
        ellipseApprox(gx, gy, 0.19, 0.24, 0.1, 0.075) <= 0 || // sol üst dal
        ellipseApprox(gx, gy, 0.81, 0.76, 0.1, 0.075) <= 0 || // sağ alt dal
        segment(gx, gy, 0.29, 0.27, 0.36, 0.42, 0.018) <= 0 || // bağlantılar
        segment(gx, gy, 0.64, 0.58, 0.71, 0.73, 0.018) <= 0;
    return ink ? [...WHITE, 255] : [...BLUE, 255];
}

function render(size, scale, roundedBackground) {
    const rgba = Buffer.alloc(size * size * 4);
    const samples = 4;
    for (let y = 0; y < size; y++) {
        for (let x = 0; x < size; x++) {
            let r = 0, g = 0, b = 0, a = 0;
            for (let sy = 0; sy < samples; sy++) {
                for (let sx = 0; sx < samples; sx++) {
                    const c = pixelColor((x + (sx + 0.5) / samples) / size, (y + (sy + 0.5) / samples) / size, scale, roundedBackground);
                    r += c[0] * c[3]; g += c[1] * c[3]; b += c[2] * c[3]; a += c[3]; // alfa ağırlıklı
                }
            }
            const total = samples * samples;
            const o = (y * size + x) * 4;
            rgba[o] = a ? Math.round(r / a) : 0;
            rgba[o + 1] = a ? Math.round(g / a) : 0;
            rgba[o + 2] = a ? Math.round(b / a) : 0;
            rgba[o + 3] = Math.round(a / total);
        }
    }
    return encodePng(size, rgba);
}

const out = path.join(__dirname, '..', 'web', 'icons');
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'icon-192.png'), render(192, 1, true));
fs.writeFileSync(path.join(out, 'icon-512.png'), render(512, 1, true));
// maskable: tüm kare dolu (sistem kendi biçimine keser), glif güvenli bölgeye (orta %80'in içine) sığar
fs.writeFileSync(path.join(out, 'icon-maskable-512.png'), render(512, 0.72, false));
console.log('simgeler yazıldı:', out);
