/*
 * E-Ink ESL Pico W appliance
 *
 * The Pico W serves the browser UI itself. The browser converts an image to
 * the calibrated Unmarked 248x128 BWRY wire format and POSTs the OTP header
 * plus packed 2-bits-per-pixel image
 * directly to this sketch. No Flask server, Python installation, or desktop
 * process is needed.
 *
 * First upload is still done through Arduino IDE/BOOTSEL. After that, power
 * the Pico W, join the displayed Wi-Fi network, and open the displayed URL.
 *
 * HAT wiring from the build guide:
 *   DIN  GP11     CLK  GP10     CS   GP13     DC   GP14
 *   RST  GP15     BUSY GP12     VCC  3V3(OUT) PWR  3V3(OUT)
 *   GND  GND
 *
 * The display path below is intentionally limited to the validated Unmarked
 * 2.06-inch BWRY (0902 OTP) profile.
 */

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>

#include "config.h"
#include "web_page.h"

constexpr uint8_t PIN_CLK = 10;
constexpr uint8_t PIN_DIN = 11;
constexpr uint8_t PIN_BUSY = 12;
constexpr uint8_t PIN_CS = 13;
constexpr uint8_t PIN_DC = 14;
constexpr uint8_t PIN_RST = 15;

constexpr uint16_t VISIBLE_WIDTH = 248;
constexpr uint16_t VISIBLE_HEIGHT = 128;
constexpr uint16_t WIRE_WIDTH = 128;
constexpr uint16_t WIRE_HEIGHT = 248;
constexpr size_t IMAGE_BYTES = (WIRE_WIDTH * WIRE_HEIGHT) / 4;
constexpr size_t OTP_PREFIX_BYTES = 56;
constexpr size_t FRAME_BYTES = OTP_PREFIX_BYTES + IMAGE_BYTES;
constexpr size_t LEGACY_PLANE_BYTES = 16 * 250;
constexpr unsigned long HTTP_HEADER_TIMEOUT_MS = 3000;
constexpr unsigned long HTTP_BODY_TIMEOUT_MS = 15000;

WiFiServer webServer(80);
uint8_t frameBuffer[FRAME_BYTES];
bool usingAccessPoint = true;
bool displayBusy = false;
unsigned long lastStatusPrint = 0;

static IPAddress webAddress() {
  return usingAccessPoint ? WiFi.softAPIP() : WiFi.localIP();
}

static void startNetwork() {
  if (strlen(EINK_HOME_WIFI_SSID) > 0) {
    usingAccessPoint = false;
    WiFi.mode(WIFI_STA);
    WiFi.begin(EINK_HOME_WIFI_SSID, EINK_HOME_WIFI_PASSWORD);

    const unsigned long deadline = millis() + 15000;
    while (WiFi.status() != WL_CONNECTED && millis() < deadline) {
      delay(250);
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    }
    if (WiFi.status() == WL_CONNECTED) {
      return;
    }
    WiFi.disconnect();
  }

  usingAccessPoint = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP(EINK_AP_SSID, EINK_AP_PASSWORD);
}

static void writeHttpResponse(
    WiFiClient &client,
    int statusCode,
    const char *statusText,
    const char *contentType,
    const uint8_t *body,
    size_t bodyLength) {
  client.print(F("HTTP/1.1 "));
  client.print(statusCode);
  client.print(' ');
  client.print(statusText);
  client.print(F("\r\nContent-Type: "));
  client.print(contentType);
  client.print(F("\r\nContent-Length: "));
  client.print(bodyLength);
  client.print(F("\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"));
  if (bodyLength > 0) {
    client.write(body, bodyLength);
  }
}

static void writeTextResponse(
    WiFiClient &client,
    int statusCode,
    const char *statusText,
    const char *contentType,
    const String &body) {
  writeHttpResponse(
      client,
      statusCode,
      statusText,
      contentType,
      reinterpret_cast<const uint8_t *>(body.c_str()),
      body.length());
}

static void writeError(WiFiClient &client, int statusCode, const char *message) {
  String body = String("{\"ok\":false,\"error\":\"") + message + "\"}";
  writeTextResponse(client, statusCode, "Error", "application/json", body);
}

static bool readHttpBody(WiFiClient &client, uint8_t *destination, size_t length) {
  size_t received = 0;
  const unsigned long deadline = millis() + HTTP_BODY_TIMEOUT_MS;
  while (received < length && millis() < deadline) {
    const int available = client.available();
    if (available <= 0) {
      delay(1);
      continue;
    }
    const size_t wanted = min(static_cast<size_t>(available), length - received);
    const int count = client.read(destination + received, wanted);
    if (count > 0) {
      received += static_cast<size_t>(count);
    }
  }
  return received == length;
}

static bool waitForHinkBusyCycle(unsigned long timeoutMs) {
  bool sawHigh = digitalRead(PIN_BUSY) == HIGH;
  bool returnedLow = false;
  const unsigned long started = millis();
  while (millis() - started < timeoutMs) {
    const int state = digitalRead(PIN_BUSY);
    if (state == HIGH) {
      sawHigh = true;
    }
    if (sawHigh && state == LOW) {
      returnedLow = true;
      break;
    }
    delay(1);
  }
  return returnedLow;
}

static bool waitForReadyHigh(unsigned long timeoutMs) {
  const unsigned long started = millis();
  while (millis() - started < timeoutMs) {
    if (digitalRead(PIN_BUSY) == HIGH) return true;
    delay(1);
  }
  return false;
}

// This explicit slow transfer matches the working HINK driver-HAT sequence.
static void hatWriteByte(uint8_t value) {
  digitalWrite(PIN_DIN, LOW);
  for (int bit = 7; bit >= 0; --bit) {
    digitalWrite(PIN_CLK, LOW);
    digitalWrite(PIN_DIN, (value >> bit) & 1);
    digitalWrite(PIN_CLK, HIGH);
  }
  digitalWrite(PIN_CLK, LOW);
}

static void hatWriteCommand(uint8_t value) {
  digitalWrite(PIN_DC, LOW);
  digitalWrite(PIN_CS, LOW);
  hatWriteByte(value);
  digitalWrite(PIN_CS, HIGH);
}

static void hatWriteData(uint8_t value) {
  digitalWrite(PIN_DC, HIGH);
  digitalWrite(PIN_CS, LOW);
  hatWriteByte(value);
  digitalWrite(PIN_CS, HIGH);
}

static void resetHink() {
  digitalWrite(PIN_RST, HIGH);
  delay(20);
  digitalWrite(PIN_RST, LOW);
  delay(2);
  digitalWrite(PIN_RST, HIGH);
  delay(20);
}

static void writeIndexData(uint8_t index, const uint8_t *data, size_t length) {
  digitalWrite(PIN_DC, LOW);
  digitalWrite(PIN_CS, LOW);
  SPI1.transfer(index);
  digitalWrite(PIN_DC, HIGH);
  for (size_t i = 0; i < length; ++i) SPI1.transfer(data[i]);
  digitalWrite(PIN_CS, HIGH);
}

static void writeIndexValue(uint8_t index, uint8_t value) {
  writeIndexData(index, &value, 1);
}

static void writeCommandFast(uint8_t command) {
  digitalWrite(PIN_DC, LOW);
  digitalWrite(PIN_CS, LOW);
  SPI1.transfer(command);
  digitalWrite(PIN_CS, HIGH);
}

static bool displayUnmarkedBwry(const uint8_t *frame) {
  // 0902/C901 OTP bytes from the upstream profile's known-good checkpoint.
  static const uint8_t otp[48] = {
      0xA5,0x05,0x02,0x05,0x08,0x0B,0x0F,0x13,0x18,0x1D,0x22,0x7F,0x7F,0x7F,0x7F,0x7F,
      0x7F,0x7F,0x00,0x01,0x13,0xFE,0x95,0xB2,0x03,0xAF,0xD4,0xBF,0x3F,0xEF,0xFE,0xFC,
      0xFB,0xF7,0xEF,0xDD,0x1F,0x3B,0x76,0xFE,0xBD,0xF9,0xF3,0xE7,0xDF,0x1F,0x7F,0xFF,
  };
  const uint8_t *image = frame + OTP_PREFIX_BYTES;
  pinMode(PIN_CLK, OUTPUT); pinMode(PIN_DIN, OUTPUT); pinMode(PIN_CS, OUTPUT);
  pinMode(PIN_DC, OUTPUT); pinMode(PIN_RST, OUTPUT); pinMode(PIN_BUSY, INPUT);
  digitalWrite(PIN_CS, HIGH); digitalWrite(PIN_DC, LOW);
  SPI1.setSCK(PIN_CLK); SPI1.setTX(PIN_DIN); SPI1.begin();
  SPI1.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));

  // The 0902 path uses a double reset and contiguous-CS index/data writes.
  digitalWrite(PIN_RST, HIGH); delay(10); digitalWrite(PIN_RST, LOW); delay(20);
  digitalWrite(PIN_RST, HIGH); delay(10); digitalWrite(PIN_RST, LOW); delay(20);
  digitalWrite(PIN_RST, HIGH); delay(10);
  if (!waitForReadyHigh(15000)) { SPI1.endTransaction(); return false; }
  writeIndexValue(0x00, 0x0E); if (!waitForReadyHigh(15000)) { SPI1.endTransaction(); return false; }
  writeIndexValue(0xE0, 0x02); writeIndexValue(0xE6, 0x01);
  const uint8_t setup1[] = {0x49,0x55,0x13,0x5D}; writeIndexData(0x66, setup1, 4);
  const uint8_t setup2[] = {0x49,0x55}; writeIndexData(0x66, setup2, 2);
  writeIndexValue(0xB0, 0x03); writeIndexData(0x01, otp + 16, 2);
  const uint8_t psr[] = {0x17,0x69}; writeIndexData(0x00, psr, 2);
  if (!waitForReadyHigh(15000)) { SPI1.endTransaction(); return false; }
  const uint8_t resolution[] = {0x00,0x80,0x00,0xF8}; writeIndexData(0x61, resolution, 4);
  if (!waitForReadyHigh(15000)) { SPI1.endTransaction(); return false; }
  writeIndexData(0x06, otp + 24, 4); writeIndexValue(0x03, 0x10);
  writeIndexValue(0x41, 0x00); writeIndexValue(0x50, 0x1F);
  const uint8_t tcon[] = {0x0C,0x05}; writeIndexData(0x60, tcon, 2);
  writeIndexValue(0x84, 0x01); writeIndexValue(0x68, 0x01); writeIndexValue(0xE9, 0x01);
  writeIndexData(0x10, image, IMAGE_BYTES);
  writeCommandFast(0x04); if (!waitForReadyHigh(15000)) { SPI1.endTransaction(); return false; }
  writeIndexValue(0x68, 0x00); writeIndexValue(0x12, 0x01); writeCommandFast(0x12);
  delay(20);
  const bool completed = waitForReadyHigh(90000);
  writeIndexValue(0x02, 0x00); SPI1.endTransaction();
  return completed;
}

static bool displayHink(const uint8_t *frame) {
  const uint8_t *blackPlane = frame;
  const uint8_t *redPlane = frame + LEGACY_PLANE_BYTES;

  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_DIN, OUTPUT);
  pinMode(PIN_CS, OUTPUT);
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_RST, OUTPUT);
  pinMode(PIN_BUSY, INPUT);
  digitalWrite(PIN_CLK, LOW);
  digitalWrite(PIN_DIN, LOW);
  digitalWrite(PIN_CS, HIGH);
  digitalWrite(PIN_DC, LOW);

  resetHink();
  hatWriteCommand(0x12);
  if (!waitForHinkBusyCycle(2500)) {
    return false;
  }

  // 250 gates, 16 bytes per row, descending Y, 3-color border mode.
  hatWriteCommand(0x01);
  hatWriteData(0xF9);
  hatWriteData(0x00);
  hatWriteData(0x00);
  hatWriteCommand(0x11);
  hatWriteData(0x01);
  hatWriteCommand(0x44);
  hatWriteData(0x00);
  hatWriteData(0x0F);
  hatWriteCommand(0x45);
  hatWriteData(0xF9);
  hatWriteData(0x00);
  hatWriteData(0x00);
  hatWriteData(0x00);
  hatWriteCommand(0x3C);
  hatWriteData(0x01);

  // Load panel temperature and OTP waveform.
  hatWriteCommand(0x18);
  hatWriteData(0x80);
  hatWriteCommand(0x22);
  hatWriteData(0xB1);
  hatWriteCommand(0x20);
  if (!waitForHinkBusyCycle(5000)) {
    return false;
  }

  // Write black and red planes to the 250x128 controller RAM.
  hatWriteCommand(0x4E);
  hatWriteData(0x00);
  hatWriteCommand(0x4F);
  hatWriteData(0xF9);
  hatWriteData(0x00);
  hatWriteCommand(0x24);
  for (size_t i = 0; i < LEGACY_PLANE_BYTES; ++i) {
    hatWriteData(blackPlane[i]);
  }

  hatWriteCommand(0x4E);
  hatWriteData(0x00);
  hatWriteCommand(0x4F);
  hatWriteData(0xF9);
  hatWriteData(0x00);
  hatWriteCommand(0x26);
  for (size_t i = 0; i < LEGACY_PLANE_BYTES; ++i) {
    hatWriteData(redPlane[i]);
  }

  hatWriteCommand(0x0C);
  hatWriteData(0x8B);
  hatWriteData(0x9C);
  hatWriteData(0x96);
  hatWriteData(0x0F);
  hatWriteCommand(0x22);
  hatWriteData(0xC7);
  hatWriteCommand(0x20);
  const bool completed = waitForHinkBusyCycle(25000);

  hatWriteCommand(0x10);
  hatWriteData(0x01);
  return completed;
}

static String statusJson() {
  const IPAddress address = webAddress();
  String json = "{\"ok\":true,\"mode\":\"";
  json += usingAccessPoint ? "access-point" : "home-wifi";
  json += "\",\"ip\":\"";
  json += address.toString();
  json += "\",\"profile\":\"Unmarked 2.06in 248x128 BWRY (0902 OTP)\",\"busy\":";
  json += displayBusy ? "true" : "false";
  json += "}";
  return json;
}

static void printNetworkUrl() {
  Serial.print(F("EINK_MODE="));
  Serial.println(usingAccessPoint ? F("access-point") : F("home-wifi"));
  Serial.print(F("EINK_WEB_URL=http://"));
  Serial.print(webAddress());
  Serial.println('/');
}

static void handleHttpClient(WiFiClient &client) {
  client.setTimeout(HTTP_HEADER_TIMEOUT_MS);
  String requestLine = client.readStringUntil('\n');
  requestLine.trim();
  const int firstSpace = requestLine.indexOf(' ');
  const int secondSpace = requestLine.indexOf(' ', firstSpace + 1);
  if (firstSpace <= 0 || secondSpace <= firstSpace) {
    writeError(client, 400, "Malformed HTTP request");
    return;
  }

  const String method = requestLine.substring(0, firstSpace);
  String path = requestLine.substring(firstSpace + 1, secondSpace);
  const int queryStart = path.indexOf('?');
  if (queryStart >= 0) {
    path = path.substring(0, queryStart);
  }

  int contentLength = 0;
  while (client.connected()) {
    String header = client.readStringUntil('\n');
    header.trim();
    if (header.length() == 0) {
      break;
    }
    if (header.startsWith("Content-Length:")) {
      contentLength = header.substring(strlen("Content-Length:")).toInt();
    }
  }

  if (method == "GET" && path == "/") {
    writeHttpResponse(
        client,
        200,
        "OK",
        "text/html; charset=utf-8",
        reinterpret_cast<const uint8_t *>(WEB_PAGE),
        sizeof(WEB_PAGE) - 1);
    return;
  }

  if (method == "GET" && path == "/api/status") {
    const String body = statusJson();
    writeTextResponse(client, 200, "OK", "application/json", body);
    return;
  }

  if (method == "POST" && path == "/api/display") {
    if (displayBusy) {
      writeError(client, 409, "A refresh is already in progress");
      return;
    }
    if (contentLength != static_cast<int>(FRAME_BYTES)) {
      writeError(client, 400, "Expected one 7992-byte 0902 BWRY frame");
      return;
    }
    if (!readHttpBody(client, frameBuffer, FRAME_BYTES)) {
      writeError(client, 408, "Timed out receiving the frame");
      return;
    }

    displayBusy = true;
    digitalWrite(LED_BUILTIN, HIGH);
    const bool completed = displayUnmarkedBwry(frameBuffer);
    displayBusy = false;
    digitalWrite(LED_BUILTIN, LOW);

    if (!completed) {
      writeError(client, 502, "The BWRY BUSY cycle did not complete; stop and check wiring/profile");
      return;
    }
    writeTextResponse(client, 200, "OK", "application/json", String(F("{\"ok\":true,\"message\":\"Refresh completed\"}")));
    return;
  }

  writeError(client, 404, "Not found");
}

// Keep the old framed USB path as a small recovery fallback. Normal operation
// is Wi-Fi-only, but a USB-connected Pico still appears on COM6 (or another
// port) and accepts the original HINK frame from an external sender.
static bool readSerialBytes(uint8_t *destination, size_t length, unsigned long timeoutMs) {
  size_t received = 0;
  const unsigned long deadline = millis() + timeoutMs;
  while (received < length && millis() < deadline) {
    if (!Serial.available()) {
      delay(1);
      continue;
    }
    destination[received++] = static_cast<uint8_t>(Serial.read());
  }
  return received == length;
}

static void serviceSerial() {
  if (displayBusy || !Serial.available()) {
    return;
  }
  if (Serial.read() != 0xE1) {
    return;
  }

  uint8_t header[9];
  if (!readSerialBytes(header, sizeof(header), 3000)) {
    Serial.write('E');
    return;
  }
  const uint8_t displayId = header[0];
  const uint16_t width = header[1] | (static_cast<uint16_t>(header[2]) << 8);
  const uint16_t height = header[3] | (static_cast<uint16_t>(header[4]) << 8);
  const uint32_t length = header[5]
      | (static_cast<uint32_t>(header[6]) << 8)
      | (static_cast<uint32_t>(header[7]) << 16)
      | (static_cast<uint32_t>(header[8]) << 24);

  const bool supportedDimensions =
      (width == VISIBLE_WIDTH && height == VISIBLE_HEIGHT)
      || (width == WIRE_WIDTH && height == WIRE_HEIGHT);
  if (displayId != 131 || !supportedDimensions || length != FRAME_BYTES) {
    Serial.write('E');
    return;
  }
  if (!readSerialBytes(frameBuffer, FRAME_BYTES, 15000)) {
    Serial.write('E');
    return;
  }

  displayBusy = true;
  const bool completed = displayUnmarkedBwry(frameBuffer);
  displayBusy = false;
  Serial.write(completed ? 'K' : 'E');
  Serial.flush();
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  Serial.begin(115200);
  startNetwork();
  webServer.begin();
  printNetworkUrl();
}

void loop() {
  serviceSerial();
  if (millis() - lastStatusPrint >= 10000) {
    lastStatusPrint = millis();
    printNetworkUrl();
  }
  WiFiClient client = webServer.accept();
  if (!client) {
    delay(1);
    return;
  }
  handleHttpClient(client);
  delay(2);
  client.stop();
}

