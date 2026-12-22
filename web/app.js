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
const textButton = document.getElementById('text');
const deleteButton = document.getElementById('delete');
const undoButton = document.getElementById('undo');
const redoButton = document.getElementById('redo');
const fillButtons = [...document.querySelectorAll('[data-fill]')];
const strokeButtons = [...document.querySelectorAll('[data-stroke]')];
const fillCustom = document.getElementById('fill-custom');
const editor = document.getElementById('editor');

const zoomInButton = document.getElementById('zoom-in');
const zoomOutButton = document.getElementById('zoom-out');
const fitButton = document.getElementById('fit');
const zoomLabel = document.getElementById('zoom-label');

const openButton = document.getElementById('open');
const saveButton = document.getElementById('save');
const fileInput = document.getElementById('file');
const exportSvgButton = document.getElementById('export-svg');
const exportPngButton = document.getElementById('export-png');

const suggestButton = document.getElementById('suggest');
const suggestCount = document.getElementById('suggest-count');
const suggestPanel = document.getElementById('suggestions');
const suggestList = document.getElementById('suggestions-list');
const suggestEmpty = document.getElementById('suggestions-empty');

const SUGGEST_DELAY_MS = 300; // düzenleme duraklayınca hesaplanır (sürüklerken her karede değil)

const addImageButton = document.getElementById('add-image');
const imageInput = document.getElementById('image-input');

const MAX_IMAGE_BYTES = 8 * 1024 * 1024; // çekirdekteki kMaxImageBytes ile aynı
const IMAGE_WIDTH = 220; // yeni resimli şeklin genişliği; yükseklik resmin oranından gelir
const IMAGE_TYPES = /\.(png|jpe?g|webp)$/i;
const MAX_FILE_BYTES = 32 * 1024 * 1024; // çekirdekteki kMaxFileBytes ile aynı; üstü hiç okunmaz
const FILE_NAME = 'harita.json';
const DOUBLE_TAP_MS = 400;
const DOUBLE_TAP_DISTANCE = 24;
const MIN_SCALE = 0.2;
const MAX_SCALE = 4;
const ZOOM_STEP = 1.25;

// "#rrggbb" -> 0xRRGGBB; "-1" (içi boş) olduğu gibi kalır.
const rgb = (value) => (value.startsWith('#') ? parseInt(value.slice(1), 16) : Number(value));

for (const button of fillButtons) if (button.dataset.fill !== '-1') button.style.background = button.dataset.fill;
for (const button of strokeButtons) button.style.background = button.dataset.stroke;

function start(core) {
    const call = (name, ...args) =>
        core.ccall(name, 'number', args.map((a) => (typeof a === 'string' ? 'string' : 'number')), args);
    const readState = () => JSON.parse(core.ccall('hr_state_json', 'string', [], []));

    let state = readState();
    let mode = 'select'; // 'select' | 'arrow'
    let selected = 0; // şekil ya da ok kimliği; 0 = yok
    let source = 0; // ok modunda tıklanmış, hedef bekleyen şekil
    let action = null; // parmağın/farenin süren işi
    let editing = 0; // yazısı düzenlenen şeklin kimliği
    let lastTap = null; // çift tıklama/dokunma için önceki tıklama
    let shownSelection = 0; // tür kutusu en son hangi seçime göre ayarlandı
    let suggestions = []; // çekirdeğin son önerileri
    let hints = new Set(); // seçili önerinin anıdığı şekiller (turuncu çerçeve)
    let activeSuggestion = ''; // seçili önerinin anahtarı (tür + şekiller)
    let suggestTimer = 0;

    // --- Dosya: kaydet / aç ---
    // "Kaydedilmemiş değişiklik var mı" sorusu, son kaydedilen/açılan dosya metniyle şimdikini
    // karşılaştırarak cevaplanır (ayrı bir "kirli" bayrağı tutmak, geri alınca yanlış kalırdı).
    const currentFile = () => core.ccall('hr_save_json', 'string', [], []);
    let cleanFile = currentFile();
    const isDirty = () => currentFile() !== cleanFile;

    function download(name, blob) {
        const url = URL.createObjectURL(blob);
        const link = document.createElement('a');
        link.href = url;
        link.download = name;
        document.body.append(link);
        link.click();
        link.remove();
        setTimeout(() => URL.revokeObjectURL(url), 10000);
    }

    const EXTENSIONS = { 'image/png': 'png', 'image/jpeg': 'jpg', 'image/webp': 'webp' };

    // Kaydet: harita.json + haritanın kullandığı her resim için `resim-<sha256>.<uzantı>` (ayrı dosyalar).
    // Elde baytı olmayan (eksik) resim indirilemez; harita yine onu özetiyle anar.
    async function saveFile() {
        const text = currentFile();
        const used = new Set(JSON.parse(text).images.map((image) => image.sha256));
        const pictures = state.images.filter((image) => used.has(image.sha) && !image.missing);
        const absent = used.size - pictures.length;
        download(FILE_NAME, new Blob([text], { type: 'application/json' }));
        for (const image of pictures) {
            await new Promise((resolve) => setTimeout(resolve, 250)); // art arda indirmeleri tarayıcı seyrek sever
            const size = call('hr_image_size', image.id);
            const pointer = core.ccall('hr_image_data', 'number', ['number'], [image.id]);
            const bytes = core.HEAPU8.slice(pointer, pointer + size);
            download(`resim-${image.sha}.${EXTENSIONS[image.mime]}`, new Blob([bytes], { type: image.mime }));
        }
        cleanFile = text;
        const parts = [`${FILE_NAME}${pictures.length ? ` ve ${pictures.length} resim` : ''} indirmeye gönderildi (tarayıcı konum ya da çoklu indirme izni sorabilir)`];
        if (absent) parts.push(`${absent} resmin dosyası elde yok, kaydedilmedi`);
        render(parts.join(' · '));
    }

    // --- Dışa aktarma (SVG, PNG): görüntü olarak paylaşmak için; harita dosyası değildir, geri açılmaz ---
    function bytesToBase64(bytes) {
        let binary = '';
        for (let i = 0; i < bytes.length; i += 0x8000) binary += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
        return btoa(binary);
    }

    // Resim baytları çekirdekten alınıp data: adresine çevrilir (SVG tek dosya olsun, dışarıya bağlı kalmasın).
    function pictureDataUris() {
        const uris = new Map();
        for (const image of state.images) {
            if (image.missing) continue;
            const size = call('hr_image_size', image.id);
            const pointer = core.ccall('hr_image_data', 'number', ['number'], [image.id]);
            uris.set(image.id, `data:${image.mime};base64,${bytesToBase64(core.HEAPU8.subarray(pointer, pointer + size))}`);
        }
        return uris;
    }

    function exportSvg() {
        closeEditor(true);
        const svg = buildSvg(state, pictureDataUris());
        if (!svg) return render('Dışa aktarılacak şekil yok.');
        download('harita.svg', new Blob([svg], { type: 'image/svg+xml' }));
        render('harita.svg indirmeye gönderildi (resim olarak; haritayı yeniden açmak için Kaydet düğmesini kullanın).');
    }

    const PNG_MAX_SIDE = 8192; // tarayıcıların tuval sınırlarının altında
    const PNG_MAX_PIXELS = 40e6;

    async function exportPng() {
        closeEditor(true);
        const svg = buildSvg(state, pictureDataUris());
        if (!svg) return render('Dışa aktarılacak şekil yok.');
        const size = /<svg [^>]*width="([\d.]+)" height="([\d.]+)"/.exec(svg);
        const width = Number(size[1]);
        const height = Number(size[2]);
        // 2 kat çözünürlük (net olsun); çok büyük haritada tuval sınırlarına göre kısılır
        const scale = Math.min(2, PNG_MAX_SIDE / Math.max(width, height), Math.sqrt(PNG_MAX_PIXELS / (width * height)));
        try {
            const image = new Image();
            image.src = `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg)}`;
            await image.decode();
            const canvas = document.createElement('canvas');
            canvas.width = Math.max(1, Math.round(width * scale));
            canvas.height = Math.max(1, Math.round(height * scale));
            canvas.getContext('2d').drawImage(image, 0, 0, canvas.width, canvas.height);
            const blob = await new Promise((resolve) => canvas.toBlob(resolve, 'image/png'));
            if (!blob) throw new Error('toBlob boş döndü');
            download('harita.png', blob);
            render(`harita.png indirmeye gönderildi (${canvas.width}×${canvas.height} piksel).`);
        } catch (error) {
            console.error(error);
            render('PNG oluşturulamadı (harita çok büyük olabilir); SVG olarak indirmeyi deneyin.');
        }
    }

    const isJsonFile = (file) => /\.json$/i.test(file.name) || file.type === 'application/json';

    // Aç: bir harita dosyası (.json) + yanındaki resim dosyaları. Resimler içeriğinin özetiyle eşlenir
    // (dosya adı önemli değil); haritanın anmadığı resimler atılır, bulunamayanlar gri yer tutucu olur.
    async function openFiles(files) {
        if (files.length === 0) return;
        let maps = files.filter(isJsonFile);
        const pictures = files.filter((file) => !isJsonFile(file) && isImageFile(file));
        if (maps.length === 0 && pictures.length > 0) {
            return render('Harita dosyası (.json) seçilmedi; resimleri haritaya eklemek için "Resim" düğmesini kullanın.');
        }
        if (maps.length === 0) maps = [files[0]]; // tanınmayan dosya: çekirdek nedenini söylesin
        if (maps.length > 1) return render('Aynı anda yalnız bir harita açılabilir.');
        await openFile(maps[0], pictures);
    }

    async function openFile(file, pictures = []) {
        if (!file) return;
        // Çekirdek de denetler; ama dev dosyayı belleğe almadan önce burada kesmek daha ucuz.
        if (file.size > MAX_FILE_BYTES) return render('Dosya çok büyük (en çok 32 MB).');
        if (isDirty() && !confirm('Kaydedilmemiş değişiklikler var; dosya açılınca silinecek. Devam edilsin mi?')) {
            return;
        }
        let bytes;
        try {
            bytes = new Uint8Array(await file.arrayBuffer());
        } catch (error) {
            console.error(error);
            return render('Dosya okunamadı.');
        }
        if (bytes[0] === 0xef && bytes[1] === 0xbb && bytes[2] === 0xbf) bytes = bytes.subarray(3); // BOM
        const pointer = call('hr_buffer', bytes.length);
        if (pointer === 0) return render('Dosya çok büyük (en çok 32 MB).');
        core.HEAPU8.set(bytes, pointer); // hr_buffer'dan SONRA oku: bellek büyüdüyse görünüm yenilenmiştir
        if (call('hr_load_buffer', bytes.length) !== 1) {
            return render(core.ccall('hr_last_error', 'string', [], [])); // harita değişmedi
        }
        closeEditor(false);
        selected = 0;
        lastTap = null;

        // Resim dosyaları: özeti haritanın anışıyla eşleşen "eksik" kayda oturur; eşleşmeyen yabancı resim
        // anılmadığı için sonra atılır. Hepsi kötü olsa da harita açık kalır (yer tutucu çizilir).
        const problems = [];
        for (const picture of pictures) {
            const { problem } = await addImageFile(picture);
            if (problem) problems.push(problem);
        }
        const strangers = pictures.length ? call('hr_prune_images') : 0;
        state = readState();
        cleanFile = currentFile();
        fitView();
        setMode('select');

        const missing = state.images.filter((image) => image.missing).length;
        const parts = [`Açıldı: ${file.name} (${state.shapes.length} şekil, ${state.arrows.length} ok)`];
        if (missing) parts.push(`${missing} resim dosyası eksik (resim-….png/jpg/webp dosyalarını da seçerek açın)`);
        if (strangers) parts.push(`${strangers} resim bu haritaya ait değil, atlandı`);
        if (problems.length) parts.push(problems.join(' · '));
        render(parts.join(' · '));
    }

    // --- Resimler ---
    // Resim baytları çekirdekte durur; çizim için her resimden bir Blob adresi üretilir. Adres özetle
    // (sha) anılır: aynı resim bir kez üretilir, haritadan kalkınca (kaydederken atılınca) serbest bırakılır.
    const pictureUrls = new Map(); // sha -> blob adresi
    const brokenPictures = new Set(); // tarayıcının açamadığı resimlerin özetleri

    function syncPictures() {
        const alive = new Set(state.images.map((image) => image.sha));
        for (const [sha, url] of pictureUrls) {
            if (!alive.has(sha)) {
                URL.revokeObjectURL(url);
                pictureUrls.delete(sha);
                brokenPictures.delete(sha);
            }
        }
        for (const image of state.images) {
            if (image.missing || pictureUrls.has(image.sha)) continue; // eksik resmin baytı yok
            const size = call('hr_image_size', image.id);
            const pointer = core.ccall('hr_image_data', 'number', ['number'], [image.id]);
            // slice kopyalar: bellek büyüyüp HEAPU8 yenilense de adres eskimez
            const bytes = core.HEAPU8.slice(pointer, pointer + size);
            pictureUrls.set(image.sha, URL.createObjectURL(new Blob([bytes], { type: image.mime })));
        }
    }

    // render() için { resim numarası -> { sha, url } }
    const picturesById = () =>
        new Map(state.images.map((image) => [image.id, { sha: image.sha, url: pictureUrls.get(image.sha), missing: image.missing }]));

    function readImageFile(file) {
        return file.arrayBuffer().then((buffer) => new Uint8Array(buffer));
    }

    // Tek resim dosyasını çekirdeğe yükler: { id } ya da { problem } (kullanıcıya gösterilecek metin).
    async function addImageFile(file) {
        if (file.size > MAX_IMAGE_BYTES) return { problem: `${file.name}: resim çok büyük (en çok 8 MB)` };
        let bytes;
        try {
            bytes = await readImageFile(file);
        } catch (error) {
            console.error(error);
            return { problem: `${file.name}: okunamadı` };
        }
        const pointer = call('hr_buffer', bytes.length);
        if (pointer === 0) return { problem: `${file.name}: resim çok büyük` };
        core.HEAPU8.set(bytes, pointer); // hr_buffer'dan SONRA oku (bellek büyüyebilir)
        const id = call('hr_add_image', bytes.length);
        if (id === 0) return { problem: `${file.name}: ${core.ccall('hr_last_error', 'string', [], [])}` };
        return { id };
    }

    // Dosyaları çekirdeğe yükler; resim numaralarını (başarısızlar atlanır) ve hata metinlerini döner.
    async function loadImages(files) {
        const ids = [];
        const problems = [];
        call('hr_prune_images'); // silinmiş şekillerin (geri alma hakkı da bitmiş) resimleri yer açsın
        for (const file of files) {
            const { id, problem } = await addImageFile(file);
            if (problem) problems.push(problem);
            else ids.push(id);
        }
        return { ids, problems };
    }

    // Resimleri haritaya koyar. `target`: tek resim ve geçerli bir şekil varsa o şeklin içine girer;
    // yoksa her resim için yeni bir şekil açılır (`at` dünya noktası, yoksa ekranın ortası, basamak basamak).
    async function addImages(files, { target = 0, at = null } = {}) {
        closeEditor(true);
        const { ids, problems } = await loadImages(files);
        let added = 0;
        const box = canvas.getBoundingClientRect();
        const origin = at ?? toWorld({ x: box.width / 2, y: box.height / 2 });
        for (const id of ids) {
            let shape;
            if (ids.length === 1 && target && findShape(target)) {
                shape = call('hr_set_image', target, id, 1) === 1 ? target : 0;
            } else {
                const step = ((state.shapes.length + added) % 8) * 30; // üst üste tam binmesin (bkz. addShape)
                shape = call('hr_add_image_shape', Number(kindSelect.value), id, origin.x - IMAGE_WIDTH / 2 + step,
                    origin.y - IMAGE_WIDTH / 4 + step, IMAGE_WIDTH);
            }
            if (shape === 0) problems.push('resim şekle bağlanamadı (sınır dolmuş olabilir)');
            else {
                selected = shape;
                added += 1;
            }
        }
        setMode('select');
        const parts = [];
        if (added) parts.push(`${added} resim eklendi`);
        if (problems.length) parts.push(problems.join(' · '));
        render(parts.length ? parts.join(' · ') : undefined);
    }

    const isImageFile = (file) => /^image\/(png|jpeg|webp)$/.test(file.type) || IMAGE_TYPES.test(file.name);

    const findShape = (id) => state.shapes.find((s) => s.id === id);
    const findArrow = (id) => state.arrows.find((a) => a.id === id);

    function render(message) {
        state = readState();
        syncPictures();
        if (!findShape(selected) && !findArrow(selected)) selected = 0;
        if (!findShape(source)) source = 0;

        let preview = null;
        if (action?.type === 'connect' && action.moved) {
            const from = findShape(action.from);
            preview = [from.x + from.w / 2, from.y + from.h / 2, action.to.x, action.to.y];
        }
        drawScene(world, state, {
            selected,
            source,
            preview,
            hints,
            pictures: picturesById(),
            broken: brokenPictures,
            onImageError: (sha) => {
                if (brokenPictures.has(sha)) return;
                brokenPictures.add(sha); // bozuk piksel verisi: yer tutucuya dön
                render();
            },
        });
        updateButtons();

        const hint = mode === 'arrow' ? 'Ok: bir şekilden diğerine sürükle (ya da ikisine sırayla tıkla)' : '';
        statusLine.textContent =
            message ?? [`${state.shapes.length} şekil, ${state.arrows.length} ok`, hint].filter(Boolean).join(' · ');
        scheduleSuggestions();
    }

    // --- Düzen önerileri: çekirdek hesaplar (kural tabanlı), burada yalnız gösterilir ---
    const suggestionKey = (s) => `${s.kind}:${s.shapes.join(',')}`;

    function scheduleSuggestions() {
        clearTimeout(suggestTimer);
        suggestTimer = setTimeout(refreshSuggestions, SUGGEST_DELAY_MS);
    }

    function refreshSuggestions() {
        clearTimeout(suggestTimer);
        suggestions = JSON.parse(core.ccall('hr_suggestions_json', 'string', [], [])).suggestions;
        suggestCount.textContent = String(suggestions.length);
        suggestCount.classList.toggle('has-items', suggestions.length > 0);
        suggestButton.setAttribute('aria-label', `Öneriler, ${suggestions.length} öneri`);
        const stale = activeSuggestion && !suggestions.some((s) => suggestionKey(s) === activeSuggestion);
        if (stale) {
            activeSuggestion = ''; // öneri artık geçerli değil (düzeltildi): vurgu kalkar
            hints = new Set();
        }
        const items = suggestions.map((s) => {
            const item = document.createElement('li');
            const button = document.createElement('button');
            button.type = 'button';
            button.textContent = s.text; // metin olarak: HTML yorumlanmaz
            button.setAttribute('aria-current', String(suggestionKey(s) === activeSuggestion));
            button.addEventListener('click', () => showSuggestion(s));
            item.append(button);
            return item;
        });
        suggestList.replaceChildren(...items);
        suggestEmpty.hidden = suggestions.length > 0;
        if (stale) render(); // vurguyu kaldır (liste yukarıda zaten yenilendi)
    }

    // Öneriyi gösterir: anılan şekilleri vurgular, ilkini seçer ve görünür alanın ortasına getirir.
    function showSuggestion(suggestion) {
        closeEditor(true);
        activeSuggestion = suggestionKey(suggestion);
        hints = new Set(suggestion.shapes);
        const shapes = state.shapes.filter((s) => hints.has(s.id));
        if (shapes.length) {
            selected = shapes[0].id;
            const x0 = Math.min(...shapes.map((s) => s.x));
            const x1 = Math.max(...shapes.map((s) => s.x + s.w));
            const y0 = Math.min(...shapes.map((s) => s.y));
            const y1 = Math.max(...shapes.map((s) => s.y + s.h));
            const box = canvas.getBoundingClientRect();
            const free = Math.max(120, box.width - (suggestPanel.hidden ? 0 : suggestPanel.offsetWidth + 16)); // panelin açıkta bıraktığı alan
            view.scale = clampScale(Math.min(view.scale, (free - 80) / (x1 - x0), (box.height - 80) / (y1 - y0)));
            view.x = free / 2 - ((x0 + x1) / 2) * view.scale;
            view.y = box.height / 2 - ((y0 + y1) / 2) * view.scale;
            applyView();
        }
        render();
        refreshSuggestions();
    }

    function toggleSuggestions() {
        suggestPanel.hidden = !suggestPanel.hidden;
        suggestButton.setAttribute('aria-expanded', String(!suggestPanel.hidden));
        if (suggestPanel.hidden) {
            activeSuggestion = '';
            hints = new Set();
            render();
        } else {
            refreshSuggestions();
        }
    }

    function updateButtons() {
        const shape = findShape(selected);
        for (const control of [...fillButtons, ...strokeButtons, fillCustom, textButton]) control.disabled = !shape;
        deleteButton.disabled = !selected;
        undoButton.disabled = !state.canUndo;
        redoButton.disabled = !state.canRedo;
        // Seçim değişince tür kutusu seçili şeklin türünü gösterir.
        if (shape && shownSelection !== selected) kindSelect.value = String(shape.kind);
        shownSelection = selected;
    }

    // --- Seçili nesne üzerindeki komutlar ---

    function removeSelected() {
        if (selected) call('hr_remove', selected);
        render();
    }

    function history(command) {
        call(command);
        render();
    }

    function paint(command, value) {
        if (findShape(selected)) call(command, selected, rgb(value));
        render();
    }

    // Tür ya da yazı değişince şekil yazıya göre boyutlanır; ikisi tek geri al adımı olur.
    function changeShape(shape, kind, text) {
        const size = sizeForText(world, kind, text, { w: WIDTH, h: HEIGHT });
        call('hr_begin_gesture');
        const accepted = text === shape.text || call('hr_set_text', shape.id, text) === 1;
        call('hr_set_kind', shape.id, kind);
        // Resimli şeklin boyutu resmin oranıdır; yazı onu bozmasın (yazı resmin üstüne biner).
        if (accepted && !shape.image) call('hr_resize', shape.id, size.w, size.h);
        call('hr_end_gesture');
        render(accepted ? undefined : 'Yazı çok uzun, kaydedilmedi.');
    }

    // --- Yazı düzenleme: şeklin üstüne bir metin kutusu açılır ---

    function openEditor(id) {
        const shape = findShape(id);
        if (!shape) return;
        editing = id;
        const corner = toScreen({ x: shape.x, y: shape.y });
        editor.style.left = `${corner.x}px`;
        editor.style.top = `${corner.y}px`;
        editor.style.width = `${Math.max(160, shape.w * view.scale)}px`;
        editor.style.height = `${Math.max(80, shape.h * view.scale)}px`;
        editor.style.fontSize = `${16 * view.scale}px`;
        editor.style.lineHeight = `${LINE_HEIGHT * view.scale}px`;
        editor.value = shape.text;
        editor.hidden = false;
        editor.focus();
        editor.select();
    }

    function closeEditor(save) {
        if (!editing) return;
        const shape = findShape(editing);
        const text = editor.value;
        editing = 0; // önce: kutu gizlenince gelen "blur" ikinci kez kaydetmesin
        editor.hidden = true;
        if (save && shape && text !== shape.text) changeShape(shape, shape.kind, text);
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

    // --- Görünüm: harita koordinatı = (ekran - kaydırma) / yakınlaştırma ---
    // Çekirdek yalnız harita koordinatını bilir; görünüm arayüzün işidir ve kaydedilmez.
    const view = { x: 0, y: 0, scale: 1 };
    const clampScale = (s) => Math.min(MAX_SCALE, Math.max(MIN_SCALE, s));
    const toWorld = (p) => ({ x: (p.x - view.x) / view.scale, y: (p.y - view.y) / view.scale });
    const toScreen = (p) => ({ x: p.x * view.scale + view.x, y: p.y * view.scale + view.y });

    function applyView() {
        world.setAttribute('transform', `translate(${view.x} ${view.y}) scale(${view.scale})`);
        zoomLabel.textContent = `%${Math.round(view.scale * 100)}`;
    }

    // `at` noktası (ekran) yerinde kalacak şekilde yakınlaştırır: imlecin altındaki yer kaymaz.
    function zoomAt(at, factor) {
        if (!Number.isFinite(factor)) return;
        closeEditor(true); // metin kutusu eski konumda kalmasın
        const scale = clampScale(view.scale * factor);
        const k = scale / view.scale;
        view.x = at.x - (at.x - view.x) * k;
        view.y = at.y - (at.y - view.y) * k;
        view.scale = scale;
        applyView();
    }

    function zoomCenter(factor) {
        const box = canvas.getBoundingClientRect();
        zoomAt({ x: box.width / 2, y: box.height / 2 }, factor);
    }

    // Bütün şekilleri görünür yapar (boş haritada başlangıç görünümüne döner).
    function fitView() {
        closeEditor(true);
        const box = canvas.getBoundingClientRect();
        if (state.shapes.length === 0) {
            Object.assign(view, { x: 0, y: 0, scale: 1 });
            return applyView();
        }
        const xs = state.shapes.flatMap((s) => [s.x, s.x + s.w]);
        const ys = state.shapes.flatMap((s) => [s.y, s.y + s.h]);
        const [x0, x1, y0, y1] = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)];
        const margin = 40;
        view.scale = clampScale(
            Math.min((box.width - 2 * margin) / (x1 - x0), (box.height - 2 * margin) / (y1 - y0), 1.5),
        );
        view.x = box.width / 2 - ((x0 + x1) / 2) * view.scale;
        view.y = box.height / 2 - ((y0 + y1) / 2) * view.scale;
        applyView();
    }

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

    // İki parmakla kıstırma: parmakların ortası ve aralarındaki uzaklık görünümü sürer.
    const pointers = new Map(); // pointerId -> son ekran konumu (tuvalde basılı olanlar)
    let pinch = null;

    function pinchMetrics() {
        const [a, b] = [...pointers.values()];
        return { center: { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 }, distance: Math.hypot(a.x - b.x, a.y - b.y) };
    }

    function startPinch() {
        if (action) finish(false); // yarım kalan sürükleme geri alınır: ikinci parmak "kaydırıyorum" demek
        const { center, distance } = pinchMetrics();
        pinch = { center, distance: Math.max(distance, 1) };
        source = 0;
        render();
    }

    function movePinch() {
        const { center, distance } = pinchMetrics();
        zoomAt(center, distance / pinch.distance);
        view.x += center.x - pinch.center.x; // aynı anda kaydır
        view.y += center.y - pinch.center.y;
        applyView();
        pinch = { center, distance: Math.max(distance, 1) };
    }

    function onPointerDown(event) {
        if (event.button !== 0) return; // sağ tık yok sayılır
        // preventDefault odağı yerinde bırakır: açık kutuyu ve son basılan denetimi kendimiz bırakırız.
        event.preventDefault();
        closeEditor(true);
        document.activeElement?.blur();
        const screen = screenPoint(event);
        canvas.setPointerCapture(event.pointerId); // imleç tuvalden çıksa da olaylar gelsin
        pointers.set(event.pointerId, screen);
        if (pointers.size === 2) return startPinch();
        if (pointers.size > 2 || action) return;

        const p = toWorld(screen);
        const pan = () => ({ type: 'pan', pointerId: event.pointerId, start: screen, view: { ...view } });

        if (mode === 'arrow') {
            const id = call('hr_shape_at', p.x, p.y);
            if (id === 0) {
                source = 0;
                action = pan();
            } else if (source && source !== id) {
                return connect(source, id);
            } else {
                action = { type: 'connect', pointerId: event.pointerId, from: id, start: screen, to: p };
            }
            return render();
        }

        // Ok ince: yakınına basmak yeter. Tolerans ekran pikseli, çekirdek harita birimi ister.
        const tolerance = (event.pointerType === 'touch' ? 16 : 8) / view.scale;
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
        } else if (!selected) {
            action = pan(); // boşluğu sürüklemek tuvali kaydırır
        }
        render();
    }

    function onPointerMove(event) {
        if (pointers.has(event.pointerId)) pointers.set(event.pointerId, screenPoint(event));
        if (pinch) return movePinch();
        if (!action || event.pointerId !== action.pointerId) return;
        const screen = screenPoint(event);
        const p = toWorld(screen);
        if (!action.moved) {
            if (Math.hypot(screen.x - action.start.x, screen.y - action.start.y) < DRAG_THRESHOLD) return;
            action.moved = true;
            if (action.type === 'move') call('hr_begin_gesture'); // sürükleme tek geri al adımı
        }
        if (action.type === 'move') {
            call('hr_move_to', action.id, p.x - action.dx, p.y - action.dy);
        } else if (action.type === 'pan') {
            view.x = action.view.x + screen.x - action.start.x;
            view.y = action.view.y + screen.y - action.start.y;
            applyView();
        } else {
            action.to = p;
        }
        render();
    }

    function onPointerEnd(event, commit) {
        pointers.delete(event.pointerId);
        if (pointers.size < 2) pinch = null;
        if (event.pointerId === action?.pointerId) finish(commit);
    }

    // commit false ise (Esc, iptal) yapılan sürükleme geri alınır.
    function finish(commit) {
        if (!action) return;
        const done = action;
        action = null;
        if (done.type === 'move' && done.moved) call(commit ? 'hr_end_gesture' : 'hr_cancel_gesture');
        if (done.type === 'move' && !done.moved && commit) {
            // Aynı şekle kısa arayla ikinci dokunuş yazıyı açar (dblclick telefonda güvenilir değil).
            const now = performance.now();
            const again =
                lastTap?.id === done.id &&
                now - lastTap.time < DOUBLE_TAP_MS &&
                Math.hypot(done.start.x - lastTap.x, done.start.y - lastTap.y) < DOUBLE_TAP_DISTANCE;
            lastTap = again ? null : { id: done.id, time: now, ...done.start };
            if (again) {
                render();
                return openEditor(done.id);
            }
        }
        if (done.type === 'connect' && commit) {
            const target = call('hr_shape_at', done.to.x, done.to.y);
            if (done.moved && target && target !== done.from) return connect(done.from, target);
            if (!done.moved) source = source === done.from ? 0 : done.from; // tıkla, sonra hedefe tıkla
        }
        render();
    }

    canvas.addEventListener('pointerdown', onPointerDown);
    canvas.addEventListener('pointermove', onPointerMove);
    canvas.addEventListener('pointerup', (event) => onPointerEnd(event, true));
    canvas.addEventListener('pointercancel', (event) => onPointerEnd(event, false));
    // Bırakma olayı hiç gelmeden yakalama kaybolursa iş açık kalmasın.
    canvas.addEventListener('lostpointercapture', (event) => onPointerEnd(event, true));
    // Fare tekeri imlecin altındaki noktaya yakınlaştırır. passive:false, sayfanın kaymasını engellemek için.
    canvas.addEventListener(
        'wheel',
        (event) => {
            event.preventDefault();
            const rate = event.ctrlKey ? 0.01 : 0.0015; // dokunmatik yüzeyde kıstırma ctrl+teker gelir
            zoomAt(screenPoint(event), Math.exp(-event.deltaY * rate));
        },
        { passive: false },
    );
    function onKeyDown(event) {
        if (['INPUT', 'SELECT', 'TEXTAREA'].includes(event.target.tagName)) return; // yazarken kısayol yok
        const key = event.key.toLowerCase();
        if (key === 'escape') {
            source = 0;
            return action ? finish(false) : setMode('select');
        }
        if (action) return; // sürükleme sürerken başka komut yok
        if (event.ctrlKey || event.metaKey) {
            if (key === 'z') history(event.shiftKey ? 'hr_redo' : 'hr_undo');
            else if (key === 'y') history('hr_redo');
            else if (key === 's') saveFile();
            else if (key === 'o') fileInput.click();
            else return; // tarayıcının öteki kısayollarına dokunma
        } else if (key === 'delete' || key === 'backspace') {
            removeSelected();
        } else if (key === 'v') {
            setMode('select');
        } else if (key === 'o') {
            setMode('arrow');
        } else if (key === 'f') {
            fitView();
        } else if (key === '+' || key === '=') {
            zoomCenter(ZOOM_STEP);
        } else if (key === '-') {
            zoomCenter(1 / ZOOM_STEP);
        } else if ((key === 'enter' || key === 'f2') && event.target.tagName !== 'BUTTON') {
            openEditor(selected);
        } else {
            return;
        }
        event.preventDefault();
    }

    window.addEventListener('keydown', onKeyDown);
    editor.addEventListener('keydown', (event) => {
        if (event.key === 'Escape') closeEditor(false);
        else if (event.key === 'Enter' && !event.shiftKey && !event.isComposing) closeEditor(true);
        else return;
        event.preventDefault();
        event.stopPropagation();
    });
    editor.addEventListener('blur', () => closeEditor(true));
    // Sayfa kapanırken yalnız kaydedilmemiş değişiklik varsa uyar.
    window.addEventListener('beforeunload', (event) => {
        if (!isDirty()) return;
        event.preventDefault();
        event.returnValue = '';
    });

    saveButton.addEventListener('click', saveFile);
    exportSvgButton.addEventListener('click', exportSvg);
    exportPngButton.addEventListener('click', exportPng);
    openButton.addEventListener('click', () => fileInput.click());
    fileInput.addEventListener('change', () => {
        const files = [...fileInput.files];
        fileInput.value = ''; // aynı dosya yeniden seçilince de "change" gelsin
        openFiles(files);
    });
    addImageButton.addEventListener('click', () => imageInput.click());
    imageInput.addEventListener('change', () => {
        const files = [...imageInput.files];
        imageInput.value = '';
        // Tek resim ve bir şekil seçiliyse o şeklin içine girer; yoksa her resim yeni şekil olur.
        addImages(files, { target: findShape(selected) ? selected : 0 });
    });

    // Dosyayı pencereye sürükleyip bırakmak da çalışır (yoksa tarayıcı dosyayı kendi açardı):
    // resimler haritaya girer (bir şeklin üstüne bırakılırsa o şekle), JSON haritayı açar.
    window.addEventListener('dragover', (event) => event.preventDefault());
    window.addEventListener('drop', (event) => {
        event.preventDefault();
        const files = [...(event.dataTransfer?.files ?? [])];
        const images = files.filter(isImageFile);
        if (images.length > 0 && images.length === files.length) {
            const at = toWorld(screenPoint(event));
            const hit = call('hr_shape_at', at.x, at.y);
            addImages(images, { target: hit, at });
        } else {
            openFiles(files);
        }
    });

    textButton.addEventListener('click', () => openEditor(selected));
    deleteButton.addEventListener('click', removeSelected);
    undoButton.addEventListener('click', () => history('hr_undo'));
    redoButton.addEventListener('click', () => history('hr_redo'));
    zoomInButton.addEventListener('click', () => zoomCenter(ZOOM_STEP));
    zoomOutButton.addEventListener('click', () => zoomCenter(1 / ZOOM_STEP));
    fitButton.addEventListener('click', fitView);
    suggestButton.addEventListener('click', toggleSuggestions);
    for (const button of fillButtons) {
        button.addEventListener('click', () => paint('hr_set_fill', button.dataset.fill));
    }
    for (const button of strokeButtons) {
        button.addEventListener('click', () => paint('hr_set_stroke', button.dataset.stroke));
    }
    // "input" değil "change": renk seçicide gezinirken her ara renk ayrı geri al adımı olmasın.
    fillCustom.addEventListener('change', () => paint('hr_set_fill', fillCustom.value));
    kindSelect.addEventListener('change', () => {
        const shape = findShape(selected);
        if (shape) changeShape(shape, Number(kindSelect.value), shape.text);
    });

    addButton.addEventListener('click', addShape);
    selectButton.addEventListener('click', () => setMode('select'));
    arrowButton.addEventListener('click', () => setMode('arrow'));
    for (const button of [addButton, selectButton, arrowButton, zoomInButton, zoomOutButton, fitButton, openButton, saveButton, addImageButton, exportSvgButton, exportPngButton, suggestButton]) {
        button.disabled = false;
    }
    applyView();
    setMode('select');
    refreshSuggestions();
}

if (typeof createHarita === 'function') {
    createHarita().then(start).catch((error) => {
        console.error(error);
        statusLine.textContent = 'Çekirdek yüklenemedi (sayfayı bir sunucudan açtın mı?).';
    });
} else {
    statusLine.textContent = 'web/wasm yok: önce build_wasm.ps1 çalıştır.';
}
