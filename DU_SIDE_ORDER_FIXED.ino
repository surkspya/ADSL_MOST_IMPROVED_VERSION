#include <SoftwareSerial.h>

#define DE 7
#define RE 8

// RS485 RX-only link
SoftwareSerial RS485Serial(2, 3);  // RO = 2 (RX), DI = 3 (TX — unused)

const int rowPins[3] = {9, 12, 11};

const int colRed[3]   = {A3, 4, A0};
const int colGreen[3] = {A4, 5, A1};
const int colBlue[3]  = {A5, 6, A2};

uint8_t ledColor[3][3] = {0};  // 0=OFF, 1=RED, 2=GREEN, 3=BLUE, 4=AMBER

String inputBuffer = "";
int ledNo = 0;
int color = 0;
bool newData = false;
volatile bool updatingData = false;  // prevents ghosting during data RX

void setup() {
  Serial.begin(9600);
  RS485Serial.begin(9600);

  pinMode(DE, OUTPUT);
  pinMode(RE, OUTPUT);

  // RX only
  digitalWrite(DE, LOW);
  digitalWrite(RE, LOW);

  for (int i = 0; i < 3; i++) {
    pinMode(rowPins[i], OUTPUT);
    pinMode(colRed[i], OUTPUT);
    pinMode(colGreen[i], OUTPUT);
    pinMode(colBlue[i], OUTPUT);

    digitalWrite(rowPins[i], LOW);
    digitalWrite(colRed[i], LOW);
    digitalWrite(colGreen[i], LOW);
    digitalWrite(colBlue[i], LOW);
  }

 // Serial.println("NANO3: RS485(2) Ready (RX-Only)");
}

void loop() {
  receiveRS485();
/*
  if (newData) {
    newData = false;
  }
*/
  if (!updatingData) {
    refreshLED();
  }
}

void receiveRS485() {
   if (!RS485Serial.available()) return;
  // Turn off LEDs before updating
  for (int r = 0; r < 3; r++) digitalWrite(rowPins[r], LOW);
  for (int c = 0; c < 3; c++) {
    digitalWrite(colRed[c], LOW);
    digitalWrite(colGreen[c], LOW);
    digitalWrite(colBlue[c], LOW);
  }

  updatingData = true;

  while (RS485Serial.available()) {
    char c = RS485Serial.read();

    if (c == '\n' || c == '\r') {
      if (inputBuffer.length() > 0) {
        parseCommand(inputBuffer);
        inputBuffer = "";
      }
    } else {
      inputBuffer += c;
      if (inputBuffer.length() > 30){
        inputBuffer = ""; 
    }
  }
}
  updatingData = false;
}

void parseCommand(String cmd) {
  cmd.trim();

  if (cmd == "CLEAR" || cmd == "CLEAR_EEPROM_MODE") {
    for (int r = 0; r < 3; r++)
      for (int c = 0; c < 3; c++)
        ledColor[r][c] = 0;

    Serial.println("NANO3: CLEAR_EEPROM_MODE → LEDs OFF");
    newData = true;
    return;
  }

  if (cmd == "LOADEEPROM") {
    Serial.println("NANO3: LOADEEPROM pattern replay start");
    return;
  }

  if (cmd == "END") {
    Serial.println("NANO3: END pattern applied");
    newData = true;
    return;
  }

  int spaceIndex = cmd.indexOf(' ');
  if (spaceIndex > 0) {
    ledNo = cmd.substring(0, spaceIndex).toInt();
    color = cmd.substring(spaceIndex + 1).toInt();

    if (ledNo >= 1 && ledNo <= 9 && color >= 0 && color <= 4) {
      int row = (ledNo - 1) / 3;
      int col = (ledNo - 1) % 3;
      ledColor[row][col] = color;
      newData = true;

      Serial.print("NANO3: LED ");
      Serial.print(ledNo);
      Serial.print(" → COLOR ");
      Serial.println(color);
    }
  }
}

void refreshLED() {
  if (updatingData) return;

  for (int r = 0; r < 3; r++) {
    // Reset all rows
    for (int i = 0; i < 3; i++) digitalWrite(rowPins[i], LOW);
    delayMicroseconds(50);

    // Reset columns
    for (int c = 0; c < 3; c++) {
      digitalWrite(colRed[c], LOW);
      digitalWrite(colGreen[c], LOW);
      digitalWrite(colBlue[c], LOW);
    }
    delayMicroseconds(100);

    for (int c = 0; c < 3; c++) {
      switch (ledColor[r][c]) {
        case 0:
          digitalWrite(colRed[c], LOW);
          digitalWrite(colGreen[c], LOW);
          digitalWrite(colBlue[c], LOW);
          break;
        case 1:
          digitalWrite(colRed[c], HIGH);
          digitalWrite(colGreen[c], LOW);
          digitalWrite(colBlue[c], LOW);
          break;
        case 2:
          digitalWrite(colRed[c], LOW);
          digitalWrite(colGreen[c], HIGH);
          digitalWrite(colBlue[c], LOW);
          break;
        case 3:
          digitalWrite(colRed[c], LOW);
          digitalWrite(colGreen[c], LOW);
          digitalWrite(colBlue[c], HIGH);
          break;
        case 4:
          digitalWrite(colRed[c], HIGH);
          digitalWrite(colGreen[c], HIGH);
          digitalWrite(colBlue[c], LOW);
          break;
        default:
          digitalWrite(colRed[c], LOW);
          digitalWrite(colGreen[c], LOW);
          digitalWrite(colBlue[c], LOW);
          break;
      }
    }

    digitalWrite(rowPins[r], HIGH);
    delayMicroseconds(800);

    // Turn off current row
    digitalWrite(rowPins[r], LOW);
    for (int c = 0; c < 3; c++) {
      digitalWrite(colRed[c], LOW);
      digitalWrite(colGreen[c], LOW);
      digitalWrite(colBlue[c], LOW);
    }
  }
}
