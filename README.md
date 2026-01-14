# ESP32 Multi-PZEM Project

Proyek ESP32 untuk monitoring energi menggunakan sensor PZEM004Tv3 dengan integrasi MQTT.

## Deskripsi

Proyek ini menggunakan ESP32 untuk membaca data energi dari sensor PZEM004Tv3 secara asinkron dan mengirimkan data statistik ke MQTT broker setiap 5 menit. Data yang dikumpulkan meliputi:

- Voltage (Tegangan)
- Current (Arus)
- Power (Daya Aktif)
- Energy (Energi)

## Fitur

- ✅ Pembacaan data PZEM004Tv3 secara asinkron
- ✅ Koneksi WiFi otomatis dengan reconnection
- ✅ Integrasi MQTT untuk pengiriman data
- ✅ Statistik agregasi (rata-rata, min, max) per periode
- ✅ Perhitungan energi akurat menggunakan counter delta
- ✅ NTP time synchronization
- ✅ Error handling dan logging

## Hardware Requirements

- ESP32 Development Board
- PZEM004Tv3 Energy Meter
- Koneksi Serial (RX: GPIO 14, TX: GPIO 27)

## Software Requirements

- PlatformIO IDE atau PlatformIO CLI
- Library dependencies (terdaftar di `platformio.ini`)

## Instalasi

1. Clone repository ini:
```bash
git clone <repository-url>
cd ESP32-Multi-Pzem-Main
```

2. Buka project di PlatformIO:
   - Jika menggunakan VS Code: Buka folder project
   - Jika menggunakan PlatformIO CLI: `pio run`

3. Konfigurasi WiFi dan MQTT:
   Edit file `src/main.cpp` dan sesuaikan:
   - `ssid`: Nama WiFi Anda
   - `password`: Password WiFi Anda
   - `mqtt_server`: Alamat MQTT broker
   - `mqtt_port`: Port MQTT (default: 1883)
   - `mqtt_client_id`: ID unik untuk device ini
   - `mqtt_topic`: Topik MQTT untuk mengirim data

4. Upload ke ESP32:
```bash
pio run --target upload
```

5. Monitor serial output:
```bash
pio device monitor
```

## Konfigurasi

### Interval Sampling

Default konfigurasi:
- **PZEM Read Interval**: 60 detik (disarankan minimum)
- **MQTT Send Interval**: 5 menit (300 detik)
- **MQTT Reconnect Interval**: 5 detik

Anda dapat mengubah interval di `src/main.cpp`:
```cpp
const unsigned long PZEM_READ_INTERVAL = 60000;  // 60 detik
const unsigned long MQTT_SEND_INTERVAL = 300000;  // 5 menit
```

### PZEM Address

Default address: `0x02`

Untuk mengubah address, edit di `setup()`:
```cpp
pzem.begin(Serial1, 14, 27, 0x02);  // Ubah 0x02 ke address yang diinginkan
```

## Format Data MQTT

Data dikirim dalam format JSON dengan struktur berikut:

```json
{
  "device_address": "02",
  "timestamp": 1234567890,
  "wifi_rssi": -65,
  "interval_minutes": 5,
  "sample_count": 5,
  "period_start": 1234567890,
  "period_end": 1234567890,
  "avg_voltage": 220.5,
  "avg_current": 2.3,
  "avg_power": 506.15,
  "total_energy_kwh": 0.042,
  "energy_method": "counter_delta",
  "min_voltage": 218.0,
  "max_voltage": 223.0,
  "min_current": 2.1,
  "max_current": 2.5,
  "min_power": 462.0,
  "max_power": 550.0,
  "current_data": {
    "voltage": 220.5,
    "current": 2.3,
    "active_power": 506.15,
    "active_energy": 1234.56
  }
}
```

## Library Dependencies

- `mathieucarbou/MycilaPZEM004Tv3@5.0.0` - Library untuk PZEM004Tv3
- `bblanchon/ArduinoJson@^7.4.2` - JSON parsing dan serialization
- `knolleary/PubSubClient@^2.8` - MQTT client
- `esp32async/AsyncTCP@^3.4.7` - Async TCP untuk ESP32

## Dokumentasi Tambahan

Lihat `PLN_CALCULATION_GUIDE.md` untuk panduan perhitungan energi PLN.

## Troubleshooting

### WiFi tidak terhubung
- Pastikan SSID dan password benar
- Cek kekuatan sinyal WiFi
- Pastikan ESP32 dalam jangkauan router

### MQTT tidak terhubung
- Pastikan MQTT broker dapat diakses dari network
- Cek firewall dan port forwarding
- Verifikasi username/password jika diperlukan

### Data PZEM tidak terbaca
- Cek koneksi serial (RX/TX)
- Pastikan PZEM address benar
- Verifikasi power supply PZEM

### NTP tidak sync
- Pastikan ESP32 terhubung ke internet
- Cek firewall yang mungkin memblokir NTP

## Lisensi

[Tambahkan lisensi sesuai kebutuhan]

## Kontribusi

Kontribusi sangat diterima! Silakan buat issue atau pull request.

## Author

[Tambahkan informasi author]
