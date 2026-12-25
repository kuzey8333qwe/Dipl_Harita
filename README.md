# Dipl_Harita

Özgür bir zihin haritası uygulaması: şekil koy, içine yazı yaz, şekilleri okla bağla. Web, PC ve telefonda aynı kodla çalışır.

![Şekiller, oklar ve seçili şeklin üstündeki çubuk](docs/ekran.jpg)

**Durum:** planın ilk 7 adımı ve öneri motoru hazır: yazılı şekil, boş şekil ve aralarında ok; renk, tür, silme, geri al/yinele, kaydırma ve yakınlaştırma; **kaydet/aç** (sürümlü JSON, bozuk ve kötü niyetli dosyaya dayanıklı); **resim ekleme** (PNG/JPEG/WebP, ayrı dosyalar); **SVG/PNG dışa aktarma**. **PWA** (çevrimdışı, kurulur). **Düzen önerileri** (kural tabanlı, çevrimdışı). Canlı demo henüz açık değil. Plan: [PLAN.md](PLAN.md), kararlar: [DECISIONS.md](DECISIONS.md).

**Kullanım:** *Şekil ekle*; şekle çift tıkla (ya da Enter) yazı; *Ok* aracıyla (O) bir şekilden diğerine sürükle ya da iki şekle sırayla tıkla; boşluğu sürükle = kaydır, teker = yakınlaştır, F = hepsini göster; Delete = sil, Ctrl+Z / Ctrl+Y = geri al / yinele; Esc = vazgeç. *Resim ekle* düğmesi (ya da resmi pencereye sürükle) şekle resim koyar. Seçili şeklin üstünde çıkan küçük çubuk dolguyu, çizgi rengini, türü ve yazıyı değiştirir ya da şekli siler.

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

Sol üstteki menüde **Kaydet** (Ctrl+S) `harita.json` indirir, **Aç** (Ctrl+O) bir dosya seçtirir; dosyayı pencereye sürükleyip bırakmak da açar. Biçim okunabilir bir JSON'dur (`format`, `version`, `nextId`, `images`, `shapes`, `arrows`), her kayıtta aynı belge aynı baytları verir. Bozuk, çok büyük, daha yeni sürümden ya da kasıtlı bozulmuş bir dosya Türkçe bir hata metniyle reddedilir ve harita olduğu gibi kalır. Kaydedilmemiş değişiklik varken sayfayı kapatmak ya da üstüne dosya açmak önce sorar.

## Resimler

**Resim ekle** düğmesi PNG, JPEG ya da WebP seçtirir (en çok 8 MB, 25 megapiksel); seçili şekil varsa tek resim onun içine girer, yoksa her resim yeni bir şekil olur. Resmi pencereye sürüklemek de olur (bir şeklin üstüne bırakılırsa o şekle). SVG kabul edilmez (içinde betik taşıyabilir); tür dosya adından değil **baytlardan** anlaşılır.

Resimler haritanın içine gömülmez: **Kaydet** `harita.json` ile birlikte her resim için `resim-<sha256>.png/jpg/webp` indirir ve harita resmi içeriğinin SHA-256 özetiyle anar. **Aç**ta `.json` ile resim dosyalarını birlikte seç (dosya adı önemsiz, içerik özetle eşleşir). Resim dosyası elde yoksa harita yine açılır ve şekilde "Resim dosyası yok" yazar; dosyayı sonradan haritayla birlikte açınca yerine oturur. Sürüm 1 (resimsiz) dosyalar okunmaya devam eder.

## Düzen önerileri

Sağ üstteki **Öneriler** düğmesi (ampul, sayaçlı) bir panel açar. Kurallar sabit ve açıklanabilir: üst üste binen şekiller, bir şekilden 7'den çok ok çıkması, 80 karakterden / 4 satırdan uzun yazı, bütün şekillerin aynı renkte olması, resimsiz yaprak şekiller. Öneriye tıklayınca ilgili şekiller turuncu çerçeveyle vurgulanır ve görünüme getirilir; sorun giderilince öneri kendiliğinden kalkar. Öneri belgeyi değiştirmez, yapay zekâ ya da internet kullanmaz.

## Dışa aktarma

Menüdeki **PNG olarak indir** ve **SVG olarak indir** haritayı bir görüntü olarak indirir (paylaşmak için; haritayı yeniden açmak için **Kaydet** kullanılır). SVG tek dosyadır (resimler gömülür), her boyda keskindir; PNG 2 kat çözünürlüktedir. Haritadaki yazı kod olarak çalışamaz: her değer kaçışlanır, `<image>` yalnız PNG/JPEG/WebP data adresi alır.

## Telefona/masaüstüne kurulum (PWA) ve canlı demo

Sayfa bir **PWA**dır: tarayıcıdan "Uygulamayı yükle / Ana ekrana ekle" ile kurulur, internet yokken de açılır (uygulamanın kendi dosyaları önbelleğe alınır; harita hiçbir yere gönderilmez). Yayın GitHub Pages ile yapılır: `.github/workflows/pages.yml` her push'ta C++ testlerini (gcc), WebAssembly derlemesini ve Node testlerini koşar, `main` dalına push'ta `web/` klasörünü yayınlar. Bir kez elle: depo **Ayarlar > Pages > Kaynak: GitHub Actions** (özel depoda Pages ücretli planda). Çıktı `https://<kullanıcı>.github.io/Dipl_Harita/` adresinde olur.

## Tarayıcıda çalıştırma

[emsdk](https://emscripten.org) gerekir (betik `C:\Projeler\emsdk` ya da `$env:EMSDK` yolunu kullanır).

```
powershell -ExecutionPolicy Bypass -File build_wasm.ps1
python -m http.server 8000 --bind 127.0.0.1 --directory web
```

Sonra `http://127.0.0.1:8000`. Sayfa dosyadan (`file://`) açılınca çalışmaz. WASM testi: `node tests/wasm_test.js`, dışa aktarma testi: `node tests/export_test.js`, çevrimdışı mantığı: `node tests/pwa_test.js`. Linux/macOS/CI'da derleme: `bash build_wasm.sh` (Windows: `build_wasm.ps1`).

## Derleme ve test (Windows, Visual Studio 2026)

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

250 test (+ `node tests/wasm_test.js`, `export_test.js`, `pwa_test.js`); rastgele işlem dizileri, rastgele bozulmuş dosyalar, bilerek bozulmuş kodu yakalama denemeleri ve her kararın gerekçesi [DECISIONS.md](DECISIONS.md)'de.
