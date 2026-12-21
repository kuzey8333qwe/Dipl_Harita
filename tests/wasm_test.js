// Derlenmiş WebAssembly modülünü Node ile sınar: önce build_wasm.ps1, sonra
//   node tests/wasm_test.js
'use strict';
const assert = require('node:assert/strict');
const createHarita = require('../web/wasm/harita_core.js');

createHarita().then((core) => {
    const call = (name, returnType, types = [], args = []) => core.ccall(name, returnType, types, args);
    const state = () => JSON.parse(call('hr_state_json', 'string'));
    const add = (kind, x, y) =>
        call('hr_add_shape', 'number', Array(5).fill('number'), [kind, x, y, 160, 80]);

    const empty = { shapes: [], arrows: [], canUndo: false, canRedo: false };
    const num = (name, ...args) => call(name, 'number', args.map(() => 'number'), args);
    assert.deepEqual(state(), empty);

    const id = add(1, 10, 20);
    assert.equal(id, 1);
    assert.equal(add(9, 0, 0), 0);
    assert.equal(add(0, NaN, 0), 0);

    const text = 'Ana fikir: "ğüşıöç" \\ \n <b>';
    assert.equal(call('hr_set_text', 'number', ['number', 'string'], [id, text]), 1);
    assert.equal(state().shapes[0].text, text);
    assert.equal(state().shapes[0].fill, null);

    assert.equal(call('hr_shape_at', 'number', ['number', 'number'], [50, 50]), id);
    assert.equal(call('hr_shape_at', 'number', ['number', 'number'], [900, 900]), 0);

    call('hr_begin_gesture', 'number');
    call('hr_move_to', 'number', ['number', 'number', 'number'], [id, 100, 200]);
    call('hr_end_gesture', 'number');
    assert.deepEqual([state().shapes[0].x, state().shapes[0].y], [100, 200]);

    const other = add(0, 500, 200);
    const arrow = num('hr_add_arrow', id, other);
    assert.ok(arrow > 0);
    assert.equal(state().arrows[0].line.length, 4);
    assert.equal(num('hr_set_fill', id, 0xfde68a), 1);
    assert.equal(state().shapes[0].fill, '#fde68a');
    assert.equal(num('hr_remove', arrow), 1);
    assert.equal(num('hr_undo'), 1);
    assert.equal(state().arrows.length, 1);
    assert.equal(num('hr_redo'), 1);
    assert.equal(state().arrows.length, 0);

    // --- Kaydet / aç: arayüzün (app.js) yaptığı gibi baytları ara belleğe yazarak ---
    const encoder = new TextEncoder();
    // HEAPU8, bellek büyüyünce yeni bir görünümle değişir: her seferinde hr_buffer'dan SONRA okunur.
    const load = (text) => {
        const bytes = typeof text === 'string' ? encoder.encode(text) : text;
        const pointer = num('hr_buffer', bytes.length);
        assert.ok(pointer > 0, 'ara bellek verilmedi');
        core.HEAPU8.set(bytes, pointer);
        return num('hr_load_buffer', bytes.length);
    };
    const save = () => call('hr_save_json', 'string');
    const lastError = () => call('hr_last_error', 'string');

    const saved = save();
    assert.ok(saved.startsWith('{\n  "format": "dipl-harita"'));
    call('hr_reset', null);
    assert.equal(load(saved), 1);
    assert.equal(save(), saved); // aynı dosya
    assert.equal(state().shapes.length, 2);
    assert.equal(state().canUndo, false);
    assert.equal(num('hr_undo'), 0);

    // Başarısız yükleme: harita aynı kalır, neden Türkçe söylenir
    const before = state();
    assert.equal(load('{"bozuk"'), 0);
    assert.match(lastError(), /Dosya okunamadı/);
    assert.deepEqual(state(), before);
    assert.equal(load(saved.replace('"version": 1', '"version": 2')), 0);
    assert.match(lastError(), /daha yeni/);
    assert.equal(load(new Uint8Array([0x7b, 0xff, 0x7d])), 0); // geçersiz UTF-8 baytı
    assert.deepEqual(state(), before);

    // Büyük gerçek dosya: bellek büyümesi ve çok satırlı yazı
    call('hr_reset', null);
    for (let i = 0; i < 3000; i++) {
        const shape = num('hr_add_shape', 1, i * 10, i, 160, 80);
        call('hr_set_text', 'number', ['number', 'string'], [shape, `Düğüm ${i} "ş" <b>\n😀`]);
    }
    const large = save();
    assert.ok(large.length > 300000);
    call('hr_reset', null);
    assert.equal(load(large), 1);
    assert.equal(save(), large);

    // Kötü niyetli büyük dosyalar: reddedilir, çökmez, yığın taşmaz
    assert.equal(load('['.repeat(20 * 1024 * 1024)), 0);
    assert.match(lastError(), /iç içelik|çok/);
    assert.equal(num('hr_buffer', 40 * 1024 * 1024), 0); // 32 MB sınırının üstü: ara bellek verilmez
    assert.equal(state().shapes.length, 3000); // hepsine rağmen harita sağlam

    call('hr_reset', null);
    assert.deepEqual(state(), empty);
    console.log('wasm testi geçti');
}).catch((error) => {
    console.error(error);
    process.exit(1);
});
