#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266httpUpdate.h>
#include <WiFiClientSecure.h>

// -----------------------------------------------------
// WiFi credentials
// -----------------------------------------------------
const char* ssid     = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// -----------------------------------------------------
// Vercel URLs (REPLACE with your project URLs)
// -----------------------------------------------------
const char* firmwareVersionURL = "https://yourproject.vercel.app/version.txt";
const char* firmwareURL        = "https://your-project.vercel.app/firmware.bin";
const char* firmwareMD5URL     = "https://your-project.vercel.app/firmware.md5";

// -----------------------------------------------------
// Firmware version
// -----------------------------------------------------
const String currentVersion = "1.0.0";

// -----------------------------------------------------
// Update check interval (5 minutes)
// -----------------------------------------------------
const unsigned long updateCheckInterval = 300000;
unsigned long lastUpdateCheck = 0;

WiFiClientSecure secureClient;

// =====================================================
// Setup
// =====================================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n\n========================================");
  Serial.println("ESP8266 OTA with Vercel Server");
  Serial.printf("Current Version: %s\n", currentVersion.c_str());
  Serial.println("========================================\n");
  Serial.println("NEW\n");
  pinMode(LED_BUILTIN, OUTPUT);

  // Connect to WiFi
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n✅ WiFi Connected!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // Allow insecure SSL (for testing only)
  secureClient.setInsecure();

  // Initial update check
  checkForUpdates();
}

// =====================================================
// Loop
// =====================================================
void loop() {
  // Periodic update check
  if (millis() - lastUpdateCheck > updateCheckInterval) {
    lastUpdateCheck = millis();
    checkForUpdates();
  }

  // Blink status LED
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  delay(1000);
}

// =====================================================
// Check firmware update
// =====================================================
void checkForUpdates() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi not connected");
    return;
  }

  Serial.println("\n🔍 Checking for updates...");

  HTTPClient http;
  http.begin(secureClient, firmwareVersionURL);

  int httpCode = http.GET();

  if (httpCode == HTTP_CODE_OK) {
    String newVersion = http.getString();
    newVersion.trim();

    Serial.printf("Current: %s | Available: %s\n",
                  currentVersion.c_str(),
                  newVersion.c_str());

    if (newVersion != currentVersion) {
      Serial.println("🆕 New version available!");

      String expectedMD5 = getMD5Checksum();

      if (expectedMD5.length() > 0) {
        performUpdate(expectedMD5);
      } else {
        Serial.println("⚠️ No MD5 checksum, updating without verification...");
        performUpdate("");
      }
    } else {
      Serial.println("✅ Firmware is up to date");
    }
  } else {
    Serial.printf("❌ Failed to check version. HTTP code: %d\n", httpCode);
  }

  http.end();
}

// =====================================================
// Get MD5 checksum
// =====================================================
String getMD5Checksum() {
  HTTPClient http;
  http.begin(secureClient, firmwareMD5URL);

  int httpCode = http.GET();
  String md5 = "";

  if (httpCode == HTTP_CODE_OK) {
    md5 = http.getString();
    md5.trim();
    Serial.printf("Expected MD5: %s\n", md5.c_str());
  }

  http.end();
  return md5;
}

// =====================================================
// Perform OTA update
// =====================================================
void performUpdate(String expectedMD5) {
  Serial.println("\n========================================");
  Serial.println("🔄 STARTING FIRMWARE UPDATE");
  Serial.println("========================================\n");

  ESPhttpUpdate.setLedPin(LED_BUILTIN, LOW);
  ESPhttpUpdate.rebootOnUpdate(false);

  t_httpUpdate_return ret;

  if (expectedMD5.length() > 0) {
    ret = ESPhttpUpdate.update(secureClient, firmwareURL, currentVersion, expectedMD5);
  } else {
    ret = ESPhttpUpdate.update(secureClient, firmwareURL);
  }

  switch (ret) {
    case HTTP_UPDATE_FAILED:
      Serial.println("❌ UPDATE FAILED");
      Serial.printf("Error (%d): %s\n",
                    ESPhttpUpdate.getLastError(),
                    ESPhttpUpdate.getLastErrorString().c_str());
      break;

    case HTTP_UPDATE_NO_UPDATES:
      Serial.println("ℹ️ No update available");
      break;

    case HTTP_UPDATE_OK:
      Serial.println("✅ UPDATE SUCCESSFUL!");
      Serial.println("Rebooting in 3 seconds...");
      delay(3000);
      ESP.restart();
      break;
  }
}