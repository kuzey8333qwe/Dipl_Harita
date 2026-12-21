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
}
