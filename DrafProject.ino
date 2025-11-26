/*
 * PROJECT SMART ROOM - ESP32 S3 (REALTIME PIR DETECTION - FIXED)
 * Fitur: Auto Time, PIR Realtime dengan Continuous Detection, AC Mitsubishi, DHT
 * Update: PIR tetap menganggap ada orang selama timeout belum tercapai
 */

// ================= PENGATURAN USER =================
#define BLYNK_TEMPLATE_ID   "TMPL6b17oCT4p"
#define BLYNK_TEMPLATE_NAME "TES DAMAGE"
#define BLYNK_AUTH_TOKEN    "KHcayO1KeDVoc5sImSpjrxqMKr9I9uEc"

char ssid[] = "milikkeluarga";
char pass[] = "M@il0619";

// ================= LIBRARY =================
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <ir_MitsubishiHeavy.h> 
#include <NTPClient.h>
#include <WiFiUdp.h>

// ================= DEFINISI PIN =================
#define PIN_DHT     4   // Sensor Suhu
#define PIN_PIR     5   // Sensor Gerak
#define PIN_IR_TX   6   // IR Transmitter
#define PIN_RELAY   10  // Relay Lampu

#define DHTTYPE DHT11

// ================= OBJEK =================
DHT dht(PIN_DHT, DHTTYPE);
IRMitsubishiHeavy88Ac ac(PIN_IR_TX); 
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 25200); 

BlynkTimer timer;

// Variabel Status
bool modeAuto = false;       
bool acState = false;        
bool lampState = false;      
volatile unsigned long lastMotionTime = 0;
volatile bool motionDetected = false;
const int TIMEOUT_PIR = 30000; // 30 detik tanpa gerakan = ruangan kosong

bool adaOrang = false; // Status keberadaan orang (persistent)

// ================= ISR (INTERRUPT SERVICE ROUTINE) =================
void IRAM_ATTR pirISR() {
  motionDetected = true;
  lastMotionTime = millis();
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1000); 

  // 1. Init Pin
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_PIR, INPUT);
  digitalWrite(PIN_RELAY, HIGH); 

  // 2. Attach Interrupt untuk PIR (REALTIME DETECTION)
  attachInterrupt(digitalPinToInterrupt(PIN_PIR), pirISR, RISING);
  Serial.println("[PIR] Interrupt Terpasang - Mode Realtime Aktif!");

  // 3. Init Komponen
  dht.begin();
  ac.begin();

  // 4. KONEKSI WIFI MANUAL (Anti Crash)
  Serial.println("\n--- MEMULAI SISTEM SMART ROOM ---");
  Serial.print("Menghubungkan ke WiFi: ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, pass);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 30) {
    delay(500);
    Serial.print(".");
    retry++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] Terhubung!");
    Serial.print("[WiFi] IP: "); Serial.println(WiFi.localIP());
    
    Blynk.config(BLYNK_AUTH_TOKEN); 
    Blynk.connect(); 
    timeClient.begin(); 
  } else {
    Serial.println("\n[WiFi] Gagal! Cek Password.");
  }

  // 5. Timer
  timer.setInterval(5000L, logicRoutine); // Cek kondisi ruangan setiap 5 detik
  timer.setInterval(60000L, syncTime);
  timer.setInterval(100L, checkPIRStatus); // Cek PIR setiap 100ms
  
  Serial.println("[SYSTEM] Siap! Menunggu siklus timer...");
}

// ================= LOOP =================
void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  }
  timer.run();
  timeClient.update();
}

void syncTime() {
  Serial.println("[TIME] Sinkronisasi Waktu Internet...");
}

// ================= CEK PIR STATUS (REALTIME) =================
void checkPIRStatus() {
  static bool lastStatusAdaOrang = false;
  
  // Cek apakah masih dalam timeout (dianggap ada orang)
  bool currentAdaOrang = (millis() - lastMotionTime <= TIMEOUT_PIR);
  
  // Update status global
  adaOrang = currentAdaOrang;
  
  // Deteksi gerakan baru
  if (motionDetected) {
    Serial.println("\n>>> [PIR] GERAKAN TERDETEKSI! (REALTIME) <<<");
    Serial.print("    Waktu: "); Serial.println(millis());
    if (Blynk.connected()) Blynk.virtualWrite(V6, 1);
    motionDetected = false; // Reset flag
  }
  
  // Deteksi perubahan status keberadaan orang
  if (currentAdaOrang != lastStatusAdaOrang) {
    if (currentAdaOrang) {
      Serial.println("\n>>> [STATUS] ADA ORANG DI RUANGAN <<<");
      if (Blynk.connected()) Blynk.virtualWrite(V6, 1);
      
      // Langsung trigger otomasi
      if (modeAuto) {
        Serial.println("[AUTO] Trigger otomasi karena ada orang...");
        executeAutoLogic();
      }
    } else {
      Serial.println("\n>>> [STATUS] RUANGAN KOSONG (Timeout 30 detik) <<<");
      if (Blynk.connected()) Blynk.virtualWrite(V6, 0);
      
      // Langsung trigger otomasi untuk mematikan
      if (modeAuto) {
        Serial.println("[AUTO] Trigger otomasi karena ruangan kosong...");
        executeAutoLogic();
      }
    }
    lastStatusAdaOrang = currentAdaOrang;
  }
}

// ================= LOGIKA UTAMA =================
void logicRoutine() {
  // --- 1. LOGGING DHT (SUHU) ---
  float hum = dht.readHumidity();
  float temp = dht.readTemperature();
  
  if (isnan(hum) || isnan(temp)) {
    Serial.println("[DHT] ERROR: Gagal membaca sensor!");
    return;
  } else {
    Serial.print("[DHT] Suhu: ");
    Serial.print(temp);
    Serial.print(" C | Lembab: ");
    Serial.print(hum);
    Serial.println(" %");
  }

  // --- 2. STATUS RUANGAN ---
  Serial.print("[ROOM] Status: ");
  if (adaOrang) {
    Serial.print("ADA ORANG (Last motion: ");
    Serial.print((millis() - lastMotionTime) / 1000);
    Serial.println(" detik yang lalu)");
  } else {
    Serial.println("KOSONG");
  }

  // Kirim ke Blynk
  if (Blynk.connected()) {
    Blynk.virtualWrite(V4, temp); 
    Blynk.virtualWrite(V5, hum);  
  }

  // --- 3. JALANKAN OTOMASI ---
  if (modeAuto) {
    executeAutoLogic();
  } else {
    Serial.println("[AUTO] Mode Non-Aktif (Manual Control)");
  }
  
  Serial.println("---------------------------------------");
}

// ================= EKSEKUSI LOGIKA OTOMATIS =================
void executeAutoLogic() {
  float temp = dht.readTemperature();
  if (isnan(temp)) return;
  
  int jamSekarang = timeClient.getHours();
  bool jamKerja = (jamSekarang >= 6 && jamSekarang < 18);
  
  Serial.print("[AUTO] Executing... Jam: "); 
  Serial.print(jamSekarang);
  Serial.print(" | Ada Orang: ");
  Serial.println(adaOrang ? "YA" : "TIDAK");

  if (jamKerja) {
    if (adaOrang) {
      // ADA ORANG - NYALAKAN SEMUA
      Serial.println("[AUTO] Kondisi: Jam Kerja + Ada Orang");
      controlLampu(true); 
      
      if (temp > 26.0) {
        Serial.println("[AUTO] Suhu > 26°C, Nyalakan AC");
        controlAC(true, 23);
      } else if (temp < 20.0) {
        Serial.println("[AUTO] Suhu < 20°C, Matikan AC");
        controlAC(false, 0);
      } else {
        Serial.println("[AUTO] Suhu Normal (20-26°C), AC tetap ON jika sudah ON");
        if (acState) {
          // Pertahankan AC tetap ON
          controlAC(true, 23);
        }
      }
    } else {
      // TIDAK ADA ORANG - MATIKAN SEMUA
      Serial.println("[AUTO] Kondisi: Jam Kerja + Tidak Ada Orang");
      controlLampu(false);
      controlAC(false, 0);
    }
  } else {
    // MALAM HARI
    if (!adaOrang) {
      Serial.println("[AUTO] Kondisi: Malam + Tidak Ada Orang");
      controlLampu(false);
      controlAC(false, 0);
    } else {
      Serial.println("[AUTO] Kondisi: Malam + Ada Orang (Tidak ada aksi otomatis)");
    }
  }
}

// ================= FUNGSI KONTROL =================

void controlLampu(bool nyala) {
  if (lampState != nyala) {
    lampState = nyala;
    digitalWrite(PIN_RELAY, nyala ? LOW : HIGH); 
    
    if (Blynk.connected()) {
      Blynk.virtualWrite(V0, nyala ? 1 : 0); 
      Blynk.virtualWrite(V2, nyala ? 255 : 0); 
    }
    Serial.print("[LAMPU] Status Berubah -> "); Serial.println(nyala ? "ON" : "OFF");
  } else {
    Serial.print("[LAMPU] Status Tetap -> "); Serial.println(nyala ? "ON" : "OFF");
  }
}

void controlAC(bool nyala, int suhu) {
  bool kirimSinyal = false;
  
  if (nyala && !acState) { // Nyalakan
    ac.on();
    ac.setFan(kMitsubishiHeavy88FanAuto); 
    ac.setMode(kMitsubishiHeavyCool);     
    ac.setTemp(suhu);
    kirimSinyal = true;
  } 
  else if (!nyala && acState) { // Matikan
    ac.off();
    kirimSinyal = true;
  }
  else if (nyala && acState) { // Update Suhu (jika perlu)
     if (ac.getTemp() != suhu) {
        ac.setTemp(suhu);
        kirimSinyal = true;
     } else {
        Serial.println("[AC] Status Tetap ON, tidak perlu kirim sinyal");
     }
  }
  else {
    Serial.println("[AC] Status Tetap OFF, tidak perlu kirim sinyal");
  }

  // --- LOGGING IR TRANSMITTER ---
  if (kirimSinyal) {
    Serial.println("\n>>> [IR TX] MENGIRIM SINYAL KE AC... <<<");
    Serial.print("    Command: "); Serial.println(nyala ? "ON" : "OFF");
    if(nyala) {
      Serial.print("    Suhu   : "); Serial.println(suhu);
      Serial.println("    Mode   : COOL");
      Serial.println("    Fan    : AUTO");
    }
    ac.send(); 
    Serial.println(">>> [IR TX] SELESAI KIRIM <<< \n");

    acState = nyala;
    
    if (Blynk.connected()) {
      Blynk.virtualWrite(V1, nyala ? 1 : 0);   
      Blynk.virtualWrite(V3, nyala ? 255 : 0); 
    }
  }
}

// ================= BLYNK WRITE =================

BLYNK_WRITE(V0) { 
  if (!modeAuto) { 
    controlLampu(param.asInt() == 1);
  } else {
    Serial.println("[BLYNK] Mode Auto aktif, kontrol manual diabaikan");
    if (Blynk.connected()) Blynk.virtualWrite(V0, lampState); 
  }
}

BLYNK_WRITE(V1) { 
  if (!modeAuto) {
    controlAC(param.asInt() == 1, 24); 
  } else {
    Serial.println("[BLYNK] Mode Auto aktif, kontrol manual diabaikan");
    if (Blynk.connected()) Blynk.virtualWrite(V1, acState);
  }
}

BLYNK_WRITE(V7) { 
  modeAuto = param.asInt() == 1;
  Serial.print("[BLYNK] Mode Auto Diubah: "); Serial.println(modeAuto ? "ON" : "OFF");
  
  // Langsung eksekusi otomasi saat mode diubah
  if (modeAuto) {
    Serial.println("[AUTO] Mode baru aktif, menjalankan logika...");
    executeAutoLogic();
  }
}