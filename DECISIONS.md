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

## Bilinen eksikler ve sınırlar
- Metnin geçerli UTF-8 olup olmadığı henüz denetlenmiyor; dosyadan yükleme (adım 5) bunu reddetmeli.
- Üst üste binen şekillerde ok çok kısa ya da ters çıkabilir; çekirdek bunu çizilebilir bırakır. Faz 2 öneri motoru "aralarını aç" diyecek.
- İki şeklin merkezi aynıysa okun yönü yoktur (`std::nullopt`); arayüz oku çizmez.
- Geri al, tüm belgeyi kopyalar: 10.000 şekilde her komut kopya maliyetlidir. Gerekirse komut desenine geçilir (karar 12).
- **Kaydetme henüz yok:** sayfa kapanınca harita gider (şekil varken tarayıcı uyarır). Adım 5.
- Şekli elle yeniden boyutlandırma (tutamaç) yok; boyut yalnız yazıya göre büyür.
- Her harekette bütün durum yeniden okunup çizilir (karar 15); yüzlerce şekilde sorun yok, binlercesinde ölçülüp bakılmalı.
- Telefonda gerçek dokunmatik denenmedi: kıstırma ve çift dokunma sentetik olaylarla sınandı, parmakla değil.
