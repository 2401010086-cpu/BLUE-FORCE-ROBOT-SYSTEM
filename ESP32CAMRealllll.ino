#include "esp_camera.h"
#include "esp_http_server.h"
#include <WiFi.h>
#include <stdlib.h>

const char* ssid = "BLUE_FORCE_CAM";
const char* password = "blueFSR21";

#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22
#define LED_FLASH_PIN      4

#define STREAM_BOUNDARY "123456789000000000000987654321"
static const char* STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" STREAM_BOUNDARY;
static const char* STREAM_PART_HEADER = "\r\n--" STREAM_BOUNDARY "\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

httpd_handle_t webServer = NULL;
httpd_handle_t streamServer = NULL;
bool flashAktif = false;

int brightnessKamera = -1;

static esp_err_t indexHandler(httpd_req_t *req) {
  const char* halamanHtml = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32-CAM Live</title>

<style>
  * {
    box-sizing: border-box;
  }

  html, body {
    width: 100%;
    height: 100%;
    margin: 0;
  }

  body {
    font-family: sans-serif;
    text-align: center;
    background: #121212;
    color: white;
    padding: 12px;
    overflow: auto;
  }

  h3 {
    margin: 8px 0 12px;
    font-size: 20px;
  }

  #videoStream {
    display: block;
    width: 100%;
    max-width: 900px;
    max-height: 70vh;
    object-fit: contain;
    margin: auto;
    border-radius: 10px;
    border: 2px solid #333;
    background: #000;
  }

  #status {
    font-size: 13px;
    color: #aaa;
    margin-top: 8px;
  }

  button {
    margin-top: 10px;
    padding: 10px 22px;
    font-size: 15px;
    border: none;
    border-radius: 6px;
    background: #007bff;
    color: white;
  }

  .control-panel {
    width: 100%;
    max-width: 500px;
    margin: 15px auto;
    padding: 15px;
    background: #1e1e1e;
    border-radius: 10px;
  }

  .control-panel label {
    display: block;
    font-size: 14px;
    margin-bottom: 12px;
  }

  #brightness {
    width: 100%;
    cursor: pointer;
    accent-color: #007bff;
  }

  .brightness-label {
    display: flex;
    justify-content: space-between;
    color: #aaa;
    font-size: 12px;
    margin-top: 5px;
  }

  @media screen and (orientation: landscape) {
    body {
      padding: 5px 12px;
    }

    h3 {
      font-size: 16px;
      margin: 4px 0 6px;
    }

    #videoStream {
      width: auto;
      height: 76vh;
      max-width: 94vw;
      max-height: 76vh;
    }

    #status {
      margin-top: 3px;
    }

    button {
      margin-top: 5px;
      padding: 7px 18px;
    }
  }
</style>
</head>
<body>
  <h3>Monitoring ESP32-Cam AeroGaruda</h3>
  <img id="videoStream" alt="Memuat stream kamera..." />
<div id="status">Menghubungkan ke stream kamera...</div>

<div class="control-panel">
  <label for="brightness">
    Kecerahan Kamera:
    <span id="brightnessValue">-1</span>
  </label>

  <input
    type="range"
    id="brightness"
    min="-2"
    max="2"
    step="1"
    value="-1"
  >

  <div class="brightness-label">
    <span>Gelap</span>
    <span>Terang</span>
  </div>

  <button onclick="fetch('/flash')">
    Toggle Lampu Flash
  </button>
</div>
  <script>
    const img = document.getElementById('videoStream');
    const statusText = document.getElementById('status');
    const streamUrl = 'http://' + window.location.hostname + ':81/stream';

    function muatStream() {
      img.src = streamUrl + '?t=' + Date.now();
    }

    img.onload = () => { statusText.innerText = 'Stream aktif'; statusText.style.color = '#4caf50'; };
    img.onerror = () => {
      statusText.innerText = 'Stream terputus, menghubungkan ulang...';
      statusText.style.color = '#ff9800';
      setTimeout(muatStream, 1500);
    };
const brightnessSlider =
  document.getElementById('brightness');

const brightnessValue =
  document.getElementById('brightnessValue');

brightnessSlider.addEventListener('input', function() {
  const value = this.value;

  brightnessValue.innerText = value;

  fetch('/brightness?value=' + value)
    .then(response => response.text())
    .then(data => {
      console.log('Brightness:', data);
    })
    .catch(error => {
      console.log('Brightness error:', error);
    });
});
    muatStream();
  </script>
</body>
</html>
)rawliteral";

  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, halamanHtml, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t streamHandler(httpd_req_t *req) {
  camera_fb_t *fb = NULL;
  esp_err_t res = ESP_OK;
  char partBuf[128];

  res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  while (true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }

    size_t hlen = snprintf(partBuf, sizeof(partBuf), STREAM_PART_HEADER, fb->len);
    res = httpd_resp_send_chunk(req, partBuf, hlen);
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
    }
    esp_camera_fb_return(fb);

    if (res != ESP_OK) break;
    vTaskDelay(pdMS_TO_TICKS(15));
  }

  return res;
}

static esp_err_t flashHandler(httpd_req_t *req) {
  flashAktif = !flashAktif;
  digitalWrite(LED_FLASH_PIN, flashAktif ? HIGH : LOW);
  httpd_resp_set_type(req, "text/plain");
  return httpd_resp_send(req, flashAktif ? "ON" : "OFF", HTTPD_RESP_USE_STRLEN);
}
static esp_err_t brightnessHandler(httpd_req_t *req) {
  char query[32];
  char valueStr[8];

  if (httpd_req_get_url_query_str(
        req, query, sizeof(query)) != ESP_OK) {
    return httpd_resp_send_err(
      req, HTTPD_400_BAD_REQUEST, "Missing value");
  }

  if (httpd_query_key_value(
        query, "value", valueStr,
        sizeof(valueStr)) != ESP_OK) {
    return httpd_resp_send_err(
      req, HTTPD_400_BAD_REQUEST, "Invalid value");
  }

  int value = atoi(valueStr);

  if (value < -2 || value > 2) {
    return httpd_resp_send_err(
      req, HTTPD_400_BAD_REQUEST, "Out of range");
  }

  sensor_t *s = esp_camera_sensor_get();

  if (s == NULL) {
    return httpd_resp_send_err(
      req, HTTPD_500_INTERNAL_SERVER_ERROR,
      "Camera sensor unavailable");
  }

  s->set_brightness(s, value);

  brightnessKamera = value;

  Serial.print("BRIGHTNESS KAMERA: ");
  Serial.println(brightnessKamera);

  String response = "Brightness: " +
                    String(brightnessKamera);

  httpd_resp_set_type(req, "text/plain");

  return httpd_resp_send(
    req, response.c_str(), HTTPD_RESP_USE_STRLEN);
}

void mulaiServerKamera() {
  httpd_config_t configWeb = HTTPD_DEFAULT_CONFIG();
  configWeb.server_port = 80;
  configWeb.max_open_sockets = 3;
  httpd_uri_t uriIndex = { .uri = "/",      .method = HTTP_GET, .handler = indexHandler, .user_ctx = NULL };
  httpd_uri_t uriFlash = { .uri = "/flash", .method = HTTP_GET, .handler = flashHandler, .user_ctx = NULL };
httpd_uri_t uriBrightness = {
  .uri = "/brightness",
  .method = HTTP_GET,
  .handler = brightnessHandler,
  .user_ctx = NULL
};
if (httpd_start(&webServer, &configWeb) == ESP_OK) {
  httpd_register_uri_handler(webServer, &uriIndex);
  httpd_register_uri_handler(webServer, &uriFlash);
  httpd_register_uri_handler(webServer, &uriBrightness);
}

  httpd_config_t configStream = HTTPD_DEFAULT_CONFIG();
  configStream.server_port = 81;
  configStream.ctrl_port = 32769;
  configStream.max_open_sockets = 3;
  configStream.core_id = 1;
  httpd_uri_t uriStream = { .uri = "/stream", .method = HTTP_GET, .handler = streamHandler, .user_ctx = NULL };

  if (httpd_start(&streamServer, &configStream) == ESP_OK) {
    httpd_register_uri_handler(streamServer, &uriStream);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_FLASH_PIN, OUTPUT);
  digitalWrite(LED_FLASH_PIN, LOW);

WiFi.mode(WIFI_AP);
WiFi.setSleep(false);

delay(500);

bool apStarted = WiFi.softAP(ssid, password, 1, 0, 2);

if (apStarted) {
  Serial.println();
  Serial.println("================================");
  Serial.println("BLUE FORCE CAMERA WIFI AKTIF");
  Serial.print("SSID: ");
  Serial.println(ssid);
  Serial.print("PASSWORD: ");
  Serial.println(password);
  Serial.print("IP ADDRESS: ");
  Serial.println(WiFi.softAPIP());
  Serial.println("================================");
} else {
  Serial.println("[GAGAL] WIFI ACCESS POINT");
}

WiFi.setTxPower(WIFI_POWER_15dBm);
camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 16000000; 
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;

  if (psramFound()) {
    config.frame_size   = FRAMESIZE_CIF;
    config.jpeg_quality = 15;
    config.fb_count     = 2;
  } else {
    config.frame_size   = FRAMESIZE_QVGA;
    config.jpeg_quality = 16;
    config.fb_count     = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[GAGAL] Inisialisasi kamera error: 0x%x\n", err);
    return;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s != NULL) {

s->set_brightness(s, -1);
s->set_contrast(s, 1);
s->set_saturation(s, 1);

s->set_whitebal(s, 1);
s->set_awb_gain(s, 1);

s->set_exposure_ctrl(s, 1);
s->set_aec2(s, 1);
s->set_ae_level(s, 0);       

s->set_gain_ctrl(s, 1);        
s->set_gainceiling(s, (gainceiling_t)6);

s->set_vflip(s, 1);
s->set_hmirror(s, 0);
  }

  for (int i = 0; i < 3; i++) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
    delay(50);
  }

mulaiServerKamera();
}

void loop() {
  delay(1000);
}