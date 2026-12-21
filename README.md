# Dipl_Harita

Özgür bir zihin haritası uygulaması: şekil koy, içine yazı yaz, şekilleri okla bağla. Web, PC ve telefonda aynı kodla çalışır.

**Durum:** adım 5/7 tamam: yazılı şekil, boş şekil ve aralarında ok; renk, tür, silme, geri al/yinele, kaydırma ve yakınlaştırma; **kaydet/aç** (sürümlü JSON, bozuk ve kötü niyetli dosyaya dayanıklı). Sırada: resim ekleme (adım 6), sonra cila. Plan: [PLAN.md](PLAN.md), kararlar: [DECISIONS.md](DECISIONS.md).

**Kullanım:** *Şekil ekle*; şekle çift tıkla (ya da Enter) yazı; *Ok* aracıyla (O) bir şekilden diğerine sürükle ya da iki şekle sırayla tıkla; boşluğu sürükle = kaydır, teker = yakınlaştır, F = hepsini göster; Delete = sil, Ctrl+Z / Ctrl+Y = geri al / yinele; Esc = vazgeç.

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

## Kaydet ve aç

Araç çubuğunda **Kaydet** (Ctrl+S) `harita.json` indirir, **Aç** (Ctrl+O) bir dosya seçtirir; dosyayı pencereye sürükleyip bırakmak da açar. Biçim okunabilir bir JSON'dur (`format`, `version`, `nextId`, `shapes`, `arrows`), her kayıtta aynı belge aynı baytları verir. Bozuk, çok büyük, daha yeni sürümden ya da kasıtlı bozulmuş bir dosya Türkçe bir hata metniyle reddedilir ve harita olduğu gibi kalır. Kaydedilmemiş değişiklik varken sayfayı kapatmak ya da üstüne dosya açmak önce sorar.

## Tarayıcıda çalıştırma

[emsdk](https://emscripten.org) gerekir (betik `C:\Projeler\emsdk` ya da `$env:EMSDK` yolunu kullanır).

```
powershell -ExecutionPolicy Bypass -File build_wasm.ps1
python -m http.server 8000 --bind 127.0.0.1 --directory web
```

Sonra `http://127.0.0.1:8000`. Sayfa dosyadan (`file://`) açılınca çalışmaz. WASM testi: `node tests/wasm_test.js`.

## Derleme ve test (Windows, Visual Studio 2026)

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

162 test (+ `node tests/wasm_test.js`); rastgele işlem dizileri, rastgele bozulmuş dosyalar, bilerek bozulmuş kodu yakalama denemeleri ve her kararın gerekçesi [DECISIONS.md](DECISIONS.md)'de.
