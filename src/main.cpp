#include <WiFi.h>
#include <esp_now.h>

/* ===== TAMBAHAN: WIFI AGAR CHANNEL SAMA ===== */
#define WIFI_SSID "UNPAMSERANG"
#define WIFI_PASS "123123123"

/* ===== PIN ULTRASONIK ===== */
#define TRIG 18
#define ECHO 19

/* ===== MAC ESP32 PENERIMA (BERAT) ===== */
// Pastikan ini adalah MAC Address milik ESP Berat!
uint8_t receiverMAC[] = {0xA8, 0x42, 0xE3, 0x4C, 0x27, 0xE8}; 

/* ===== STRUCT DATA ===== */
typedef struct
{
  float jarak; // tinggi badan (cm)
} DataKirim;

DataKirim data;

/* ===== ULTRASONIK ===== */
float bacaUltrasonik()
{
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  long durasi = pulseIn(ECHO, HIGH, 30000); // timeout 30ms
  if (durasi == 0)
    return -1; // tidak ada echo

  return durasi * 0.034 / 2; // cm
}

/* ===== CALLBACK PENGIRIMAN ===== */
void onDataSent(const uint8_t *mac_addr, esp_now_send_status_t status)
{
  Serial.print("Status kirim ke MAC: ");
  for (int i = 0; i < 6; i++)
  {
    Serial.printf("%02X", mac_addr[i]);
    if (i < 5)
      Serial.print(":");
  }
  Serial.print(" -> ");
  Serial.println(status == ESP_OK ? "BERHASIL" : "GAGAL");
}

/* ===== SETUP ===== */
void setup()
{
  Serial.begin(9600);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  WiFi.mode(WIFI_STA);
  
  // --- PERBAIKAN: Konek WiFi agar Channel Sinkron ---
  Serial.print("Menghubungkan ke WiFi untuk sinkronisasi channel");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Terhubung. Channel saat ini: " + String(WiFi.channel()));
  // ---------------------------------------------------

  // Inisialisasi ESP-NOW
  if (esp_now_init() != ESP_OK)
  {
    Serial.println("ESP-NOW INIT GAGAL");
    while (true)
      delay(1000);
  }
  else
  {
    Serial.println("ESP-NOW INIT BERHASIL");
    esp_now_register_send_cb(onDataSent);

    // Tambahkan peer receiver
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, receiverMAC, 6);
    
    // --- PERBAIKAN: Gunakan channel dari WiFi ---
    peerInfo.channel = WiFi.channel(); 
    // ------------------------------------------
    
    peerInfo.encrypt = false;
    Serial.print("Sender channel set to: ");
    Serial.println(peerInfo.channel);
    
    if (!esp_now_is_peer_exist(receiverMAC))
    {
      if (esp_now_add_peer(&peerInfo) != ESP_OK)
      {
        Serial.println("GAGAL MENAMBAH PEER");
        while (true)
          delay(1000);
      }
    }

    Serial.println("ESP32 ULTRASONIK READY");
  }
}

/* ===== LOOP ===== */
void loop()
{
  float jarak = bacaUltrasonik();

  if (jarak > 0 && jarak < 250)
  { // filter data valid
    data.jarak = jarak;

    esp_err_t result = esp_now_send(receiverMAC, (uint8_t *)&data, sizeof(data));

    switch (result)
    {
    case ESP_OK:
      Serial.println("OK");
      break;
    case ESP_ERR_ESPNOW_NOT_INIT:
      Serial.println("GAGAL: ESP-NOW belum di-inisialisasi");
      break;
    case ESP_ERR_ESPNOW_ARG:
      Serial.println("GAGAL: Argumen salah");
      break;
    case ESP_ERR_ESPNOW_NO_MEM:
      Serial.println("GAGAL: Tidak cukup memori");
      break;
    case ESP_ERR_ESPNOW_NOT_FOUND:
      Serial.println("GAGAL: Peer tidak ditemukan (Cek MAC Address)");
      break;
    default:
      Serial.printf("GAGAL: Error code %d\n", result);
      break;
    }
    
    if (result != ESP_OK)
    {
      Serial.println("GAGAL, coba kirim ulang dalam 500ms...");
      delay(500);
      esp_now_send(receiverMAC, (uint8_t *)&data, sizeof(data)); // kirim ulang
    }
  }
  else
  {
    Serial.println("Data ultrasonik tidak valid");
  }

  delay(1000); 
}