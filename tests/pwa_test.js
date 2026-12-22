// PWA testi (Node): manifest, simgeler ve service worker mantığı. Gerçek service worker'ı Node'da çalıştıramayız,
// bu yüzden sw.js sahte `self`, `caches` ve `fetch` ile bir bağlamda yüklenip davranışı sınanır.
// Çalıştır: node tests/pwa_test.js
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const web = path.join(__dirname, '..', 'web');
const manifest = JSON.parse(fs.readFileSync(path.join(web, 'manifest.webmanifest'), 'utf8'));

// --- Manifest ---
assert.equal(manifest.display, 'standalone');
assert.equal(manifest.start_url, './'); // alt dizinde (GitHub Pages) da çalışsın: göreli
assert.equal(manifest.scope, './');
assert.ok(manifest.name && manifest.short_name && manifest.theme_color && manifest.background_color);
const purposes = new Set();
for (const icon of manifest.icons) {
    const png = fs.readFileSync(path.join(web, icon.src));
    assert.equal(png.subarray(1, 4).toString('ascii'), 'PNG', `${icon.src} PNG değil`);
    const [w, h] = [png.readUInt32BE(16), png.readUInt32BE(20)];
    assert.equal(`${w}x${h}`, icon.sizes, `${icon.src} boyutu bildirilenle aynı değil`);
    purposes.add(icon.purpose);
}
assert.ok(purposes.has('any') && purposes.has('maskable'));
assert.ok(manifest.icons.some((i) => i.sizes === '192x192') && manifest.icons.some((i) => i.sizes === '512x512'));

// --- index.html bağlantıları ---
const html = fs.readFileSync(path.join(web, 'index.html'), 'utf8');
assert.match(html, /<link rel="manifest" href="manifest.webmanifest">/);
assert.match(html, /<script src="pwa.js"><\/script>/);
for (const src of [...html.matchAll(/<script src="([^"]+)"/g)].map((m) => m[1])) {
    if (!src.startsWith('wasm/')) assert.ok(fs.existsSync(path.join(web, src)), `index.html ${src} dosyasını anıyor ama yok`);
}

// --- Service worker ---
const source = fs.readFileSync(path.join(web, 'sw.js'), 'utf8');

function makeWorker({ files, online = true }) {
    const handlers = {};
    const stores = new Map(); // önbellek adı -> Map(url -> yanıt)
    const state = { online, fetches: [], skipped: false, claimed: false };
    const keyOf = (request, options = {}) => {
        const url = new URL(typeof request === 'string' ? request : request.url, 'https://app.test/');
        if (options.ignoreSearch) url.search = '';
        return url.href;
    };
    const makeCache = (name) => {
        const entries = stores.get(name) ?? new Map();
        stores.set(name, entries);
        return {
            async addAll(urls) { for (const u of urls) await this.add(u); },
            async add(u) {
                const response = await fakeFetch(u);
                if (!response.ok) throw new Error(`${u} ${response.status}`);
                entries.set(keyOf(u), response);
            },
            async put(request, response) { entries.set(keyOf(request), response); },
            async match(request, options) {
                const wanted = keyOf(request, options);
                for (const [key, value] of entries) if (keyOf(key, options) === wanted) return value;
                return undefined;
            },
        };
    };
    const fakeFetch = async (request) => {
        const url = keyOf(request);
        state.fetches.push(url);
        if (!state.online) throw new TypeError('ağ yok');
        const path = new URL(url).pathname.replace(/^\//, '') || './';
        const found = files[path] ?? files[path + '?'];
        return found === undefined ? { ok: false, status: 404, clone() { return this; } } : { ok: true, status: 200, body: found, clone() { return this; } };
    };
    const self = {
        location: { origin: 'https://app.test' },
        addEventListener: (type, handler) => { handlers[type] = handler; },
        skipWaiting: async () => { state.skipped = true; },
        clients: { claim: async () => { state.claimed = true; } },
    };
    const caches = {
        open: async (name) => makeCache(name),
        keys: async () => [...stores.keys()],
        delete: async (name) => stores.delete(name),
    };
    vm.runInNewContext(source, { self, caches, fetch: fakeFetch, URL, Promise, console }, { filename: 'sw.js' });

    const dispatch = async (type, extra = {}) => {
        let pending;
        await handlers[type]({ waitUntil: (p) => { pending = p; }, respondWith: (p) => { pending = p; }, ...extra });
        return pending;
    };
    return { dispatch, state, stores, handlers };
}

const everything = Object.fromEntries(
    ['index.html', 'style.css', 'app.js', 'render.js', 'export.js', 'pwa.js', 'wasm/harita_core.js', 'wasm/harita_core.wasm', 'manifest.webmanifest',
        'icons/icon-192.png', 'icons/icon-512.png', 'icons/icon-maskable-512.png'].map((f) => [f, `içerik:${f}`]),
);
everything['./'] = 'içerik:index';
// "./" adresi kökü (boş yol) çağırır
const rooted = { ...everything, '': everything['./'] };

const req = (url, init = {}) => ({ url: new URL(url, 'https://app.test/').href, method: 'GET', mode: 'cors', ...init });

(async () => {
    // Kurulum: tüm dosyalar önbelleğe girer, skipWaiting çağrılır
    {
        const w = makeWorker({ files: rooted });
        await w.dispatch('install');
        assert.ok(w.state.skipped);
        const [name] = w.stores.keys();
        assert.equal(name, 'dipl-harita-v1');
        assert.equal(w.stores.get(name).size, 13, 'çekirdek 9 + ek 4 dosya önbelleğe girmeli');
    }
    // Çekirdek dosya (wasm) eksikse kurulum BAŞARISIZ olur (yarım uygulama kurulmasın)
    {
        const files = { ...rooted };
        delete files['wasm/harita_core.wasm'];
        const w = makeWorker({ files });
        await assert.rejects(() => w.dispatch('install'));
    }
    // Simge eksikse kurulum yine başarılı
    {
        const files = { ...rooted };
        delete files['icons/icon-512.png'];
        const w = makeWorker({ files });
        await w.dispatch('install');
        assert.equal(w.stores.get('dipl-harita-v1').size, 12);
    }
    // Etkinleşme: eski sürüm önbellekleri silinir, istemciler devralınır
    {
        const w = makeWorker({ files: rooted });
        await w.dispatch('install');
        w.stores.set('dipl-harita-v0', new Map([['x', 1]]));
        await w.dispatch('activate');
        assert.deepEqual([...w.stores.keys()], ['dipl-harita-v1']);
        assert.ok(w.state.claimed);
    }
    // Çevrimiçi: ağdan gelir ve önbellek tazelenir
    {
        const w = makeWorker({ files: rooted });
        await w.dispatch('install');
        rooted['app.js'] = 'yeni sürüm';
        const response = await w.dispatch('fetch', { request: req('app.js') });
        assert.equal(response.body, 'yeni sürüm');
        const cached = w.stores.get('dipl-harita-v1').get('https://app.test/app.js');
        assert.equal(cached.body, 'yeni sürüm', 'önbellek en yeni dosyayla güncellenmeli');
        rooted['app.js'] = everything['app.js'];
    }
    // Çevrimdışı: önbellekten gelir; ?v=4 gibi sorgu dizgisi eşleşmeyi bozmaz; gezinme index.html'e düşer
    {
        const w = makeWorker({ files: rooted });
        await w.dispatch('install');
        w.state.online = false;
        assert.equal((await w.dispatch('fetch', { request: req('app.js?v=4') })).body, 'içerik:app.js');
        assert.equal((await w.dispatch('fetch', { request: req('wasm/harita_core.wasm') })).body, 'içerik:wasm/harita_core.wasm');
        const page = await w.dispatch('fetch', { request: req('/baska-sayfa', { mode: 'navigate' }) });
        assert.equal(page.body, 'içerik:index.html');
        // önbellekte olmayan, gezinme olmayan istek: hata (uydurma yanıt yok)
        await assert.rejects(() => w.dispatch('fetch', { request: req('yok.png') }));
    }
    // Karışmaz: başka kökenli istek ve POST service worker'dan geçmez
    {
        const w = makeWorker({ files: rooted });
        let handled = false;
        const event = (request) => ({ request, respondWith: () => { handled = true; } });
        w.handlers.fetch(event(req('https://baska.example/x.js')));
        w.handlers.fetch(event(req('app.js', { method: 'POST' })));
        assert.equal(handled, false);
    }
    // 404 önbelleğe girmez
    {
        const w = makeWorker({ files: rooted });
        await w.dispatch('install');
        const before = w.stores.get('dipl-harita-v1').size;
        const response = await w.dispatch('fetch', { request: req('olmayan.js') });
        assert.equal(response.status, 404);
        assert.equal(w.stores.get('dipl-harita-v1').size, before);
    }
    console.log('PWA testi geçti');
})().catch((error) => {
    console.error(error);
    process.exit(1);
});
