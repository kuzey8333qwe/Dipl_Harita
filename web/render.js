// Çizim: çekirdekten gelen durumu SVG öğelerine çevirir. Karar vermez, yalnız çizer.
'use strict';

const SVG_NS = 'http://www.w3.org/2000/svg';
const LINE_HEIGHT = 20;

function svgElement(name, attributes) {
    const element = document.createElementNS(SVG_NS, name);
    for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, value);
    return element;
}

// Koyu dolguda yazı okunsun diye: rengin algılanan parlaklığı düşükse beyaz yazılır.
function isDark(hex) {
    const n = parseInt(hex.slice(1), 16);
    return 0.299 * (n >> 16) + 0.587 * ((n >> 8) & 255) + 0.114 * (n & 255) < 128;
}

// Şeklin dış çizgisi (dikdörtgen, yuvarlak köşeli ya da elips); `attributes` üstüne biner.
function geometryElement(shape, attributes) {
    if (shape.kind === 2) {
        return svgElement('ellipse', {
            ...attributes,
            cx: shape.x + shape.w / 2,
            cy: shape.y + shape.h / 2,
            rx: shape.w / 2,
            ry: shape.h / 2,
        });
    }
    return svgElement('rect', {
        ...attributes,
        x: shape.x,
        y: shape.y,
        width: shape.w,
        height: shape.h,
        rx: shape.kind === 1 ? 14 : 0,
    });
}

function shapeElement(shape) {
    return geometryElement(shape, { class: 'shape', fill: shape.fill ?? 'none', stroke: shape.stroke });
}

// Şekildeki resim: şeklin biçimine kırpılır, üstüne çerçeve çizilir (resim çizginin iç yarısını örtmesin).
// Resim henüz hazır değilse ya da tarayıcı açamadıysa (bozuk piksel verisi) gri yer tutucu gösterilir.
// pictures: Map(resim numarası -> { sha, url }); broken: açılamayan özetler; onError: açılamazsa çağrılır.
function pictureElements(shape, pictures, broken, onError) {
    const picture = pictures.get(shape.image);
    if (!picture || picture.missing || broken.has(picture.sha)) {
        const note = svgElement('text', {
            class: 'picture-note',
            x: shape.x + shape.w / 2,
            y: shape.y + shape.h / 2,
            'text-anchor': 'middle',
            'dominant-baseline': 'middle',
        });
        note.textContent = picture && picture.missing ? 'Resim dosyası yok' : 'Resim açılamadı';
        return [geometryElement(shape, { class: 'picture-missing' }), note];
    }
    const clipId = `clip-${shape.id}`;
    const clip = svgElement('clipPath', { id: clipId });
    clip.append(geometryElement(shape, {}));
    const image = svgElement('image', {
        class: 'picture',
        href: picture.url, // blob: adresi; çekirdek yalnız PNG/JPEG/WebP kabul eder (SVG yok)
        x: shape.x,
        y: shape.y,
        width: shape.w,
        height: shape.h,
        preserveAspectRatio: 'xMidYMid slice',
        'clip-path': `url(#${clipId})`,
    });
    image.addEventListener('error', () => onError(picture.sha));
    return [clip, image, geometryElement(shape, { class: 'frame', fill: 'none', stroke: shape.stroke })];
}

// SVG satır kaydırmaz: her satır ayrı bir <tspan>, blok şeklin ortasına hizalanır.
function labelElement(shape) {
    const lines = shape.text.split('\n');
    const cx = shape.x + shape.w / 2;
    const top = shape.y + shape.h / 2 - ((lines.length - 1) * LINE_HEIGHT) / 2;
    const label = svgElement('text', { 'text-anchor': 'middle' });
    if (shape.image) label.classList.add('on-image'); // resmin üstünde okunsun diye beyaz kenarlı
    else if (shape.fill && isDark(shape.fill)) label.classList.add('light');
    lines.forEach((line, i) => {
        const span = svgElement('tspan', {
            x: cx,
            y: top + i * LINE_HEIGHT,
            'dominant-baseline': 'middle',
        });
        span.textContent = line; // innerHTML yok: metin kod olarak çalışamaz
        label.append(span);
    });
    return label;
}

// Yazının sığacağı boyut: geçici bir <text> çizilip kutusu ölçülür. Çekirdek yazı tipini bilmez,
// ölçmek arayüzün işi; sonucu yine çekirdeğe (hr_resize) yazarız.
function sizeForText(layer, kind, text, base) {
    if (!text) return base;
    const probe = labelElement({ x: 0, y: 0, w: 0, h: 0, fill: null, text });
    layer.append(probe);
    const box = probe.getBBox();
    probe.remove();
    const room = kind === 2 ? Math.SQRT2 : 1; // elipste köşeler kırpılır, daha çok yer gerekir
    return {
        w: Math.max(base.w, Math.ceil(box.width * room) + 24),
        h: Math.max(base.h, Math.ceil(box.height * room) + 24),
    };
}

function lineElement(x1, y1, x2, y2, className, head) {
    const line = svgElement('line', { x1, y1, x2, y2, class: className });
    line.setAttribute('marker-end', `url(#${head})`);
    return line;
}

// Seçimi şeklin kendi çizgisini değiştirmeden göstermek için etrafına kesikli çerçeve.
function outlineElement(shape, className) {
    return svgElement('rect', {
        class: className,
        x: shape.x - 6,
        y: shape.y - 6,
        width: shape.w + 12,
        height: shape.h + 12,
        rx: 6,
    });
}

// Sıra önemli: oklar altta, şekiller üstte (çekirdeğin isabet testi de şekle öncelik verir).
// marks: { selected, source, preview, pictures, broken, onImageError, hints }
// (seçili kimlik, ok başlangıcı, çizilmekte olan ok, resim adresleri, açılamayan resimler, hata geri çağrısı,
//  öneride anılan şekil kimlikleri: Set)
function drawScene(layer, state, marks) {
    const elements = [];
    for (const arrow of state.arrows) {
        if (!arrow.line) continue; // iki şekil aynı merkezdeyse okun yönü yok
        const chosen = arrow.id === marks.selected;
        elements.push(
            lineElement(...arrow.line, chosen ? 'arrow selected' : 'arrow', chosen ? 'head-selected' : 'head'),
        );
    }
    for (const shape of state.shapes) {
        elements.push(shapeElement(shape));
        if (shape.image) {
            elements.push(...pictureElements(shape, marks.pictures, marks.broken, marks.onImageError));
        }
        if (shape.text) elements.push(labelElement(shape));
        if (shape.id === marks.selected) elements.push(outlineElement(shape, 'outline'));
        if (shape.id === marks.source) elements.push(outlineElement(shape, 'outline source'));
        if (marks.hints?.has(shape.id)) elements.push(outlineElement(shape, 'outline hint'));
    }
    if (marks.preview) elements.push(lineElement(...marks.preview, 'arrow preview', 'head'));
    layer.replaceChildren(...elements);
}
