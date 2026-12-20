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

## 6. Bağlantılar (oklar) şekil kimliğine bağlanacak, koordinata değil
Şekil taşınınca ok kendiliğinden gelir. Karşılığında şekil silinince oklar da silinmeli (adım 2).

## 7. Rastgele tutarlılık testi
Tohumlu sözde rastgele işlemler (bozuk sayılar dahil) 8.000 adım boyunca belgenin kurallarını bozmuyor: geometri geçerli, kimlikler artan ve benzersiz, sayı sınırı aşılmıyor. Sabit tohum kullanıldığı için hata çıkarsa aynı sırayla yeniden üretilir.

## 8. Testlerin hata yakaladığı denendi
`move_to`'daki doğrulama bilerek kaldırıldı: 3 test düştü (rastgele test de 1. tohumun 87. adımında yakaladı), geri alındı. `isfinite` kaldırılınca **hiçbir test düşmedi**; bunun nedeni gereksiz olması (karar 4'teki gibi aralık kontrolü zaten eliyor), test eksiği değil. Hiç düşmeyen bir test ya da satır sorulmalı: ne işe yarıyor?

## Bilinen eksikler (sonraki adımlarda)
- Metnin geçerli UTF-8 olup olmadığı henüz denetlenmiyor; dosyadan yükleme (adım 5) bunu reddetmeli.
- Okların kendisi ve geri al/yinele adım 2'de.
