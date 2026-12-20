# Dipl_Harita

Özgür bir zihin haritası uygulaması: şekil koy, içine yazı yaz, şekilleri okla bağla. Web, PC ve telefonda aynı kodla çalışır.

**Durum:** adım 1/6 tamam (çekirdek model). Sırada: oklar, geometri, geri al/yinele. Plan: [PLAN.md](PLAN.md), kararlar: [DECISIONS.md](DECISIONS.md).

## Nasıl yapılıyor
- **Çekirdek (C++17):** şekiller, oklar, geri al/yinele, dosya biçimi, ileride öneri motoru.
- **Arayüz (HTML/CSS/JS):** çizim (SVG), fare ve dokunmatik, dosya açma/kaydetme.
- Çekirdek **WebAssembly**'ye derlenir; tarayıcı, masaüstünde yüklü uygulama ve telefon aynı çekirdeği kullanır.

## Çekirdek bugün neler yapıyor

```cpp
harita::Document doc;
auto a = doc.add_shape(harita::ShapeKind::Rectangle, 0, 0, 160, 80);  // kimliği döner
doc.set_text(*a, "Ana fikir");
doc.move_to(*a, 100, 50);
doc.remove_shape(*a);
```

Geçersiz değer (NaN, sınır dışı, çok uzun metin) reddedilir ve belge olduğu gibi kalır.

## Derleme ve test (Windows, Visual Studio 2026)

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```
