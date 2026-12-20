from flask import Flask, request, jsonify, send_from_directory
import os
from datetime import datetime
import numpy as np
from PIL import Image
from google import genai
import threading
import time
import requests  # Blynk API'sine veri göndermek için eklendi
import urllib.parse

try:
    from dotenv import load_dotenv  # .env dosyasındaki ayarları yükler
    load_dotenv()
except ImportError:
    pass

app = Flask(__name__)
app.config['MAX_CONTENT_LENGTH'] = 16 * 1024 * 1024  # 16MB

# ---------------- CONFIG ----------------
DESKTOP_PATH = os.getenv("PLANTCARE_DATA_DIR", os.path.join(os.path.expanduser("~"), "Desktop"))
os.makedirs(DESKTOP_PATH, exist_ok=True)
LOG_FILE_PATH = os.path.join(DESKTOP_PATH, "sensor_verileri.txt")

# --- BLYNK AYARLARI (.env dosyasından okunur, bkz. .env.example) ---
BLYNK_AUTH_TOKEN = os.getenv("BLYNK_AUTH_TOKEN", "")
FLASK_SERVER_URL = os.getenv("FLASK_SERVER_URL", "http://127.0.0.1:5000")

# ---------------- GEMINI ----------------
GEMINI_API_KEY = os.getenv("GEMINI_API_KEY", "")
client = genai.Client(api_key=GEMINI_API_KEY)

# ---------------- THREAD LIMIT ----------------
thread_lock = threading.BoundedSemaphore(2)

# ---------------- BLYNK API ERİŞİMİ ----------------
def blynk_veri_gonder(pin, deger):
    try:
        import urllib.parse  # Hatayı önlemek için doğrudan fonksiyon içinde import ediyoruz
        
        if pin.lower() == "v4":
            guvenli_deger = urllib.parse.quote(str(deger))
            url = f"https://blynk.cloud/external/api/update?token={BLYNK_AUTH_TOKEN}&v4=1&urls={guvenli_deger}"
        elif pin.lower() == "v5":
            terminal_metni = f"\n>>> AI RAPORU:\n{deger}\n----------------\n"
            guvenli_deger = urllib.parse.quote(terminal_metni)
            url = f"https://blynk.cloud/external/api/update?token={BLYNK_AUTH_TOKEN}&v5={guvenli_deger}"
        else:
            guvenli_deger = urllib.parse.quote(str(deger))
            url = f"https://blynk.cloud/external/api/update?token={BLYNK_AUTH_TOKEN}&{pin}={guvenli_deger}"
            
        response = requests.get(url, timeout=5)
        if response.status_code == 200:
            print(f"[BLYNK API] {pin} başarıyla güncellendi.")
        else:
            print(f"[BLYNK API HATA] {pin} Gönderilemedi. Kod: {response.status_code}")
    except Exception as e:
        print(f"[BLYNK API ERROR] {e}")
# ---------------- GEMINI RETRY WRAPPER ----------------
def gemini_generate(prompt, img):
    for i in range(3):
        try:
            response = client.models.generate_content(
                model="gemini-2.5-flash",
                contents=[prompt, img]
            )
            return response.text
        except Exception as e:
            print(f"[GEMINI RETRY {i+1}] Hata: {e}")
            time.sleep(2 ** i)
    return "AI analiz başarısız oldu."

# ---------------- BACKGROUND ANALYSIS ----------------
def arka_plan_gemini_analizi(filepath, filename, timestamp_str, sicaklik, nem, toprak_nemi, ldr_isik):
    with thread_lock:
        try:
            print(f"[AI] Analiz başladı: {filename}")
            img = Image.open(filepath)

            prompt = f"""
Sen bir botanik uzmanısın.
Sensör verileri:
- Sıcaklık: {sicaklik} °C
- Nem: %{nem}
- Toprak Nemi: {toprak_nemi}
- Işık: {ldr_isik}

Görev:
1. Bitki türü, 2. Sağlık durumu, 3. Çevresel etkiler, 4. Bakım önerisi.
Kural: Maksimum 4-5 kısa cümle halinde tek bir paragraf yaz. Çok uzun olmasın.
"""
            ai_output = gemini_generate(prompt, img)

            print("\n" + "="*50)
            print(f"[{timestamp_str}] AI RAPOR")
            print(ai_output)
            print("="*50 + "\n")

            # --- 1. BLYNK'E YAPAY ZEKA METNİNİ GÖNDER (V5) ---
            # Blynk widget'ı düzgün gösterilsin diye satır başlarını temizliyoruz
            temiz_blynk_metni = ai_output.replace("\n", " ").replace("\r", "")
            blynk_veri_gonder("v5", temiz_blynk_metni)

            # --- 2. BLYNK'E FOTOĞRAF LİNKİNİ GÖNDER (V4) ---
            # Blynk Image Gallery, fotoğrafı çekebilmek için bir URL'e ihtiyaç duyar.
            # Flask üzerinden bu resme erişebileceği linki yolluyoruz:
            foto_url = f"{FLASK_SERVER_URL}/get_image/{filename}"
            blynk_veri_gonder("v4", foto_url)

            # Log dosyasına kaydet
            clean_log = ai_output.replace("\n", " ").replace("|", "-")
            with open(LOG_FILE_PATH, "a", encoding="utf-8") as f:
                f.write(f"{timestamp_str} | {filename} | {sicaklik}C | %{nem} | {toprak_nemi} | {ldr_isik} | {clean_log}\n")
                
        except Exception as e:
            print(f"[AI ERROR] {e}")

# ---------------- UPLOAD ENDPOINT ----------------
@app.route('/upload', methods=['POST'])
def upload_file():
    try:
        sicaklik = request.form.get('temperature', '0')
        nem = request.form.get('humidity', '0')
        toprak_nemi = request.form.get('soil', '0')
        ldr_isik = request.form.get('ldr', '0')

        file = request.files.get('image')
        if not file:
            return jsonify({"error": "image missing"}), 400

        timestamp_str = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

        file_bytes = file.read()
        raw = np.frombuffer(file_bytes, dtype=np.uint8)

        # RGB565 Çözümlemesi
        hi = raw[0::2].astype(np.uint16)
        lo = raw[1::2].astype(np.uint16)
        rgb565 = (hi << 8) | lo
        rgb565 = rgb565.reshape((240, 320))

        r = ((rgb565 >> 11) & 0x1F) * 255 // 31
        g = ((rgb565 >> 5) & 0x3F) * 255 // 63
        b = (rgb565 & 0x1F) * 255 // 31

        img = Image.fromarray(np.dstack((r, g, b)).astype(np.uint8))
        
        filename = f"esp32_{datetime.now().strftime('%Y%m%d_%H%M%S')}.jpg"
        filepath = os.path.join(DESKTOP_PATH, filename)
        img.save(filepath)

        print(f"[OK] Image saved: {filename}")

        threading.Thread(
            target=arka_plan_gemini_analizi,
            args=(filepath, filename, timestamp_str, sicaklik, nem, toprak_nemi, ldr_isik)
        ).start()

        return jsonify({"status": "ok"}), 200

    except Exception as e:
        return jsonify({"error": str(e)}), 500

# ---- BLYNK'İN FOTOĞRAFI ÇEKEBİLMESİ İÇİN YENİ ENDPOINT ----
@app.route('/get_image/<filename>', methods=['GET'])
def get_image(filename):
    # Masaüstündeki resimleri dış dünyaya (Blynk'e) açan güvenli kapı
    return send_from_directory(DESKTOP_PATH, filename)

# ---------------- RUN ----------------
if __name__ == '__main__':
    # Flask yerel ağdaki cihazlara (Blynk'e) açık olmalı
    app.run(host='0.0.0.0', port=5000, debug=os.getenv("FLASK_DEBUG", "0") == "1")