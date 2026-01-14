/*
 * PZEM004Tv3 dengan pembacaan asinkron dan MQTT
 * 
 * PRINSIP PERHITUNGAN PLN:
 * ========================
 * PLN menagih energi listrik (kWh), BUKAN daya (VA atau Watt).
 * 
 * - Daya (Watt/kW): Kapasitas/kemampuan peralatan
 * - Energi (kWh): Total konsumsi dalam periode waktu
 * - Rumus: Energi (kWh) = Daya (kW) × Waktu pemakaian (jam)
 * 
 * Meteran PLN mencatat akumulasi kWh secara kumulatif.
 * Tagihan bulanan = Selisih angka meter akhir - angka meter awal.
 * 
 * Daya tersambung (VA) hanya membatasi kapasitas maksimum,
 * BUKAN menentukan tagihan langsung. Lama pemakaian adalah
 * faktor utama pembengkakan biaya.
 * 
 * Library yang diperlukan:
 * - MycilaPZEM004Tv3
 * - ArduinoJson
 * - WiFi
 * - PubSubClient
 * - AsyncTCP (untuk ESP32)
 */

#include <Arduino.h>
#include <ArduinoJson.h>
#include <MycilaPZEM004Tv3.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <time.h>

// Konfigurasi WiFi
const char* ssid = "FOOM-G2";
const char* password = "@FOOM2024";

// Konfigurasi MQTT
const char* mqtt_server = "103.87.67.139";
const int mqtt_port = 1883;
const char* mqtt_client_id = "ESP32_PZEM_003";
const char* mqtt_topic = "energy/pzem/data";
const char* mqtt_username = "";  // Kosongkan jika tidak ada username
const char* mqtt_password = "";  // Kosongkan jika tidak ada password

// Objek global
Mycila::PZEM pzem;
WiFiClient espClient;
PubSubClient mqtt_client(espClient);

// Variabel untuk timing asinkron
unsigned long lastPZEMRead = 0;
unsigned long lastMQTTSend = 0;
unsigned long lastMQTTReconnect = 0;
unsigned long lastWiFiReconnect = 0;
unsigned long lastNTPCheck = 0;
// Default sampling: 60s (recommended minimum in guide). Change if you need faster sampling.
const unsigned long PZEM_READ_INTERVAL = 60000;  // Baca PZEM setiap 60 detik
const unsigned long MQTT_SEND_INTERVAL = 300000;  // Kirim ke MQTT setiap 5 menit (300000ms)
const unsigned long MQTT_RECONNECT_INTERVAL = 5000;  // Coba koneksi ulang setiap 5 detik
const unsigned long WIFI_RECONNECT_INTERVAL = 10000;  // Coba koneksi WiFi ulang setiap 10 detik
const unsigned long NTP_CHECK_INTERVAL = 3600000;  // Cek NTP sync setiap 1 jam
const unsigned long PZEM_READ_TIMEOUT = 5000;  // Timeout untuk PZEM read (5 detik)

// Error handling dan retry mechanism
struct ErrorStats {
  int pzem_read_errors = 0;
  int pzem_read_success = 0;
  int mqtt_send_errors = 0;
  int mqtt_send_success = 0;
  int wifi_reconnect_count = 0;
  int mqtt_reconnect_count = 0;
  unsigned long last_error_time = 0;
  
  void resetPZEMErrors() {
    pzem_read_errors = 0;
    pzem_read_success = 0;
  }
  
  void resetMQTTErrors() {
    mqtt_send_errors = 0;
    mqtt_send_success = 0;
  }
};

ErrorStats error_stats;

// Konstanta untuk validasi data
const float MIN_VOLTAGE = 100.0;   // Minimum voltage (V)
const float MAX_VOLTAGE = 300.0;  // Maximum voltage (V)
const float MIN_CURRENT = 0.0;     // Minimum current (A)
const float MAX_CURRENT = 100.0;  // Maximum current (A) - adjust sesuai rating
const float MIN_POWER = 0.0;      // Minimum power (W)
const float MAX_POWER = 50000.0;  // Maximum power (W) - adjust sesuai rating
const float MIN_FREQUENCY = 45.0;  // Minimum frequency (Hz)
const float MAX_FREQUENCY = 55.0;  // Maximum frequency (Hz)

uint8_t address;
bool pzem_data_available = false;
// Use DynamicJsonDocument for runtime documents
static DynamicJsonDocument last_pzem_data(512);

// Variabel untuk data statistik 5 menit
struct PZEMStats {
  float voltage_sum = 0;
  float current_sum = 0;
  float power_sum = 0;
  float energy_sum = 0;
  float voltage_min = 999;
  float voltage_max = 0;
  float current_min = 999;
  float current_max = 0;
  float power_min = 999;
  float power_max = 0;
  int sample_count = 0;
  unsigned long first_timestamp = 0;
  unsigned long last_timestamp = 0;
  float first_energy = NAN; // store first energy counter in the period (kWh)
  float last_energy = NAN;  // store last energy counter in the period (kWh)
  
  void reset() {
    voltage_sum = current_sum = power_sum = energy_sum = 0;
    voltage_min = current_min = power_min = 999;
    voltage_max = current_max = power_max = 0;
    sample_count = 0;
    first_timestamp = last_timestamp = 0;
    first_energy = last_energy = NAN;
  }
  
  bool isValidData(float voltage, float current, float power, float energy, float frequency = 50.0) {
    // Validasi data sesuai dengan range yang masuk akal
    if (isnan(voltage) || isnan(current) || isnan(power) || isnan(energy)) {
      return false;
    }
    if (voltage < MIN_VOLTAGE || voltage > MAX_VOLTAGE) {
      return false;
    }
    if (current < MIN_CURRENT || current > MAX_CURRENT) {
      return false;
    }
    if (power < MIN_POWER || power > MAX_POWER) {
      return false;
    }
    if (frequency < MIN_FREQUENCY || frequency > MAX_FREQUENCY) {
      return false;
    }
    // Energy harus monotonik naik (kecuali reset)
    if (!isnan(first_energy) && energy < first_energy - 0.1) { // Allow small tolerance
      return false; // Energy counter mungkin reset atau error
    }
    return true;
  }
  
  void addSample(JsonDocument& data, unsigned long timestamp) {
    if (sample_count == 0) {
      first_timestamp = timestamp;
    }
    last_timestamp = timestamp;
    
    float voltage = data["voltage"] | NAN;
    float current = data["current"] | NAN;
    float power = data["active_power"] | NAN;
    float energy = data["active_energy"] | NAN;
    float frequency = data["frequency"] | 50.0;
    
    // Validasi data sebelum digunakan
    if (!isValidData(voltage, current, power, energy, frequency)) {
      Serial.printf("WARNING: Invalid data detected - V:%.2f, I:%.2f, P:%.2f, E:%.3f\n", 
                    voltage, current, power, energy);
      return; // Skip invalid data
    }
    
    // Sum untuk average
    voltage_sum += voltage;
    current_sum += current;
    power_sum += power;
    
    // Keep energy counter values as first/last for accurate delta calculation
    if (sample_count == 0) {
      first_energy = energy;
    }
    last_energy = energy;
    
    // Min/Max tracking (hanya untuk data valid)
    if (voltage < voltage_min) voltage_min = voltage;
    if (voltage > voltage_max) voltage_max = voltage;
    if (current < current_min) current_min = current;
    if (current > current_max) current_max = current;
    if (power < power_min) power_min = power;
    if (power > power_max) power_max = power;
    
    sample_count++;
  }
};

PZEMStats stats;

// Fungsi untuk setup WiFi dengan retry mechanism
bool setupWiFi() {
  const int MAX_RETRIES = 20; // Maksimal 20 kali retry (10 detik)
  const int RETRY_DELAY = 500; // Delay antar retry (ms)
  
  Serial.println();
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  
  WiFi.begin(ssid, password);

  int retry_count = 0;
  while (WiFi.status() != WL_CONNECTED && retry_count < MAX_RETRIES) {
    delay(RETRY_DELAY);
    Serial.print(".");
    retry_count++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("");
    Serial.println("WiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    Serial.print("RSSI: ");
    Serial.println(WiFi.RSSI());
    error_stats.wifi_reconnect_count++;
    return true;
  } else {
    Serial.println("");
    Serial.println("WiFi connection FAILED!");
    Serial.print("Status: ");
    Serial.println(WiFi.status());
    return false;
  }
}

// Callback untuk pesan MQTT yang diterima
void mqttCallback(char* topic, byte* message, unsigned int length) {
  Serial.print("Message arrived on topic: ");
  Serial.print(topic);
  Serial.print(". Message: ");
  String messageTemp;
  
  for (int i = 0; i < length; i++) {
    Serial.print((char)message[i]);
    messageTemp += (char)message[i];
  }
  Serial.println();
}

// Fungsi untuk koneksi ke MQTT broker dengan error handling
bool connectToMQTT() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected, cannot connect to MQTT");
    return false;
  }
  
  Serial.print("Attempting MQTT connection to ");
  Serial.print(mqtt_server);
  Serial.print(":");
  Serial.print(mqtt_port);
  Serial.print(" as ");
  Serial.print(mqtt_client_id);
  Serial.print("...");
  
  // Set buffer size for larger messages (default is 256 bytes)
  mqtt_client.setBufferSize(2048);
  
  // Set keepalive dan timeout
  mqtt_client.setKeepAlive(60);
  mqtt_client.setSocketTimeout(5);

  bool connected = false;
  // If username provided, attempt auth connection
  if (strlen(mqtt_username) > 0) {
    connected = mqtt_client.connect(mqtt_client_id, mqtt_username, mqtt_password);
  } else {
    connected = mqtt_client.connect(mqtt_client_id);
  }

  if (connected) {
    Serial.println(" connected!");
    
    // Optional: Publish a connection status
    DynamicJsonDocument status_doc(256);
    status_doc["status"] = "connected";
    status_doc["device"] = mqtt_client_id;
    status_doc["address"] = String(address, HEX);
    status_doc["timestamp"] = (unsigned long)time(nullptr);
    
    String status_msg;
    serializeJson(status_doc, status_msg);
    mqtt_client.publish("energy/pzem/status", status_msg.c_str());
    
    error_stats.mqtt_reconnect_count++;
    
    // Subscribe ke topik jika diperlukan
    // mqtt_client.subscribe("energy/pzem/command");
    
    return true;
  } else {
    Serial.print(" failed, rc=");
    Serial.print(mqtt_client.state());
    
    // Print error meaning
    switch (mqtt_client.state()) {
      case -4: Serial.println(" (MQTT_CONNECTION_TIMEOUT)"); break;
      case -3: Serial.println(" (MQTT_CONNECTION_LOST)"); break;
      case -2: Serial.println(" (MQTT_CONNECT_FAILED)"); break;
      case -1: Serial.println(" (MQTT_DISCONNECTED)"); break;
      case 1: Serial.println(" (MQTT_CONNECT_BAD_PROTOCOL)"); break;
      case 2: Serial.println(" (MQTT_CONNECT_BAD_CLIENT_ID)"); break;
      case 3: Serial.println(" (MQTT_CONNECT_UNAVAILABLE)"); break;
      case 4: Serial.println(" (MQTT_CONNECT_BAD_CREDENTIALS)"); break;
      case 5: Serial.println(" (MQTT_CONNECT_UNAUTHORIZED)"); break;
      default: Serial.println(" (Unknown error)"); break;
    }
    
    return false;
  }
}

// Fungsi untuk membaca data PZEM dengan retry mechanism dan validasi
bool readPZEMWithRetry(int max_retries = 3) {
  for (int attempt = 1; attempt <= max_retries; attempt++) {
    unsigned long start_time = millis();
    
    if (pzem.read()) {
      // Clear previous data
      last_pzem_data.clear();

      // Convert to JSON
      pzem.toJson(last_pzem_data.to<JsonObject>());
      
      // Validasi data yang diterima
      float voltage = last_pzem_data["voltage"] | NAN;
      float current = last_pzem_data["current"] | NAN;
      float power = last_pzem_data["active_power"] | NAN;
      float energy = last_pzem_data["active_energy"] | NAN;
      
      // Validasi dasar
      if (stats.isValidData(voltage, current, power, energy)) {
        pzem_data_available = true;
        error_stats.pzem_read_success++;
        error_stats.pzem_read_errors = 0; // Reset error counter on success
        
        // Use epoch seconds for timestamps (NTP must be synced)
        time_t now = time(nullptr);
        unsigned long ts = (unsigned long)now; // seconds since epoch

        // Tambahkan ke statistik
        stats.addSample(last_pzem_data, ts);

        // Print ke serial untuk debugging (setiap pembacaan)
        Serial.printf("0x%02X ", address);
        serializeJson(last_pzem_data, Serial);
        Serial.printf(" [Sample: %d, Attempt: %d/%d]\n", 
                      stats.sample_count, attempt, max_retries);
        
        return true;
      } else {
        Serial.printf("WARNING: Invalid PZEM data on attempt %d/%d\n", attempt, max_retries);
        if (attempt < max_retries) {
          delay(100); // Short delay before retry
        }
      }
    } else {
      Serial.printf("PZEM read failed (attempt %d/%d)\n", attempt, max_retries);
      if (attempt < max_retries) {
        delay(100 * attempt); // Exponential backoff
      }
    }
    
    // Timeout check
    if (millis() - start_time > PZEM_READ_TIMEOUT) {
      Serial.printf("PZEM read timeout (attempt %d/%d)\n", attempt, max_retries);
      if (attempt < max_retries) {
        delay(100);
      }
    }
  }
  
  // All retries failed
  error_stats.pzem_read_errors++;
  error_stats.last_error_time = millis();
  Serial.printf("ERROR: Failed to read PZEM after %d attempts\n", max_retries);
  Serial.printf("Error stats - Success: %d, Errors: %d\n", 
                error_stats.pzem_read_success, error_stats.pzem_read_errors);
  
  // Jika terlalu banyak error berturut-turut, reset PZEM connection
  if (error_stats.pzem_read_errors >= 10) {
    Serial.println("CRITICAL: Too many PZEM errors, attempting recovery...");
    // Bisa tambahkan reset PZEM di sini jika diperlukan
    error_stats.resetPZEMErrors();
  }
  
  return false;
}

// Fungsi untuk membaca data PZEM secara asinkron dengan error handling
void readPZEMAsync() {
  unsigned long currentMillis = millis();

  if (currentMillis - lastPZEMRead >= PZEM_READ_INTERVAL) {
    lastPZEMRead = currentMillis;
    
    // Baca dengan retry mechanism
    readPZEMWithRetry(3); // Maksimal 3 kali retry
  }
}

// Fungsi untuk mengirim data via MQTT (setiap 5 menit)
void sendMQTTData() {
  unsigned long currentMillis = millis();
  
  // Cek apakah sudah waktunya mengirim (5 menit)
  if (currentMillis - lastMQTTSend >= MQTT_SEND_INTERVAL && stats.sample_count > 0) {
    lastMQTTSend = currentMillis;

    // Debug: Check MQTT connection status
    if (!mqtt_client.connected()) {
      Serial.println("MQTT not connected, cannot send data");
      return;
    }

    // Build MQTT payload using ArduinoJson
    DynamicJsonDocument mqtt_doc(2048);
    // Device metadata
    mqtt_doc["device_address"] = String(address, HEX);
    time_t now = time(nullptr);
    mqtt_doc["timestamp"] = (unsigned long)now; // epoch seconds
    mqtt_doc["wifi_rssi"] = WiFi.RSSI();
    mqtt_doc["interval_minutes"] = MQTT_SEND_INTERVAL / 60000;
    mqtt_doc["sample_count"] = stats.sample_count;
    mqtt_doc["period_start"] = stats.first_timestamp; // epoch seconds
    mqtt_doc["period_end"] = stats.last_timestamp; // epoch seconds

    // Averages (dengan validasi untuk menghindari division by zero)
    float avg_voltage = (stats.sample_count > 0) ? (stats.voltage_sum / stats.sample_count) : NAN;
    float avg_current = (stats.sample_count > 0) ? (stats.current_sum / stats.sample_count) : NAN;
    float avg_power = (stats.sample_count > 0) ? (stats.power_sum / stats.sample_count) : NAN;
    
    // Validasi nilai sebelum mengirim
    if (isnan(avg_voltage) || isnan(avg_current) || isnan(avg_power)) {
      Serial.println("WARNING: Invalid average values, skipping MQTT send");
      return; // Skip sending jika data tidak valid
    }
    
    mqtt_doc["avg_voltage"] = avg_voltage;
    mqtt_doc["avg_current"] = avg_current;
    mqtt_doc["avg_power"] = avg_power;

    // ============================================================
    // PERHITUNGAN ENERGI (kWh) - PRINSIP PLN
    // ============================================================
    // PENTING: PLN menagih energi listrik (kWh), BUKAN daya (VA atau Watt)
    //
    // Definisi:
    // - Daya (Power): Watt atau kW - menunjukkan kapasitas/kemampuan peralatan
    // - Energi (Energy): kWh - menunjukkan total konsumsi dalam periode waktu
    //
    // Rumus utama: Energi (kWh) = Daya (kW) × Waktu pemakaian (jam)
    //
    // Cara kerja meteran PLN:
    // - Meteran PLN mencatat akumulasi energi (kWh) secara kumulatif
    // - Tagihan bulanan = Selisih angka meter akhir - angka meter awal
    // - Daya tersambung (VA) hanya membatasi kapasitas maksimum,
    //   BUKAN menentukan tagihan langsung
    // - Lama pemakaian adalah faktor utama pembengkakan biaya
    //
    // Contoh:
    // - Lampu 100W menyala 10 jam = 100W × 10 jam = 1000 Wh = 1 kWh
    // - AC 1000W menyala 8 jam = 1000W × 8 jam = 8000 Wh = 8 kWh
    // - Total harian = 9 kWh → Total bulanan (30 hari) = 270 kWh
    //
    // Perhitungan biaya PLN:
    // - Biaya energi = Total kWh × Tarif per kWh (dengan sistem blok)
    // - Komponen tambahan: Abonemen, PPN 11%, PPJ (jika berlaku)
    // ============================================================
    
    float total_energy_kwh = NAN;
    
    // Metode 1: Energy Counter Difference (PALING AKURAT - seperti meteran PLN)
    // Menggunakan selisih energy counter kumulatif (akumulatif seperti meteran PLN)
    if (!isnan(stats.first_energy) && !isnan(stats.last_energy) && stats.last_energy >= stats.first_energy) {
      // Konsumsi = Meter akhir - Meter awal (sama seperti cara PLN menghitung)
      total_energy_kwh = stats.last_energy - stats.first_energy;
      mqtt_doc["energy_method"] = "counter_delta";
    } else {
      // Metode 2: Fallback - Average Power × Duration
      // Jika energy counter tidak valid, hitung dari daya dan waktu
      // Rumus: Energi (kWh) = Daya (kW) × Waktu (jam)
      float duration_hours = 0.0;
      if (stats.last_timestamp > stats.first_timestamp) {
        duration_hours = (stats.last_timestamp - stats.first_timestamp) / 3600.0; // detik -> jam
      }
      // avg_power dalam Watt, duration_hours dalam jam
      // Hasil: W × jam = Wh, dibagi 1000 untuk konversi ke kWh
      total_energy_kwh = (avg_power * duration_hours) / 1000.0; // W × hours -> Wh / 1000 = kWh
      mqtt_doc["energy_method"] = "power_integration_fallback";
    }
    mqtt_doc["total_energy_kwh"] = total_energy_kwh;

    // Min/Max
    mqtt_doc["min_voltage"] = stats.voltage_min;
    mqtt_doc["max_voltage"] = stats.voltage_max;
    mqtt_doc["min_current"] = stats.current_min;
    mqtt_doc["max_current"] = stats.current_max;
    mqtt_doc["min_power"] = stats.power_min;
    mqtt_doc["max_power"] = stats.power_max;

    // Error statistics untuk monitoring (opsional, bisa di-disable jika tidak diperlukan)
    JsonObject error_info = mqtt_doc.createNestedObject("error_stats");
    error_info["pzem_read_success"] = error_stats.pzem_read_success;
    error_info["pzem_read_errors"] = error_stats.pzem_read_errors;
    error_info["mqtt_send_success"] = error_stats.mqtt_send_success;
    error_info["mqtt_send_errors"] = error_stats.mqtt_send_errors;
    error_info["wifi_reconnects"] = error_stats.wifi_reconnect_count;
    error_info["mqtt_reconnects"] = error_stats.mqtt_reconnect_count;

    // Attach last snapshot as nested object (hanya jika data tersedia dan valid)
    if (pzem_data_available && last_pzem_data.size() > 0) {
      JsonObject current = mqtt_doc.createNestedObject("current_data");
      JsonObject snap = last_pzem_data.as<JsonObject>();
      for (JsonPair kv : snap) {
        current[kv.key().c_str()] = kv.value();
      }
    } else {
      // Jika tidak ada data valid, set current_data sebagai null atau kosong
      mqtt_doc["current_data"] = JsonObject();
    }

    // Serialize
    String payload;
    serializeJson(mqtt_doc, payload);

    // Debug
    Serial.printf("\n=== SENDING %d-MINUTE SUMMARY ===\n", MQTT_SEND_INTERVAL / 60000);
    Serial.printf("Samples collected: %d\n", stats.sample_count);
    Serial.printf("Average Power: %.2f W\n", avg_power);
    Serial.printf("Payload size: %d bytes\n", payload.length());
    Serial.printf("Sending to topic: %s\n", mqtt_topic);

    // If payload too large, send simplified summary
    if (payload.length() > 1024) {
      Serial.println("Payload too large, sending simplified data");
      DynamicJsonDocument simple_doc(512);
      simple_doc["device_address"] = String(address, HEX);
      simple_doc["timestamp"] = (unsigned long)now;
      simple_doc["interval_minutes"] = MQTT_SEND_INTERVAL / 60000;
      simple_doc["sample_count"] = stats.sample_count;
      simple_doc["avg_voltage"] = avg_voltage;
      simple_doc["avg_current"] = avg_current;
      simple_doc["avg_power"] = avg_power;
      simple_doc["total_energy_kwh"] = total_energy_kwh;
      simple_doc["energy_method"] = mqtt_doc["energy_method"] | "unknown";
      payload = "";
      serializeJson(simple_doc, payload);
    }

    // Publish dengan retry mechanism
    bool publish_success = false;
    const int MAX_PUBLISH_RETRIES = 3;
    
    for (int retry = 0; retry < MAX_PUBLISH_RETRIES; retry++) {
      if (mqtt_client.publish(mqtt_topic, payload.c_str())) {
        publish_success = true;
        error_stats.mqtt_send_success++;
        error_stats.mqtt_send_errors = 0; // Reset error counter on success
        Serial.println("✓ Summary sent to MQTT successfully");
        break;
      } else {
        Serial.printf("✗ Failed to send summary to MQTT (attempt %d/%d)\n", 
                     retry + 1, MAX_PUBLISH_RETRIES);
        Serial.printf("MQTT State: %d\n", mqtt_client.state());
        Serial.printf("WiFi Status: %d\n", WiFi.status());
        
        if (retry < MAX_PUBLISH_RETRIES - 1) {
          // Coba reconnect jika tidak terhubung
          if (!mqtt_client.connected()) {
            Serial.println("MQTT disconnected, attempting reconnect...");
            connectToMQTT();
          }
          delay(500 * (retry + 1)); // Exponential backoff
        }
      }
    }
    
    if (!publish_success) {
      error_stats.mqtt_send_errors++;
      error_stats.last_error_time = millis();
      Serial.println("✗ CRITICAL: Failed to send summary after all retries");
      Serial.printf("Error stats - Success: %d, Errors: %d\n", 
                    error_stats.mqtt_send_success, error_stats.mqtt_send_errors);
      lastMQTTReconnect = 0; // trigger reconnect soon
      
      // Jika terlalu banyak error berturut-turut, reset MQTT connection
      if (error_stats.mqtt_send_errors >= 10) {
        Serial.println("CRITICAL: Too many MQTT errors, resetting connection...");
        mqtt_client.disconnect();
        error_stats.resetMQTTErrors();
      }
    }

    // Reset statistik untuk periode berikutnya
    stats.reset();
    Serial.println("Statistics reset for next period");
    Serial.println("=====================================\n");
  }
}

// Fungsi untuk handle koneksi MQTT secara asinkron
void handleMQTTConnection() {
  unsigned long currentMillis = millis();
  
  if (!mqtt_client.connected()) {
    if (currentMillis - lastMQTTReconnect >= MQTT_RECONNECT_INTERVAL) {
      lastMQTTReconnect = currentMillis;
      connectToMQTT();
    }
  } else {
    // Maintain connection dengan loop() dan ping jika perlu
    mqtt_client.loop();
  }
}

// Fungsi untuk handle WiFi reconnection
void handleWiFiConnection() {
  unsigned long currentMillis = millis();
  
  if (WiFi.status() != WL_CONNECTED) {
    if (currentMillis - lastWiFiReconnect >= WIFI_RECONNECT_INTERVAL) {
      lastWiFiReconnect = currentMillis;
      Serial.println("WiFi connection lost. Reconnecting...");
      setupWiFi();
    }
  }
}

// Fungsi untuk check dan sync NTP jika diperlukan
void checkNTPSync() {
  unsigned long currentMillis = millis();
  
  if (currentMillis - lastNTPCheck >= NTP_CHECK_INTERVAL) {
    lastNTPCheck = currentMillis;
    
    time_t now = time(nullptr);
    if (now < 1000000000) { // NTP belum sync (epoch < 2001)
      Serial.println("WARNING: NTP not synced, attempting re-sync...");
      configTime(7 * 3600, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
      
      // Wait up to 10 seconds for time to be set
      for (int i = 0; i < 10; ++i) {
        delay(1000);
        now = time(nullptr);
        if (now > 1000000000) {
          Serial.println("NTP re-sync successful");
          break;
        }
        Serial.print(".");
      }
      
      if (now < 1000000000) {
        Serial.println("ERROR: NTP re-sync failed");
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial)
    continue;

  Serial.println("Starting ESP32 PZEM004Tv3 with MQTT...");
  
  // Initialize PZEM
  pzem.begin(Serial1, 14, 27, 0x02);
  address = pzem.getDeviceAddress();
  
  Serial.printf("PZEM Device Address: 0x%02X\n", address);
  
  // Setup WiFi
  setupWiFi();
  
  // Setup MQTT
  mqtt_client.setServer(mqtt_server, mqtt_port);
  mqtt_client.setCallback(mqttCallback);
  
  // Setup NTP (GMT+7 for Asia/Jakarta) dengan multiple servers untuk reliability
  configTime(7 * 3600, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  Serial.println("Waiting for NTP time sync...");
  time_t start = time(nullptr);
  bool ntp_synced = false;
  
  // Wait up to 15 seconds for time to be set dengan retry
  for (int i = 0; i < 15; ++i) {
    time_t now = time(nullptr);
    if (now > 1000000000) { // Valid epoch time (after 2001)
      ntp_synced = true;
      Serial.println();
      Serial.print("NTP synced: ");
      Serial.println(ctime(&now));
      break;
    }
    delay(1000);
    Serial.print(".");
  }
  
  if (!ntp_synced) {
    Serial.println();
    Serial.println("WARNING: NTP sync failed, will retry in background");
    Serial.println("System will continue but timestamps may be inaccurate");
  }

  // Initial MQTT connection
  connectToMQTT();
  
  Serial.println("Setup completed. Starting main loop...");
}

void loop() {
  // Handle WiFi reconnection dengan retry mechanism
  handleWiFiConnection();
  
  // Check NTP sync secara berkala
  checkNTPSync();
  
  // Handle MQTT connection (termasuk loop() di dalamnya)
  handleMQTTConnection();
  
  // Read PZEM data asynchronously dengan retry dan validasi
  readPZEMAsync();
  
  // Send data via MQTT dengan retry mechanism
  sendMQTTData();
  
  // Small delay to prevent watchdog reset
  delay(10);
  
  // Watchdog feed (jika menggunakan ESP32 watchdog)
  // ESP32 tidak memerlukan manual feed, tapi bisa ditambahkan jika perlu
}