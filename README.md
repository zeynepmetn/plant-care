# 🌱 PlantCare: IoT ve Yapay Zeka Tabanlı Bitki Hastalık Teşhis ve Tedavi Sistemi

PlantCare; ESP32-CAM ve çevresel sensörlerle bitkinin fotoğrafını ve ortam verilerini toplayan, bunları **Gemini 2.5** çok modlu yapay zeka modeliyle analiz ederek **botanik teşhis raporu** ve **anlık bakım/tedavi önerisi** üreten bir IoT sistemidir. Sonuçlar **Blynk** mobil uygulaması üzerinden kullanıcıya anlık olarak iletilir.

> Hitit Üniversitesi, Mühendislik Fakültesi, Bilgisayar Mühendisliği Bölümü proje çalışmasıdır.
> Proje posteri: [`docs/plantcare_poster.pdf`](docs/plantcare_poster.pdf)

---

## 📋 İçindekiler
- [Özellikler](#-özellikler)
- [Sistem Mimarisi](#-sistem-mimarisi)
- [Donanım](#-donanım)
- [Kullanılan Teknolojiler](#-kullanılan-teknolojiler)
- [Proje Yapısı](#-proje-yapısı)
- [Kurulum](#-kurulum)
- [Blynk Sanal Pinleri](#-blynk-sanal-pinleri)
- [Sunucu API'si](#-sunucu-apisi)
- [Kullanım Alanları](#-kullanım-alanları)
- [Gelecek Geliştirmeler](#-gelecek-geliştirmeler)
- [Ekip](#-ekip)

---

## ✨ Özellikler
- 🌡️ **Ortam sıcaklığı ve hava nemi** ölçümü (DHT22)
- 💧 **Toprak nemi** ölçümü (kök seviyesinde hidrasyon)
- ☀️ **Işık şiddeti** ölçümü (LDR)
- 📷 **Yaprak fotoğrafı** çekimi (ESP32-CAM, QVGA 320×240)
- 🤖 **Yapay zeka ile teşhis:** bitki türü, sağlık durumu, çevresel etkiler ve bakım önerisi
- 📱 **Mobil arayüz:** Blynk üzerinden canlı sensör verileri, AI raporu ve fotoğraf galerisi
- 🔘 **Manuel tetikleme:** Analiz, Blynk uygulamasındaki butona basılınca başlar (gereksiz API kullanımını önler)
- 📝 **Kayıt tutma:** Tüm ölçümler ve AI raporları `sensor_verileri.txt` dosyasına loglanır

---

## 🏗️ Sistem Mimarisi

```
┌──────────────┐   Wi-Fi / HTTP POST    ┌─────────────────────┐    API     ┌───────────────┐
│  ESP32-CAM   │ ─────────────────────► │  Flask Sunucusu     │ ─────────► │  Gemini 2.5   │
│ + DHT22      │  (fotoğraf + sensör)   │  (NumPy + Pillow)   │ ◄───────── │  Flash        │
│ + Toprak Nem │                        └─────────┬───────────┘  teşhis    └───────────────┘
│ + LDR        │                                  │ REST API (rapor + fotoğraf linki)
└──────┬───────┘                                  ▼
       │  sensör verileri (V0–V3)        ┌─────────────────────┐
       └───────────────────────────────► │    Blynk Cloud      │ ◄──► 📱 Blynk Mobil
                                         └─────────────────────┘
```

**Veri analiz ve teşhis akışı:**
1. **Ham veri edinimi:** ESP32, sensör verilerini okur ve yaprağın fotoğrafını çeker.
2. **Kablosuz iletişim:** Veriler Wi-Fi üzerinden Flask sunucusuna `multipart/form-data` olarak gönderilir.
3. **Sunucu ön işleme:** Kameradan gelen ham RGB565 görüntü NumPy ile çözülür, Pillow ile JPEG'e dönüştürülür.
4. **Çok modlu yapay zeka:** Görüntü ve sensör verileri Gemini 2.5 Flash modeline gönderilir; model teşhis ve bakım önerisi üretir.
5. **Bulut senkronizasyonu:** Teşhis metni ve fotoğraf bağlantısı Blynk Cloud'a yazılır.
6. **Mobil arayüz:** Kullanıcı sonuçları Blynk Mobile uygulamasında anlık olarak görür.

---

## 🔌 Donanım

| Bileşen | Görev | ESP32 Pini |
|---|---|---|
| ESP32-CAM (AI Thinker) | Görüntü yakalama + Wi-Fi | — |
| DHT22 | Hava sıcaklığı (°C) ve nemi (%) | GPIO 14 |
| Toprak Nem Sensörü | Toprak nemi (analog) | GPIO 12 |
| LDR | Işık şiddeti (analog) | GPIO 13 |
| USB-TTL Dönüştürücü | Kod yükleme, seri hata ayıklama (UART), güç | U0R / U0T |

> **Not:** ESP32'de ADC2 pinleri Wi-Fi açıkken kullanılamaz. Bu nedenle firmware, analog sensörleri okumadan önce Wi-Fi'yi kısa süreliğine kapatır, ardından yeniden bağlanır.

---

## 🛠️ Kullanılan Teknolojiler

| Katman | Teknoloji |
|---|---|
| Donanım / IDE | Arduino IDE, ESP32 Core (C++), UART |
| Sunucu | Python, Flask, NumPy, Pillow |
| Yapay Zeka | Google Gemini 2.5 Flash (`google-genai`) |
| Bulut & Mobil | Blynk Cloud, Blynk REST API, Blynk Mobile |

---

## 📁 Proje Yapısı

```
plant-care/
├── firmware/
│   └── plantcare/
│       ├── plantcare.ino         # Ana ESP32 programı (sensörler, kamera, Blynk, HTTP gönderimi)
│       ├── secrets.example.h     # Wi-Fi / Blynk bilgileri için şablon → secrets.h olarak kopyalayın
│       ├── board_config.h        # Kamera modeli seçimi (AI Thinker)
│       ├── camera_pins.h         # Kamera modellerine göre pin tanımları
│       ├── app_httpd.cpp         # ESP32 kamera web sunucusu (Espressif örneğinden)
│       ├── camera_index.h        # Kamera web arayüzü (Espressif örneğinden)
│       ├── partitions.csv        # Özel flash bölümleme tablosu
│       └── ci.yml                # Arduino CI derleme ayarları
├── server/
│   ├── app.py                    # Flask sunucusu + Gemini analizi + Blynk entegrasyonu
│   ├── requirements.txt          # Python bağımlılıkları
│   └── .env.example              # API anahtarları için şablon → .env olarak kopyalayın
├── docs/
│   └── plantcare_poster.pdf      # Proje posteri
└── README.md
```

---

## 🚀 Kurulum

### 1. Sunucu (Python / Flask)

```bash
cd server
python -m venv venv
source venv/bin/activate        # Windows: venv\Scripts\activate
pip install -r requirements.txt

cp .env.example .env            # Windows: copy .env.example .env
# .env dosyasını açıp GEMINI_API_KEY, BLYNK_AUTH_TOKEN ve FLASK_SERVER_URL değerlerini doldurun

python app.py
```

Sunucu `0.0.0.0:5000` adresinde çalışır. ESP32 ile aynı yerel ağda olmalıdır.

- Gemini API anahtarı: [Google AI Studio](https://aistudio.google.com/apikey)
- Blynk token: Blynk Console → Device → Device Info

### 2. Firmware (ESP32-CAM)

1. Arduino IDE'ye **ESP32 board paketini** (Espressif) kurun.
2. Kütüphaneleri yükleyin: **Blynk**, **DHT sensor library** (Adafruit), **Adafruit Unified Sensor**.
3. `firmware/plantcare/secrets.example.h` dosyasını **`secrets.h`** adıyla kopyalayın ve Wi-Fi adı/şifresi, sunucu IP'si ve Blynk token'ını girin.
4. `plantcare.ino` dosyasındaki `BLYNK_TEMPLATE_ID` değerini kendi Blynk şablonunuzla değiştirin.
5. Kart ayarları:
   - **Board:** AI Thinker ESP32-CAM
   - **Partition Scheme:** Custom (`partitions.csv`) veya en az 3 MB APP alanı olan bir şema
6. USB-TTL dönüştürücü ile bağlayın, **GPIO0'ı GND'ye** çekerek yükleme moduna alın ve kodu yükleyin.
7. GPIO0–GND bağlantısını çıkarıp kartı yeniden başlatın. Seri monitör: **115200 baud**.

---

## 📱 Blynk Sanal Pinleri

| Pin | Yön | İçerik | Önerilen Widget |
|---|---|---|---|
| V0 | ESP32 → Blynk | Sıcaklık (°C) | Gauge / Label |
| V1 | ESP32 → Blynk | Hava nemi (%) | Gauge / Label |
| V2 | ESP32 → Blynk | Işık (ham ADC) | Gauge / Label |
| V3 | ESP32 → Blynk | Toprak nemi (ham ADC) | Gauge / Label |
| V4 | Sunucu → Blynk | Son çekilen fotoğrafın URL'si | Image Gallery |
| V5 | Sunucu → Blynk | Yapay zeka teşhis raporu | Terminal |
| V6 | Blynk → ESP32 | Analizi başlatma butonu | Button (Push) |

---

## 🌐 Sunucu API'si

| Metot | Yol | Açıklama |
|---|---|---|
| `POST` | `/upload` | ESP32'den `multipart/form-data` alır: `temperature`, `humidity`, `soil`, `ldr`, `image` (320×240 ham RGB565). Görüntüyü kaydeder ve arka planda AI analizini başlatır. |
| `GET` | `/get_image/<dosya_adı>` | Kaydedilen fotoğrafı döndürür (Blynk Image Gallery için). |

---

## 🌍 Kullanım Alanları
- **Endüstriyel akıllı seralar:** Büyük ölçekli alanlarda az insan gücüyle otonom yönetim
- **Dikey tarım:** Şehir içi kapalı üretim ünitelerinde tam kontrollü bakım
- **Tohum gen bankaları:** Nadir ve endemik türlerin yaşam döngüsünün izlenmesi
- **Hobi bahçeciliği:** Evde uzman bitki bakım desteği

**Çözüm sunduğu sorunlar:** tarımsal ürün kayıpları (erken hastalık tespiti), bilinçsiz pestisit kullanımı, su israfı (toprak nemine göre sulama) ve iklim kaynaklı bitki stresi.

---

## 🔮 Gelecek Geliştirmeler
- **Edge AI:** İnternet olmayan arazilerde cihaz üzerinde çalışan sıkıştırılmış derin öğrenme modelleri
- **Otonom drone entegrasyonu:** Geniş tarlaların havadan çok sensörlü taranması
- **Robotik noktasal ilaçlama:** Hastalıklı yaprağa milimetrik dozda müdahale
- **Mikrobiyal yakıt hücreleri (MFC):** Topraktaki mikroorganizmalardan enerji üretimiyle enerji bağımsızlığı

---

## 👥 Ekip

| İsim | Rol |
|---|---|
| Zeynep METİN | Bilgisayar Mühendisliği |
| Sinem YILMAZ | Bilgisayar Mühendisliği |
| Sena MATUR | Bilgisayar Mühendisliği |
| Doç. Dr. Hakan KÖR | Proje Danışmanı |

**Hitit Üniversitesi, Mühendislik Fakültesi**

---

## ⚠️ Güvenlik Notu
API anahtarları, Blynk token'ı ve Wi-Fi şifresi bu repoda **bulunmaz**. Bunları yalnızca yerelde `server/.env` ve `firmware/plantcare/secrets.h` dosyalarında tutun; bu dosyalar `.gitignore` ile GitHub'a yüklenmez.
