# Dipl_Harita

Özgür bir zihin haritası uygulaması: şekil koy, içine yazı yaz, şekilleri okla bağla. Web, PC ve telefonda aynı kodla çalışır.

**Durum:** adım 2/6 tamam (oklar, geometri, isabet testi, geri al/yinele). Sırada: WebAssembly ve ilk arayüz. Plan: [PLAN.md](PLAN.md), kararlar: [DECISIONS.md](DECISIONS.md).

## Nasıl yapılıyor
- **Çekirdek (C++17):** şekiller, oklar, geri al/yinele, dosya biçimi, ileride öneri motoru.
- **Arayüz (HTML/CSS/JS):** çizim (SVG), fare ve dokunmatik, dosya açma/kaydetme.
- Çekirdek **WebAssembly**'ye derlenir; tarayıcı, masaüstünde yüklü uygulama ve telefon aynı çekirdeği kullanır.

## Çekirdek bugün neler yapıyor

```cpp
harita::Editor ed;                                   // belge + geri al/yinele
auto a = ed.add_shape(harita::ShapeKind::Rectangle, 0, 0, 160, 80);
auto b = ed.add_shape(harita::ShapeKind::Ellipse, 300, 0, 120, 80);
ed.set_text(*a, "Ana fikir");
auto arrow = ed.add_arrow(*a, *b);                   // oklar şekil kimliğine bağlı

auto seg = ed.doc().arrow_segment(*arrow);           // a'nın kenarından b'nin kenarına doğru
auto hit = ed.doc().hit_test({50, 40}, /*ok toleransı*/ 6);  // tıklanan nesne: şekil, ok ya da hiçbiri

ed.begin_gesture();                                  // sürükleme = tek geri al adımı
ed.move_to(*a, 20, 30);
ed.end_gesture();
ed.undo();
```

Geçersiz değer (NaN, sınır dışı, çok uzun metin) reddedilir ve belge olduğu gibi kalır. Şekil silinince ona bağlı oklar da silinir.

## Derleme ve test (Windows, Visual Studio 2026)

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

105 test; rastgele işlem dizileri, bilerek bozulmuş kodu yakalama denemeleri ve her kararın gerekçesi [DECISIONS.md](DECISIONS.md)'de.
