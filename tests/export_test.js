// SVG dışa aktarma testi (Node): web/render.js + web/export.js bir bağlamda yüklenir, buildSvg sınanır.
// Çalıştır: node tests/export_test.js
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const context = vm.createContext({ console });
for (const file of ['render.js', 'export.js']) {
    // const/function bildirimleri aynı bağlamda kalsın diye tek betik olarak çalıştırılır
    vm.runInContext(fs.readFileSync(path.join(__dirname, '..', 'web', file), 'utf8'), context, { filename: file });
}
const buildSvg = (state, uris) => vm.runInContext('buildSvg', context)(state, uris);

const shape = (over = {}) => ({
    id: 1, kind: 0, x: 0, y: 0, w: 100, h: 50, text: '', fill: null, stroke: '#333333', image: 0, ...over,
});
const stateOf = (shapes, arrows = [], images = []) => ({ shapes, arrows, images });

// Boş harita: dışa aktarılacak bir şey yok
assert.equal(buildSvg(stateOf([])), null);

// Tek şekil: belge başlığı, ölçüler (24 boşluk her yandan), arka plan
{
    const svg = buildSvg(stateOf([shape()]));
    assert.ok(svg.startsWith('<?xml version="1.0" encoding="UTF-8"?>\n<svg xmlns="http://www.w3.org/2000/svg"'));
    assert.match(svg, /width="148" height="98" viewBox="-24 -24 148 98"/);
    assert.match(svg, /<rect x="-24" y="-24" width="148" height="98" fill="#ffffff"\/>/);
    assert.match(svg, /<rect x="0" y="0" width="100" height="50" fill="none" stroke="#333333" stroke-width="2"\/>/);
    assert.ok(svg.trimEnd().endsWith('</svg>'));
}

// Türler: yuvarlak köşe ve elips
{
    const svg = buildSvg(stateOf([shape({ kind: 1 }), shape({ id: 2, kind: 2, x: 200, w: 120, h: 80, fill: '#bbf7d0' })]));
    assert.match(svg, /<rect [^>]*rx="14"/);
    assert.match(svg, /<ellipse cx="260" cy="40" rx="60" ry="40" fill="#bbf7d0"/);
}

// Yazı: kaçışlanır, betik olamaz, geçersiz XML karakterleri atılır, satırlar ayrı tspan
{
    const evil = '<script>alert(1)</script> & "q" \'a\'\u0001\u0008\uFFFE ok\nikinci satır';
    const svg = buildSvg(stateOf([shape({ text: evil })]));
    assert.ok(!svg.includes('<script'), 'betik etiketi olmamalı');
    assert.ok(svg.includes('&lt;script&gt;alert(1)&lt;/script&gt; &amp; "q" \'a\' ok'));
    assert.ok(!/[\u0000-\u0008\u000B\u000C\u000E-\u001F\uFFFE\uFFFF]/.test(svg), 'geçersiz XML karakteri kalmamalı');
    assert.equal((svg.match(/<tspan /g) || []).length, 2);
    assert.match(svg, /ikinci satır<\/tspan>/);
    // iki satırlık blok şeklin ortasına: ilk satır merkezin 10 yukarısında
    assert.match(svg, /<tspan x="50" y="15" /);
    assert.match(svg, /<tspan x="50" y="35" /);
}

// Koyu dolguda beyaz yazı
{
    assert.match(buildSvg(stateOf([shape({ text: 'a', fill: '#000000' })])), /<text [^>]*fill="#ffffff"/);
    assert.match(buildSvg(stateOf([shape({ text: 'a', fill: '#fde68a' })])), /<text [^>]*fill="#111111"/);
}

// Oklar: çizgi ve uç; yönü olmayan ok atlanır
{
    const svg = buildSvg(stateOf([shape(), shape({ id: 2, x: 300 })], [
        { id: 3, from: 1, to: 2, line: [100, 25, 300, 25] },
        { id: 4, from: 2, to: 1, line: null },
    ]));
    assert.equal((svg.match(/<line /g) || []).length, 1);
    assert.match(svg, /<line x1="100" y1="25" x2="300" y2="25" stroke="#555555" stroke-width="2" marker-end="url\(#head\)"\/>/);
    assert.match(svg, /<marker id="head"/);
}

// Renk: çekirdekten bozuk bir değer gelse bile dosyaya girmez (özellik enjeksiyonu yok)
{
    const svg = buildSvg(stateOf([shape({ fill: '#fff" onload="x', stroke: 'red' })]));
    assert.ok(!svg.includes('onload'));
    assert.match(svg, /fill="none" stroke="#333333"/);
}

// Resim: data adresi, şekle kırpma, çerçeve; resim sırası şekil < resim < çerçeve < yazı
{
    const uri = 'data:image/png;base64,iVBORw0KGgo=';
    const svg = buildSvg(
        stateOf([shape({ image: 1, text: 'etiket' })], [], [{ id: 1, w: 10, h: 10, mime: 'image/png', sha: 'a'.repeat(64), missing: false }]),
        new Map([[1, uri]]),
    );
    assert.match(svg, /<clipPath id="clip-1"><rect [^>]*\/><\/clipPath>/);
    assert.ok(svg.includes(`<image href="${uri}"`));
    assert.match(svg, /clip-path="url\(#clip-1\)"/);
    assert.match(svg, /stroke="#ffffff" stroke-width="4"/); // yazı halesi
    const body = svg.indexOf('<rect x="0" y="0" width="100"'); // şeklin gövdesi (arka plan değil)
    const picture = svg.indexOf('<image ');
    const frame = svg.lastIndexOf('fill="none" stroke="#333333" stroke-width="2"'); // üstteki çerçeve
    const text = svg.indexOf('<text ');
    assert.ok(body >= 0 && body < picture && picture < frame && frame < text, 'çizim sırası bozuk');
}

// Güvensiz resim adresleri asla <image> olmaz: yer tutucuya düşer
{
    const image = { id: 1, w: 10, h: 10, mime: 'image/png', sha: 'a'.repeat(64), missing: false };
    for (const bad of ['javascript:alert(1)', 'https://example.com/x.png', 'data:image/svg+xml;base64,PHN2Zz4=',
        'data:image/png;base64,AAA" onload="x', 'data:text/html;base64,AAAA', 42, undefined]) {
        const svg = buildSvg(stateOf([shape({ image: 1 })], [], [image]), new Map([[1, bad]]));
        assert.ok(!svg.includes('<image'), `güvensiz adres kabul edildi: ${bad}`);
        assert.match(svg, /Resim açılamadı/);
    }
}

// Eksik resim: "Resim dosyası yok" yer tutucusu
{
    const image = { id: 1, w: 10, h: 10, mime: 'image/png', sha: 'a'.repeat(64), missing: true };
    const svg = buildSvg(stateOf([shape({ image: 1 })], [], [image]), new Map([[1, 'data:image/png;base64,AAAA']]));
    assert.ok(!svg.includes('<image'));
    assert.match(svg, /Resim dosyası yok/);
    assert.match(svg, /fill="#e5e7eb"/);
}

// Sınırlar: negatif koordinat ve büyük harita, sayılar sonlu
{
    const svg = buildSvg(stateOf([shape({ x: -500, y: -300 }), shape({ id: 2, x: 900, y: 700, w: 200, h: 100 })]));
    assert.match(svg, /viewBox="-524 -324 1648 1148"/);
    assert.ok(!/NaN|Infinity/.test(svg));
}

console.log('dışa aktarma testi geçti');
