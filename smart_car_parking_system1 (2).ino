#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_NeoPixel.h>
#include <Servo.h>
#include <Keypad.h>

// PINS
#define pingPin   13
#define neoPin    2
#define PIRPin    3
#define buzzerPin 4
#define servoIn   5
#define servoOut  6
#define redLed    7
#define greenLed  8

// LCD
LiquidCrystal_I2C lcd(0x27, 16, 2);

// NEOPIXEL
#define neoCount 12
Adafruit_NeoPixel pixels(neoCount, neoPin, NEO_GRB + NEO_KHZ800);

// SERVO
Servo serv_in;
Servo serv_out;

// KEYPAD
const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

byte rowPins[ROWS] = {9, 10, 11, 12};
byte colPins[COLS] = {A0, A1, A2, A3};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// PASSWORD
String correctCode = "1234";
String enteredCode = "";

// CONSTANTS
#define barLow  0
#define barHigh 90
#define carDelay 4000
#define capacity 12
#define minDistance 100

// VARIABLES
bool en_entry = false;
volatile bool exitRequest = false;
long pingDistance = 0;
int availableSpots = 4;

// BUZZER
void beepOnce() {
  tone(buzzerPin, 1000, 200);
  delay(250);
}

void beepTwice() {
  tone(buzzerPin, 1000, 150);
  delay(200);
  tone(buzzerPin, 1000, 150);
  delay(200);
}

// show parking status on ring
void updateNeoParking() {
  for (int i = 0; i < neoCount; i++) {
    if (i < availableSpots) {
      pixels.setPixelColor(i, pixels.Color(0, 150, 0));   // green = free
    } else {
      pixels.setPixelColor(i, pixels.Color(150, 0, 0));   // red = taken
    }
  }
  pixels.show();
}

// yellow while waiting for password
void showWaitingColor() {
  for (int i = 0; i < neoCount; i++) {
    pixels.setPixelColor(i, pixels.Color(150, 150, 0));
  }
  pixels.show();
}

// full parking = all red
void showParkingFull() {
  for (int i = 0; i < neoCount; i++) {
    pixels.setPixelColor(i, pixels.Color(150, 0, 0));
  }
  pixels.show();
}

bool checkPassword() {
  enteredCode = "";

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Enter Password");
  lcd.setCursor(0, 1);

  unsigned long startTime = millis();

  while (true) {
    char key = keypad.getKey();

    if (key) {
      if (key >= '0' && key <= '9') {
        if (enteredCode.length() < 4) {
          enteredCode += key;
          lcd.setCursor(enteredCode.length() - 1, 1);
          lcd.print("*");
        }
      }
      else if (key == '*') {
        enteredCode = "";
        lcd.setCursor(0, 1);
        lcd.print("                ");
        lcd.setCursor(0, 1);
      }
      else if (key == '#') {
        break;
      }
      delay(200);
    }

    if (millis() - startTime > 10000) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Timeout");
      delay(1000);
      return false;
    }
  }

  if (enteredCode == correctCode) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Correct");
    lcd.setCursor(0, 1);
    lcd.print("Password");
    delay(1000);
    return true;
  } else {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Wrong");
    lcd.setCursor(0, 1);
    lcd.print("Password");
    beepTwice();
    delay(1500);
    return false;
  }
}

long getPingDistance() {
  pinMode(pingPin, OUTPUT);
  digitalWrite(pingPin, LOW);
  delayMicroseconds(5);

  digitalWrite(pingPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(pingPin, LOW);

  pinMode(pingPin, INPUT);
  long duration = pulseIn(pingPin, HIGH, 30000);

  if (duration == 0) return -1;

  return duration / 29 / 2;
}

void openGate() {
  digitalWrite(greenLed, HIGH);
  digitalWrite(redLed, LOW);

  if (en_entry) {
    serv_in.write(barHigh);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Gate Opening");
    lcd.setCursor(0, 1);
    lcd.print("Car Enter");
    beepOnce();
  } else {
    serv_out.write(barHigh);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Exit Gate Open");
    lcd.setCursor(0, 1);
    lcd.print("Car Exit");
    beepTwice();
  }
}

void closeGate() {
  if (en_entry) {
    serv_in.write(barLow);
  } else {
    serv_out.write(barLow);
  }

  digitalWrite(greenLed, LOW);
  digitalWrite(redLed, HIGH);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Gate Closed");
  delay(1000);
}

void letCarOut() {
  exitRequest = true;
}

void showIdle() {
  digitalWrite(greenLed, LOW);
  digitalWrite(redLed, HIGH);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Free Spots:");
  lcd.setCursor(0, 1);
  lcd.print(availableSpots);

  updateNeoParking();
}

void setup() {
  Serial.begin(9600);

  serv_in.attach(servoIn);
  serv_out.attach(servoOut);

  serv_in.write(barLow);
  serv_out.write(barLow);

  pinMode(redLed, OUTPUT);
  pinMode(greenLed, OUTPUT);
  pinMode(PIRPin, INPUT);
  pinMode(buzzerPin, OUTPUT);

  digitalWrite(redLed, HIGH);
  digitalWrite(greenLed, LOW);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("LU Smart Parking");
  lcd.setCursor(0, 1);
  lcd.print("System");
  delay(2000);
  lcd.clear();

  pixels.begin();
  pixels.setBrightness(50);
  updateNeoParking();

  attachInterrupt(digitalPinToInterrupt(PIRPin), letCarOut, RISING);
}

void loop() {
  // EXIT LOGIC
  if (exitRequest) {
    exitRequest = false;

    if (availableSpots < capacity) {
      en_entry = false;
      openGate();
      delay(carDelay);
      closeGate();

      availableSpots++;         // spot becomes free after car exits
      updateNeoParking();
    }
  }

  pingDistance = getPingDistance();

  // IF PARKING FULL
  if (availableSpots <= 0) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Parking Full");
    lcd.setCursor(0, 1);
    lcd.print("Gate Locked");

    digitalWrite(greenLed, LOW);
    digitalWrite(redLed, HIGH);

    showParkingFull();   // all red
    delay(500);
    return;
  }

  // IF CAR DETECTED AT ENTRY
  if (pingDistance > 0 && pingDistance <= minDistance) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Car Detected");
    lcd.setCursor(0, 1);
    lcd.print("Press A");

    showWaitingColor();

    unsigned long waitStart = millis();
    bool startPassword = false;

    while (millis() - waitStart < 8000) {
      char key = keypad.getKey();

      if (key == 'A') {
        startPassword = true;
        break;
      }
    }

    if (startPassword) {
      if (checkPassword()) {

        // check again before opening gate
        if (availableSpots > 0) {
          en_entry = true;

          openGate();

          availableSpots--;     // one spot taken now
          updateNeoParking();   // show remaining spots on ring immediately

          lcd.clear();
          lcd.setCursor(0, 0);
          lcd.print("Available:");
          lcd.setCursor(0, 1);
          lcd.print(availableSpots);

          delay(carDelay);
          closeGate();
          en_entry = false;
        } else {
          lcd.clear();
          lcd.setCursor(0, 0);
          lcd.print("Parking Full");
          lcd.setCursor(0, 1);
          lcd.print("No Entry");
          showParkingFull();
          beepTwice();
          delay(1500);
        }

      } else {
        updateNeoParking();
      }
    } else {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("No Input");
      delay(1000);
      updateNeoParking();
    }
  } else {
    showIdle();
    delay(300);
  }
}