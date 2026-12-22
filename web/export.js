// Dışa aktarma: çekirdekten gelen durumu, kendi içinde tam bir SVG metnine çevirir (başka dosya istemez).
// Metni DOM ile değil elle kurar ve her değeri kaçışlar: haritadaki yazı kod olarak çalışamaz, ve bu dosya
// Node'da da sınanabilir. render.js'in isDark ve LINE_HEIGHT'ını kullanır (aynı görünüm).
'use strict';

const EXPORT_PADDING = 24; // çevresindeki boşluk
const EXPORT_FONT = "system-ui, 'Segoe UI', Arial, sans-serif";
const PLACEHOLDER_FILL = '#e5e7eb';

// XML 1.0'da olamayan karakterler (denetim karakterleri, U+FFFE/FFFF) atılır: haritadaki bir yazı \x01 taşıyabilir
// ve o hâliyle SVG'yi bozardı. \t, \n, \r serbesttir.
const XML_INVALID = /[\u0000-\u0008\u000B\u000C\u000E-\u001F\uFFFE\uFFFF]/g;

const xmlText = (text) => String(text).replace(XML_INVALID, '').replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const xmlAttr = (text) => xmlText(text).replace(/"/g, '&quot;').replace(/\n/g, '&#10;').replace(/\r/g, '&#13;').replace(/\t/g, '&#9;');

// Sayıyı en çok 3 ondalıkla yazar; sonsuz/NaN gelirse 0 (dosya bozulmasın).
const num = (value) => (Number.isFinite(value) ? String(Math.round(value * 1000) / 1000) : '0');

// Renk "#rrggbb" olmalı; başka bir şey gelirse (çekirdek zaten denetler) güvenli varsayılan.
const color = (value, fallback) => (typeof value === 'string' && /^#[0-9a-fA-F]{6}$/.test(value) ? value : fallback);

// Yalnız bizim ürettiğimiz data: adresleri girer (PNG/JPEG/WebP); başka bir şey asla <image> adresi olmaz.
const SAFE_DATA_URI = /^data:image\/(png|jpeg|webp);base64,[A-Za-z0-9+/]*={0,2}$/;

function geometry(shape, attributes) {
    if (shape.kind === 2) {
        return `<ellipse cx="${num(shape.x + shape.w / 2)}" cy="${num(shape.y + shape.h / 2)}" rx="${num(shape.w / 2)}" ry="${num(shape.h / 2)}" ${attributes}/>`;
    }
    const rx = shape.kind === 1 ? ' rx="14"' : '';
    return `<rect x="${num(shape.x)}" y="${num(shape.y)}" width="${num(shape.w)}" height="${num(shape.h)}"${rx} ${attributes}/>`;
}

function label(shape, onImage) {
    const lines = shape.text.split('\n');
    const cx = shape.x + shape.w / 2;
    const top = shape.y + shape.h / 2 - ((lines.length - 1) * LINE_HEIGHT) / 2;
    let fill = '#111111';
    if (!onImage && shape.fill && isDark(shape.fill)) fill = '#ffffff';
    const halo = onImage ? ' stroke="#ffffff" stroke-width="4" stroke-linejoin="round" paint-order="stroke"' : '';
    const spans = lines
        .map((line, i) => `<tspan x="${num(cx)}" y="${num(top + i * LINE_HEIGHT)}" dominant-baseline="middle">${xmlText(line)}</tspan>`)
        .join('');
    return `<text text-anchor="middle" fill="${fill}"${halo} style="white-space:pre">${spans}</text>`;
}

function pictureMarkup(shape, imageById, dataUris) {
    const image = imageById.get(shape.image);
    const uri = image && !image.missing ? dataUris.get(shape.image) : undefined;
    if (typeof uri !== 'string' || !SAFE_DATA_URI.test(uri)) {
        const note = image && image.missing ? 'Resim dosyası yok' : 'Resim açılamadı';
        return (
            geometry(shape, `fill="${PLACEHOLDER_FILL}"`) +
            `<text text-anchor="middle" dominant-baseline="middle" fill="#6b7280" font-size="13" x="${num(shape.x + shape.w / 2)}" y="${num(shape.y + shape.h / 2)}">${note}</text>`
        );
    }
    const clipId = `clip-${shape.id}`;
    return (
        `<clipPath id="${clipId}">${geometry(shape, '')}</clipPath>` +
        `<image href="${uri}" x="${num(shape.x)}" y="${num(shape.y)}" width="${num(shape.w)}" height="${num(shape.h)}" preserveAspectRatio="xMidYMid slice" clip-path="url(#${clipId})"/>` +
        geometry(shape, `fill="none" stroke="${xmlAttr(color(shape.stroke, '#333333'))}" stroke-width="2"`)
    );
}

// state: hr_state_json'un çözülmüş hâli; dataUris: Map(resim numarası -> "data:image/...;base64,...").
// Haritada hiç şekil yoksa null döner (dışa aktarılacak bir şey yok). Çıktı bağımsız, geçerli bir SVG belgesidir.
function buildSvg(state, dataUris = new Map()) {
    if (!state.shapes.length) return null;

    let minX = Infinity;
    let minY = Infinity;
    let maxX = -Infinity;
    let maxY = -Infinity;
    for (const shape of state.shapes) {
        minX = Math.min(minX, shape.x);
        minY = Math.min(minY, shape.y);
        maxX = Math.max(maxX, shape.x + shape.w);
        maxY = Math.max(maxY, shape.y + shape.h);
    }
    const x = minX - EXPORT_PADDING;
    const y = minY - EXPORT_PADDING;
    const w = maxX - minX + 2 * EXPORT_PADDING;
    const h = maxY - minY + 2 * EXPORT_PADDING;

    const imageById = new Map(state.images.map((image) => [image.id, image]));
    const out = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        `<svg xmlns="http://www.w3.org/2000/svg" width="${num(w)}" height="${num(h)}" viewBox="${num(x)} ${num(y)} ${num(w)} ${num(h)}" font-family="${xmlAttr(EXPORT_FONT)}" font-size="16">`,
        '<defs><marker id="head" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="12" markerHeight="12" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0L10 5L0 10z" fill="#555555"/></marker></defs>',
        `<rect x="${num(x)}" y="${num(y)}" width="${num(w)}" height="${num(h)}" fill="#ffffff"/>`,
    ];

    for (const arrow of state.arrows) {
        if (!arrow.line) continue; // iki şekil aynı merkezdeyse okun yönü yok
        const [x1, y1, x2, y2] = arrow.line;
        out.push(`<line x1="${num(x1)}" y1="${num(y1)}" x2="${num(x2)}" y2="${num(y2)}" stroke="#555555" stroke-width="2" marker-end="url(#head)"/>`);
    }
    for (const shape of state.shapes) {
        const fill = shape.fill ? color(shape.fill, 'none') : 'none';
        out.push(geometry(shape, `fill="${xmlAttr(fill)}" stroke="${xmlAttr(color(shape.stroke, '#333333'))}" stroke-width="2"`));
        if (shape.image) out.push(pictureMarkup(shape, imageById, dataUris));
        if (shape.text) out.push(label(shape, Boolean(shape.image)));
    }
    out.push('</svg>');
    return out.join('\n') + '\n';
}
