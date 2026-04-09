#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// --- CONFIGURATION ---
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
#define BOTtoken "YOUR_TELEGRAM_BOT_TOKEN" 

WiFiClientSecure client;
UniversalTelegramBot bot(BOTtoken, client);

// --- PIN DEFINITIONS ---
const int soilMoisturePin = 34;    
const int trigPin = 5;       
const int echoPin = 17;      
const int motorPin = 15; 

const int ledGreen = 18;
const int ledBlue = 19;
const int ledYellow = 21;
const int ledRed = 22;

// --- VARIABLES & TIMERS ---
unsigned long lastReportTime = 0;
const unsigned long reportInterval = 600000; // 10 minutes
unsigned long lastAutoWaterTime = 0;
const unsigned long autoWaterCooldown = 600000; // 10 minutes cooldown
String registeredChatId = ""; 

void setup() {
  Serial.begin(115200);
  
  // Initialize motor pin as INPUT to keep relay off during boot (High Impedance)
  pinMode(motorPin, INPUT); 

  pinMode(ledGreen, OUTPUT);
  pinMode(ledBlue, OUTPUT);
  pinMode(ledYellow, OUTPUT);
  pinMode(ledRed, OUTPUT);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  WiFi.begin(ssid, password);
  client.setInsecure(); 

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
}

int readWaterLevel() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 30000);
  int distance = duration * 0.034 / 2;
  if (distance == 0) return 0;
  // Map distance (2cm-20cm) to percentage (100%-0%)
  int percentage = map(distance, 2, 20, 100, 0); 
  return constrain(percentage, 0, 100);
}

int readSoilMoisture() {
  int rawValue = analogRead(soilMoisturePin);
  // Adjust map values (4095-1500) based on your specific sensor calibration
  int percentage = map(rawValue, 4095, 1500, 0, 100); 
  return constrain(percentage, 0, 100);
}

void updateStatusLEDs(int moisture, int water) {
  digitalWrite(ledGreen, LOW);
  digitalWrite(ledBlue, LOW);
  digitalWrite(ledYellow, LOW);
  digitalWrite(ledRed, LOW);

  if (moisture >= 50 && water >= 30) digitalWrite(ledGreen, HIGH);
  else if (moisture >= 50 && water < 30) digitalWrite(ledBlue, HIGH);
  else if (moisture < 50 && water >= 30) digitalWrite(ledYellow, HIGH);
  else digitalWrite(ledRed, HIGH);
}

void executeWatering() {
  // Logic Level Fix: Toggle Input/Output to simulate physical connection
  pinMode(motorPin, INPUT); 
  delay(50);
  pinMode(motorPin, OUTPUT); 
  digitalWrite(motorPin, LOW); // Trigger Relay (Low Level Trigger)
  
  delay(5000); // Water for 5 seconds
  
  digitalWrite(motorPin, HIGH); 
  delay(20);
  pinMode(motorPin, INPUT); // Return to High Impedance state
}

void loop() {
  int currentMoisture = readSoilMoisture();
  int currentWaterLevel = readWaterLevel();
  updateStatusLEDs(currentMoisture, currentWaterLevel);

  // --- AUTOMATIC IRRIGATION LOGIC ---
  if (currentMoisture < 30 && currentWaterLevel > 15 && (millis() - lastAutoWaterTime > autoWaterCooldown)) {
    if (registeredChatId != "") {
      bot.sendMessage(registeredChatId, "🌱 Soil is dry (" + String(currentMoisture) + "%). Starting automatic irrigation...", "");
    }
    executeWatering();
    lastAutoWaterTime = millis();
    if (registeredChatId != "") {
      bot.sendMessage(registeredChatId, "✅ Automatic irrigation completed.", "");
    }
  }

  // Periodic Status Report
  if (millis() - lastReportTime > reportInterval) {
    if (registeredChatId != "") {
      String report = "📊 System Report:\nMoisture: " + String(currentMoisture) + "%\nWater Level: " + String(currentWaterLevel) + "%";
      bot.sendMessage(registeredChatId, report, "");
    }
    lastReportTime = millis();
  }

  // Telegram Command Handling
  int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
  while(numNewMessages) {
    for (int i=0; i<numNewMessages; i++) {
      String text = bot.messages[i].text;
      String chat_id = String(bot.messages[i].chat_id);
      registeredChatId = chat_id; 

      if (text == "/status") {
        String msg = "🔍 Sensor Data:\n💧 Moisture: " + String(currentMoisture) + "%\n🚰 Water Level: " + String(currentWaterLevel) + "%";
        bot.sendMessage(chat_id, msg, "");
      }
      
      if (text == "/water") {
        if (currentWaterLevel > 10) { 
          bot.sendMessage(chat_id, "🚀 Starting manual irrigation...", "");
          executeWatering();
          bot.sendMessage(chat_id, "✅ Irrigation complete.", "");
        } else {
          bot.sendMessage(chat_id, "❌ ERROR: Insufficient water in tank!", "");
        }
      }
    }
    numNewMessages = bot.getUpdates(bot.last_message_received + 1);
  }
  delay(500);
}