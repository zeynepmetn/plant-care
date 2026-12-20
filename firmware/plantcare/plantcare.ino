#define BLYNK_TEMPLATE_ID "TMPL6juCBrG9w"
#define BLYNK_TEMPLATE_NAME "PlantCare"
#include "secrets.h"  // WIFI_SSID, WIFI_PASSWORD, SERVER_IP, BLYNK_AUTH_TOKEN (bkz. secrets.example.h)

#include <Arduino.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include "esp_camera.h"
#include <DHT.h>
#include "board_config.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#define DHTPIN 14
#define DHTTYPE DHT22
#define SOIL_PIN 12  // Şemadaki GPIO12
#define LDR_PIN 13   // Şemadaki GPIO13

DHT dht(DHTPIN, DHTTYPE);

const char *ssid = WIFI_SSID;
const char *password = WIFI_PASSWORD;
const char *serverIP = SERVER_IP;
const int serverPort = 5000;

unsigned long last_ai_time = 0;
const unsigned long AI_INTERVAL = 10000; // Bekleme süresini manuel kullanım için kısalttık

// =====================
// MANUEL TETİK SİSTEMİ
// =====================
bool manuel_tetik = false;

// Blynk V6 Butonuna basıldığında bu fonksiyon çalışır
BLYNK_WRITE(V6) {
  int buton_durumu = param.asInt();
  if (buton_durumu == 1) {
    manuel_tetik = true;
    Serial.println("[BLYNK] Butona basildi! Kamera hazirlaniyor...");
  }
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Brownout kapat
  Serial.begin(115200);
  Serial.println("\n[BOOT] Akilli Bitki Sistemi - MANUEL MOD basliyor...");

  dht.begin();

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 10000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;

  if (esp_camera_init(&config) != ESP_OK) {
    Serial.println("[HATA] Kamera baslatilamadi!");
    return;
  }
  Serial.println("[OK] Kamera Hazir.");
}

void interneteBaglan() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.print("[WIFI] Baglaniyor");
    WiFi.begin(ssid, password);
    int deneme = 0;
    while (WiFi.status() != WL_CONNECTED && deneme < 20) {
      delay(500);
      Serial.print(".");
      deneme++;
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\n[WIFI] Baglandi.");
      Blynk.config(BLYNK_AUTH_TOKEN);
      Blynk.connect(4000);
    }
  }
}

void loop() {
  Serial.println("\n--- YENI DÖNGÜ (OKUMA BASLADI) ---");

  // 1. ADIM: ANALOG KİLİDİNİ AÇMAK İÇİN BAĞLANTIYI KES
  Blynk.disconnect();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(500); 

  // 2. ADIM: SENSÖRLERİ TERTEMİZ OKU
  int soil = analogRead(SOIL_PIN);
  int light = analogRead(LDR_PIN);
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();

  if (isnan(temp) || isnan(hum)) {
    temp = 0; hum = 0;
  }

  Serial.printf("[OKUNAN] Sicaklik: %.2f | Nem: %.2f | Toprak: %d | Isik: %d\n", temp, hum, soil, light);

  // 3. ADIM: VERİLERİ GÖNDERMEK İÇİN İNTERNETİ GERİ AÇ
  WiFi.mode(WIFI_STA);
  interneteBaglan();
  Blynk.run();
  
  // ÖNEMLİ: ESP32 offline iken butona basıldıysa sunucudan o bilgiyi zorla çeker
  Blynk.syncVirtual(V6); 

// Sunucudan buton durumunun gelmesi için sisteme 2.5 saniye zaman tanıyoruz
  for (int i = 0; i < 25; i++) {
    Blynk.run(); // Gelen cevabı arka planda yakalaması için sürekli çalıştırıyoruz
    delay(100);  
  }
  // 4. ADIM: BLYNK GÜNCELLE
  if (Blynk.connected()) {
    Blynk.virtualWrite(V0, temp);
    Blynk.virtualWrite(V1, hum);
    Blynk.virtualWrite(V2, light);
    Blynk.virtualWrite(V3, soil);
    Serial.println("[BLYNK] Veriler gonderildi.");
  }

  // 5. ADIM: MANUEL TETİK KONTROLÜ
  if (!manuel_tetik) {
    Serial.println("[AI] Butona basilmadi. Bekleniyor...");
    delay(4000); // Butonun tepkisel olması için döngü beklemesini çok kısa tuttuk
    return;
  }

  // 6. ADIM: COOLDOWN KONTROLÜ
  if (millis() - last_ai_time < AI_INTERVAL) {
    Serial.println("[AI] Sistem henuz hazir degil, lutfen biraz bekleyin.");
    manuel_tetik = false;
    Blynk.virtualWrite(V6, 0); // Butonu telefonda kapat
    delay(2000);
    return;
  }
  last_ai_time = millis();
// 7. ADIM: FOTOĞRAF ÇEK VE FLASK SUNUCUSUNA GÖNDER
  Serial.println("[KAMERA] Fotoğraf çekilmesi için güç dengeleniyor...");
  
  // WiFi akımının düşmesi ve voltajın kendine gelmesi için tam burada bekliyoruz:
  delay(1500); 

  Serial.println("[KAMERA] Deklanşöre basıldı, fotoğraf çekiliyor...");
  camera_fb_t *fb = esp_camera_fb_get();

  // Fotoğraf çekilemediyse hata kontrolü
  if (!fb) {
    Serial.println("[HATA] Kamera fotoğraf çekemedi!");
    manuel_tetik = false;
    Blynk.virtualWrite(V6, 0);
    delay(3000);
    return;
  }

  WiFiClient client;
  if (client.connect(serverIP, serverPort)) {
    String boundary = "----ESP32BOUNDARY";
    String body =
      "--" + boundary + "\r\n"
      "Content-Disposition: form-data; name=\"temperature\"\r\n\r\n" + String(temp) + "\r\n"
      "--" + boundary + "\r\n"
      "Content-Disposition: form-data; name=\"humidity\"\r\n\r\n" + String(hum) + "\r\n"
      "--" + boundary + "\r\n"
      "Content-Disposition: form-data; name=\"soil\"\r\n\r\n" + String(soil) + "\r\n"
      "--" + boundary + "\r\n"
      "Content-Disposition: form-data; name=\"ldr\"\r\n\r\n" + String(light) + "\r\n"
      "--" + boundary + "\r\n"
      "Content-Disposition: form-data; name=\"image\"; filename=\"plant.raw\"\r\n"
      "Content-Type: application/octet-stream\r\n\r\n";

    String end = "\r\n--" + boundary + "--\r\n";
    uint32_t contentLength = body.length() + fb->len + end.length();

    client.print("POST /upload HTTP/1.1\r\n");
    client.print("Host: " + String(serverIP) + "\r\n");
    client.print("Content-Length: " + String(contentLength) + "\r\n");
    client.print("Content-Type: multipart/form-data; boundary=" + boundary + "\r\n");
    client.print("Connection: close\r\n\r\n");
    client.print(body);

    uint8_t *image_buf = fb->buf;
    size_t image_len = fb->len;
    size_t chunk_size = 2048;

    for (size_t n = 0; n < image_len; n += chunk_size) {
      if (n + chunk_size < image_len) {
        client.write(image_buf, chunk_size);
      } else {
        client.write(image_buf, image_len - n);
      }
      image_buf += chunk_size;
    }
    client.print(end);

    Serial.println("[OK] Veri gönderildi, sunucudan cevap bekleniyor...");

    long timeoutTimer = millis();
    while (!client.available() && (millis() - timeoutTimer < 10000)) {
      delay(100);
    }

    Serial.println("--- SUNUCU CEVABI ---");
    while (client.available()) {
      Serial.print((char)client.read());
    }
    Serial.println("\n---------------------");
  } else {
    Serial.println("[HATA] Sunucuya baglanilamadi!");
  }

  esp_camera_fb_return(fb);
  client.stop();

  // 8. ADIM: İŞLEM BİTTİ, BUTONU SIFIRLA
  manuel_tetik = false;
  Blynk.virtualWrite(V6, 0); // Blynk'teki butonu otomatik "kapalı" hale getir
  Serial.println("[SLEEP] Islemler tamam. Yeni dongu icin bekleniyor...");
  delay(3000);
}