#include <SPI.h>
#include <MFRC522.h>
#include <ThreeWire.h>
#include <RtcDS1302.h>

// MFRC522 Pins
#define SS_PIN 10
#define RST_PIN 9

// LED & Button Pins
#define LED_GRN 7
#define LED_RED 8
const int buttonPin = 3;

// DS1302 RTC Pins (DAT/IO = 4, CLK/SCLK = 5, RST/CE = 6)
ThreeWire myWire(4, 5, 6);
RtcDS1302<ThreeWire> Rtc(myWire);

volatile bool newPress = false;
unsigned long lastPressTime = 0;

bool manual = false;
String pendingAction = "";

const int MAX = 20;
String tag_Arr[MAX] = {"B3718040", "76DC3F29", "4743C55F"};
int tagCount = 3;

String tagID = "";
MFRC522 mfrc522(SS_PIN, RST_PIN);

void setup() {
  pinMode(LED_GRN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(buttonPin, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(buttonPin), buttonPress, FALLING);

  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();

  // Initialize DS1302 RTC
  Rtc.Begin();
  RtcDateTime compiled = RtcDateTime(__DATE__, __TIME__);

  if (!Rtc.IsDateTimeValid()) {
    Rtc.SetDateTime(compiled);
  }
  if (Rtc.GetIsWriteProtected()) {
    Rtc.SetIsWriteProtected(false);
  }
  if (!Rtc.GetIsRunning()) {
    Rtc.SetIsRunning(true);
  }
  if (Rtc.GetDateTime() < compiled) {
    Rtc.SetDateTime(compiled);
  }

  Serial.println("Auto Mode");
  Serial.println("TIMESTAMP           | UID      | STATUS");
  Serial.println("-----------------------------------------");
}

void loop() {
  if (newPress) {
    newPress = false;
    if (millis() - lastPressTime > 500) {
      lastPressTime = millis();
      manual = !manual;
      pendingAction = "";

      if (manual) {
        Serial.println("Manual Mode");
        Serial.println("Type 'Add' or 'Remove' (or press button to exit):");
      } else {
        Serial.println("Auto Mode");
        Serial.println("TIMESTAMP           | UID      | STATUS");
        Serial.println("-----------------------------------------");
      }
    }
  }

  if (manual) {
    runManualMode();
  } else {
    runNormalMode();
  }
}

// Formats RTC date & time as "YYYY-MM-DD HH:MM:SS"
String getTimestamp() {
  RtcDateTime now = Rtc.GetDateTime();
  char buf[20];
  snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u",
           now.Year(), now.Month(), now.Day(),
           now.Hour(), now.Minute(), now.Second());
  return String(buf);
}

void runNormalMode() {
  if (readID()) {
    bool isApproved = (findTagIndex(tagID) != -1);
    String timestamp = getTimestamp();

    // Print clean formatted log directly to Serial Monitor
    Serial.print(timestamp);
    Serial.print(" | ");
    Serial.print(tagID);
    Serial.print(" | ");
    Serial.println(isApproved ? "APPROVED" : "DECLINED");

    if (isApproved) {
      digitalWrite(LED_GRN, HIGH);
      delay(2400);
      digitalWrite(LED_GRN, LOW);
    } else {
      digitalWrite(LED_RED, HIGH);
      delay(2400);
      digitalWrite(LED_RED, LOW);
    }
  }
}

void runManualMode() {
  if (pendingAction == "" && Serial.available() > 0) {
    String choice = Serial.readStringUntil('\n');
    choice.trim();

    if (choice.equalsIgnoreCase("Add")) {
      if (tagCount >= MAX) {
        Serial.println("ERR: Memory Full;");
      } else {
        pendingAction = "ADD";
      }
    } else if (choice.equalsIgnoreCase("Remove")) {
      pendingAction = "REMOVE";
    } else {
      Serial.println("ERR:Misinput; Add/Remove:");
    }
  }

  if (pendingAction != "" && readID()) {
    if (pendingAction == "ADD") {
      if (findTagIndex(tagID) != -1) {
        Serial.println("ERR:UID already Qualified;");
      } else {
        tag_Arr[tagCount++] = tagID;
        Serial.println("UID Qualified: " + tagID);
      }
    } else if (pendingAction == "REMOVE") {
      int index = findTagIndex(tagID);
      if (index == -1) {
        Serial.println("ERR:UID not Qualified;");
      } else {
        for (int i = index; i < tagCount - 1; i++) {
          tag_Arr[i] = tag_Arr[i + 1];
        }
        tag_Arr[--tagCount] = "";
        Serial.println("UID Removed: " + tagID);
      }
    }

    pendingAction = "";
    Serial.println("Add/Remove:");
  }
}

int findTagIndex(String uid) {
  for (int i = 0; i < tagCount; i++) {
    if (tag_Arr[i] == uid) return i;
  }
  return -1;
}

boolean readID() {
  if (!mfrc522.PICC_IsNewCardPresent()) return false;
  if (!mfrc522.PICC_ReadCardSerial()) return false;

  tagID = "";
  for (uint8_t i = 0; i < 4; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10) tagID.concat("0");
    tagID.concat(String(mfrc522.uid.uidByte[i], HEX));
  }
  tagID.toUpperCase();
  mfrc522.PICC_HaltA();
  return true;
}

void buttonPress() {
  newPress = true;
}