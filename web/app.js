// Arayüz belge tutmaz: komutu çekirdeğe (C++/WASM) gönderir, çizilecek durumu geri okur.
// Burada yalnız "o an ne seçili, parmak ne yapıyor" bilgisi tutulur.
'use strict';

const WIDTH = 160;
const HEIGHT = 80;
const DRAG_THRESHOLD = 4; // ekran pikseli: bundan az oynama tıklama sayılır

const canvas = document.getElementById('canvas');
const world = document.getElementById('world');
const addButton = document.getElementById('add');
const kindSelect = document.getElementById('kind');
const selectButton = document.getElementById('mode-select');
const arrowButton = document.getElementById('mode-arrow');
const statusLine = document.getElementById('status');

function start(core) {
    const call = (name, ...args) =>
        core.ccall(name, 'number', args.map((a) => (typeof a === 'string' ? 'string' : 'number')), args);
    const readState = () => JSON.parse(core.ccall('hr_state_json', 'string', [], []));

    let state = readState();
    let mode = 'select'; // 'select' | 'arrow'
    let selected = 0; // şekil ya da ok kimliği; 0 = yok
    let source = 0; // ok modunda tıklanmış, hedef bekleyen şekil
    let action = null; // parmağın/farenin süren işi

    const findShape = (id) => state.shapes.find((s) => s.id === id);
    const findArrow = (id) => state.arrows.find((a) => a.id === id);

    function render(message) {
        state = readState();
        if (!findShape(selected) && !findArrow(selected)) selected = 0;
        if (!findShape(source)) source = 0;

        let preview = null;
        if (action?.type === 'connect' && action.moved) {
            const from = findShape(action.from);
            preview = [from.x + from.w / 2, from.y + from.h / 2, action.to.x, action.to.y];
        }
        drawScene(world, state, { selected, source, preview });

        const hint = mode === 'arrow' ? 'Ok: bir şekilden diğerine sürükle (ya da ikisine sırayla tıkla)' : '';
        statusLine.textContent =
            message ?? [`${state.shapes.length} şekil, ${state.arrows.length} ok`, hint].filter(Boolean).join(' · ');
    }

    function setMode(next) {
        mode = next;
        source = 0;
        selectButton.setAttribute('aria-pressed', String(mode === 'select'));
        arrowButton.setAttribute('aria-pressed', String(mode === 'arrow'));
        canvas.classList.toggle('connecting', mode === 'arrow');
        render();
    }

    // Olayın tuval içindeki ekran konumu.
    function screenPoint(event) {
        const box = canvas.getBoundingClientRect();
        return { x: event.clientX - box.left, y: event.clientY - box.top };
    }
    const toWorld = (p) => p; // kaydırma/yakınlaştırma gelince ekran ile harita ayrışacak

    // Yeni şekiller üst üste tam binmesin diye basamak basamak, görünen alanın ortasına yerleşir.
    function addShape() {
        const box = canvas.getBoundingClientRect();
        const step = (state.shapes.length % 8) * 30;
        const center = toWorld({ x: box.width / 2, y: box.height / 2 });
        const id = call(
            'hr_add_shape',
            Number(kindSelect.value),
            center.x - WIDTH / 2 + step,
            center.y - HEIGHT / 2 + step,
            WIDTH,
            HEIGHT,
        );
        if (id === 0) return render('Şekil eklenemedi (sınır dolmuş olabilir).');
        selected = id;
        setMode('select');
    }

    function connect(from, to) {
        const id = call('hr_add_arrow', from, to);
        source = 0;
        render(id === 0 ? 'Bu yönde ok zaten var.' : undefined);
    }

    function onPointerDown(event) {
        if (action || event.button !== 0) return; // ikinci parmak ve sağ tık yok sayılır
        event.preventDefault();
        const screen = screenPoint(event);
        const p = toWorld(screen);
        canvas.setPointerCapture(event.pointerId); // imleç tuvalden çıksa da olaylar gelsin

        if (mode === 'arrow') {
            const id = call('hr_shape_at', p.x, p.y);
            if (id === 0) source = 0;
            else if (source && source !== id) return connect(source, id);
            else action = { type: 'connect', pointerId: event.pointerId, from: id, start: screen, to: p };
            return render();
        }

        const tolerance = event.pointerType === 'touch' ? 16 : 8; // ok ince: yakınına basmak yeter
        selected = call('hr_hit', p.x, p.y, tolerance);
        const shape = readState().shapes.find((s) => s.id === selected);
        if (shape) {
            action = {
                type: 'move',
                pointerId: event.pointerId,
                id: shape.id,
                start: screen,
                dx: p.x - shape.x, // tutulan nokta ile şeklin sol üst köşesi arası
                dy: p.y - shape.y,
            };
        }
        render();
    }

    function onPointerMove(event) {
        if (!action || event.pointerId !== action.pointerId) return;
        const screen = screenPoint(event);
        const p = toWorld(screen);
        if (!action.moved) {
            if (Math.hypot(screen.x - action.start.x, screen.y - action.start.y) < DRAG_THRESHOLD) return;
            action.moved = true;
            if (action.type === 'move') call('hr_begin_gesture'); // sürükleme tek geri al adımı
        }
        if (action.type === 'move') call('hr_move_to', action.id, p.x - action.dx, p.y - action.dy);
        else action.to = p;
        render();
    }

    // commit false ise (Esc, iptal) yapılan sürükleme geri alınır.
    function finish(commit) {
        if (!action) return;
        const done = action;
        action = null;
        if (done.type === 'move' && done.moved) call(commit ? 'hr_end_gesture' : 'hr_cancel_gesture');
        if (done.type === 'connect' && commit) {
            const target = call('hr_shape_at', done.to.x, done.to.y);
            if (done.moved && target && target !== done.from) return connect(done.from, target);
            if (!done.moved) source = source === done.from ? 0 : done.from; // tıkla, sonra hedefe tıkla
        }
        render();
    }

    canvas.addEventListener('pointerdown', onPointerDown);
    canvas.addEventListener('pointermove', onPointerMove);
    canvas.addEventListener('pointerup', (event) => {
        if (event.pointerId === action?.pointerId) finish(true);
    });
    canvas.addEventListener('pointercancel', (event) => {
        if (event.pointerId === action?.pointerId) finish(false);
    });
    // Bırakma olayı hiç gelmeden yakalama kaybolursa iş açık kalmasın.
    canvas.addEventListener('lostpointercapture', (event) => {
        if (event.pointerId === action?.pointerId) finish(true);
    });
    window.addEventListener('keydown', (event) => {
        if (event.key !== 'Escape') return;
        source = 0;
        if (action) finish(false);
        else setMode('select');
    });

    addButton.addEventListener('click', addShape);
    selectButton.addEventListener('click', () => setMode('select'));
    arrowButton.addEventListener('click', () => setMode('arrow'));
    for (const button of [addButton, selectButton, arrowButton]) button.disabled = false;
    setMode('select');
}

if (typeof createHarita === 'function') {
    createHarita().then(start).catch((error) => {
        console.error(error);
        statusLine.textContent = 'Çekirdek yüklenemedi (sayfayı bir sunucudan açtın mı?).';
    });
} else {
    statusLine.textContent = 'web/wasm yok: önce build_wasm.ps1 çalıştır.';
}
