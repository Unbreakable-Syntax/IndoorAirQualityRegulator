#define BLYNK_TEMPLATE_ID "TMPL6rBOpKE_V"
#define BLYNK_TEMPLATE_NAME "Indoor Air Regulator"

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <LiquidCrystal_I2C.h>
#include <dtostrf.h>
#include <MHZ19.h>
#include <ZE15_CO.h>

#define COBUTTON 34
#define CO2BUTTON 35
#define AUTOBUTTON 32
#define DISPLAYBUTTON 33
#define INTAKEBUTTON1 17
#define INTAKEBUTTON2 18
#define OUTTAKEBUTTON1 19
#define OUTTAKEBUTTON2 21
#define LCDSDA 26
#define LCDSCL 25
#define CORX 13 
#define COTX 12 
#define CO2RX 27 
#define CO2TX 14
#define INTAKEPIN1 15
#define INTAKEPIN2 16
#define OUTTAKEPIN1 23
#define OUTTAKEPIN2 22
#define LCDRELAY 4

int coButton = 1;
int co2Button = 1;
int blynkButton = 1;
int displayButton = 1;
int intakeButton1 = 1;
int intakeButton2 = 1;
int outtakeButton1 = 1;
int outtakeButton2 = 1;

int vircoButton = 1;
int virco2Button = 1;
int virBlynkButton = 1;
int virDisplayButton = 1;
int virIntakeButton1 = 1;
int virIntakeButton2 = 1;
int virOuttakeButton1 = 1;
int virOuttakeButton2 = 1;
int displayMode = 1;
int coValue = 0;
int co2Value = 0;
float tempCO = 0.0;

bool blynkEnabled = false;
bool coSensorEnabled = true;
bool co2SensorEnabled = true;
bool in1FanEnabled = false;
bool in2FanEnabled = false;
bool out1FanEnabled = false;
bool out2FanEnabled = false;
bool read_flag = false;
bool overrideMode = false;

String in1FanStatus = "ON";
String in2FanStatus = "ON";
String out1FanStatus = "ON";
String out2FanStatus = "ON";
String firstLine = "";
String secondLine = "";

// WiFi credentials
char auth[] = "0uCLukY9NJyOJAnBLbHt4Jb6XULQZmM4";
char ssid[] = "OwenA72";
char pass[] = "multiboxes7998";

LiquidCrystal_I2C lcd(0x27, 16, 2);
HardwareSerial coSerial(1);   // ZE15-CO

unsigned long previousMillis = 0; 
unsigned long currentMillis = 0;
unsigned long lastPressTime[8]  = {0,0,0,0,0,0,0,0};
unsigned long debounceDelay = 150;
unsigned long lastWifi = 0;

MHZ19 co2Sensor(CO2RX, CO2TX); 
ZE15_CO ZE15_CO(&coSerial);

void setup() {
  Serial.begin(9600);
  coSerial.begin(9600, SERIAL_8N1, CORX, COTX);
  co2Sensor.begin(CO2RX, CO2TX);
  co2Sensor.setAutoCalibration(false);
  delay(3000);
  firstLine.reserve(20);
  secondLine.reserve(20);
  in1FanStatus.reserve(4);
  in2FanStatus.reserve(4);
  out1FanStatus.reserve(4);
  out2FanStatus.reserve(4);
  pinMode(COBUTTON, INPUT);  // Uses external resistor: GPIO -> resistor -> 3.3V (positive)
  pinMode(CO2BUTTON, INPUT);
  pinMode(AUTOBUTTON, INPUT_PULLUP);
  pinMode(DISPLAYBUTTON, INPUT_PULLUP);
  pinMode(INTAKEBUTTON1, INPUT_PULLUP);
  pinMode(INTAKEBUTTON2, INPUT_PULLUP);
  pinMode(OUTTAKEBUTTON1, INPUT_PULLUP);
  pinMode(OUTTAKEBUTTON2, INPUT_PULLUP);
  pinMode(INTAKEPIN1, OUTPUT);
  pinMode(INTAKEPIN2, OUTPUT);
  pinMode(OUTTAKEPIN1, OUTPUT);
  pinMode(OUTTAKEPIN2, OUTPUT);
  pinMode(LCDRELAY, OUTPUT);
  digitalWrite(INTAKEPIN1, HIGH);
  digitalWrite(INTAKEPIN2, HIGH);
  digitalWrite(OUTTAKEPIN1, HIGH);
  digitalWrite(OUTTAKEPIN2, HIGH);
  digitalWrite(LCDRELAY, LOW);

  WiFi.setAutoReconnect(false);
  WiFi.persistent(false);
  Blynk.config(auth);  // Do not put inside any condition
  if (blynkEnabled) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, pass);
    Blynk.connect();
    Blynk.run();
  }
  else {
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
  }

  // Initialize LCD
  Wire.begin(LCDSDA, LCDSCL);
  lcd.init();
  lcd.backlight();

  // Pre-calibration
  lcd.setCursor(0, 0);
  lcd.print("Warming up");
  lcd.setCursor(0, 1);
  lcd.print("Ready in: 60s");
  Blynk.virtualWrite(V8, "Warming up");
  Blynk.virtualWrite(V9, "Ready in: 60s");
  int timer = 60;
  while (timer >= 1) {
    delay(1000);
    secondLine = "";
    --timer;
    lcd.setCursor(0, 1);
    secondLine += "Ready in: ";
    secondLine += timer;
    secondLine += "s";
    for (int i = secondLine.length(); i <= 16; ++i) secondLine += " ";
    lcd.print(secondLine);
    Blynk.virtualWrite(V9, secondLine);
    if (timer % 2 == 0) {
      ZE15_CO.Request_CO_data(); 
      co2Sensor.getMeasurement();
    }
  }
}

BLYNK_WRITE(V0) {   // CO Sensor
  vircoButton = param.asInt();
}

BLYNK_WRITE(V1) {   // CO2 Sensor
  virco2Button = param.asInt();
}

BLYNK_WRITE(V2) {   // Auto
  virBlynkButton = param.asInt();
}

BLYNK_WRITE(V3) {   // Display
  virDisplayButton = param.asInt();
}

BLYNK_WRITE(V4) {   // Intake 1
  virIntakeButton1 = param.asInt();
}

BLYNK_WRITE(V5) {   // Intake 2
  virIntakeButton2 = param.asInt();
}

BLYNK_WRITE(V6) {   // Outtake 1
  virOuttakeButton1 = param.asInt();
}

BLYNK_WRITE(V7) {   // Outtake 2
  virOuttakeButton2 = param.asInt();
}

void loop() {
  if (blynkEnabled) {
    Blynk.run(); 
    if (!Blynk.connected()) resetVirtualButtons();  // Fixes edge case where a virtual button is pressed then Blynk connection is lost
  }

  coButton = digitalRead(COBUTTON);
  co2Button = digitalRead(CO2BUTTON);
  blynkButton = digitalRead(AUTOBUTTON);
  displayButton = digitalRead(DISPLAYBUTTON);
  intakeButton1 = digitalRead(INTAKEBUTTON1);
  intakeButton2 = digitalRead(INTAKEBUTTON2);
  outtakeButton1 = digitalRead(OUTTAKEBUTTON1);
  outtakeButton2 = digitalRead(OUTTAKEBUTTON2);

  if (coSensorEnabled || co2SensorEnabled) {
    if (coValue >= 35 || co2Value >= 2000) {
      overrideMode = true;
      digitalWrite(INTAKEPIN1, LOW);
      in1FanEnabled = true;
      digitalWrite(INTAKEPIN2, LOW);
      in2FanEnabled = true;
      digitalWrite(OUTTAKEPIN1, LOW);
      out1FanEnabled = true;
      digitalWrite(OUTTAKEPIN2, LOW);
      out2FanEnabled = true;
    }
    else if (overrideMode == false && co2Value >= 1000) {
      digitalWrite(INTAKEPIN1, LOW);
      in1FanEnabled = true;
      digitalWrite(OUTTAKEPIN1, LOW);
      out1FanEnabled = true;
      digitalWrite(INTAKEPIN2, HIGH);
      in2FanEnabled = false;
      digitalWrite(OUTTAKEPIN2, HIGH);
      out2FanEnabled = false;
    }
    else if (coValue < 15 && co2Value < 900) {
      overrideMode = false;
      digitalWrite(INTAKEPIN1, HIGH);
      in1FanEnabled = false;
      digitalWrite(INTAKEPIN2, HIGH);
      in2FanEnabled = false;
      digitalWrite(OUTTAKEPIN1, HIGH);
      out1FanEnabled = false;
      digitalWrite(OUTTAKEPIN2, HIGH);
      out2FanEnabled = false;
    }
  }
  currentMillis = millis();
  if (blynkButton == 0 || virBlynkButton == 0) {
    if (currentMillis - lastPressTime[0] >= debounceDelay) {
      blynkEnabled = !blynkEnabled;
      if (!blynkEnabled) {
        Blynk.virtualWrite(V8, "Blynk: OFF");
        Blynk.virtualWrite(V9, "Status: Offline");
        Blynk.disconnect();
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
        resetVirtualButtons();
      }
      lastPressTime[0] = millis();
    }
  }
  if (coButton == 0 || vircoButton == 0) {
    if (currentMillis - lastPressTime[1] >= debounceDelay) {
      coSensorEnabled = !coSensorEnabled;
      if (!coSensorEnabled) coValue = 0;
      lastPressTime[1] = millis();
    }
  }
  if (co2Button == 0 || virco2Button == 0) {
    if (currentMillis - lastPressTime[2] >= debounceDelay) {
      co2SensorEnabled = !co2SensorEnabled;
      if (!co2SensorEnabled) co2Value = 0;
      lastPressTime[2] = millis();
    }
  }
  if (displayButton == 0 || virDisplayButton == 0) {
    if (currentMillis - lastPressTime[3] >= debounceDelay) {
      ++displayMode;
      if (displayMode <= 0 || displayMode > 4) displayMode = 1;
      lastPressTime[3] = millis();
    }
  }
  if (!coSensorEnabled && !co2SensorEnabled) {
    if (intakeButton1 == 0 || virIntakeButton1 == 0) {
      if (currentMillis - lastPressTime[4] >= debounceDelay) {
        in1FanEnabled = !in1FanEnabled;
        if (in1FanEnabled) digitalWrite(INTAKEPIN1, LOW);
        else digitalWrite(INTAKEPIN1, HIGH);
        lastPressTime[4] = millis();
      }
    }
    if (intakeButton2 == 0 || virIntakeButton2 == 0) {
      if (currentMillis - lastPressTime[5] >= debounceDelay) {
        in2FanEnabled = !in2FanEnabled;
        if (in2FanEnabled) digitalWrite(INTAKEPIN2, LOW); 
        else digitalWrite(INTAKEPIN2, HIGH);
        lastPressTime[5] = millis();
      }
    }
    if (outtakeButton1 == 0 || virOuttakeButton1 == 0) {
      if (currentMillis - lastPressTime[6] >= debounceDelay) {
        out1FanEnabled = !out1FanEnabled;
        if (out1FanEnabled) digitalWrite(OUTTAKEPIN1, LOW);
        else digitalWrite(OUTTAKEPIN1, HIGH);
        lastPressTime[6] = millis();
      }
    }
    if (outtakeButton2 == 0 || virOuttakeButton2 == 0) {
      if (currentMillis - lastPressTime[7] >= debounceDelay) {
        out2FanEnabled = !out2FanEnabled;
        if (out2FanEnabled) digitalWrite(OUTTAKEPIN2, LOW);
        else digitalWrite(OUTTAKEPIN2, HIGH);
        lastPressTime[7] = millis();
      }
    }
  }
  if (displayMode == 1) displayPPM();
  else if (displayMode == 2) displaySensors();
  else if (displayMode == 3) displayFans();
  else displayStatus();
  
  if (currentMillis - previousMillis >= 2000) {
    if (co2SensorEnabled) {
      measurement_t m = co2Sensor.getMeasurement();
      co2Value = m.co2_ppm;
    }
    if (coSensorEnabled) ZE15_CO.Request_CO_data();
    previousMillis = millis();
  }
  if (coSensorEnabled) {
    ZE15_CO.update_data(tempCO, read_flag);
    coValue = (int)tempCO;
  }

  // Reconnect to Wi-Fi and Blynk if something goes wrong
  if (blynkEnabled && currentMillis - lastWifi >= 3000) {
    if (WiFi.status() != WL_CONNECTED) {
      if (WiFi.getMode() == WIFI_OFF) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid, pass);
      } 
      else WiFi.reconnect();
    }
    if (!Blynk.connected()) Blynk.connect(4000);
    lastWifi = millis();  // Fixes 3-second gap between reconnection attempts to be truly consistent
  }
}

void displayPPM() {
  String coReading = String(coValue);
  String co2Reading = String(co2Value);
  firstLine = "";
  secondLine = "";

  lcd.setCursor(0,0);
  firstLine += "CO:  ";
  firstLine += coReading;
  firstLine += " ppm";
  for (int i = firstLine.length();  i <= 16; ++i) firstLine += " ";
  lcd.print(firstLine);
  lcd.setCursor(0,1);
  secondLine += "CO2: ";
  secondLine += co2Reading;
  secondLine += " ppm";
  for (int i = secondLine.length();  i <= 16; ++i) secondLine += " ";
  lcd.print(secondLine);

  if (blynkEnabled) {
    Blynk.virtualWrite(V8, firstLine);
    Blynk.virtualWrite(V9, secondLine);
  }
}

void displayFans() {
  firstLine = "";
  secondLine = "";
  lcd.setCursor(0,0);
  firstLine += "IN 1: ";
  if (in1FanEnabled) {
    firstLine += "ON";
    in1FanStatus = "ON";
  }
  else {
    firstLine += "OFF";
    in1FanStatus = "OFF";
  }
  firstLine += " 2: ";
  if (in2FanEnabled) {
    firstLine += "ON";
    in2FanStatus = "ON";
  }
  else {
    firstLine += "OFF";
    in2FanStatus = "OFF";
  }
  for (int i = firstLine.length();  i <= 16; ++i) firstLine += " ";
  lcd.print(firstLine);
  lcd.setCursor(0,1);
  secondLine += "EX 1: ";
  if (out1FanEnabled) {
    secondLine += "ON";
    out1FanStatus = "ON";
  }
  else {
    secondLine += "OFF";
    out1FanStatus = "OFF";
  }
  secondLine += " 2: ";
  if (out2FanEnabled) {
    secondLine += "ON";
    out2FanStatus = "ON";
  }
  else {
    secondLine += "OFF";
    out2FanStatus = "OFF";
  }
  for (int i = secondLine.length();  i <= 16; ++i) secondLine += " ";
  lcd.print(secondLine);

  if (blynkEnabled) {
    Blynk.virtualWrite(V8, "Intake Fan 1: " + in1FanStatus + " | 2: " + in2FanStatus);
    Blynk.virtualWrite(V9, "Exhaust Fan 1: " + out1FanStatus + " | 2: " + out2FanStatus);
  }
}

void displaySensors() {
  firstLine = "";
  secondLine = "";
  lcd.setCursor(0,0);
  firstLine += "CO:  ";
  if (coSensorEnabled) firstLine += "ON";
  else firstLine += "OFF";
  for (int i = firstLine.length();  i <= 16; ++i) firstLine += " ";
  lcd.print(firstLine);
  lcd.setCursor(0,1);
  secondLine += "CO2: ";
  if (co2SensorEnabled) secondLine += "ON";
  else secondLine += "OFF";
  for (int i = secondLine.length();  i <= 16; ++i) secondLine += " ";
  lcd.print(secondLine);

  if (blynkEnabled) {
    Blynk.virtualWrite(V8, firstLine);
    Blynk.virtualWrite(V9, secondLine);
  }
}

void displayStatus() {
  firstLine = "";
  secondLine = "";
  lcd.setCursor(0, 0);
  firstLine += "Blynk: ";
  if (blynkEnabled) firstLine += "ON";
  else firstLine += "OFF";
  for (int i = firstLine.length();  i <= 16; ++i) firstLine += " ";
  lcd.print(firstLine);
  lcd.setCursor(0, 1);
  secondLine += "Status: ";
  if (Blynk.connected()) secondLine += "Online";
  else secondLine += "Offline";
  for (int i = secondLine.length();  i <= 16; ++i) secondLine += " ";
  lcd.print(secondLine);

  if (blynkEnabled) {
    Blynk.virtualWrite(V8, firstLine);
    Blynk.virtualWrite(V9, secondLine);
  }
}

void resetVirtualButtons() {
  vircoButton = 1;  // Reset all virtual buttons to not pressed
  virco2Button = 1;
  virBlynkButton = 1;
  virDisplayButton = 1;
  virIntakeButton1 = 1;
  virIntakeButton2 = 1;
  virOuttakeButton1 = 1;
  virOuttakeButton2 = 1;
}