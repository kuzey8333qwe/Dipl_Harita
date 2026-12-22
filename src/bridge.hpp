#pragma once

// Çekirdek ile arayüz (JavaScript) arasındaki sınır: düz C işlevleri, yalnız sayı ve metin.
// Tek bir harita vardır (sayfa başına bir Editor). İşlevler WebAssembly olmadan da derlenir ve
// test edilir. Başarı 1, başarısızlık 0 döner; başarısız işlem haritayı değiştirmez.

extern "C" {

void hr_reset();  // boş harita, boş geçmiş

// kind: 0 dikdörtgen, 1 yuvarlak köşeli, 2 elips. Yeni kimliği döner; reddedilirse 0.
int hr_add_shape(int kind, double x, double y, double w, double h);
// Okun kimliğini döner; reddedilirse (kendine, aynı yönde ikinci kez, olmayan şekil) 0.
int hr_add_arrow(int from, int to);
// Kimlik şekle de oka da ait olabilir (ortak sayaç). Şekil silinince bağlı oklar da gider.
int hr_remove(int id);

int hr_set_text(int id, const char* utf8);
int hr_set_kind(int id, int kind);
// rgb: 0xRRGGBB. hr_set_fill için -1 "içi boş" demektir.
int hr_set_fill(int id, int rgb);
int hr_set_stroke(int id, int rgb);
int hr_move_to(int id, double x, double y);
int hr_resize(int id, double w, double h);

// Noktadaki en üstteki şeklin kimliği; şekil yoksa 0 (oklara bakmaz).
int hr_shape_at(double x, double y);
// Seçim için: önce şekiller, sonra `arrow_tolerance` kadar yakındaki ok. Hiçbiri yoksa 0.
int hr_hit(double x, double y, double arrow_tolerance);

// Hareket: begin ... komutlar ... end. Tek geri al adımı olur; cancel haritayı başa döndürür.
int hr_begin_gesture();
int hr_end_gesture();
int hr_cancel_gesture();

int hr_undo();
int hr_redo();

// Haritanın çizilecek hali (JSON). Dönen metin bir sonraki çağrıya kadar geçerlidir.
const char* hr_state_json();

// Düzen önerileri (kural tabanlı, suggest.hpp): {"suggestions":[{"kind","shapes":[id...],"text"}]}.
// Belgeyi DEĞİŞTİRMEZ (geri al geçmişine girmez). Ayrı işlev: durum JSON'u her çizimde okunur, bu istenince.
// Dönen metin bir sonraki çağrıya kadar geçerlidir.
const char* hr_suggestions_json();

// --- Resimler (belgeden ayrı depo; şekil yalnız numara taşır) ---
// Ekleme: p = hr_buffer(n); JS n baytı p'ye yazar; id = hr_add_image(n). Başarısızsa 0 (neden hr_last_error).
// Aynı içerik tekrar eklenirse eski numara döner. Yalnız PNG/JPEG/WebP; sınırlar image.hpp'de.
int hr_add_image(int length);
// Şekle resim bağlar (image 0 = kaldır). fit=1: şekil resmin en-boy oranına getirilir. Tek geri al adımı.
int hr_set_image(int id, int image, int fit);
// Resmi olan yeni şekil (genişlik w, yükseklik resmin oranından); ekleme + bağlama TEK geri al adımı. 0 = olmadı.
int hr_add_image_shape(int kind, int image, double x, double y, double w);
// Kullanılmayan resimleri atar (belge ve geri al geçmişi kullanmıyorsa); sayıyı döner. Yalnız bir resim yükleme
// turunun BAŞINDA çağrılmalı: eklenmiş ama henüz şekle bağlanmamış resim de "kullanılmıyor" sayılır.
int hr_prune_images();
// Resmin baytları: boyut ve işaretçi (JS hemen kopyalamalı: HEAPU8.slice(p, p + n)).
int hr_image_size(int image);
const char* hr_image_data(int image);

// --- Kaydet / aç ---
// Dosya metni (UTF-8 JSON, biçim: serialize.hpp). Dönen metin bir sonraki çağrıya kadar geçerlidir.
const char* hr_save_json();

// Yükleme iki adımdır; dev dosya yığına sığmasın diye metin ara belleğe baytlarla yazılır:
//   1) p = hr_buffer(n)   n baytlık yer ayırır (n çok büyükse ya da negatifse nullptr)
//   2) JavaScript n baytı p'ye yazar
//   3) hr_load_buffer(n)  ayrıştırır; başarılıysa haritanın yerine geçer (geçmiş SIFIRLANIR)
// Başarısızsa 0 döner, harita ve geçmiş HİÇ değişmez, nedeni hr_last_error() verir.
// Ara bellek her yüklemeden sonra boşaltılır; yüklemeden önce hr_buffer yeniden çağrılmalı.
char* hr_buffer(int size);
int hr_load_buffer(int length);
const char* hr_last_error();  // son yüklemenin hata metni; başarıda boş
}
