#include <Keypad.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <HTTPClient.h>

#define DHTPIN 14
#define DHTTYPE DHT22
#define PIRPIN 27
#define LEDPIN 32
#define BUZZERPIN 12
#define BUTTONPIN 13

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

#define BUF_SIZE 200
char buffer[BUF_SIZE];
const char *payload =
"{ \
\"sender\": \"alarm\", \
\"recipient\": \"server\", \
\"messageText\": \"Temp: %.1f*C, Vlaznost: %.1f%%, PIR: %d\" \
}";

// WiFi i server
String server = "https://bipfunctionns2024.azurewebsites.net/api/";
const char* api_key = "";     // uneti API key
const char* ssid = "Wokwi-GUEST"; 
const char* password = ""; 

// Keypad
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {19, 18, 5, 17};
byte colPins[COLS] = {16, 4, 2, 15};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

DHT dht(DHTPIN, DHTTYPE);
String correctPIN = "1";
String enteredPIN = "";
bool systemArmed = true;
unsigned long lastSensorRead = 0;
unsigned long sensorInterval = 10000;
int displayMode = 0;

float lastTemp = 0;
float lastHum = 0;
int lastMotion = 0;

void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(PIRPIN, INPUT);
  pinMode(LEDPIN, OUTPUT);
  pinMode(BUZZERPIN, OUTPUT);
  pinMode(BUTTONPIN, INPUT_PULLUP);

  randomSeed(analogRead(0));

  // OLED inicijalizacija
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("Ne mogu da inicijalizujem OLED!");
  }
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(0, 10);
  display.println("ARMED");
  display.display();

  // Wi-Fi povezivanje
  Serial.println("Povezivanje na Wi-Fi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nPovezan!");
}

// Button
void handleButton() {
  static bool lastState = HIGH;
  bool currentState = digitalRead(BUTTONPIN);

  if (lastState == LOW && currentState == HIGH) {
    displayMode = (displayMode + 1) % 2;
    updateOLEDDisplay(lastTemp, lastHum, lastMotion);
  }

  lastState = currentState;
}

// Slanje poruke serveru
void send_message(float Temp, float Vlaznost, int PIR){
  HTTPClient http;
  String url = server + "Message";
  http.begin(url);
  http.addHeader("x-functions-key", api_key, true, true);

  snprintf(buffer, BUF_SIZE, payload, Temp, Vlaznost, PIR);

  Serial.println("Slanje podataka:");
  Serial.println(buffer);

  int httpCode = http.POST(buffer);
  if (httpCode > 0) {
    Serial.printf("HTTP kod: %d\n", httpCode);
    if (httpCode == HTTP_CODE_OK) {
      String resp = http.getString();
      Serial.println("Odgovor servera:");
      Serial.println(resp);
    }
  } else {
    Serial.printf("Greska pri POST: %s\n", http.errorToString(httpCode).c_str());
  }
  http.end();
}

void loop() {
  unsigned long currentMillis = millis();

  handleButton();

  // Keypad unos
  char key = keypad.getKey();
  if (key) {
    if (key == '#') {
      if (enteredPIN == correctPIN) {
        systemArmed = !systemArmed;
        Serial.println(systemArmed ? "Sistem AKTIVIRAN" : "Sistem DEAKTIVIRAN");
        updateOLED();
      } else {
        Serial.println("Pogresan PIN!");
        tone(BUZZERPIN, 1000, 200);
      }
      enteredPIN = "";
    } else {
      enteredPIN += key;
      Serial.print("*");
      delay(150);
    }
  }

  // Ocitavanje senzora
  if (currentMillis - lastSensorRead >= sensorInterval) {
    lastSensorRead = currentMillis;

    float temp = random(180, 350) / 10.0;
    float hum = random(300, 800) / 10.0;
    int motion = random(0, 2);

    lastTemp = temp;
    lastHum = hum;
    lastMotion = motion;

    Serial.print("Temp: "); Serial.print(temp);
    Serial.print(" °C, Vlaznost: "); Serial.print(hum);
    Serial.print("%, PIR: ");
    Serial.println(motion ? "DETEKTOVAN" : "NEMA POKRETA");

    updateOLEDDisplay(temp, hum, motion);

    if (motion == 1 && systemArmed) {
        digitalWrite(LEDPIN, HIGH);
        tone(BUZZERPIN, 1200);
    } else {
        digitalWrite(LEDPIN, LOW);
        noTone(BUZZERPIN);
    }

    send_message(temp, hum, motion);
  }

  // Serial komande
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    processCommand(cmd);
  }
}

// OLED update
void updateOLEDDisplay(float temp, float hum, int motion) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);

  if (displayMode == 0) {
    display.println("Status: " + String(systemArmed ? "ARMED" : "SAFE"));
    display.println("Temp: " + String(temp) + " C");
    display.println("Hum: " + String(hum) + " %");
  } else {
    display.println("Detaljni prikaz:");
    display.println("Temp: " + String(temp) + " C");
    display.println("Vlaznost: " + String(hum) + " %");
    display.println("PIR: " + String((motion == 1) ? "DETEKTOVAN" : "NEMA"));
    display.println("Interval: " + String(sensorInterval/1000) + " s");
  }

  display.display();
}

void updateOLED() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 10);
  display.println(systemArmed ? "ARMED" : "SAFE");
  display.display();
}

// Serial komande
void processCommand(String cmd) {
  if (cmd.startsWith("SET_PIN ")) {
    correctPIN = cmd.substring(8);
    Serial.println("Novi PIN postavljen.");
  } else if (cmd.startsWith("SET_INTERVAL ")) {
    sensorInterval = cmd.substring(13).toInt() * 1000;
    Serial.println("Novi interval očitavanja postavljen.");
  } else {
    Serial.println("Nepoznata komanda!");
  }
}
