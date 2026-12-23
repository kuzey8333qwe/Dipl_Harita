# Tasarım kararları

Her karar kısa: ne seçildi, neden, alternatif neydi.

## 1. Çekirdek belgenin tek sahibidir
Arayüz (JS) belge tutmaz, çekirdeğe komut gönderir ve durumu geri okur. Mantık ekrandan bağımsız test edilir. Alternatif: durumu JS'te tutup çekirdeği yardımcı yapmak; seçilmedi, çünkü iki yerde durum eşitlemek hata kaynağı.

## 2. Hata fırlatmak yok, `false` / `std::nullopt` var
Çekirdek WebAssembly'ye derlenecek, orada istisnalar varsayılan olarak kapalı. Ayrıca "başarısız işlem belgeyi değiştirmez" kuralı açık kalır: her değiştirici önce doğrular, sonra yazar.

## 3. Kimlikler 1'den başlar, artar, asla yeniden kullanılmaz
Silinen şeklin kimliği başkasına verilmez. Gerekçe: oklar şekillere kimlikle bağlanacak (adım 2) ve geri al, silinmiş bir şekli aynı kimlikle geri getirecek. Yeniden kullanım, eski bir ok yanlış şekle bağlanmasına yol açardı. Kopyalanan belge sayacı da taşır, bu yüzden test edildi.

## 4. Sınırlar baştan var (10.000 şekil, 10.000 bayt metin, koordinat ±1.000.000)
Dosyadan ya da arayüzden gelen değere güvenilmez. NaN ve sonsuz kasıtlı olarak reddedilir. `NaN` ile yapılan her karşılaştırma yanlış çıkar; bu yüzden `v >= low && v <= high` şeklinde yazılmış bir aralık kontrolü NaN'ı zaten eler. Tehlike kontrolün tersinden yazılmasıdır (`!(v < low || v > high)` NaN'ı geçirir). `isfinite` bu yüzden ikinci kapı olarak bırakıldı. Metin sınırı karakter değil **bayt** sayısıdır.

## 5. Çizim sırası = depolama sırası
Dizideki ilk şekil en altta, son en üstte. Silme sırayı bozmaz. İleride "öne getir" bu diziyi yeniden sıralayacak; isabet testi sondan başa bakacak.

## 6. Bağlantılar (oklar) şekil kimliğine bağlıdır, koordinata değil
Şekil taşınınca ok kendiliğinden gelir. Karşılığında şekil silinince oklar da silinir (karar 9).

## 7. Rastgele tutarlılık testi
Tohumlu sözde rastgele işlemler (bozuk sayılar dahil) 8.000 adım boyunca belgenin kurallarını bozmuyor: geometri geçerli, kimlikler artan ve benzersiz, sayı sınırı aşılmıyor. Sabit tohum kullanıldığı için hata çıkarsa aynı sırayla yeniden üretilir.

## 8. Testlerin hata yakaladığı denendi
`move_to`'daki doğrulama bilerek kaldırıldı: 3 test düştü (rastgele test de 1. tohumun 87. adımında yakaladı), geri alındı. `isfinite` kaldırılınca **hiçbir test düşmedi**; bunun nedeni gereksiz olması (karar 4'teki gibi aralık kontrolü zaten eliyor), test eksiği değil. Hiç düşmeyen bir test ya da satır sorulmalı: ne işe yarıyor?

## 9. Oklar şekil kimliğine bağlı; şekil ve ok tek kimlik sayacını paylaşır
Kendine ok, bilinmeyen şekle ok ve aynı yönde yinelenen ok reddedilir; ters yön serbest (A→B ve B→A birlikte olabilir). Tek sayaç sayesinde bir kimlik yalnızca tek bir nesneye aittir: arayüz "bu kimlik şekil mi ok mu" diye ayrıca sormak zorunda kalmaz. Şekil silinince ona bağlı oklar da silinir, ucu boşta ok oluşamaz (rastgele testle doğrulandı).

## 10. Yuvarlak köşeli dikdörtgen, kenar hesabında dikdörtgen sayılır
Ok ucu hesabı (`edge_point`) dikdörtgen ve elips için kesin, yuvarlak köşeli için dikdörtgen. Köşe yarıçapı küçük olduğundan fark birkaç pikseldir. Alternatif: köşe yayını da hesaplamak; seçilmedi, görünür kazancı az, kod karmaşıklığı fazla.

## 11. İsabet testi: şekiller önce (en üstteki kazanır), sonra tolerans içindeki en yakın ok
Ok ince olduğu için tıklamada tolerans gerekir; tolerans çekirdeğe sabit yazılmadı, arayüz verir (ekran pikselini harita birimine çevirir, yakınlaştırınca da aynı his). Eşit uzaklıkta sonra eklenen ok seçilir (çizimde üstte olan). 20.000 ok ve 10.000 şekilde doğrusal arama yavaş olacağından kimlikten şekle tablo kurulur.

## 12. Geri al: belgenin anlık görüntüsü, 100 adım, sürükleme tek adım
Komut deseni (her komutun tersini yazmak) yerine komuttan önce belgenin kopyası saklanır: daha az kod, ters işlem yazma hatası yok. Bedeli bellektir, bu yüzden geçmiş 100 adımla sınırlı. Ayrıntılar:
- Başarısız ya da hiçbir şeyi değiştirmeyen komut geri al noktası bırakmaz.
- Sürükleme (`begin_gesture` ... `end_gesture`) yüzlerce `move_to` üretir ama **tek** geri al adımıdır; `cancel_gesture` (Esc) belgeyi başa döndürür, nokta bırakmaz.
- **Kimlik sayacı geri sarılmaz.** Aksi halde geri alınan şeklin kimliği başka bir nesneye verilir ve arayüzde o kimliği hâlâ tutan bir seçim yanlış nesneyi gösterirdi (karar 3'ün devamı).
- Yeni bir komut gelince yinele dalı silinir.

## 13. Gereksiz ama bilinçli bırakılan korumalar
Bilinçli bozma denemeleri üç korumanın kaldırılınca hiçbir testi düşürmediğini gösterdi, çünkü kod zaten doğru çalışıyor: `isfinite` (karar 4), `edge_point` içindeki sıfıra bölme koruması (IEEE'de `a / 0.0` zaten `+inf`) ve `Editor::edit` içindeki `result` kontrolü (başarısız komut belgeyi zaten değiştirmiyor, `doc_ != *before` aynı işi görüyor). Hepsi ikinci kapı olarak bırakıldı; bu, gelecekteki bir hataya (ters yazılmış koşul, `-ffast-math`, kısmen değiştirip `false` dönen yeni bir komut) karşı sigortadır. Test açığı değil.

## 14. Test düzeninden öğrenilenler
- **Mutasyon sayımı çıkış koduna bakmalı.** İlk denemede bozulmuş sürüm çöktü, çökme "0 test düştü" gibi göründü ve yakalanmamış sanıldı. Doğrusu: hata sayısı artmış ya da program çökmüş = yakalandı.
- **Test, hata sonrası çökmemeli.** `ptr->alan` yazan test, `find()` boş dönünce programı çökertip diğer testleri gizliyordu. Editor testlerinde `at(ed, id)` yardımcısı var: şekil yoksa eşleşmeyen bir "boş" şekil döner, kontroller düşer, mesaj görünür.
- **Gerçek bir test açığı bulundu:** yineleme sonrası tekrar geri alma hiçbir testte yoktu (`redo` geri al noktasını geri kurmuyordu ve test düşmüyordu). Test eklendi, rastgele teste "yinele, sonra yine hepsini geri al" adımı eklendi.

## 15. Sınır düz C işlevleri, durum JSON
Embind yerine `extern "C"` (PLAN §3). Komutlar sayı ve metin alır; harita `hr_state_json` ile bütün olarak okunur. Metin JSON için çekirdekte kaçışlanır. Sürüklemede her harekette tüm durum yeniden okunup çizilir: basit, ama binlerce şekilde yavaşlayabilir.

## 16. Tıklanan şekli tarayıcı değil çekirdek bulur
SVG olayının hedefine bakmak yerine `hr_shape_at` sorulur: kural tek yerde (ve test edilmiş) kalır, içi boş şeklin ortası da tutulur.

## 17. Okun çizgisini çekirdek hesaplar, arayüz yalnız çizer
`hr_state_json` her ok için `line: [x1, y1, x2, y2]` verir (kenardan kenara). Elips ile dikdörtgenin kenar kesişimi arayüzde tekrar yazılsaydı iki yerde iki farklı cevap çıkabilirdi. Merkezler çakışıksa `line` boştur ve ok çizilmez. Ok ucu SVG `marker`'ıyla çizilir (`userSpaceOnUse`: yakınlaştırınca birlikte büyür).

## 18. Kimlik şekle de oka da ait olabilir: `hr_remove`
Şekiller ve oklar tek sayacı paylaştığı için (karar 2'nin devamı) arayüz "bu şekil mi ok mu" diye ayırmadan tek komutla siler; önce şekil, bulunamazsa ok denenir. Seçim de tek sayıdır. Şekil silinince ona bağlı oklar da gider, geri al ikisini birlikte döndürür (denendi).

## 19. Görünüm (kaydırma, yakınlaştırma) arayüzdedir, belgede değil
`harita = (ekran - kaydırma) / ölçek`. Çekirdek yalnız harita koordinatını bilir; görünüm geri alınmaz ve (adım 5'te) dosyaya yazılmaz, çünkü "nereye baktığım" belgenin içeriği değil. Ok tıklama toleransı ekran pikselidir (fare 8, dokunma 16) ve çekirdeğe harita birimine çevrilip verilir (`tolerans / ölçek`): yakınlaştırınca da aynı his. Ölçek 0,2-4 arası kısılır.

## 20. Tek parmak şekli, boşluğu ve oku ayırır; iki parmak görünümü sürer
Boşluğu sürüklemek tuvali kaydırır, şekli sürüklemek taşır, oka dokunmak seçer. İkinci parmak gelirse süren sürükleme **iptal edilir** (şekil yerine döner): "iki parmakla kaydırıyorum" demek, şekli yanlış yere bırakmaz. Sürükleme eşiği 4 piksel; altındaki hareket tıklama sayılır, bu yüzden çift dokunma (400 ms, 24 piksel) telefonda da yazıyı açar.

## 21. Yazıya göre boyut: ölçmek arayüzün, saklamak çekirdeğin işi
Yazı tipini yalnız tarayıcı bilir. Arayüz geçici bir `<text>` çizip kutusunu ölçer, sonucu `hr_resize` ile çekirdeğe yazar (elipste köşeler kırpıldığı için √2 payı). Şekil yalnız **büyür**, küçülmez. Yazı + tür + boyut tek geri al adımıdır (`begin/end_gesture`).

## 22. Yazı hep düz metin
Şekil yazısı SVG'ye `textContent` ile girer (`<b>x</b>` yazılırsa ekranda aynen `<b>x</b>` görünür; denendi). Satırlar ayrı `<tspan>`'dır, çünkü SVG satır kaydırmaz.

## 23. Dosya biçimi: sürümlü, belirli, yalnız belge
`{"format":"dipl-harita","version":1,"nextId":N,"shapes":[...],"arrows":[...]}`, girintili ve alan sırası sabit: aynı belge her zaman aynı baytları verir (git farkı okunur, "kaydedilmemiş değişiklik var mı" sorusu iki metni karşılaştırarak cevaplanır). Sayılar en kısa gidiş-dönüş hassasiyetiyle yazılır (%.15-17g): kaydet-aç ondalıkları bozmaz (testte bit bit aynı). `nextId` dosyada saklanır; yoksa silinen en büyük kimlik yeniden verilir ve eski bir ok yanlış şekle bağlanırdı. Görünüm (kaydırma/ölçek) dosyaya yazılmaz (karar 19). Eski sürüm dosyaları okumak için `version` var: **biçim değişirse sürümü artır, eskisini de oku**; daha yeni sürüm "daha yeni sürümle kaydedilmiş" diye açıkça reddedilir. `tests` içindeki "biçim kararlı" testi biçim yanlışlıkla değişirse düşer. Bilinmeyen alanlar yok sayılır (ileriye uyum), eksik zorunlu alan reddedilir.

## 24. Kötü niyetli dosyaya karşı: sıkı okuyucu, hepsi ya da hiçbiri
Okuyucu bizim yazdığımız biçimi okur, "JSON'a benzer her şeyi" değil. Elle yazılmış ayrıştırıcı (yığın taşmasın diye özyineleme sınırı), sınırlar: dosya 32 MB, iç içelik 16, toplam değer 250.000, bir nesnede 64 alan, sayı 64 karakter, şekil/ok/metin sınırları (karar 4); aynı alanın iki kez yazılması reddedilir (iki okuyucu iki farklı şey görmesin); ham denetim karakteri, geçersiz UTF-8 (kısa yazımlar, vekil yarıları, U+10FFFF üstü), tek başına vekil `\uD800` ve **NUL** (`\u0000` dahil) reddedilir; sayı JSON dilbilgisine uymalı ve sonlu olmalı. Okuma sonunda `Document::from_parts` kimlik tekrarı, sayaç, ok uçları, aynı yönde ikinci ok gibi tutarlılığı ayrıca denetler: dosya yüzünden belge **geçersiz bir hâle girmez**. Yükleme ya tamamen başarılıdır ya da harita ve geri al geçmişi hiç değişmez. Hata metni Türkçedir ve satır numarası verir. Başarılı yüklemede geri al geçmişi sıfırlanır (dosya yeni bir başlangıçtır). **Bozma denemesi:** 30 koruma tek tek kaldırıldı; 29'unda test düştü, kalan (UTF-8 çözücüde "dizi yarım" sınırı) denk: `std::string` sonundaki `'\0'` da aynı sonucu verir, koruma `string_view`'a geçilirse gerekli olur, o yüzden duruyor. İlk turda 4 koruma yakalanmadı (başka bir katman aynı hatayı yakaladığı için); okuyucunun kendi korumaları artık bilinmeyen alanlarda da sınanıyor.

## 25. Yükleme ara belleği: dev dosya yığına sığmaz
`ccall` ile 'string' vermek metni **yığına** koyar; 32 MB'lık dosya yığını taşırdı. Bu yüzden iki adım: `hr_buffer(n)` çekirdekte yer ayırır, JavaScript baytları `HEAPU8`'e yazar, `hr_load_buffer(n)` okur ve ara belleği hemen boşaltır. İnce nokta: `HEAPU8` bellek büyüyünce **yeni bir görünümle değişir**; `hr_buffer`'dan önce alınan görünüm eskir, o yüzden her seferinde ondan sonra okunur. Arayüz dosyayı belleğe almadan önce boyutuna bakıp 32 MB üstünü keser; çekirdek yine de kendi sınırını denetler (arayüze güvenilmez). Dosya `TextDecoder` ile metne çevrilmez: baytlar çekirdeğe gider, UTF-8'i çekirdek denetler (tek doğruluk kaynağı). Başındaki UTF-8 BOM atılır.

## 26. Kaydedilmemiş değişiklik = son kaydedilen metinle şimdiki metin farklı
Ayrı bir "kirli" bayrağı tutmak geri alınca yanlış kalır (değiştir, geri al: hâlâ kirli görünür). Bunun yerine son kaydedilen/açılan dosya metni saklanır ve şimdikiyle karşılaştırılır (karar 23 belirli çıktı verdiği için doğru). Sayfa kapanırken ve **Aç** ile üstüne yazarken yalnız gerçekten fark varsa sorar. Tarayıcı güvenliği gereği "Kaydet" bir indirmedir: dosyayı nereye yazacağı tarayıcıda (indirme klasörü ya da "nereye kaydedilsin" penceresi). Uygulamanın kaydın gerçekten diske yazıldığını bilmesi mümkün değildir; "kaydedildi" yerine "indirmeye gönderildi" denir.

## 27. Resimler belgeden ayrı bir depoda; şekil yalnız numara taşır
Geri al her komutta belgeyi kopyalar (karar 12); resim baytları belgede olsaydı her kopya megabaytlar taşırdı. Bu yüzden `ImageStore` ayrı durur, `Shape::image` yalnız bir `ImageId` taşır (0 = resim yok). Numaralar 1'den başlar, artar, **silinse bile yeniden verilmez** (karar 3'ün aynısı: geri al silinmiş bir şekli resim numarasıyla geri getirir, numara başka resme kaymamalı). Bağlama ve boyutu resmin oranına getirme **tek geri al adımıdır** (`hr_set_image`, `hr_add_image_shape`); resim eklemek belgeyi ve geçmişi değiştirmez. Aynı içerik (aynı özet) ikinci kez eklenirse yeni kopya açılmaz, eski numara döner: aynı resmi on şekle koymak depoda bir kopya, kayıtta bir dosyadır.

## 28. Yalnız PNG, JPEG, WebP; baytlara bakılır, ada ve türe değil
SVG kabul edilmez: içinde betik taşıyabilir. GIF/BMP/HEIC de yok (kapsam). Tür dosya adından ya da tarayıcının söylediği MIME'dan değil **baytlardan** anlaşılır (`inspect_image`): PNG imzası + IHDR, JPEG işaret yürüyüşü ile SOF (DHT/JPG/DAC SOF sayılmaz), WebP RIFF boyutu dosya boyutuna eşit olmalı ve ilk parça VP8/VP8L/VP8X. Okuyucu her okumada sınır denetler (kırpık başlık çökertmez). Sınırlar: dosya 8 MB, toplam 32 MB, en çok 200 resim, kenar 10.000 px, 25 megapiksel (açıldığında bellekte kenar×kenar×4 bayt tutar: 10.000×10.000 resim 400 MB eder, bu yüzden kenar sınırına ek olarak piksel sınırı var). **Piksel verisini çekirdek çözmez:** başlığı geçerli ama verisi bozuk bir resim denetimi geçer; tarayıcı açamazsa gri "Resim açılamadı" yer tutucusu çizilir. Denemede Chrome kırpık/bozuk PNG'yi kısmen çözüp gösterdi (yalnız geçersiz renk türü gibi başlık kusuru açılmadı); piksel çözmek ayrı bir kütüphane ve ayrı bir saldırı yüzeyi olurdu, yer tutucu yeterli. **Bozma denemesi (adım 6):** resim koruması olan 33 satır tek tek kaldırıldı (bayt/kenar/piksel/adet/toplam sınırları, PNG/JPEG/WebP başlık denetimleri, eksik kayıt kuralları, biçim okuyucusu, geçmiş taraması); 33'ünde de test düştü. İlk turda 10 mutasyon uygulanamadı (betik dosyası BOM'suz olduğundan Türkçe harfli aranan metinler eşleşmedi, sessizce "uygulanamadı" yazdı); betik BOM ile kaydedilip o 10 yeniden koşuldu. Ders: "yakalandı" kadar "uygulandı mı" da sayılmalı.

## 29. Resim kimliği içerik özetidir (SHA-256, kendi gerçeklememiz)
Resim dosyada ve diskte numarayla değil **içeriğinin SHA-256'sıyla** anılır (`resim-<64 hane>.png`). Böylece dosya adı değişse de doğru resim bulunur, başka içerik yanlışlıkla eşleşmez, aynı resim iki kez saklanmaz. SHA-256 (FIPS 180-4) bağımlılık olmasın diye elle yazıldı ve standart vektörler, milyon `a`, dolgu sınırları (55-129 bayt) ve .NET `SHA256` ile üretilen değerlerle sınandı. Özet güvenlik amaçlı değil, **kimlik** amaçlıdır (kötü niyetli çakışma tehdidi yok: resim zaten sandık içinde, kod taşımıyor).

## 30. Resim ömrü: silinen şeklin resmi geri alma bitene dek yaşar
Şekli silmek resmi depodan hemen düşürmez, çünkü geri al şekli geri getirebilir. `Editor::used_images` belgeyi, geri al/yinele geçmişini ve süren hareketin başlangıç görüntüsünü tarar; `hr_prune_images` bunların **dışındakini** atar. Arayüz bunu resim yükleme turunun başında ve haritayı resim dosyalarıyla açtıktan sonra çağırır (anılmayan yabancı resim böylece atılır). Çağrı zamanı önemli: bir resim eklenmiş ama henüz şekle bağlanmamışsa "kullanılmıyor" görünür ve atılırdı, bu yüzden tur ortasında çağrılmaz. Geçmiş 100 adımla sınırlı olduğundan eski resimler kendiliğinden yer açar.

## 31. Dosya biçimi sürüm 2: resimler ayrı dosyalar, haritada özetle anılır
`harita.json` artık `"images": [{sha256, format, w, h}]` listesi taşır ve şekilde isteğe bağlı `"image": "<sha256>"` vardır; **baytlar JSON'a girmez** (Kuzey kararı, 22 Ara: ayrı dosyalar). Yalnız belgenin kullandığı resimler yazılır. Sürüm 1 dosyalar okunmaya devam eder (karar 23'ün sözü); yeni sürümden dosya "daha yeni" diye reddedilir. **Kaydet** `harita.json` + her resim için `resim-<özet>.<uzantı>` indirir (tarayıcı art arda indirmede izin sorabilir). **Aç** bir `.json` + yanındaki resim dosyalarını birlikte alır ve resimleri **içerik özetiyle** eşler: dosya adı önemsiz, doğru içerikli adı değişmiş dosya da yerine oturur; haritanın anmadığı resim atılır ve söylenir. **Eksik resim açmayı bozmaz:** dosyanın andığı ama elde olmayan resim depoda `missing` kayıt olur, şekil ona bağlı kalır, "Resim dosyası yok" yer tutucusu çizilir, dosya sonradan bulunup eklenirse aynı numaraya oturur ve yeniden kayıt eksik resmi de özetiyle yazar (kullanıcı resim dosyalarını bir kez kaybetse haritanın bağları kaybolmaz). Okuyucu aynı sıkılıkta: özet 64 küçük onaltılık, `format` yalnız png/jpeg/webp, kenar ve piksel sınırları, en çok 200 resim, aynı özet iki kez yazılamaz, şeklin `image`ı listede olmalı. Yazıcı, depoda olmayan bir resmi anan şekli resimsiz yazar (asılı bağ bırakmaz).

## 32. Resim arayüzü: Blob adresi, şekle kırpma, yer tutucu
Baytlar çekirdekte kalır; çizim için her resimden **özetle anılan** bir Blob adresi üretilir (aynı resim bir kez, haritadan kalkınca `revokeObjectURL`). SVG `<image>` yalnız `blob:` adresiyle beslenir; resim, şeklin biçimine `clipPath` ile kırpılır ve çerçeve resmin ÜSTÜNE çizilir (resim çizginin iç yarısını örtmesin); yazı resmin üstünde okunsun diye beyaz kenarlıdır (`paint-order: stroke`). Resim ve çerçeve tıklamayı şekle bırakır (`pointer-events: none`), yoksa şekil seçilemezdi. Boş yere bırakılan resim yeni şekil olur, bir şeklin üstüne ya da seçili şekle bırakılan **tek** resim o şeklin içine girer; birden fazla resim hep yeni şekil. Resimli şeklin boyutu yazıya göre ayarlanmaz (resim oranı bozulmasın).

## 33. Dışa aktarma: elle kurulan SVG, DOM yok, her değer kaçışlı
SVG metni DOM'dan serileştirilmez, dizgeyle kurulur (`web/export.js`, `buildSvg`): çıktı belirlidir, Node'da sınanır ve her değer tek bir yerden kaçışlanır. Haritadaki yazı `<script>` taşıyabilir ve `\x01` gibi denetim karakterleri de taşıyabilir (çekirdek bunlara izin verir, karar 22); `&`, `<`, `>` kaçışlanır, XML 1.0'da geçersiz karakterler **atılır**, yoksa SVG tarayıcıda hiç açılmazdı. `<image>` adresi yalnız `data:image/(png|jpeg|webp);base64,…` olabilir (8 güvensiz adres testte: `javascript:`, `https:`, svg, tırnak kaçıran, `text/html`, sayı, tanımsız); renk `#rrggbb` değilse varsayılana düşer. SVG kendi içinde tamdır: resimler data adresi olarak gömülür, dışarıya bağlı kalmaz (bu yüzden resimli SVG büyür: baytların ~%133'ü). PNG, SVG'nin bir `<img>` aracılığıyla tuvale çizilmesidir (2 kat çözünürlük, kenar 8192 ve 40 megapiksel sınırı: tarayıcı tuval sınırlarının altında). **Dışa aktarma bir harita dosyası değildir**: geri açılmaz, yalnız paylaşmak içindir; harita Kaydet ile saklanır.

## 34. Çevrimdışı: "önce ağ, olmazsa önbellek"; yayın CI'da, wasm depoda yok
Service worker (`web/sw.js`) uygulama kabuğunu kurulumda önbelleğe alır. **Önce ağ** seçildi (önbellek-önce değil): çevrimiçiyken hep en yeni dosya gelir, yayın sonrası kullanıcı eski sürümde takılı kalmaz ve geliştirmede bayat dosya sorunu olmaz; bedeli çevrimiçi açılışta bir ağ turudur (küçük dosyalar). Çekirdek dosyalardan biri (wasm dahil) önbelleğe alınamazsa kurulum **başarısız** olur (yarım uygulama kurulmasın); simge eksikse kurulur. Yalnız aynı kökenli GET istekleri işlenir. Manifest `start_url`/`scope` göreli (`./`): GitHub Pages alt dizininde de çalışır. Sürüm değişince `CACHE` adı artırılır (eski önbellek etkinleşmede silinir). **Doğrulama sınırı:** gömülü tarayıcı panelinde service worker kaydı boş bir dosya için bile çalışmadı (ortam sınırı), bu yüzden gerçek kurulum ve çevrimdışı açılış denenmedi; mantık Node'da sahte `self/caches/fetch` ile 8 senaryo + 5 mutasyonla sınandı. `web/wasm/` depoya girmez (.gitignore): Pages için CI derler (`build_wasm.sh`, yerelde Git Bash ile denendi) ve C++ testleri Linux/gcc 16 ile de warning'siz geçti (WSL). Pages ve Actions ayarı Kuzey'dedir.

## 35. Öneri motoru: kural tabanlı, çekirdekte, ayrı köprü işlevi; yalnız öneri, otomatik düzeltme yok
Faz 2 başladı (`src/suggest.{hpp,cpp}`). **Beş kural, hepsi sabit eşikli** (eşikler `suggest.hpp`te adlı sabit; değişince testler düşer, bilinçli karar olsun): üst üste binme (örtüşen alan küçük şeklin %30'unu **aşarsa**), bir şekilden 7'den **çok** ok (7±2), yazı 80 karakterden ya da 4 satırdan **uzun** (karakter UTF-8 devam baytı saymadan: Türkçe ve emoji doğru), hepsi aynı renk (≥4 şekil ve ≥1 ok), resimsiz yazılı yaprak ≥3. Yaprak = ok alıp ok çıkarmayan şekil. **Neden çekirdekte:** tek doğruluk kaynağı ilkesi (kurallar C++'ta sınanır, arayüz yalnız gösterir). **Neden ayrı `hr_suggestions_json`:** durum JSON'u her çizimde okunur; tarama sol kenara göre sıralı olsa da en kötü durumda (hepsi aynı sütunda) karesel, bu yüzden arayüz yalnız duraklayınca (300 ms) ve panel isteyince çağırır. **Sınırlar:** toplam 50 öneri, öneri başına 50 kimlik, 10 üst üste binme çifti (10.000 şekilde de biter; testli). Elips sınır kutusuyla karşılaştırılır (basit ve açıklanabilir; köşeler boşken küçük sapma). **Yapay zekâ yok, otomatik düzeltme yok:** öneri belgeyi değiştirmez ve geri al geçmişine girmez; kullanıcı kendisi uygular. **Sıra** sabit (önce üst üste binme, sonra çok dal, uzun yazı, renk, görsel): aynı belge hep aynı listeyi verir. Düzeltilen öneri kendiliğinden kalkar, geri al onu geri getirir. Doğrulama: 18 çekirdek + 4 köprü testi, bozma denemesi 20/20 (ilk gerçek sonuç 17/20 idi; **dersi:** bozma betiği çöken testi "yakalandı" saymıştı ve kopyalanan dosyaların eski zaman damgası eski nesne dosyalarını kullandırmıştı; artık çökme ayrı sayılıyor ve temiz derleme yapılıyor).

## 36. Arayüz: tuval bütün ekran, araçlar yüzen panellerde, renkler seçili şeklin yanında
Üstteki iki satırlık araç çubuğu her düğmeyi her an gösteriyordu; telefonda tuvalin büyük kısmını alıyordu. Şimdi tuval pencerenin tamamıdır: menü (dosya, dışa aktarma) sol üstte, araçlar üst ortada, öneriler sağ üstte, geri al ve görünüm sol altta. Dolgu, çizgi, tür, yazı ve sil yalnız bir şey seçiliyken, **seçimin üstündeki çubukta** çıkar; okta yalnız Sil kalır. 700 pikselden dar ekranda araçlar alta iner, düğmeler 44 piksel olur.

Çubuk SVG'nin değil HTML'in içindedir: yakınlaştırmada büyüyüp küçülmez, dışa aktarmaya karışmaz. Konumu her çizimde hesaplanır; üstte yer yoksa alta geçer, kenardan taşmaz; sürüklerken, yazarken ve ok modunda gizlidir. "Hepsini göster" ve öneri vurgusu panellerin kapladığı yeri düşer (`freeArea`). Menü tarayıcının kendi `popover`'ıdır (dışına tıklama ve Esc hazır gelir; Chrome 114, Firefox 125, Safari 17 ve sonrası). Simgeler sayfanın içinde elle çizilmiş SVG'dir, dış bağımlılık yoktur. Yeni şeklin türü, en son seçilen şeklin türüdür.

## Bilinen eksikler ve sınırlar
- Üst üste binen şekillerde ok çok kısa ya da ters çıkabilir; çekirdek bunu çizilebilir bırakır. Faz 2 öneri motoru "aralarını aç" diyecek.
- İki şeklin merkezi aynıysa okun yönü yoktur (`std::nullopt`); arayüz oku çizmez.
- Geri al, tüm belgeyi kopyalar: 10.000 şekilde her komut kopya maliyetlidir. Gerekirse komut desenine geçilir (karar 12).
- Kaydet bir indirmedir (karar 26): her kayıt yeni dosya adı alabilir (`harita (1).json`); sayfa dosyayı doğrudan üzerine yazamaz. Gerekirse sonra File System Access API (yalnız Chromium).
- Resim kaydı çoklu dosya indirmesidir (karar 31): tarayıcı art arda indirmede izin isteyebilir ve kullanıcı dosyaları bir arada tutmalıdır. Tek dosya (ZIP ya da gömülü) isteniyorsa sürüm 3 ile gelir.
- Resimli şekil elle yeniden boyutlandırılamaz (tutamaç yok) ve oranı sabit kalır; kırpma `slice` (kenarlar taşan kısımdan kesilir), tüm resmi göstermek ("sığdır") ayrı bir seçenek olarak yok.
- Öneri paneli yalnız elle (tarayıcıda) denendi, otomatik arayüz testi yok (app.js tarayıcıya bağlı); öneri mantığı çekirdekte testli. Öneriyi "bir daha gösterme" ya da tek tıkla uygulama yok (sonraki iş).
- GitHub Actions iş akışı yerelde çalıştırılamadı (YAML denenmedi); ilk push'ta kırmızı çıkarsa log'a bakılır. Çoğu olası neden: emsdk sürümü, `actions/*` sürümleri, Pages ayarının kapalı olması.
- Telefonda resim seçici (galeri/kamera) gerçek cihazda denenmedi.
- SVG dışa aktarma yazı tipini yazmaz (`system-ui, Segoe UI, Arial` istenir): SVG'yi açan cihazda o yazı tipleri yoksa yazı farklı görünür; PNG dışa aktarma bu sorunu taşımaz (yazı piksele çevrilir). Çok satırlı yazının satır aralığı sabit 20 px.
- Şekli elle yeniden boyutlandırma (tutamaç) yok; boyut yalnız yazıya göre büyür.
- Her harekette bütün durum yeniden okunup çizilir (karar 15); yüzlerce şekilde sorun yok, binlercesinde ölçülüp bakılmalı.
- Telefonda gerçek dokunmatik denenmedi: kıstırma ve çift dokunma sentetik olaylarla sınandı, parmakla değil.
