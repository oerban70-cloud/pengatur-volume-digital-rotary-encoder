// Pengatur Volume Digital — rotary encoder KY-040 + OLED SSD1306 + ESP32
//
// Cara kerja:
//   Rotary encoder KY-040 mengeluarkan dua sinyal quadrature (CLK dan DT).
//   Saat CLK jatuh, kondisi DT menunjukkan arah putaran: DT HIGH berarti
//   putar searah jarum jam (volume naik), DT LOW berarti berlawanan arah
//   (volume turun). Putaran dibaca lewat interupsi di kaki CLK supaya tidak
//   ada detent yang terlewat saat loop sedang sibuk menulis ke OLED.
//   Putar pelan: langkah 1 persen. Putar cepat (jeda antar detent kurang
//   dari BATAS_CEPAT_MS): langkah 5 persen sekali detent.
//   Tekan kenop (tombol SW): mute/unmute. LED menyala bila suara hidup
//   (volume di atas 0 dan tidak mute), padam bila mute atau volume 0.
//   OLED 128x64 menampilkan angka persen besar, bar volume, dan status MUTE.
//
// Wiring:
//   KY-040 CLK -> GPIO32 (interupsi), DT -> GPIO33, SW -> GPIO25
//            (tombol aktif LOW, pull-up internal), + -> 3V3, GND -> GND
//   OLED SSD1306 I2C (0x3C): SDA -> GPIO21, SCL -> GPIO22,
//             VCC -> 3V3, GND -> GND
//   LED hijau: GPIO2 -> resistor 220 ohm -> GND (menyala bila suara hidup)
//
// Library yang dipakai (sudah terinstal di ~/Arduino/libraries):
//   Adafruit_SSD1306, Adafruit_GFX, Adafruit_BusIO, Adafruit_Unified_Sensor
// Board: ESP32 Dev Module (ESP32 core 4.0.0).

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- konfigurasi pin ----------------
const int PIN_ENC_CLK = 32;    // KY-040 CLK, dibaca lewat interupsi
const int PIN_ENC_DT = 33;     // KY-040 DT, menentukan arah putaran
const int PIN_ENC_SW = 25;     // KY-040 SW, tombol tekan aktif LOW
const int PIN_LED = 2;         // LED hijau, aktif HIGH
const int PIN_OLED_SDA = 21;   // bus I2C OLED
const int PIN_OLED_SCL = 22;   // bus I2C OLED

// ---------------- konfigurasi layar ----------------
const int OLED_LEBAR = 128;    // lebar OLED, piksel
const int OLED_TINGGI = 64;    // tinggi OLED, piksel
const int OLED_RESET = -1;     // OLED berbagi pin reset dengan ESP32
const uint8_t ALAMAT_OLED = 0x3C;  // alamat I2C SSD1306

// ---------------- konfigurasi volume ----------------
const int VOLUME_MINIMUM = 0;    // volume terendah, persen
const int VOLUME_MAKSIMUM = 100; // volume tertinggi, persen
const int VOLUME_AWAL = 50;      // volume saat alat dinyalakan, persen
const int LANGKAH_PELAN = 1;     // langkah per detent saat putar pelan
const int LANGKAH_CEPAT = 5;     // langkah per detent saat putar cepat
const int BATAS_CEPAT_MS = 50;   // jeda antar detent di bawah ini = cepat
const int DEBOUNCE_TOMBOL_MS = 250;  // jeda minimum antar tekan tombol, ms
const int JEDA_LOOP_MS = 20;     // jeda antar putaran loop utama, ms

// Arah putaran dari interupsi: +1 naik, -1 turun, 0 belum ada putaran.
// volatile karena ditulis di ISR dan dibaca di loop utama.
volatile int arahPutaran = 0;
volatile unsigned long waktuPutaranMs = 0;

int volumeSaatIni = VOLUME_AWAL;
bool suaraBisu = false;
unsigned long waktuPutaranTerakhirMs = 0;
unsigned long waktuTekanTerakhirMs = 0;
int statusTombolTerakhir = HIGH;

Adafruit_SSD1306 layar(OLED_LEBAR, OLED_TINGGI, &Wire, OLED_RESET);

// ---------------- interupsi encoder (jalan di tiap detent) ----------------
// Dipanggil saat CLK jatuh. DT HIGH = searah jarum jam (naik),
// DT LOW = berlawanan arah (turun). Hanya mencatat arah dan waktu;
// pengolahan volume dilakukan di loop utama supaya ISR tetap pendek.
void IRAM_ATTR saatEncoderBerputar() {
  arahPutaran = digitalRead(PIN_ENC_DT) == HIGH ? 1 : -1;
  waktuPutaranMs = millis();
}

// ---------------- terapkan satu detent putaran ke volume ----------------
void terapkanPutaran(int arah, unsigned long jedaMs) {
  int langkah = jedaMs < (unsigned long)BATAS_CEPAT_MS
                    ? LANGKAH_CEPAT
                    : LANGKAH_PELAN;
  volumeSaatIni += arah * langkah;
  if (volumeSaatIni < VOLUME_MINIMUM) {
    volumeSaatIni = VOLUME_MINIMUM;
  }
  if (volumeSaatIni > VOLUME_MAKSIMUM) {
    volumeSaatIni = VOLUME_MAKSIMUM;
  }
  // Memutar kenop membatalkan mute: suara kembali hidup.
  suaraBisu = false;
}

// ---------------- tangani tombol tekan (mute/unmute) ----------------
void tanganiTombol() {
  int statusTombol = digitalRead(PIN_ENC_SW);
  unsigned long sekarangMs = millis();
  if (statusTombol == LOW && statusTombolTerakhir == HIGH &&
      sekarangMs - waktuTekanTerakhirMs >= (unsigned long)DEBOUNCE_TOMBOL_MS) {
    suaraBisu = !suaraBisu;
    waktuTekanTerakhirMs = sekarangMs;
  }
  statusTombolTerakhir = statusTombol;
}

// ---------------- tampilkan volume di OLED ----------------
void tampilkanVolume() {
  int lebarBar = volumeSaatIni * (OLED_LEBAR - 4) / VOLUME_MAKSIMUM;

  layar.clearDisplay();
  layar.setTextColor(SSD1306_WHITE);

  layar.setTextSize(1);
  layar.setCursor(0, 0);
  layar.print("VOLUME");

  layar.setTextSize(3);
  layar.setCursor(0, 12);
  layar.print(volumeSaatIni);
  layar.setTextSize(1);
  layar.print(" %");

  // Bar volume 0-100 persen
  layar.drawRect(0, 44, OLED_LEBAR, 8, SSD1306_WHITE);
  layar.fillRect(2, 46, lebarBar, 4, SSD1306_WHITE);

  // Status mute di baris bawah
  layar.setTextSize(1);
  layar.setCursor(0, 56);
  if (suaraBisu) {
    layar.print("MUTE - tekan kenop");
  } else {
    layar.print("tekan kenop = mute");
  }

  layar.display();
}

// ---------------- LED menyala bila suara hidup ----------------
void perbaruiLed() {
  bool ledNyala = !suaraBisu && volumeSaatIni > VOLUME_MINIMUM;
  digitalWrite(PIN_LED, ledNyala ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);

  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK),
                  saatEncoderBerputar, FALLING);

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!layar.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED)) {
    Serial.println("OLED tidak ditemukan, periksa wiring I2C!");
    while (true) {
      delay(1000);
    }
  }
  layar.clearDisplay();
  layar.setTextSize(1);
  layar.setTextColor(SSD1306_WHITE);
  layar.setCursor(0, 20);
  layar.println("Pengatur Volume");
  layar.println("KY-040 + OLED");
  layar.display();
  delay(1500);

  tampilkanVolume();
  perbaruiLed();
  Serial.println("Pengatur volume digital siap.");
}

void loop() {
  // Konsumsi putaran yang dicatat ISR (sekali per detent).
  if (arahPutaran != 0) {
    unsigned long waktuIsr = waktuPutaranMs;
    int arah = arahPutaran;
    arahPutaran = 0;
    unsigned long jedaMs = waktuIsr - waktuPutaranTerakhirMs;
    waktuPutaranTerakhirMs = waktuIsr;
    terapkanPutaran(arah, jedaMs);
    tampilkanVolume();
    perbaruiLed();
    Serial.print("Volume: ");
    Serial.print(volumeSaatIni);
    Serial.println("%");
  }

  tanganiTombol();
  // Tampilkan ulang hanya bila status mute berubah (tombol ditekan).
  static bool bisuTerakhir = false;
  if (suaraBisu != bisuTerakhir) {
    bisuTerakhir = suaraBisu;
    tampilkanVolume();
    perbaruiLed();
    Serial.println(suaraBisu ? "MUTE" : "Suara hidup");
  }

  delay(JEDA_LOOP_MS);
}
