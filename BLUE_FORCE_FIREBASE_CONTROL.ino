  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <PubSubClient.h>
  #include <HTTPClient.h>
  #include <ArduinoJson.h>
  #include <Wire.h>
  #include <SPI.h>
  #include <SD.h>
  #include <ESP32Servo.h>
  #include <Adafruit_GFX.h>
  #include <Adafruit_SSD1306.h>
  #include <Adafruit_MLX90614.h>
  #include <RTClib.h>
  #include <time.h>
  #include <WiFiManager.h>

  const char* UBIDOTS_TOKEN = "BBUS-uEsmF2jRk9JEZBWmKcBtYu58nJaoKY";
  const char* UBIDOTS_DEVICE_LABEL = "esp32-monitoring";
  const char* MQTT_SERVER = "industrial.api.ubidots.com";
  const uint16_t MQTT_PORT = 1883;
  const float BATAS_SUHU_C = 45.0;

// AUTOMATIC HARDWARE RECOVERY
RTC_DATA_ATTR uint32_t recoveryMagic = 0;
RTC_DATA_ATTR uint8_t componentRecoveryCount = 0;

const uint32_t RECOVERY_MAGIC_VALUE = 0xB10F2026;
const unsigned long HARDWARE_CHECK_INTERVAL_MS = 500;
unsigned long lastHardwareCheck = 0; 
unsigned long hardwareHealthySince = 0;
const unsigned long HARDWARE_STABLE_TIME_MS = 30000;
  const char* FIREBASE_URL =
    "https://garudaoperationiot-default-rtdb.asia-southeast1.firebasedatabase.app/missions/team21.json";

  const char* TEAM_FIREBASE_HOST =
    "blue-force-control-default-rtdb.asia-southeast1.firebasedatabase.app";

  const char* FIREBASE_API_KEY =
    "AIzaSyC5r_vHxz2ipvanUxLV7NWnwAXRheQ_JM0";

  const char* ESP32_EMAIL =
    "isi email";

  const char* ESP32_PASSWORD =
    "isipw";

  const char* TEAM_COMMAND_PATH =
    "/robot_control/team21/commands.json";

  const char* TEAM_STATUS_PATH =
    "/robot_control/team21/status.json";

  WiFiClientSecure firebaseClient;
  String firebaseIdToken = "";
  String firebaseRefreshToken = "";

  WiFiClientSecure firebaseStreamClient;
  bool firebaseStreamConnected = false;
  bool sseFirstSnapshot = true;  
  unsigned long lastStreamAttempt = 0;
  unsigned long lastStreamActivity = 0;
  const unsigned long STREAM_RECONNECT_INTERVAL_MS = 5000;
  const unsigned long STREAM_TIMEOUT_MS = 45000;
  String sseEvent = "";
  String sseData = "";
  String sseLine = "";

  unsigned long lastCommandPoll = 0;
  unsigned long lastTokenRefresh = 0;

bool commandProcessing = false;

  const unsigned long COMMAND_POLL_INTERVAL_MS = 250;
  const unsigned long STATUS_UPDATE_INTERVAL_MS = 5000;
  unsigned long lastStatusUpdate = 0;
  const unsigned long TEAM_LOGIN_RETRY_MS = 10000;
  const unsigned long TEAM_TOKEN_REFRESH_MS = 3000000;

  unsigned long lastTeamLoginAttempt = 0;

unsigned long lastFirebaseSend = 0;
const unsigned long FIREBASE_INTERVAL_MS = 2500;
bool firebaseOK = false;
  bool teamFirebaseOK = false;
uint64_t lastCommandTimestamp = 0;

  const int SDA_PIN = 21;
  const int SCL_PIN = 22;

  const int OLED_ADDR = 0x3C;
  const int OLED_WIDTH = 128;
  const int OLED_HEIGHT = 64;

  const int SD_CS = 5;      
  const int SD_SCK = 18;
  const int SD_MISO = 19;
  const int SD_MOSI = 23;

  const int ENA = 32;
  const int IN1 = 27;
  const int IN2 = 26;
  const int IN3 = 16;
  const int IN4 = 17;
  const int ENB = 33;

  const int GRIPPER_PIN = 13;
  const int LIFT_PIN = 14;

  const int MOTOR_SPEED = 200;
  const unsigned long COMMAND_TIMEOUT_MS = 1500;
  const unsigned long SENSOR_INTERVAL_MS = 5000;
  const unsigned long OLED_INTERVAL_MS = 5000;
  const unsigned long LOG_INTERVAL_MS = 5000;
  const unsigned long UBIDOTS_INTERVAL_MS = 5000;
  const unsigned long MQTT_RETRY_INTERVAL_MS = 7000;
  const unsigned long WIFI_RETRY_INTERVAL_MS = 10000;

  const long GMT_OFFSET_SEC = 7L * 3600L; 
  char CSV_PATH[40] = "";

  int gripperAngle = 90;
  int liftAngle = 130;
  const int SERVO_STEP = 6;

  const int GRIPPER_MIN = 5;
  const int GRIPPER_MAX = 160;
  const int LIFT_MIN = 10;
  const int LIFT_MAX = 180;

  Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
  Adafruit_MLX90614 mlx;
  RTC_DS3231 rtc;
  Servo gripper;
  Servo lift;

  WiFiClient espClient;
  PubSubClient mqttClient(espClient);

  bool oledOK = false;
  bool mlxOK = false;
  bool rtcOK = false;
  bool rtcValid = false;
  bool sdOK = false;
  bool gripperOK = false;
  bool liftOK = false;
  bool wifiOK = false;
  bool mqttOK = false;

  float objectC = NAN;
  float ambientC = NAN;

  String motion = "stop";
  String lastError = "NONE";

  unsigned long lastHeartbeat = 0;
  unsigned long lastSensorRead = 0;
  unsigned long lastLogWrite = 0;
  unsigned long lastUbidotsPublish = 0;
  unsigned long lastMqttRetry = 0;
  unsigned long dataCount = 0;
  int logNumber = 0;

  void stopMotors();
  void fatalHalt(const String& step, const String& reason);
  void componentFault(const String& step, const String& reason);
bool checkI2CDevice(uint8_t address);
bool checkI2CDevice(uint8_t address) {

  Wire.beginTransmission(address);

  return Wire.endTransmission() == 0;
}
void checkHardwareHealth();
  void drive(int a, int b, int c, int d, const String& cmd);
  void showStatus(const String& title, const String& line1,
                  const String& line2 = "");
  void publishUbidots();
  bool loginTeamFirebase();
  bool refreshTeamFirebaseToken();
  bool readTeamFirebaseCommand();
  bool sendTeamFirebaseStatus();
  bool connectFirebaseStream();
  void processFirebaseStream();

  String twoDigits(int n) {
    return n < 10 ? "0" + String(n) : String(n);
  }

  String timestampNow() {
    if (!rtcOK || !rtcValid) return "INVALID";

    DateTime t = rtc.now();
    return String(t.year()) + "-" +
          twoDigits(t.month()) + "-" +
          twoDigits(t.day()) + " " +
          twoDigits(t.hour()) + ":" +
          twoDigits(t.minute()) + ":" +
          twoDigits(t.second());
  }


  bool loginTeamFirebase() {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("TEAM FIREBASE: WiFi disconnected");
      teamFirebaseOK = false;
      return false;
    }

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient https;

    String url =
      "https://identitytoolkit.googleapis.com/v1/"
      "accounts:signInWithPassword?key=" +
      String(FIREBASE_API_KEY);

    StaticJsonDocument<256> requestDoc;
    requestDoc["email"] = ESP32_EMAIL;
    requestDoc["password"] = ESP32_PASSWORD;
    requestDoc["returnSecureToken"] = true;

    String requestBody;
    serializeJson(requestDoc, requestBody);

    Serial.println("TEAM FIREBASE: Logging in...");

    if (!https.begin(client, url)) {
      Serial.println("TEAM FIREBASE: HTTPS begin failed");
      teamFirebaseOK = false;
      return false;
    }

    https.addHeader("Content-Type", "application/json");
    https.setTimeout(15000);

    int httpCode = https.POST(requestBody);
    String response = https.getString();

    if (httpCode == 200) {
      StaticJsonDocument<2048> responseDoc;
      DeserializationError error =
        deserializeJson(responseDoc, response);

      if (!error) {
        firebaseIdToken =
          responseDoc["idToken"].as<String>();

        firebaseRefreshToken =
          responseDoc["refreshToken"].as<String>();

        if (firebaseIdToken.length() > 0 &&
            firebaseRefreshToken.length() > 0) {

          lastTokenRefresh = millis();
          teamFirebaseOK = true;

          Serial.println("TEAM FIREBASE LOGIN: SUCCESS");
          https.end();
          return true;
        }
      }
    }

    Serial.print("TEAM FIREBASE LOGIN FAILED: ");
    Serial.println(httpCode);
    Serial.println(response);

    teamFirebaseOK = false;
    https.end();
    return false;
  }

  bool refreshTeamFirebaseToken() {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("TOKEN REFRESH: WiFi disconnected");
      teamFirebaseOK = false;
      return false;
    }

    if (firebaseRefreshToken.length() == 0) {
      Serial.println("TOKEN REFRESH: Refresh token missing");
      return loginTeamFirebase();
    }


    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient https;

    String url =
      "https://securetoken.googleapis.com/v1/token?key=" +
      String(FIREBASE_API_KEY);

    String requestBody =
      "grant_type=refresh_token&refresh_token=" +
      firebaseRefreshToken;

    if (!https.begin(client, url)) {
      Serial.println("TOKEN REFRESH: HTTPS begin failed");
      teamFirebaseOK = false;
      return false;
    }

    https.addHeader(
      "Content-Type",
      "application/x-www-form-urlencoded"
    );

    https.setTimeout(15000);

    Serial.println("TEAM FIREBASE: Refreshing token...");

    int httpCode = https.POST(requestBody);
    String response = https.getString();

    if (httpCode == 200) {
      StaticJsonDocument<2048> responseDoc;

      DeserializationError error =
        deserializeJson(responseDoc, response);

      if (!error) {
        String newIdToken =
          responseDoc["id_token"].as<String>();

        String newRefreshToken =
          responseDoc["refresh_token"].as<String>();

        if (newIdToken.length() > 0 &&
            newRefreshToken.length() > 0) {

          firebaseIdToken = newIdToken;
          firebaseRefreshToken = newRefreshToken;

          lastTokenRefresh = millis();
          teamFirebaseOK = true;

          Serial.println("TEAM FIREBASE TOKEN: REFRESH SUCCESS");

          https.end();
          return true;
        }
      }
    }

    Serial.print("TOKEN REFRESH FAILED: ");
    Serial.println(httpCode);
    Serial.println(response);

    teamFirebaseOK = false;
    https.end();

    return false;
  }

  bool readTeamFirebaseCommand() {
    if (WiFi.status() != WL_CONNECTED) {
      teamFirebaseOK = false;
      stopMotors();
      return false;
    }

    if (firebaseIdToken.length() == 0) {
      teamFirebaseOK = false;
      stopMotors();
      return false;
    }

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient https;

    String url =
      "https://" + String(TEAM_FIREBASE_HOST) +
      String(TEAM_COMMAND_PATH) +
      "?auth=" + firebaseIdToken;

    if (!https.begin(client, url)) {
      Serial.println("COMMAND: HTTPS begin failed");
      return false;
    }

  https.setTimeout(1000);
    int httpCode = https.GET();

    if (httpCode != 200) {
      Serial.print("COMMAND HTTP ERROR: ");
      Serial.println(httpCode);
      https.end();

      if (httpCode == 401 || httpCode == 403) {
        teamFirebaseOK = false;
      }

      stopMotors();
      return false;
    }

    String response = https.getString();
    https.end();

    StaticJsonDocument<1024> doc;

    DeserializationError error =
      deserializeJson(doc, response);

    if (error) {
      Serial.println("COMMAND JSON ERROR");
      stopMotors();
      return false;
    }

    if (doc.isNull()) {
      stopMotors();
      return true;
    }

  uint64_t commandTimestamp =
    doc["timestamp"] | (uint64_t)0;

    String action =
      doc["action"] | "stop";

    String servo =
      doc["servo"] | "";

    String servoAction =
      doc["servo_action"] | "";

  if (commandTimestamp == 0 ||
      commandTimestamp <= lastCommandTimestamp) {
    return true;
  }

    lastCommandTimestamp = commandTimestamp;
    if (action == "forward") {
      drive(LOW, HIGH, HIGH, LOW, "forward");
    }
    else if (action == "backward") {
      drive(HIGH, LOW, LOW, HIGH, "backward");
    }
    else if (action == "left") {
      drive(LOW, HIGH, LOW, HIGH, "left");
    }
    else if (action == "right") {
      drive(HIGH, LOW, HIGH, LOW, "right");
    }
    else if (action == "stop") {
      stopMotors();
      lastHeartbeat = 0;
    }

    else if (action == "servo") {
      stopMotors();

      if (servo == "gripper") {
        if (servoAction == "open") {
          gripperAngle -= SERVO_STEP;
        }
        else if (servoAction == "close") {
          gripperAngle += SERVO_STEP;
        }

        gripperAngle =
          constrain(gripperAngle, GRIPPER_MIN, GRIPPER_MAX);

        gripper.write(gripperAngle);
      }

      else if (servo == "lift") {
        if (servoAction == "up") {
          liftAngle += SERVO_STEP;
        }
        else if (servoAction == "down") {
          liftAngle -= SERVO_STEP;
        }

        liftAngle =
          constrain(liftAngle, LIFT_MIN, LIFT_MAX);

        lift.write(liftAngle);
      }
    }

    else {
      Serial.println("UNKNOWN COMMAND - MOTOR STOPPED");
      stopMotors();
    }

    Serial.print("FIREBASE COMMAND: ");
    Serial.println(action);

    return true;
  }

  bool sendTeamFirebaseStatus() {
    if (WiFi.status() != WL_CONNECTED ||
        firebaseIdToken.length() == 0) {
      teamFirebaseOK = false;
      return false;
    }

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient https;

    String url =
      "https://" + String(TEAM_FIREBASE_HOST) +
      String(TEAM_STATUS_PATH) +
      "?auth=" + firebaseIdToken;

    if (!https.begin(client, url)) {
      Serial.println("STATUS: HTTPS begin failed");
      return false;
    }

    StaticJsonDocument<512> doc;

    doc["connection"] = "online";
    doc["motor"] = motion;
    doc["gripper_angle"] = gripperAngle;
    doc["lift_angle"] = liftAngle;

    if (!isnan(objectC)) {
      doc["object_temp_c"] = objectC;
    }

    if (!isnan(ambientC)) {
      doc["ambient_temp_c"] = ambientC;
    }

    doc["rtc_valid"] = rtcValid;
    doc["sd_ok"] = sdOK;
    doc["mqtt_ok"] = mqttClient.connected();
    doc["data_count"] = dataCount;
    doc["last_update"] = millis();

    String payload;
    serializeJson(doc, payload);

    https.addHeader("Content-Type", "application/json");
    https.setTimeout(1000);

    int httpCode = https.PATCH(payload);

    if (httpCode >= 200 && httpCode < 300) {
      teamFirebaseOK = true;
      Serial.println("TEAM FIREBASE STATUS: UPDATED");
      https.end();
      return true;
    }

    Serial.print("STATUS UPDATE FAILED: ");
    Serial.println(httpCode);

    https.end();
    teamFirebaseOK = false;
    return false;
  }


bool clearProcessedCommand(uint64_t processedTimestamp) {
  if (WiFi.status() != WL_CONNECTED ||
      firebaseIdToken.length() == 0) {
    Serial.println("COMMAND CLEAR: WiFi/token unavailable");
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient https;

  String url =
    "https://" + String(TEAM_FIREBASE_HOST) +
    String(TEAM_COMMAND_PATH) +
    "?auth=" + firebaseIdToken;

  if (!https.begin(client, url)) {
    Serial.println("COMMAND CLEAR: HTTPS begin failed");
    return false;
  }

  https.setTimeout(2000);

  int code = https.GET();

  if (code != 200) {
    Serial.print("COMMAND CLEAR GET FAILED: ");
    Serial.println(code);
    https.end();
    return false;
  }

  String response = https.getString();

  StaticJsonDocument<512> doc;
  DeserializationError error = deserializeJson(doc, response);

  if (error) {
    Serial.println("COMMAND CLEAR: JSON error");
    https.end();
    return false;
  }

  uint64_t currentTimestamp =
    doc["timestamp"] | (uint64_t)0;

  if (currentTimestamp != processedTimestamp) {
    Serial.println("COMMAND CLEAR: Newer command detected, not deleted");
    https.end();
    return false;
  }

  https.end();

  WiFiClientSecure deleteClient;
  deleteClient.setInsecure();

  HTTPClient deleteHttp;

  if (!deleteHttp.begin(deleteClient, url)) {
    Serial.println("COMMAND CLEAR: DELETE begin failed");
    return false;
  }

  deleteHttp.addHeader("Content-Type", "application/json");
  deleteHttp.setTimeout(2000);

  int deleteCode = deleteHttp.sendRequest("DELETE");

  Serial.print("COMMAND CLEAR HTTP: ");
  Serial.println(deleteCode);

  bool success = deleteCode >= 200 && deleteCode < 300;

  if (success) {
    Serial.println("COMMAND CLEARED: SUCCESS");
  } else {
    Serial.println("COMMAND CLEARED: FAILED");
  }

  deleteHttp.end();
  deleteClient.stop();

  return success;
}

void executeFirebaseCommand(JsonObject command) {
  uint64_t commandTimestamp =
    command["timestamp"] | (uint64_t)0;

  if (commandTimestamp == 0 ||
      commandTimestamp <= lastCommandTimestamp) {
    Serial.println("COMMAND IGNORED: OLD OR INVALID");
    return;
  }

  commandProcessing = true;
  lastCommandTimestamp = commandTimestamp;

  String action = command["action"] | "stop";
  String servo = command["servo"] | "";
  String servoAction = command["servo_action"] | "";

  Serial.print("EXECUTING COMMAND: ");
  Serial.println(action);

  if (action == "forward") {
    drive(LOW, HIGH, HIGH, LOW, "forward");
  }
  else if (action == "backward") {
    drive(HIGH, LOW, LOW, HIGH, "backward");
  }
  else if (action == "left") {
    drive(LOW, HIGH, LOW, HIGH, "left");
  }
  else if (action == "right") {
    drive(HIGH, LOW, HIGH, LOW, "right");
  }
  else if (action == "stop") {
    stopMotors();
    lastHeartbeat = 0;
  }
  else if (action == "servo") {
    stopMotors();
    lastHeartbeat = 0;

    if (servo == "gripper") {
      if (servoAction == "open") gripperAngle -= SERVO_STEP;
      else if (servoAction == "close") gripperAngle += SERVO_STEP;

      gripperAngle = constrain(
        gripperAngle, GRIPPER_MIN, GRIPPER_MAX
      );

      gripper.write(gripperAngle);
    }
    else if (servo == "lift") {
      if (servoAction == "up") liftAngle += SERVO_STEP;
      else if (servoAction == "down") liftAngle -= SERVO_STEP;

      liftAngle = constrain(
        liftAngle, LIFT_MIN, LIFT_MAX
      );

      lift.write(liftAngle);
    }
  }
  else {
    Serial.println("UNKNOWN COMMAND");
    stopMotors();
    lastHeartbeat = 0;
  }

  commandProcessing = false;

  Serial.println("SYSTEM READY FOR NEXT COMMAND");
}


  bool connectFirebaseStream() {

    if (WiFi.status() != WL_CONNECTED ||
        firebaseIdToken.length() == 0) {
      Serial.println("SSE: WiFi or token unavailable");
      return false;
    }

    firebaseStreamClient.stop();
    firebaseStreamClient.setTimeout(1000);
    firebaseStreamClient.setInsecure();

    String host = TEAM_FIREBASE_HOST;

    String requestPath =
      String(TEAM_COMMAND_PATH) +
      "?auth=" + firebaseIdToken;

    for (int attempt = 0; attempt < 3; attempt++) {

      Serial.print("SSE connecting to: ");
      Serial.println(host);

  if (!firebaseStreamClient.connect(host.c_str(), 443)) {

    Serial.println("SSE: TLS CONNECTION FAILED");

    char tlsError[256];

    int errorCode = firebaseStreamClient.lastError(
        tlsError,
        sizeof(tlsError)
    );

    Serial.print("TLS ERROR CODE: ");
    Serial.println(errorCode);

    Serial.print("TLS ERROR DETAIL: ");
    Serial.println(tlsError);

    Serial.print("FREE HEAP: ");
    Serial.println(ESP.getFreeHeap());

    firebaseStreamConnected = false;
    return false;
}

      firebaseStreamClient.print(
        String("GET ") + requestPath + " HTTP/1.1\r\n"
      );

      firebaseStreamClient.print(
        String("Host: ") + host + "\r\n"
      );

      firebaseStreamClient.print(
        "Accept: text/event-stream\r\n"
      );

      firebaseStreamClient.print(
        "Cache-Control: no-cache\r\n"
      );

      firebaseStreamClient.print(
        "Connection: keep-alive\r\n\r\n"
      );

      String statusLine =
        firebaseStreamClient.readStringUntil('\n');

      statusLine.trim();

      Serial.print("SSE HTTP: ");
      Serial.println(statusLine);

      String location = "";

      while (firebaseStreamClient.connected()) {

        String header =
          firebaseStreamClient.readStringUntil('\n');

        header.trim();

        if (header.length() == 0) {
          break;
        }

        if (header.startsWith("Location:") ||
            header.startsWith("location:")) {
          location = header.substring(9);
          location.trim();
        }
      }

      if (statusLine.startsWith("HTTP/1.1 200") ||
          statusLine.startsWith("HTTP/1.0 200")) {

      firebaseStreamConnected = true;
      sseFirstSnapshot = true;
      sseEvent = "";
      sseData = "";
      lastStreamActivity = millis();
      return true;
      }

      if (statusLine.indexOf("307") >= 0 &&
          location.length() > 0) {

        Serial.println("SSE: Redirect detected");

        firebaseStreamClient.stop();

        if (!location.startsWith("https://")) {
          Serial.println("SSE: Unsupported redirect URL");
          firebaseStreamConnected = false;
          return false;
        }

        String redirect = location.substring(8);

        int slashPosition = redirect.indexOf('/');

        if (slashPosition < 0) {
          Serial.println("SSE: Invalid redirect path");
          firebaseStreamConnected = false;
          return false;
        }

        host = redirect.substring(0, slashPosition);
        requestPath = redirect.substring(slashPosition);

        Serial.print("SSE redirect host: ");
        Serial.println(host);

        continue;
      }

      Serial.println("SSE: HTTP response rejected");

      firebaseStreamClient.stop();
      firebaseStreamConnected = false;
      return false;
    }

    Serial.println("SSE: Maximum redirect attempts reached");

    firebaseStreamClient.stop();
    firebaseStreamConnected = false;

    return false;
  }


void processFirebaseStream() {

  if (!firebaseStreamConnected) return;

  if (!firebaseStreamClient.connected()) {
    firebaseStreamConnected = false;
    stopMotors();
    lastHeartbeat = 0;
    Serial.println("SSE: Connection lost");
    return;
  }

  if (millis() - lastStreamActivity > STREAM_TIMEOUT_MS) {
    Serial.println("SSE: Stream timeout");

    firebaseStreamClient.stop();
    firebaseStreamConnected = false;

    stopMotors();
    lastHeartbeat = 0;
    return;
  }

  while (firebaseStreamClient.available()) {

    char c = firebaseStreamClient.read();

    if (c == '\r') continue;

    if (c != '\n') {
      if (sseLine.length() < 1500) {
        sseLine += c;
      }
      continue;
    }

    String line = sseLine;
    sseLine = "";

    if (line.length() == 0) {

      if (sseData.length() > 0) {

        StaticJsonDocument<1536> eventDoc;

        DeserializationError error =
          deserializeJson(eventDoc, sseData);

        if (!error) {

          String eventPath =
            eventDoc["path"] | "";

          JsonVariant payload = eventDoc["data"];

if ((sseEvent == "put" || sseEvent == "patch") &&
    eventPath == "/") {

  if (payload.is<JsonObject>()) {

    JsonObject command = payload.as<JsonObject>();

    if (command.containsKey("action")) {

      uint64_t commandTimestamp =
        command["timestamp"] | (uint64_t)0;

      if (sseFirstSnapshot) {

        lastCommandTimestamp = commandTimestamp;
        sseFirstSnapshot = false;

        stopMotors();
        lastHeartbeat = 0;

        Serial.println("SSE: Initial snapshot ignored");
      }
else if (commandTimestamp > lastCommandTimestamp &&
         commandTimestamp > 0 &&
         !commandProcessing) {

  Serial.println("========== NEW COMMAND ==========");
  Serial.print("ACTION: ");
  Serial.println(command["action"].as<String>());

  Serial.print("TIMESTAMP: ");
  Serial.println((unsigned long long)commandTimestamp);

  Serial.println("=================================");

  executeFirebaseCommand(command);
}
    }
  }
  else if (sseFirstSnapshot) {

    sseFirstSnapshot = false;

    stopMotors();
    lastHeartbeat = 0;

    Serial.println("SSE: Empty initial snapshot");
  }
}

}
}

      sseEvent = "";
      sseData = "";
      lastStreamActivity = millis();

      continue;
    }

    if (line.startsWith("event:")) {
      sseEvent = line.substring(6);
      sseEvent.trim();
    }

    else if (line.startsWith("data:")) {

      String value = line.substring(5);
      value.trim();

      if (sseData.length() > 0) {
        sseData += "\n";
      }

      sseData += value;
    }

    lastStreamActivity = millis();
  }
}


void kirimDataFirebase() {
  float suhu = objectC;

  Serial.println();
  Serial.println("========== FIREBASE DOSEN ==========");
  Serial.print("SUHU OBJEK: ");
  Serial.println(suhu);

  // Kirim hanya jika suhu lebih dari 45 C
  if (isnan(suhu) || suhu <= BATAS_SUHU_C) {
    firebaseOK = false;
    Serial.println("SUHU BELUM LEBIH DARI 45 C");
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;

    if (!http.begin(FIREBASE_URL)) {
      firebaseOK = false;
      Serial.println("HTTP BEGIN GAGAL");
      return;
    }

    http.addHeader("Content-Type", "application/json");
    http.setTimeout(10000);

    // Kirim status hotspot dan suhu aktual sekaligus
    String jsonPayload =
      "{\"hotspot\":true,\"temperature\":" +
      String(suhu, 2) + "}";

    Serial.print("PAYLOAD: ");
    Serial.println(jsonPayload);

    int httpResponseCode = http.PATCH(jsonPayload);

    Serial.print("HTTP RESPONSE CODE: ");
    Serial.println(httpResponseCode);

    if (httpResponseCode > 0) {
      Serial.print("FIREBASE RESPONSE: ");
      Serial.println(http.getString());
    } else {
      Serial.print("HTTP ERROR: ");
      Serial.println(http.errorToString(httpResponseCode));
    }

    firebaseOK =
      (httpResponseCode >= 200 && httpResponseCode < 300);

    Serial.println(firebaseOK
      ? "FIREBASE DOSEN: BERHASIL"
      : "FIREBASE DOSEN: GAGAL");

    http.end();

  } else {
    firebaseOK = false;
    Serial.println("WIFI TIDAK TERHUBUNG");
  }

  Serial.println("====================================");
}



  void showStatus(const String& title, const String& line1,
                  const String& line2) {
    if (!oledOK) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("ROBOT CONTROLLER");
    display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
    display.setCursor(0, 16);
    display.println(title);
    display.setCursor(0, 32);
    display.println(line1);
    display.setCursor(0, 46);
    display.println(line2);
    display.display();
  }
  void componentFault(const String& step, const String& reason) {

  // Matikan motor terlebih dahulu
  stopMotors();

  lastHeartbeat = 0;

  lastError = step + ": " + reason;

  Serial.println();
  Serial.println("================================");
  Serial.println("HARDWARE COMPONENT FAILURE");
  Serial.print("COMPONENT: ");
  Serial.println(step);
  Serial.print("REASON: ");
  Serial.println(reason);
  Serial.println("MOTORS: STOPPED");
  Serial.println("================================");

  if (oledOK) {
    showStatus("COMPONENT ERROR", step, reason);
  }

  // Maksimal satu percobaan recovery sebelum
  // sistem berhasil menyelesaikan inisialisasi
  if (componentRecoveryCount < 1) {

    componentRecoveryCount++;

    Serial.println("AUTOMATIC RECOVERY STARTED");
    Serial.println("ESP32 RESTART IN 500 MS");

    delay(500);

    ESP.restart();

  } else {

    Serial.println("RECOVERY FAILED");
    Serial.println("SYSTEM HALTED FOR SAFETY");

    while (true) {
      stopMotors();
      delay(100);
    }
  }
}

  void fatalHalt(const String& step, const String& reason) {
    stopMotors();
    lastError = step + ": " + reason;

    Serial.println();
    Serial.println("================================");
    Serial.println("FATAL INITIALIZATION ERROR");
    Serial.print("STEP: ");
    Serial.println(step);
    Serial.print("REASON: ");
    Serial.println(reason);
    Serial.println("Startup halted. Later steps were NOT initialized.");
    Serial.println("Motors are disabled.");
    Serial.println("================================");

    showStatus("INIT FAILED", step, reason);

    while (true) {
      stopMotors();
      delay(250);
    }
  }
  void stopMotors() {
    analogWrite(ENA, 0);
    analogWrite(ENB, 0);
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
    motion = "stop";
  }

  void initSafeMotorPins() {
    pinMode(ENA, OUTPUT);
    pinMode(ENB, OUTPUT);
    pinMode(IN1, OUTPUT);
    pinMode(IN2, OUTPUT);
    pinMode(IN3, OUTPUT);
    pinMode(IN4, OUTPUT);
    stopMotors();
    Serial.println("[1/10] Motor outputs set SAFE: OK");
  }

  void drive(int a, int b, int c, int d, const String& cmd) {
    digitalWrite(IN1, a);
    digitalWrite(IN2, b);
    digitalWrite(IN3, c);
    digitalWrite(IN4, d);
    analogWrite(ENA, MOTOR_SPEED);
    analogWrite(ENB, MOTOR_SPEED);
    motion = cmd;
    lastHeartbeat = millis();
  }

  bool initOLED() {
    Wire.begin(SDA_PIN, SCL_PIN);

    if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
      return false;
    }

    oledOK = true;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("ROBOT CONTROLLER");
    display.println("Starting...");
    display.display();
    return true;
  }

  void updateOLED() {
    if (!oledOK) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);

    display.setCursor(16, 0);
    display.println("BLUE FORCE READY");
    display.drawLine(0, 9, 127, 9, SSD1306_WHITE);

    display.setCursor(0, 11);
    display.print("SUHU API : ");
    display.print(objectC, 1);
    display.println(" C");

    display.setCursor(0, 19);
    display.print("CUACA    : ");
    display.print(ambientC, 1);
    display.println(" C");

    display.setCursor(0, 27);
    display.print("DATA: ");
    display.println(dataCount);

    display.setCursor(0, 35);
    display.print("LOG: ");
    display.println(CSV_PATH + 1);

    display.setCursor(0, 43);
    if (rtcOK && rtcValid) {
      DateTime t = rtc.now();
      display.print(twoDigits(t.hour()));
      display.print(":");
      display.print(twoDigits(t.minute()));
      display.print(":");
      display.println(twoDigits(t.second()));
    } else {
      display.println("--:--:--");
    }

    display.setCursor(0, 51);
    if (WiFi.status() == WL_CONNECTED) {
      display.print(WiFi.localIP());
    } else {
      display.print("OFFLINE");
    }

    display.display();
  }
  bool initMLX() {
    if (!mlx.begin(0x5A, &Wire)) return false;

    float a = mlx.readAmbientTempC();
    float o = mlx.readObjectTempC();

    if (isnan(a) || isnan(o)) return false;

    ambientC = a;
    objectC = o;
    mlxOK = true;
    return true;
  }

  bool initRTC() {
    if (!rtc.begin()) return false;

    rtcOK = true;

    if (!rtc.lostPower()) {
      DateTime t = rtc.now();
      if (t.year() >= 2024) rtcValid = true;
    }

    return true;
  }

  bool syncRTCFromNTP() {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("NTP: WiFi disconnected");
      return false;
    }

    Serial.println("NTP: Starting time synchronization...");

    configTime(
      GMT_OFFSET_SEC,
      0,
      "pool.ntp.org",
      "time.google.com",
      "time.cloudflare.com"
    );

    struct tm ti;

    for (int attempt = 1; attempt <= 3; attempt++) {
      Serial.print("NTP attempt: ");
      Serial.println(attempt);

      if (getLocalTime(&ti, 15000)) {
        if (ti.tm_year >= (2024 - 1900)) {

          rtc.adjust(DateTime(
            ti.tm_year + 1900,
            ti.tm_mon + 1,
            ti.tm_mday,
            ti.tm_hour,
            ti.tm_min,
            ti.tm_sec
          ));

          rtcValid = true;

          Serial.println("NTP synchronization SUCCESS");
          Serial.println(timestampNow());

          return true;
        }
      }

      delay(1000);
    }

    Serial.println("NTP synchronization FAILED");
    return false;
  }
  bool initSD() {
    Serial.println("MicroSD: starting SPI...");
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

    Serial.println("MicroSD: calling SD.begin...");
    if (!SD.begin(SD_CS, SPI, 4000000)) {
      Serial.println("MicroSD ERROR: SD.begin() failed");
      return false;
    }

    Serial.println("MicroSD: SD.begin() OK");

    bool fileCreated = false;

    for (int n = 1; n <= 9999; n++) {

      snprintf(CSV_PATH, sizeof(CSV_PATH),
              "/robot_log_%03d.csv", n);

      if (!SD.exists(CSV_PATH)) {

        logNumber = n;

        File f = SD.open(CSV_PATH, FILE_WRITE);

        if (!f) {
          Serial.println("MicroSD ERROR: cannot create CSV");
          return false;
        }

        f.println("timestamp,object_temp_c,ambient_temp_c,motion,gripper_angle,lift_angle,rtc_valid");

        f.flush();
        f.close();

        fileCreated = true;
        break;
      }
    }

    if (!fileCreated) {
      Serial.println("MicroSD ERROR: no available log number");
      return false;
    }

    dataCount = 0;
    sdOK = true;

    Serial.print("New log created: ");
    Serial.println(CSV_PATH);

    Serial.print("Log number: ");
    Serial.println(logNumber);

    Serial.println("Data count reset to 0");

    return true;
  }

  bool initServos() {
    Serial.println("Initializing Gripper Servo...");
    gripper.setPeriodHertz(50);

    int gripperChannel = gripper.attach(GRIPPER_PIN, 500, 2400);
    gripperOK = (gripperChannel >= 0);

    Serial.print("Gripper channel: ");
    Serial.println(gripperChannel);

    if (!gripperOK) return false;

    Serial.println("Initializing Lift Servo...");
    lift.setPeriodHertz(50);

    int liftChannel = lift.attach(LIFT_PIN, 500, 2400);
    liftOK = (liftChannel >= 0);

    Serial.print("Lift channel: ");
    Serial.println(liftChannel);

    if (!liftOK) return false;

    gripper.write(gripperAngle);
    lift.write(liftAngle);

    return true;
  }
  void checkHardwareHealth() {

  // Pemeriksaan setiap 500 ms
  if (millis() - lastHardwareCheck <
      HARDWARE_CHECK_INTERVAL_MS) {
    return;
  }

  lastHardwareCheck = millis();

  // 1. OLED SSD1306
  if (oledOK && !checkI2CDevice(OLED_ADDR)) {

    componentFault(
      "OLED",
      "SSD1306 NOT DETECTED"
    );

    return;
  }

  // 2. MLX90614
  if (mlxOK && !checkI2CDevice(0x5A)) {

    componentFault(
      "MLX90614",
      "SENSOR NOT DETECTED"
    );

    return;
  }

  // 3. RTC DS3231
  if (rtcOK && !checkI2CDevice(0x68)) {

    componentFault(
      "DS3231",
      "RTC NOT DETECTED"
    );

    return;
  }

  // 4. MicroSD
  if (sdOK && SD.cardType() == CARD_NONE) {

    componentFault(
      "MICROSD",
      "SD CARD NOT DETECTED"
    );

    return;
  }

  // 5. Servo Gripper
  if (gripperOK && !gripper.attached()) {

    componentFault(
      "GRIPPER",
      "SERVO CHANNEL DETACHED"
    );

    return;
  }

  // 6. Servo Lift
  if (liftOK && !lift.attached()) {

    componentFault(
      "LIFT",
      "SERVO CHANNEL DETACHED"
    );

    return;
  }
}
  bool initWiFi() {
    WiFiManager wm;

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);

    wm.setConnectTimeout(15);

    wm.setConfigPortalTimeout(180);

    Serial.println("Mencoba menghubungkan WiFi tersimpan...");

    bool connected = wm.autoConnect("BLUE_FORCE_SETUP");

    if (!connected) {
      wifiOK = false;
      Serial.println("WiFi gagal terhubung atau portal timeout.");
      return false;
    }

    wifiOK = true;

    Serial.println("WiFi berhasil terhubung!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    return true;
  }
  void reconnectWiFi() {
    static unsigned long lastWiFiRetry = 0;

    if (WiFi.status() == WL_CONNECTED) {
      wifiOK = true;
      return;
    }

    wifiOK = false;

    if (motion != "stop") {
      stopMotors();
      Serial.println("FAILSAFE: WiFi disconnected, motors stopped.");
    }

    if (millis() - lastWiFiRetry >= WIFI_RETRY_INTERVAL_MS) {
      lastWiFiRetry = millis();

      Serial.println("WiFi disconnected. Reconnecting...");
      WiFi.reconnect();
    }
  }
  bool connectUbidots() {
    mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
    mqttClient.setBufferSize(384);
    mqttClient.setKeepAlive(30);

    mqttClient.setSocketTimeout(2);

    String clientID = "ESP32-";
    clientID += WiFi.macAddress();
    clientID.replace(":", "");

    Serial.println("Connecting to Ubidots MQTT...");

    bool connected = mqttClient.connect(
      clientID.c_str(),
      UBIDOTS_TOKEN,
      ""
    );

    mqttOK = connected;

    if (mqttOK) {
      Serial.println("UBIDOTS MQTT CONNECTED");
    } else {
      Serial.println("UBIDOTS OFFLINE - Local system continues");
    }

    return mqttOK;
  }

  void publishUbidots() {
    if (!mqttClient.connected()) {
      mqttOK = false;
      return;
    }

    char topic[100];
    char payload[320];

    snprintf(topic, sizeof(topic),
            "/v1.6/devices/%s",
            UBIDOTS_DEVICE_LABEL);

  snprintf(
    payload,
    sizeof(payload),
    "{\"object_temp_c\":%.2f,"
    "\"ambient_temp_c\":%.2f,"
    "\"gripper_angle\":%d,"
    "\"lift_angle\":%d,"
    "\"motion\":\"%s\","
    "\"rtc_valid\":%d,"
    "\"sd_ok\":%d,"
    "\"log_number\":%d,"
    "\"data_count\":%lu}",
    objectC,
    ambientC,
    gripperAngle,
    liftAngle,
    motion.c_str(),
    rtcValid ? 1 : 0,
    sdOK ? 1 : 0,
    logNumber,
    dataCount
  );

    if (mqttClient.publish(topic, payload)) {
      Serial.println("UBIDOTS PUBLISH OK");
      Serial.println(payload);
      mqttOK = true;
    } else {
      Serial.println("UBIDOTS PUBLISH FAILED");
      mqttOK = false;
    }
  }
  void readSensors() {
    if (!mlxOK) return;

    float o = mlx.readObjectTempC();
    float a = mlx.readAmbientTempC();

    if (!isnan(o) && !isnan(a)) {
      objectC = o;
      ambientC = a;
    } else {
componentFault(
  "MLX90614",
  "RUNTIME SENSOR READ FAILED"
);
    }
  if (millis() - lastFirebaseSend >= FIREBASE_INTERVAL_MS) {
    lastFirebaseSend = millis();
    kirimDataFirebase();
  }
  }
  void writeLog() {
    if (!sdOK) return;

    File f = SD.open(CSV_PATH, FILE_APPEND);

    if (!f) {
componentFault(
  "MICROSD",
  "RUNTIME CSV APPEND FAILED"
);
      return;
    }

    f.print(timestampNow());
    f.print(",");
    f.print(objectC, 2);
    f.print(",");
    f.print(ambientC, 2);
    f.print(",");
    f.print(motion);
    f.print(",");
    f.print(gripperAngle);
    f.print(",");
    f.print(liftAngle);
    f.print(",");
    f.println(rtcValid ? "true" : "false");

    f.flush();
    f.close();

    dataCount++;
  }

void setup() {
  Serial.begin(115200);
  delay(500);

  // Inisialisasi recovery memory saat cold boot
  if (recoveryMagic != RECOVERY_MAGIC_VALUE) {
    recoveryMagic = RECOVERY_MAGIC_VALUE;
    componentRecoveryCount = 0;
  }

    initSafeMotorPins();

    Serial.println("[2/10] Initializing OLED...");
if (!initOLED()) {
  componentFault(
    "OLED",
    "SSD1306 not detected at I2C 0x3C"
  );
}    showStatus("INITIALIZING", "OLED: OK", "Step 2/10 complete");

    Serial.println("[3/10] Initializing MLX90614...");
    showStatus("INITIALIZING", "MLX90614...");
if (!initMLX()) {
  componentFault(
    "MLX90614",
    "Sensor not found or invalid reading"
  );
}    Serial.println("MLX90614: OK");
    showStatus("INITIALIZING", "MLX90614: OK", "Step 3/10 complete");

    Serial.println("[4/10] Initializing DS3231...");
    showStatus("INITIALIZING", "DS3231 RTC...");
if (!initRTC()) {
  componentFault(
    "DS3231",
    "RTC module not detected"
  );
}
    Serial.println("DS3231: OK");

if (!rtcValid) {
  Serial.println("RTC TIME INVALID");
  Serial.println("NTP SYNCHRONIZATION DEFERRED");
  Serial.println("WAITING FOR WIFI INITIALIZATION");
}

  Serial.print("RTC VALID: ");
  Serial.println(rtcValid ? "YES" : "NO");

    Serial.println("[6/10] Initializing MicroSD...");
    showStatus("INITIALIZING", "MicroSD...");
if (!initSD()) {
  componentFault(
    "MICROSD",
    "SD.begin or CSV creation failed"
  );
}
    Serial.println("MicroSD: OK");
    showStatus("INITIALIZING", "MicroSD: OK", "Step 6/10 complete");

    Serial.println("[7/10] Attaching servos...");
    showStatus("INITIALIZING", "Servo channels...");
if (!initServos()) {
  componentFault(
    "SERVOS",
    "Gripper or lift servo attach failed"
  );
}    Serial.println("Servos: OK");
    showStatus("INITIALIZING", "Servos: OK", "Step 7/10 complete");
    // Semua komponen hardware berhasil diinisialisasi
// Hardware berhasil diinisialisasi.
// Penghitung recovery akan direset setelah hardware
// stabil selama 30 detik.
Serial.println("HARDWARE INITIALIZATION: SUCCESS");
Serial.println("RECOVERY COUNTER: WAITING FOR STABILITY");
Serial.println("HARDWARE RECOVERY: READY");

    Serial.println("[8/10] Connecting WiFi...");
    showStatus("INITIALIZING", "WiFi hotspot...");

 if (WiFi.status() != WL_CONNECTED) {

  if (!initWiFi()) {

    wifiOK = false;

    Serial.println("WIFI CONNECTION FAILED");
    Serial.println("ROBOT CONTINUES IN OFFLINE MODE");

    showStatus(
      "WIFI OFFLINE",
      "Local hardware active",
      "Waiting connection"
    );

  } else {

    wifiOK = true;

    showStatus(
      "WIFI CONNECTED",
      WiFi.localIP().toString(),
      "IP ADDRESS ESP32"
    );

  }

} else {

  wifiOK = true;

  showStatus(
    "WIFI CONNECTED",
    WiFi.localIP().toString(),
    "IP ADDRESS ESP32"
  );

}

delay(3000);

// NTP SYNCHRONIZATION AFTER WIFI INITIALIZATION
if (!rtcValid && WiFi.status() == WL_CONNECTED) {

  Serial.println("RTC INVALID - STARTING NTP SYNCHRONIZATION");

  showStatus(
    "WIFI CONNECTED",
    WiFi.localIP().toString(),
    "Synchronizing RTC"
  );

  if (!syncRTCFromNTP()) {

    rtcValid = false;

    Serial.println("NTP SYNCHRONIZATION FAILED");
    Serial.println("CONTINUING WITH INVALID RTC");

    showStatus(
      "NTP FAILED",
      WiFi.localIP().toString(),
      "RTC INVALID"
    );

  } else {

    Serial.println("RTC TIME SYNCHRONIZED SUCCESSFULLY");
  }

} else if (!rtcValid) {

  Serial.println("WIFI OFFLINE - NTP SKIPPED");
  Serial.println("RTC WILL CONTINUE WITHOUT NTP");
}

Serial.println("Connecting Team Firebase...");

if (loginTeamFirebase()) {
  Serial.println("TEAM FIREBASE LOGIN: SUCCESS");

  if (connectFirebaseStream()) {
    Serial.println("FIREBASE SSE: CONNECTED");
  } else {
    Serial.println("FIREBASE SSE: CONNECTION FAILED");
  }

} else {
  Serial.println("TEAM FIREBASE LOGIN: FAILED");
  Serial.println("Continuing without Team Firebase...");
}
Serial.println("[9/10] Checking Ubidots MQTT...");

if (!connectUbidots()) {
  mqttOK = false;
  Serial.println("Ubidots unavailable.");
  Serial.println("Continuing without Ubidots...");
}
}

void loop() {

  // AUTOMATIC HARDWARE HEALTH CHECK
  checkHardwareHealth();

  // Reset recovery counter setelah hardware stabil 30 detik
  if (componentRecoveryCount > 0) {

    if (hardwareHealthySince == 0) {
      hardwareHealthySince = millis();
    }

    if (millis() - hardwareHealthySince >= HARDWARE_STABLE_TIME_MS) {

      componentRecoveryCount = 0;
      hardwareHealthySince = 0;

      Serial.println("HARDWARE STABLE");
      Serial.println("RECOVERY COUNTER RESET");
    }
  }

  if (WiFi.status() == WL_CONNECTED &&
      firebaseStreamConnected) {
    processFirebaseStream();
  }

  if (motion != "stop" &&
      millis() - lastHeartbeat > COMMAND_TIMEOUT_MS) {

    stopMotors();
    lastHeartbeat = 0;

    Serial.println("FAILSAFE: MOTOR STOP - COMMAND TIMEOUT");
  }


  if (millis() - lastSensorRead >= SENSOR_INTERVAL_MS) {
    lastSensorRead = millis();
    readSensors();
  }

  static unsigned long lastOLEDUpdate = 0;

  if (millis() - lastOLEDUpdate >= OLED_INTERVAL_MS) {
    lastOLEDUpdate = millis();
    updateOLED();
  }


  if (millis() - lastLogWrite >= LOG_INTERVAL_MS) {
    lastLogWrite = millis();
    writeLog();
  }

  if (WiFi.status() == WL_CONNECTED &&
      motion == "stop") {

    if (mqttClient.connected()) {

      mqttClient.loop();
      mqttOK = mqttClient.connected();

      if (mqttOK &&
          millis() - lastUbidotsPublish >= UBIDOTS_INTERVAL_MS) {

        lastUbidotsPublish = millis();
        publishUbidots();
      }

    } else {

      mqttOK = false;

      if (millis() - lastMqttRetry >= MQTT_RETRY_INTERVAL_MS) {

        lastMqttRetry = millis();

        Serial.println("Ubidots disconnected. Reconnecting...");
        connectUbidots();
      }
    }

    if (firebaseIdToken.length() == 0) {

      if (millis() - lastTeamLoginAttempt >= TEAM_LOGIN_RETRY_MS) {

        lastTeamLoginAttempt = millis();

        if (loginTeamFirebase()) {
          connectFirebaseStream();
        }
      }
    }

    if (firebaseIdToken.length() > 0 &&
        millis() - lastTokenRefresh >= TEAM_TOKEN_REFRESH_MS) {

      firebaseStreamClient.stop();
      firebaseStreamConnected = false;

      if (refreshTeamFirebaseToken()) {
        connectFirebaseStream();
      }
    }

    if (firebaseIdToken.length() > 0 &&
        !firebaseStreamConnected &&
        millis() - lastStreamAttempt >= STREAM_RECONNECT_INTERVAL_MS) {

      lastStreamAttempt = millis();
      connectFirebaseStream();
    }

    if (firebaseIdToken.length() > 0 &&
        millis() - lastStatusUpdate >= STATUS_UPDATE_INTERVAL_MS) {

      lastStatusUpdate = millis();
      sendTeamFirebaseStatus();
    }
  }

if (WiFi.status() != WL_CONNECTED) {

  if (motion != "stop") {
    stopMotors();
    lastHeartbeat = 0;

    Serial.println("FAILSAFE: WIFI DISCONNECTED");
  }

  firebaseStreamClient.stop();
  firebaseStreamConnected = false;
  mqttOK = false;

  // Automatic WiFi reconnection
  reconnectWiFi();

} else {
  wifiOK = true;
}
}
