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

    call('hr_reset', null);
    assert.deepEqual(state(), empty);
    console.log('wasm testi geçti');
}).catch((error) => {
    console.error(error);
    process.exit(1);
});
