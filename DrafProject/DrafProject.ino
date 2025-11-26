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
// CATATAN: Pastikan Pin GPIO 6 aman di board S3 kamu. 
// Jika Crash saat kirim IR, pindah ke GPIO 17 atau 18.
#define PIN_DHT     4
#define PIN_PIR     5
#define PIN_IR_TX   6 
#define PIN_RELAY   10

#define DHTTYPE DHT11

// ================= OBJEK =================
DHT dht(PIN_DHT, DHTTYPE);
IRMitsubishiHeavy88Ac ac(PIN_IR_TX); 
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 25200);

BlynkTimer timer;

// ================= VARIABEL GLOBAL =================
bool modeAuto = true;
bool acState = false;
bool lampState = false;

// Variabel Logic PIR
volatile unsigned long lastMotionTime = 0;
volatile bool motionTriggered = false; // Flag dari Interrupt
const int TIMEOUT_PIR = 30000;         // 30 Detik timeout

bool adaOrang = false;

// ================= HELPER FUNCTIONS =================
String getTimestamp() {
  timeClient.update();
  unsigned long epochTime = timeClient.getEpochTime();
  char timeStr[9];
  sprintf(timeStr, "%02d:%02d:%02d", (epochTime % 86400L) / 3600, (epochTime % 3600) / 60, epochTime % 60);
  return String(timeStr);
}

void logEvent(String category, String message) {
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("[" + getTimestamp() + "] ");
  }
  Serial.print("[" + category + "] ");
  Serial.println(message);
}

// ================= ISR (INTERRUPT) =================
// Fungsi ini dipanggil otomatis saat PIN PIR berubah sinyal
void IRAM_ATTR pirISR() {
  motionTriggered = true;
  lastMotionTime = millis(); // Langsung reset timer di level hardware
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n--- SMART ROOM SYSTEM REBOOT ---");

  // 1. Init Pin
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_PIR, INPUT_PULLDOWN); // Pakai Pulldown agar tidak floating
  digitalWrite(PIN_RELAY, HIGH); // Default OFF (Relay Active LOW biasanya)

  // 2. Attach Interrupt - RISING (Saat mendeteksi gerakan awal)
  // Kita gunakan RISING agar setiap ada sinyal naik, timer reset.
  attachInterrupt(digitalPinToInterrupt(PIN_PIR), pirISR, RISING);
  logEvent("INIT", "PIR Sensor Ready (RISING Edge Mode)");

  // 3. Init Komponen Lain
  dht.begin();
  ac.begin();
  
  // 4. WiFi
  WiFi.begin(ssid, pass);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 20) {
    delay(500); Serial.print("."); retry++;
  }
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.config(BLYNK_AUTH_TOKEN);
    Blynk.connect();
    timeClient.begin();
    logEvent("NET", "Online Mode IP: " + WiFi.localIP().toString());
  } else {
    logEvent("NET", "Offline Mode");
  }

  // 5. Timer
  timer.setInterval(10000L, loggingRoutine); // Log suhu tiap 10 detik
  timer.setInterval(250L, logicRoutine);     // Cek logic PIR tiap 250ms
}

// ================= LOOP =================
void loop() {
  if (WiFi.status() == WL_CONNECTED) Blynk.run();
  timer.run();
}

// ================= LOGIC UTAMA (LOOPING) =================
void logicRoutine() {
  unsigned long currentMillis = millis();
  bool isPirHigh = digitalRead(PIN_PIR) == HIGH;

  // 1. LOGIC DETEKSI GERAKAN (Double Check: Interrupt + Polling)
  // Jika Interrupt terpanggil ATAU Pin sedang HIGH (orang masih joget)
  if (motionTriggered || isPirHigh) {
    lastMotionTime = currentMillis; // RESET TIMER KE 0
    motionTriggered = false;        // Reset flag interrupt
    
    // Debugging visual agar tau sensor "melihat" kita
    // Hanya print jika sebelumnya dianggap kosong agar serial tidak banjir
    if (!adaOrang) {
       logEvent("SENS", ">> Motion Detected! Timer Reset.");
    }
  }

  // 2. HITUNG STATUS OKUPANSI
  // Apakah selisih waktu sekarang dan gerak terakhir masih dalam batas timeout?
  bool statusSekarang = (currentMillis - lastMotionTime <= TIMEOUT_PIR);

  // Jika Status Berubah (Ada -> Kosong ATAU Kosong -> Ada)
  if (adaOrang != statusSekarang) {
    adaOrang = statusSekarang; // Update variabel global

    Serial.println("\n--------------------------------");
    if (adaOrang) {
      logEvent("ROOM", "STATUS: OCCUPIED (Orang Masuk/Gerak)");
      if (Blynk.connected()) Blynk.virtualWrite(V6, 1); // LED Blynk ON
      if (modeAuto) executeAuto(true);
    } else {
      logEvent("ROOM", "STATUS: EMPTY (Timeout " + String(TIMEOUT_PIR/1000) + "s)");
      if (Blynk.connected()) Blynk.virtualWrite(V6, 0); // LED Blynk OFF
      if (modeAuto) executeAuto(false);
    }
    Serial.println("--------------------------------\n");
  }
}

// ================= EKSEKUSI PERANGKAT =================
void executeAuto(bool active) {
  if (active) {
    controlLampu(true);
    controlAC(true, 23);
  } else {
    controlLampu(false);
    controlAC(false, 0);
  }
}

void controlLampu(bool nyala) {
  // Hanya eksekusi jika status berbeda (biar relay gak cetak-cetek)
  if (lampState != nyala) {
    lampState = nyala;
    digitalWrite(PIN_RELAY, nyala ? LOW : HIGH); // Asumsi Relay Active LOW
    logEvent("DEV", nyala ? "Lampu ON" : "Lampu OFF");
    if (Blynk.connected()) Blynk.virtualWrite(V0, nyala ? 1 : 0);
  }
}

void controlAC(bool nyala, int suhu) {
  // Logic AC: Kirim IR hanya jika state berubah atau suhu target berubah
  bool shouldSend = false;

  if (nyala && !acState) { // Mau nyala, sebelumnya mati
    ac.on(); ac.setFan(kMitsubishiHeavy88FanAuto);
    ac.setMode(kMitsubishiHeavyCool); ac.setTemp(suhu);
    shouldSend = true;
  } 
  else if (!nyala && acState) { // Mau mati, sebelumnya nyala
    ac.off();
    shouldSend = true;
  }
  else if (nyala && acState && ac.getTemp() != suhu) { // Ganti suhu
    ac.setTemp(suhu);
    shouldSend = true;
  }

  if (shouldSend) {
    ac.send();
    acState = nyala;
    logEvent("DEV", nyala ? "AC ON Temp: " + String(suhu) : "AC OFF");
    if (Blynk.connected()) Blynk.virtualWrite(V1, nyala ? 1 : 0);
  }
}

// ================= LOGGING SUHU =================
void loggingRoutine() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (!isnan(h) && !isnan(t)) {
    String logMsg = "Temp: " + String(t, 1) + "C | Hum: " + String(h, 0) + "%";
    // Tampilkan sisa waktu sebelum mati lampu (Countdown)
    if (adaOrang) {
      long timeLeft = (TIMEOUT_PIR - (millis() - lastMotionTime)) / 1000;
      logMsg += " | Timeout in: " + String(timeLeft) + "s";
    } else {
      logMsg += " | Room Empty";
    }
    logEvent("ENV", logMsg);

    if (Blynk.connected()) {
      Blynk.virtualWrite(V4, t);
      Blynk.virtualWrite(V5, h);
    }
  }
}

// ================= BLYNK CONTROL =================
BLYNK_WRITE(V0) {
  if (!modeAuto) controlLampu(param.asInt());
}
BLYNK_WRITE(V1) {
  if (!modeAuto) controlAC(param.asInt(), 23);
}
BLYNK_WRITE(V7) {
  modeAuto = param.asInt();
  logEvent("MODE", modeAuto ? "AUTO MODE ACTIVE" : "MANUAL MODE ACTIVE");
  // Saat pindah ke Auto, langsung cek kondisi
  if (modeAuto) executeAuto(adaOrang);
}