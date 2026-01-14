# Cara Membuat Repository di GitHub

## ⚠️ Repository Belum Dibuat

Error "Repository not found" berarti repository `ESP32-Multi-Pzem-Main` belum dibuat di akun GitHub Anda (`Bearson-norm`).

## Langkah-Langkah Membuat Repository

### 1. Buka GitHub dan Login
- Buka https://github.com
- Login dengan akun `Bearson-norm`

### 2. Buat Repository Baru
1. Klik tombol **"+"** di pojok kanan atas
2. Pilih **"New repository"**

### 3. Isi Informasi Repository
- **Repository name**: `ESP32-Multi-Pzem-Main` (harus sama persis)
- **Description**: (opsional) "ESP32 project untuk monitoring energi menggunakan PZEM004Tv3 dengan integrasi MQTT"
- **Visibility**: 
  - ✅ **Public** - jika ingin repository terbuka
  - ✅ **Private** - jika ingin repository tertutup (disarankan karena ada kredensial)
- **JANGAN centang** checkbox berikut:
  - ❌ Add a README file
  - ❌ Add .gitignore
  - ❌ Choose a license

### 4. Klik "Create repository"

### 5. Setelah Repository Dibuat

Jalankan perintah berikut di terminal:

```bash
git push -u origin main
```

## Alternatif: Buat Repository dengan Nama Berbeda

Jika Anda ingin menggunakan nama yang berbeda, update remote URL:

```bash
# Hapus remote yang lama
git remote remove origin

# Tambahkan remote baru (ganti YOUR_REPO_NAME dengan nama yang diinginkan)
git remote add origin https://github.com/Bearson-norm/YOUR_REPO_NAME.git

# Push ke repository baru
git push -u origin main
```

## Troubleshooting

### Jika masih error "Repository not found" setelah membuat repository:
1. Pastikan nama repository **sama persis** dengan yang di remote URL
2. Pastikan Anda sudah login ke GitHub
3. Cek apakah repository sudah benar-benar dibuat di https://github.com/Bearson-norm

### Jika error "Authentication failed":
- Gunakan Personal Access Token (PAT) untuk autentikasi
- Atau gunakan SSH: `git remote set-url origin git@github.com:Bearson-norm/ESP32-Multi-Pzem-Main.git`

### Cek Status Remote:
```bash
git remote -v
```

---

**Setelah repository dibuat di GitHub, jalankan:**
```bash
git push -u origin main
```
