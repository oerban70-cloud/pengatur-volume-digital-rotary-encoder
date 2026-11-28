# Pengatur Volume Digital — Rotary Encoder KY-040 + OLED SSD1306 + ESP32

Volume speaker loncat-loncat tiap ditekan tombolnya? Satu kenop putar
KY-040 mengaturnya halus sampai satu persen. Putar pelan naik 1 persen,
putar cepat naik 5 persen sekali detent, tekan kenopnya dan suara langsung
bisu — semuanya terbaca di layar OLED 128x64.

Video penjelasan (60 detik):
https://www.youtube.com/shorts/_iCuUj_O9bo

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| KY-040 | Rotary encoder + tombol tekan |
| OLED SSD1306 128x64 I2C (0x3C) | Tampil angka persen + bar + status MUTE |
| LED hijau + resistor 220 Ω | Menyala bila suara hidup |
| Adaptor USB 5V 2A | Catu daya |

## Wiring

| Dari | Ke |
|---|---|
| KY-040 CLK | GPIO32 (interupsi) |
| KY-040 DT | GPIO33 (arah putaran) |
| KY-040 SW | GPIO25 (tombol mute, aktif LOW) |
| KY-040 + | 3V3 ESP32 |
| KY-040 GND | GND |
| OLED SDA | GPIO21 |
| OLED SCL | GPIO22 |
| OLED VCC | 3V3 ESP32 |
| OLED GND | GND |
| LED hijau (anoda) | GPIO2 |
| LED hijau (katoda) | Resistor 220 Ω ke GND |
| Adaptor 5V | VIN ESP32 |
| Adaptor GND | GND |

## Cara kerja

KY-040 mengeluarkan dua sinyal quadrature (CLK dan DT). Saat CLK jatuh,
kondisi DT menunjukkan arah putaran: DT HIGH berarti putar searah jarum
jam (volume naik), DT LOW berarti berlawanan arah (volume turun). Putaran
dibaca lewat interupsi di kaki CLK supaya tidak ada detent yang terlewat
saat loop sedang menulis ke OLED.

Kecepatan putaran ikut dihitung: jeda antar detent di bawah 50 ms dianggap
putar cepat dan langkahnya jadi 5 persen, selebihnya 1 persen. Tombol SW
di kenop (aktif LOW, pull-up internal) membisukan dan menghidupkan lagi
suara; memutar kenop membatalkan mute. OLED menampilkan angka persen
besar, bar 0–100 persen, dan status MUTE. LED hijau menyala bila suara
hidup (volume di atas 0 dan tidak mute), padam bila mute atau volume 0.

Catatan: kalau arah putaran terbalik di perangkatmu (putar kanan malah
turun), balik kondisi DT di ISR `saatEncoderBerputar` — satu baris saja.

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
`PengaturVolumeDigitalRotaryEncoder/PengaturVolumeDigitalRotaryEncoder.ino`:

| Konstanta | Nilai | Keterangan |
|---|---|---|
| `PIN_ENC_CLK` / `PIN_ENC_DT` / `PIN_ENC_SW` | GPIO32 / GPIO33 / GPIO25 | Pin KY-040 |
| `PIN_LED` | GPIO2 | LED hijau, aktif HIGH |
| `PIN_OLED_SDA` / `PIN_OLED_SCL` | GPIO21 / GPIO22 | Bus I2C OLED |
| `ALAMAT_OLED` | 0x3C | Alamat I2C SSD1306 |
| `VOLUME_MINIMUM` / `VOLUME_MAKSIMUM` | 0 / 100 | Rentang volume, persen |
| `VOLUME_AWAL` | 50 | Volume saat dinyalakan, persen |
| `LANGKAH_PELAN` / `LANGKAH_CEPAT` | 1 / 5 | Langkah per detent, persen |
| `BATAS_CEPAT_MS` | 50 | Jeda detent di bawah ini = putar cepat, ms |
| `DEBOUNCE_TOMBOL_MS` | 250 | Jeda minimum antar tekan tombol, ms |

## Hasil compile (terverifikasi)

- Board: ESP32 Dev Module (ESP32 core 4.0.0)
- Arduino CLI 1.6.0, compile 28 Nov 2026
- Sketch: 329.753 byte (25% dari 1.310.720 byte)
- RAM (global): 25.296 byte (7% dari 327.680 byte)
- Library: Adafruit_SSD1306 2.5.17, Adafruit_GFX 1.13.0,
  Adafruit_BusIO 1.17.4, Adafruit_Unified_Sensor 1.1.15
  (tersedia di folder `libraries/`)

## Skema

![Skema](schematic.png)

## Lisensi

MIT — lihat file `LICENSE`.
