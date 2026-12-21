// Arayüz belge tutmaz: komutu çekirdeğe (C++/WASM) gönderir, çizilecek durumu geri okur.
'use strict';

const SVG_NS = 'http://www.w3.org/2000/svg';
const WIDTH = 160;
const HEIGHT = 80;

const canvas = document.getElementById('canvas');
const addButton = document.getElementById('add');
const kindSelect = document.getElementById('kind');
const statusLine = document.getElementById('status');

function svgElement(name, attributes) {
    const element = document.createElementNS(SVG_NS, name);
    for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, value);
    return element;
}

function start(core) {
    const call = (name, returnType, args = []) =>
        core.ccall(name, returnType, args.map(() => 'number'), args);
    const state = () => JSON.parse(call('hr_state_json', 'string'));

    let drag = null; // { pointerId, id, dx, dy }: tutulan nokta ile şeklin sol üst köşesi arası

    function shapeElement(shape) {
        const common = { class: 'shape', fill: shape.fill ?? 'none', stroke: shape.stroke };
        if (shape.kind === 2) {
            return svgElement('ellipse', {
                ...common,
                cx: shape.x + shape.w / 2,
                cy: shape.y + shape.h / 2,
                rx: shape.w / 2,
                ry: shape.h / 2,
            });
        }
        return svgElement('rect', {
            ...common,
            x: shape.x,
            y: shape.y,
            width: shape.w,
            height: shape.h,
            rx: shape.kind === 1 ? 14 : 0,
        });
    }

    function render() {
        const { shapes } = state();
        const elements = [];
        for (const shape of shapes) {
            elements.push(shapeElement(shape));
            if (shape.text) {
                const label = svgElement('text', {
                    x: shape.x + shape.w / 2,
                    y: shape.y + shape.h / 2,
                    'text-anchor': 'middle',
                    'dominant-baseline': 'middle',
                });
                label.textContent = shape.text; // innerHTML yok: metin kod olarak çalışamaz
                elements.push(label);
            }
        }
        canvas.replaceChildren(...elements);
        statusLine.textContent = `${shapes.length} şekil`;
    }

    // Ekran koordinatını tuval koordinatına çevirir.
    function point(event) {
        const box = canvas.getBoundingClientRect();
        return { x: event.clientX - box.left, y: event.clientY - box.top };
    }

    // Yeni şekiller üst üste tam binmesin diye basamak basamak, görünen alanda yerleşir.
    function addShape() {
        const index = state().shapes.length;
        const box = canvas.getBoundingClientRect();
        const room = (size, shapeSize) => Math.max(1, size - shapeSize - 40);
        const x = 20 + ((index * 40) % room(box.width, WIDTH));
        const y = 20 + ((index * 50) % room(box.height, HEIGHT));
        const id = call('hr_add_shape', 'number', [Number(kindSelect.value), x, y, WIDTH, HEIGHT]);
        render();
        if (id === 0) statusLine.textContent = 'Şekil eklenemedi (sınır dolmuş olabilir).';
    }

    function finishDrag(command) {
        if (!drag) return;
        drag = null;
        call(command, 'number');
        render();
    }

    canvas.addEventListener('pointerdown', (event) => {
        if (drag || event.button !== 0) return; // ikinci parmak ve sağ tık yok sayılır
        const p = point(event);
        const id = call('hr_shape_at', 'number', [p.x, p.y]);
        if (id === 0) return;
        const shape = state().shapes.find((s) => s.id === id);
        drag = { pointerId: event.pointerId, id, dx: p.x - shape.x, dy: p.y - shape.y };
        call('hr_begin_gesture', 'number');
        canvas.setPointerCapture(event.pointerId); // imleç tuvalden çıksa da olaylar gelsin
    });

    canvas.addEventListener('pointermove', (event) => {
        if (!drag || event.pointerId !== drag.pointerId) return;
        const p = point(event);
        call('hr_move_to', 'number', [drag.id, p.x - drag.dx, p.y - drag.dy]);
        render();
    });

    canvas.addEventListener('pointerup', (event) => {
        if (drag && event.pointerId === drag.pointerId) finishDrag('hr_end_gesture');
    });
    canvas.addEventListener('pointercancel', (event) => {
        if (drag && event.pointerId === drag.pointerId) finishDrag('hr_cancel_gesture');
    });
    // Bırakma olayı hiç gelmeden yakalama kaybolursa sürükleme açık kalmasın.
    canvas.addEventListener('lostpointercapture', (event) => {
        if (drag && event.pointerId === drag.pointerId) finishDrag('hr_end_gesture');
    });
    window.addEventListener('keydown', (event) => {
        if (event.key === 'Escape') finishDrag('hr_cancel_gesture');
    });

    addButton.addEventListener('click', addShape);
    addButton.disabled = false;
    render();
}

if (typeof createHarita === 'function') {
    createHarita().then(start).catch((error) => {
        console.error(error);
        statusLine.textContent = 'Çekirdek yüklenemedi (sayfayı bir sunucudan açtın mı?).';
    });
} else {
    statusLine.textContent = 'web/wasm yok: önce build_wasm.ps1 çalıştır.';
}
