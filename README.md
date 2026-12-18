# IoT Smart Room

Project IoT berbasis ESP32 untuk mengontrol lampu dan AC berdasarkan deteksi keberadaan orang di ruangan. Sistem membaca sensor PIR dan DHT11, lalu mengirim data ke Blynk.

## Fitur

- Mode otomatis: lampu dan AC menyala saat ada gerakan, lalu mati setelah tidak ada gerakan selama 30 detik.
- Mode manual: kontrol lampu dan AC dari aplikasi Blynk.
- Monitoring suhu dan kelembapan (DHT11) ke Blynk.
- Log status ke Serial Monitor dengan waktu NTP.

## Perangkat keras

- ESP32
- Sensor PIR (deteksi gerakan)
- Sensor DHT11 (suhu dan kelembapan)
- Modul relay (lampu)
- LED IR transmitter (kontrol AC Mitsubishi Heavy)

## Pin (sesuai kode)

| Komponen | Pin ESP32 |
|---|---:|
| DHT11 data | GPIO 4 |
| PIR output | GPIO 5 |
| IR transmitter | GPIO 6 |
| Relay lampu | GPIO 10 |

Catatan: komentar di kode menyebut GPIO 6 perlu dipastikan aman pada board ESP32-S3 yang dipakai. Jika terjadi crash saat mengirim sinyal IR, pindahkan ke GPIO 17 atau 18.

## File penting

- `DrafProject/DrafProject.ino`: kode utama.
- `DrafProject/secrets.example.h`: contoh file kredensial.
- `ProjectJarkom.fzz`: skema Fritzing.
- `ProjectJarkom_bb.png`: gambar wiring.

## Konfigurasi

1. Salin `DrafProject/secrets.example.h` menjadi `DrafProject/secrets.h`.
2. Isi nilai berikut di `secrets.h`:
   - `BLYNK_TEMPLATE_ID`
   - `BLYNK_TEMPLATE_NAME`
   - `BLYNK_AUTH_TOKEN`
   - `WIFI_SSID`
   - `WIFI_PASS`
3. Pastikan library Arduino berikut sudah terpasang:
   - Blynk
   - DHT sensor library
   - IRremoteESP8266
   - NTPClient

File `secrets.h` diabaikan oleh Git lewat `.gitignore`.

## Virtual pin Blynk

| Virtual Pin | Fungsi |
|---|---|
| V0 | Kontrol/status lampu |
| V1 | Kontrol/status AC |
| V4 | Suhu (C) |
| V5 | Kelembapan (%) |
| V6 | Status okupansi ruangan |
| V7 | Mode auto/manual |

## Cara pakai

1. Buka `DrafProject/DrafProject.ino` di Arduino IDE.
2. Pilih board ESP32 yang sesuai.
3. Isi `DrafProject/secrets.h`.
4. Upload ke board.
5. Buka Serial Monitor pada 115200 baud untuk melihat log.

## Catatan keamanan

Kredensial WiFi dan token Blynk tidak disimpan di `DrafProject.ino`. Gunakan `DrafProject/secrets.h` untuk kredensial lokal. Jika token atau sandi WiFi pernah tersimpan di riwayat Git, ganti token/sandi tersebut di layanan terkait.
