# Dipl_Harita: plan

Tarih: 20 Ara 2026. Bu belge canlıdır: karar değişince burada güncellenir, gerekçesi `DECISIONS.md`'ye yazılır.

## 1. Amaç

**Özgürce zihin haritası yapabilmek.** Kural dayatan bir ağaç değil, boş bir tuval: şekil koy, içine yazı yaz, şekilleri okla bağla, istediğin yere taşı.

Uzun vadeli hedefler (sonraki dallar):
- Uygulama **öneri yapsın**: renklendirme, şekillendirme, görsel ekleme (kural tabanlı, çevrimdışı).
- İçinde **öğretici (tutorial)** olsun.
- Web, PC ve telefonda çalışsın; telefonda en azından rahat okunsun.

## 2. İlk hedef (MVP): "tabanı kur"

> İçine yazı yazılmış bir şekil + içi boş başka bir şekil + birinden diğerine çıkan bir ok.

Bunun dışındaki her şey MVP'den sonra. MVP'nin tanımı bu üç şeyin (yazılı şekil, boş şekil, ok) ekranda yapılabilmesi, taşınabilmesi ve dosyaya kaydedilebilmesi.

## 3. Mimari

```
   ┌──────────────── Arayüz (HTML/CSS/JS) ────────────────┐
   │ SVG çizim · fare/dokunmatik hareketleri · dosya aç/kaydet │
   └───────────────▲──────────────────────┬────────────────┘
        durum (JSON)│                      │komut (add, move, connect, undo...)
   ┌───────────────┴──────────────────────▼────────────────┐
   │              Çekirdek (C++17 → WebAssembly)             │
   │  Belge: şekiller + oklar · geri al/yinele · isabet testi │
   │  geometri · JSON kaydet/yükle · (sonra) öneri motoru     │
   └──────────────────────────────────────────────────────────┘
```

**Kural: gerçeğin tek kaynağı çekirdek.** Arayüz ne çizeceğini çekirdekten JSON olarak alır; kullanıcı bir şey yapınca çekirdeğe komut gönderir. Böylece mantık ekrandan bağımsız test edilir (Dipl_Ajanda'daki gibi).

- **Çekirdekte yok:** dosya okuma/yazma, istisna (exception), platforma özel kod. Dosya işini JS yapar, çekirdek yalnız metin alır/verir.
- **Arayüzde yok:** belge mantığı. Sürükleme hareketi (fare basıldı/hareket etti/bırakıldı) JS'te, sonuç komutu çekirdekte.
- **Çekirdek ↔ JS sınırı:** düz C arayüzü (`extern "C"`), değerler sayı ve JSON metni. Emscripten'in daha karmaşık bağlayıcıları (Embind) kullanılmaz. Bu, C'den bildiklerinle örtüşür ve hatayı arayanı kolaylaştırır.
- **Kütüphane yok:** çizim ve etkileşim kendi SVG + JS kodumuzla. Hazır kütüphaneler (React Flow, JointJS, mind-elixir, Konva) karşılaştırma için incelenir, kullanılmaz.

### Veri modeli (ilk taslak)

```
Belge   { sürüm, şekiller[], oklar[] }
Şekil   { id, tür (dikdörtgen | yuvarlak köşeli | elips), x, y, genişlik, yükseklik,
          metin, dolgu (boş olabilir), çizgi rengi }
Ok      { id, kaynak_şekil_id, hedef_şekil_id, uç (ok ucu var/yok) }
```

- Oklar şekil **kimliğine** bağlıdır, koordinata değil: şekil taşınınca ok kendiliğinden gelir.
- Okun iki ucu, iki şeklin merkezlerini birleştiren doğrunun şekil kenarıyla kesiştiği noktadır (çekirdekte hesaplanır).
- Şekil silinince ona bağlı oklar da silinir.

## 4. Adımlar (günde bir adım, her adımda 3-4 commit)

| # | İş | Biter bitmez elde olan |
| --- | --- | --- |
| 1 | **Çekirdek model:** `Belge`, `Şekil`, kimlik üretimi, ekle/sil/taşı/metin değiştir + CMake + testler (`mini_test` Dipl_Ajanda'dan alınır) | Test geçen belge modeli |
| 2 | **Oklar ve geometri:** `Ok`, kenar kesişim hesabı, isabet testi (`hit_test`), şekil silince oklar, **geri al/yinele** (komut yığını) | Test geçen ok mantığı |
| 3 | **WebAssembly + ilk arayüz:** `extern "C"` arayüz, `emcc` derlemesi, sayfada şekil çizimi (SVG), "şekil ekle" düğmesi, sürükleyerek taşıma | **Ekranda görünen ilk şekiller** |
| 4 | **Ok aracı + tuval:** iki şekil arasında ok çizme, çift tıkla metin düzenle, **renk ve şekil türü**, silme, geri al/yinele, kaydırma ve yakınlaştırma, fare + dokunmatik (pointer events) | **MVP tamam** (yazılı şekil + boş şekil + ok) |
| 5 | **Kaydet/yükle:** sürümlü JSON biçimi, dosya aç/kaydet, bozuk ve kötü niyetli dosyaya dayanıklılık + testler | Haritayı kapatıp açabilme |
| 6 | **Resim ekleme:** yalnız PNG/JPEG/WebP (SVG yok: içinde kod taşıyabilir), boyut sınırı; resimler belgeden ayrı tutulur, şekil yalnız resmin numarasını taşır (geri al kopyaları şişmesin). **Kayıtta resimler ayrı dosyalardır** (Kuzey kararı, 22 Ara): `harita.json` + `resim-<SHA-256>.png/jpg/webp`; JSON resmi içeriğinin özetiyle (hash) anar, açarken dosyalar birlikte seçilir, özet tutmayan dosya reddedilir, eksik resim yerine yer tutucu çizilir (açma başarısız olmaz). Parçalar: 6.1 şekle resim no · 6.2 resim deposu + imza/sınır denetimi · 6.3 SHA-256 · 6.4 köprü · 6.5 arayüz ekleme · 6.6 silme/geri al · 6.7 sürüm 2 biçim + çoklu dosya kaydet/aç · 6.8 deneme ve belge | Şekillerde görsel |
| 7 | **Cila:** PNG/SVG dışa aktarma, PWA (çevrimdışı, telefona kurulur), README, GitHub Pages | Canlı demo bağlantısı |

22 Ara'da sıra değişti (Kuzey onayı): renk, silme ve geri al 4. adıma alındı; resim ekleme Faz 2'den 6. adıma geldi.

**İlerleme (20 Ara):** adım 1 ✅ (4 commit, 37 test) · adım 2 ✅ (4 commit, 105 test) · adım 3 ✅ (21 Ara; 4 commit, 111 test + wasm testi) · adım 4 ✅ (22 Ara; 4 commit + belge, 119 test + wasm testi, tarayıcıda elle denendi) · adım 5 ✅ (22 Ara; 6 commit, 162 test + wasm testi, tarayıcıda elle denendi: kaydet, aç, bozuk/yeni sürüm/dev dosya, kirli uyarısı) · adım 6 ✅ (22 Ara; 8 parça, ~14 commit, resim ekleme: ayrı resim dosyaları, SHA-256 özetle anılır, eksik resim yer tutucusu, sürüm 2 biçim; tarayıcıda elle denendi) · Faz 2.1 öneri motoru ✅ (23 Ara öncesi gece: çekirdek + köprü + panel, 250 test) · adım 7 (cila) sürüyor: SVG/PNG dışa aktarma ✅ (22 Ara), PWA ✅ (Node'da sınandı, gerçek tarayıcıda denenmedi), CI + GitHub Pages iş akışı yazıldı (Kuzey push edip Pages'i açınca canlanır).

**Yedek plan:** 3. adımda WebAssembly bağlantısı takılırsa arayüz önce çekirdeğin yerel (masaüstü) sürümüyle sınanır; en kötü durumda çekirdek aynı arayüzle JavaScript'e taşınır. (Not: `emsdk` çalıştığı 20 Ara'da doğrulandı; risk düşük.)

## 5. MVP'den sonra (Faz 2, öncelik sırası senin)

1. **Öneri motoru** ✅ (beş kuralın beşi yapıldı, bkz. DECISIONS 35; "Öneriler" paneli). Örnek kurallar:
   - Bütün şekiller aynı renkteyse: "Dalları renklerle ayırmak ister misin?"
   - Bir şekilden 7'den fazla ok çıkıyorsa: "Bunları gruplayabilirsin."
   - Metin çok uzunsa: "Kısalt ya da ikiye böl."
   - Yaprak şekillerinde görsel yoksa: "Bir simge ya da resim ekle."
   - Şekiller üst üste bindiyse: "Aralarını aç."
2. **Öğretici:** ilk açılışta, kendisi de bir zihin haritası olan "Başlangıç" haritası açılır; adım adım görevlerle (şekil koy, ok çıkar, renk ver) uygulamayı öğretir.
3. Simgeler, renk temaları (resim ekleme 6. adıma alındı).
4. Çoklu seçim, hizalama, otomatik yerleşim ("düzenle" düğmesi).
5. Markdown/Obsidian içe aktarma (başlıklardan harita).
6. Çok daha sonra: isteğe bağlı bulut senkronu (Supabase) ve yapay zekâ önerileri (anahtar güvenliği ayrı iş).

## 6. Değişiklik önerileri (20 Ara'da hepsi kabul edildi)

| # | Öneri | Gerekçe |
| --- | --- | --- |
| Ö1 | MVP'de **otomatik yerleşim yok**, tuval tamamen serbest | "Özgürce" isteğin; yerleşim algoritması sonra "düzenle" düğmesi olur |
| Ö2 | **Geri al/yinele 2. adımda** gelsin | Sonradan eklemek çekirdeğin yarısını yeniden yazdırır |
| Ö3 | **Dosya biçiminde baştan `sürüm` alanı** | Biçim değişince eski dosyalar açılmaz olmasın |
| Ö4 | **Yerelde çalış, hesap yok**; telefona dosyayla (Telegram'la APK aktardığın gibi) ya da PWA bağlantısıyla aktarılır | Hesap/senkron ayrı güvenlik işi; veri kimseye gitmez |
| Ö5 | **Öneri motoru kural tabanlı**, yapay zekâ sonra isteğe bağlı | Çevrimdışı, ücretsiz, test edilebilir; anahtar sızdırma riski yok |
| Ö6 | **Güvenlik baştan:** metin SVG'ye `textContent` ile yazılır (`innerHTML` yok), dosya boyutu/şekil sayısı/iç içelik sınırı, bozuk dosya testleri | Başkasının gönderdiği harita seni hackleyemesin; DiplPaswKeys'te öğrendiğin refleks |
| Ö7 | **Dokunmatik baştan** (pointer events: fare ve parmak aynı kod) | Sonradan telefona uyarlamak tüm sürükleme kodunu değiştirir |
| Ö8 | **2. adımda küçük bir parçayı sen yaz** (şekil kenarı ile doğru kesişimi, ~30-45 dk, geometri) | "Bu parçayı sen yaz" teklifi; istemezsen ben yazarım |
| Ö9 | **Takvim:** DiplPaswKeys ve Dipl_Ajanda günlük işlerini bozmadan, bu proje gün aşırı ya da CV haftasından sonra ilerlesin | Aynı gün üç proje + CV; hız yerine süreklilik |

## 7. Riskler

| Risk | Önlem |
| --- | --- |
| WebAssembly/araç zinciri sürtünmesi | 20 Ara'da doğrulandı; 3. adımda yedek plan var |
| Dokunmatikte sürükleme sayfayı kaydırır | `touch-action: none`, 4. adımda testle |
| Metin genişliği (şekle sığmama) | İlk sürümde sabit boyut, kullanıcı boyutlandırır; otomatik sığdırma sonra |
| Telefonda klavye açılınca ekran daralır | 7. adımda ayrıca ele alınır |
| Kapsam şişmesi | MVP'nin tanımı §2'dir; yeni istek Faz 2 listesine yazılır |

## 8. Açık sorular

- Proje adı: `Dipl_Harita` (öneri, değişebilir).

