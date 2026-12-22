// XIAO ESP32S3 Sense - Mic Test FINAL
#include <Arduino.h>
#include <WiFi.h>
#include <driver/i2s.h>
#include <WebServer.h>

#include "secrets.h"  // defines WIFI_SSID / WIFI_PASSWORD (copy secrets.h.example, not committed)
const char *ssid = WIFI_SSID;
const char *password = WIFI_PASSWORD;

WebServer server(80);

void handleRoot() {
  server.send(200, "text/html", "<h1>MIC FINAL</h1><div id=l>0</div><script>setInterval(()=>fetch('/l').then(r=>r.text()).then(t=>document.getElementById('l').innerText=t),100)</script>");
}

void handleLevel() {
  int16_t s[128];
  size_t bytes = 0;
  i2s_read(I2S_NUM_0, s, sizeof(s), &bytes, 100);

  if (bytes == 0) {
    server.send(200, "text/plain", "0");
    return;
  }

  long sum = 0;
  int16_t maxVal = 0;
  int n = bytes / 2;
  for (int i = 0; i < n; i++) {
    int16_t val = abs((int)s[i]);
    sum += val;
    if (val > maxVal) maxVal = val;
  }
  int avg = sum / n;

  // I2S mic baseline is ~20,000. Variation is small (19k-21k = 2k range)
  // Subtract baseline, then scale
  int baseline = 19500;
  int signal = avg - baseline;
  if (signal < 0) signal = 0;

  // Scale 0-2000 to 0-50 (40 per level)
  int level = signal / 40;
  if (level > 50) level = 50;

  Serial.print("AVG="); Serial.print(avg);
  Serial.print(" SIG="); Serial.print(signal);
  Serial.print(" LVL="); Serial.println(level);

  server.send(200, "text/plain", String(level));
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("MIC FINAL v1");

  pinMode(21, OUTPUT);
  digitalWrite(21, HIGH);
  delay(100);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(300); Serial.print("."); }
  Serial.println("\nWIFI OK");

  // Correct PDM config for XIAO ESP32S3 Sense
  i2s_config_t cfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 44100,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = 0,
    .dma_buf_count = 4,
    .dma_buf_len = 128,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };

  // I2S pins (NOT PDM) - XIAO ESP32S3 Sense uses I2S for mic
  i2s_pin_config_t pin = {
    .bck_io_num = 42,
    .ws_io_num = 40,
    .data_out_num = -1,
    .data_in_num = 41
  };

  i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin);

  // Enable mic power
  pinMode(1, OUTPUT);  // USB UART pin - don't use
  digitalWrite(1, LOW);

  Serial.println("I2S init done");

  server.on("/", handleRoot);
  server.on("/l", handleLevel);
  server.begin();
  Serial.println(WiFi.localIP());
}

void loop() {
  server.handleClient();
}