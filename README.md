# Dipl_Harita

Özgür bir zihin haritası uygulaması: şekil koy, içine yazı yaz, şekilleri okla bağla. Web, PC ve telefonda aynı kodla çalışır.

**Durum:** planlama aşaması. Ayrıntı: [PLAN.md](PLAN.md).

## Nasıl yapılıyor
- **Çekirdek (C++17):** şekiller, oklar, geri al/yinele, dosya biçimi, ileride öneri motoru.
- **Arayüz (HTML/CSS/JS):** çizim (SVG), fare ve dokunmatik, dosya açma/kaydetme.
- Çekirdek **WebAssembly**'ye derlenir; tarayıcı, masaüstünde yüklü uygulama ve telefon aynı çekirdeği kullanır.
