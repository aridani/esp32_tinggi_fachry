#include <WiFi.h>
#include <esp_now.h>

/* ===== PIN ULTRASONIK ===== */
#define TRIG 18
#define ECHO 19

/* ===== MAC ESP32 PENERIMA ===== */
uint8_t receiverMAC[] = {0xA8, 0x42, 0xE3, 0x4C, 0x27, 0xE8}; // ganti sesuai receiver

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
  Serial.print(" → ");
  Serial.println(status == ESP_OK ? "BERHASIL" : "GAGAL");
}

/* ===== SETUP ===== */
void setup()
{
  Serial.begin(9600); // naikkan baud rate untuk debug lebih cepat
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  WiFi.mode(WIFI_STA); // wajib STA untuk ESP-NOW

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
    peerInfo.channel = 1; // 0 = gunakan channel STA saat ini
    peerInfo.encrypt = false;
    Serial.print("Sender channel: ");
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

  // Debug: tampilkan channel & MAC sender

  if (jarak > 0 && jarak < 250)
  { // filter data valid
    data.jarak = jarak;

    esp_err_t result = esp_now_send(receiverMAC, (uint8_t *)&data, sizeof(data));

    // Serial.print("Kirim tinggi: ");
    // Serial.print(jarak);
    // Serial.print(" cm → ");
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
      Serial.println("GAGAL: Peer tidak ditemukan");
      break;
    default:
      Serial.printf("GAGAL: Error code %d\n", result);
      break;
    }
    if (result == ESP_OK)
    {
      Serial.println("OK");
    }
    else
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

  delay(1000); // delay 1 detik
}
