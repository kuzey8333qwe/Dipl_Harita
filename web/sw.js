// Çevrimdışı çalışma: uygulama kabuğu ilk açılışta önbelleğe alınır; sonra ağ yokken oradan açılır.
// Strateji "önce ağ, olmazsa önbellek": çevrimiçiyken hep en yeni dosya gelir (güncelleme gecikmez),
// çevrimdışıyken son görülen sürüm açılır. Veri (harita) hiçbir yere gönderilmez; bu dosya yalnız
// uygulamanın kendi dosyalarını saklar. Dosya listesi değişince CACHE adını artır (eski önbellek silinir).
'use strict';

const CACHE = 'dipl-harita-v1';
const CORE = ['./', 'index.html', 'style.css', 'app.js', 'render.js', 'export.js', 'pwa.js', 'wasm/harita_core.js', 'wasm/harita_core.wasm'];
const EXTRA = ['manifest.webmanifest', 'icons/icon-192.png', 'icons/icon-512.png', 'icons/icon-maskable-512.png'];

self.addEventListener('install', (event) => {
    event.waitUntil(
        (async () => {
            const cache = await caches.open(CACHE);
            await cache.addAll(CORE); // çekirdek dosyalardan biri eksikse kurulum başarısız olur (yarım uygulama kurulmasın)
            await Promise.allSettled(EXTRA.map((url) => cache.add(url))); // simge eksikse uygulama yine çalışır
            await self.skipWaiting();
        })(),
    );
});

self.addEventListener('activate', (event) => {
    event.waitUntil(
        (async () => {
            for (const name of await caches.keys()) if (name !== CACHE) await caches.delete(name);
            await self.clients.claim();
        })(),
    );
});

self.addEventListener('fetch', (event) => {
    const request = event.request;
    const url = new URL(request.url);
    if (request.method !== 'GET' || url.origin !== self.location.origin) return; // yalnız kendi dosyalarımız

    event.respondWith(
        (async () => {
            const cache = await caches.open(CACHE);
            try {
                const response = await fetch(request);
                if (response.ok) cache.put(request, response.clone());
                return response;
            } catch (error) {
                const cached = (await cache.match(request, { ignoreSearch: true })) ?? (request.mode === 'navigate' ? await cache.match('index.html') : undefined);
                if (cached) return cached;
                throw error;
            }
        })(),
    );
});