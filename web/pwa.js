// Çevrimdışı çalışma için service worker kaydı. Başarısızlık (eski tarayıcı, file:// vb.) uygulamayı bozmaz.
'use strict';
if ('serviceWorker' in navigator) {
    window.addEventListener('load', () => {
        navigator.serviceWorker.register('sw.js').catch((error) => console.warn('Çevrimdışı mod açılamadı:', error));
    });
}