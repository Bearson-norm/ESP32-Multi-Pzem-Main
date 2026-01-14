# Panduan Publikasi ke GitHub

Repository Git sudah diinisialisasi dan commit awal sudah dibuat. Ikuti langkah-langkah berikut untuk mempublikasikan ke GitHub:

## Langkah 1: Buat Repository Baru di GitHub

1. Buka [GitHub](https://github.com) dan login ke akun Anda
2. Klik tombol **"+"** di pojok kanan atas, pilih **"New repository"**
3. Isi informasi repository:
   - **Repository name**: `ESP32-Multi-Pzem-Main` (atau nama yang Anda inginkan)
   - **Description**: "ESP32 project untuk monitoring energi menggunakan PZEM004Tv3 dengan integrasi MQTT"
   - **Visibility**: Pilih **Public** atau **Private** sesuai kebutuhan
   - **JANGAN** centang "Initialize this repository with a README" (karena kita sudah punya)
4. Klik **"Create repository"**

## Langkah 2: Hubungkan Repository Lokal ke GitHub

Setelah repository dibuat, GitHub akan menampilkan instruksi. Jalankan perintah berikut di terminal (ganti `YOUR_USERNAME` dengan username GitHub Anda):

```bash
git remote add origin https://github.com/YOUR_USERNAME/ESP32-Multi-Pzem-Main.git
git branch -M main
git push -u origin main
```

**Atau jika menggunakan SSH:**

```bash
git remote add origin git@github.com:YOUR_USERNAME/ESP32-Multi-Pzem-Main.git
git branch -M main
git push -u origin main
```

## Langkah 3: Verifikasi

Setelah push berhasil, buka repository di GitHub dan pastikan semua file sudah ter-upload.

## Catatan Penting

⚠️ **PERINGATAN KEAMANAN**: File `src/main.cpp` berisi kredensial WiFi dan informasi MQTT server. Sebelum push ke repository publik, pertimbangkan untuk:

1. **Membuat file konfigurasi terpisah** (misalnya `config.h.example`) dan menambahkan `config.h` ke `.gitignore`
2. **Menggunakan environment variables** atau **secrets management**
3. **Membuat repository private** jika berisi informasi sensitif

### Contoh: Membuat Config Template

1. Buat file `src/config.h.example`:
```cpp
#ifndef CONFIG_H
#define CONFIG_H

// WiFi Configuration
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// MQTT Configuration
const char* mqtt_server = "YOUR_MQTT_SERVER";
const int mqtt_port = 1883;
const char* mqtt_client_id = "ESP32_PZEM_001";
const char* mqtt_topic = "energy/pzem/data";
const char* mqtt_username = "";
const char* mqtt_password = "";

#endif
```

2. Tambahkan `src/config.h` ke `.gitignore`
3. Copy `config.h.example` ke `config.h` dan isi dengan kredensial Anda
4. Include `config.h` di `main.cpp`

## Troubleshooting

### Error: "remote origin already exists"
```bash
git remote remove origin
git remote add origin https://github.com/YOUR_USERNAME/ESP32-Multi-Pzem-Main.git
```

### Error: "failed to push some refs"
Pastikan Anda sudah membuat repository di GitHub terlebih dahulu.

### Error: Authentication failed
- Pastikan Anda sudah login ke GitHub
- Gunakan Personal Access Token jika diperlukan
- Atau gunakan SSH key untuk autentikasi

## Langkah Selanjutnya

Setelah repository berhasil di-push:

1. ✅ Tambahkan **topics/tags** di GitHub (misalnya: `esp32`, `pzem`, `mqtt`, `iot`, `energy-monitoring`)
2. ✅ Tambahkan **license** jika diperlukan
3. ✅ Update **README.md** dengan informasi tambahan jika perlu
4. ✅ Buat **issues** atau **projects** untuk tracking development
5. ✅ Tambahkan **GitHub Actions** untuk CI/CD jika diperlukan

---

**Selamat! Repository Anda sudah siap dipublikasikan! 🎉**
