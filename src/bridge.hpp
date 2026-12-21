#pragma once

// Çekirdek ile arayüz (JavaScript) arasındaki sınır: düz C işlevleri, yalnız sayı ve metin.
// Tek bir harita vardır (sayfa başına bir Editor). İşlevler WebAssembly olmadan da derlenir ve
// test edilir. Başarı 1, başarısızlık 0 döner; başarısız işlem haritayı değiştirmez.

extern "C" {

void hr_reset();  // boş harita, boş geçmiş

// kind: 0 dikdörtgen, 1 yuvarlak köşeli, 2 elips. Yeni kimliği döner; reddedilirse 0.
int hr_add_shape(int kind, double x, double y, double w, double h);
int hr_set_text(int id, const char* utf8);
int hr_move_to(int id, double x, double y);

// Noktadaki en üstteki şeklin kimliği; şekil yoksa 0 (oklar adım 4'te).
int hr_shape_at(double x, double y);

// Sürükleme: begin ... move_to ... end. Tek geri al adımı olur; cancel haritayı başa döndürür.
int hr_begin_gesture();
int hr_end_gesture();
int hr_cancel_gesture();

// Haritanın çizilecek hali (JSON). Dönen metin bir sonraki çağrıya kadar geçerlidir.
const char* hr_state_json();
}
