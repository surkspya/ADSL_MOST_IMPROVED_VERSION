#include <SoftwareSerial.h>
#include "PatternEEPROM.h"

#define DE 7
#define RE 8
SoftwareSerial RS485Serial(2,3); // RX(RO)=2 TX(DI)=3

const int rowpins[3]   = {11, 10, 9};
const int colred[3]    = {A2, 4, A5};
const int colgreen[3]  = {A1, 5, A4};
const int colblue[3]   = {A0, 6, A3};

uint8_t ledcolor[3][3]  = {0};
uint8_t lastpattern[3][3]= {0};

String inputbuffer = "";
int ledno = 0; // maps to pushbuttons (1..9)
int color = 0;

volatile bool updatingdata = false; // true while parsing incoming Serial
bool patternchanged = false;
bool rs485sending = false;

PatternEEPROM eepromHandler;

void startupanimation() {
    const int steps = 4; // RED, GREEN, BLUE, AMBER
    const int loops = 1; 
    const int frameDelay = 500; 

    uint8_t colors[steps] = {1, 2, 3, 4}; // RED, GREEN, BLUE, AMBER

    for (int l = 0; l < loops; l++) {
        for (int s = 0; s < steps; s++) {
            for (int r = 0; r < 3; r++) {
                digitalWrite(rowpins[r], LOW);

                for (int c = 0; c < 3; c++) {
                    switch (colors[s]) {
                        case 1: digitalWrite(colred[c], HIGH); digitalWrite(colgreen[c], LOW); digitalWrite(colblue[c], LOW); break;
                        case 2: digitalWrite(colred[c], LOW); digitalWrite(colgreen[c], HIGH); digitalWrite(colblue[c], LOW); break;
                        case 3: digitalWrite(colred[c], LOW); digitalWrite(colgreen[c], LOW); digitalWrite(colblue[c], HIGH); break;
                        case 4: digitalWrite(colred[c], HIGH); digitalWrite(colgreen[c], HIGH); digitalWrite(colblue[c], LOW); break;
                        default: digitalWrite(colred[c], LOW); digitalWrite(colgreen[c], LOW); digitalWrite(colblue[c], LOW); break;
                    }
                }

                // enable row
                digitalWrite(rowpins[r], HIGH);
            }

            delay(frameDelay); 

            // turn all LEDs off before next color
            for (int r = 0; r < 3; r++) digitalWrite(rowpins[r], LOW);
            for (int c = 0; c < 3; c++) {
                digitalWrite(colred[c], LOW);
                digitalWrite(colgreen[c], LOW);
                digitalWrite(colblue[c], LOW);
            }
        }
    }
    for (int r = 0; r < 3; r++) digitalWrite(rowpins[r], LOW);
    for (int c = 0; c < 3; c++) {
        digitalWrite(colred[c], LOW);
        digitalWrite(colgreen[c], LOW);
        digitalWrite(colblue[c], LOW);
    }
}


void sendClearToRS485() {
 // Serial.println("[RS485 TX] Sending CLEAR message to downstream (Nano3).");
  digitalWrite(DE, HIGH);
  digitalWrite(RE, HIGH);
  delayMicroseconds(200);

  RS485Serial.println("CLEAR");
  RS485Serial.flush();
  delay(2);

  digitalWrite(DE, LOW);
  digitalWrite(RE, LOW);
  delay(3);

 // Serial.println("[RS485 TX] CLEAR sent.");
}

// forward current pattern over RS485 (sends 1..9 lines + END)
void forwardpatterntoRS485() {
  rs485sending = true;

 // Serial.println("[RS485 TX] forwardpatterntoRS485() begin");

  // backup pattern (safe-guard)
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++)
      lastpattern[r][c] = ledcolor[r][c];

  // Put RS485 transceiver into TX mode
  digitalWrite(DE, HIGH);
  digitalWrite(RE, HIGH);
  delayMicroseconds(200);

  // Send all 9 LED states; keep refreshing display between sends
  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 3; c++) {
      int ledindex = r * 3 + c + 1;
      int colorvalue = ledcolor[r][c];

      RS485Serial.print(ledindex);
      RS485Serial.print(" ");
      RS485Serial.println(colorvalue);

      // keep local display alive while sending
      refreshled();
      delayMicroseconds(200); 
    }
  }

  RS485Serial.println("END");
  RS485Serial.flush();
  delay(2);

  // return transceiver to RX mode and allow bus to settle
  digitalWrite(DE, LOW);
  digitalWrite(RE, LOW);
  delay(3);

  // restore pattern 
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++)
      ledcolor[r][c] = lastpattern[r][c];

  
  rs485sending = false;
  for (int i = 0; i < 4; i++) {
    refreshled();
    delay(1);
  }

  //Serial.println("[RS485 TX] Pattern forwarded to downstream (END).");
}


void setup() {
  Serial.begin(9600);          
  RS485Serial.begin(9600);      

  pinMode(DE, OUTPUT);
  pinMode(RE, OUTPUT);
  digitalWrite(DE, LOW);
  digitalWrite(RE, LOW); // start in receive mode

  for (int i = 0; i < 3; i++) {
    pinMode(rowpins[i], OUTPUT);
    pinMode(colred[i], OUTPUT);
    pinMode(colgreen[i], OUTPUT);
    pinMode(colblue[i], OUTPUT);

    digitalWrite(rowpins[i], LOW);
    digitalWrite(colred[i], LOW);
    digitalWrite(colblue[i], LOW);
    digitalWrite(colgreen[i], LOW);
  }
  startupanimation();

  delay(500);

 // Serial.println("[INIT] Nano2 booting...");
  eepromHandler.load(ledcolor);
 // Serial.println("[INIT] EEPROM load completed.");

  // Check if EEPROM had any non-zero entry
  bool anyNonZero = false;
  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 3; c++) {
      if (ledcolor[r][c] > 0 && ledcolor[r][c] <= 4) {
        anyNonZero = true;
        break;
      }
    }
    if (anyNonZero) break;
  }

  if (anyNonZero) {
  //  Serial.println("[INIT] Valid pattern found in EEPROM. Displaying and forwarding to downstream.");
    patternchanged = true;       // ensure display will show it
    // forward to downstream so Nano3 mirrors this state on boot
    forwardpatterntoRS485();
   // Serial.println("[INIT] Startup pattern forwarded to downstream (Nano3).");
  } else {
   // Serial.println("[INIT] EEPROM empty or cleared. LEDs remain OFF.");
    // ensure downstream also OFF
    sendClearToRS485();
  }

  delay(100);
}

void loop() {
  receivedata();

  // Refresh display whenever we are NOT parsing incoming serial.
  // We allow refresh even while rs485sending (refresh occurs inside forward as well),
  // because forward calls refreshled() between sends — this ensures no blanking.
  if (!updatingdata) {
    refreshled();
  }
}


void receivedata() {
  if (!Serial.available()) return;

  updatingdata = true;
 // Serial.println("[RX] Serial data available - parsing...");

  while (Serial.available()) {
    char data = Serial.read();

    if (data == '\n' || data == '\r') {
      if (inputbuffer.length() > 0) {
        Serial.print("[RX] Full command: ");
        Serial.println(inputbuffer);

       
        if (inputbuffer == "CLEAR") {
       //   Serial.println("[CMD] CLEAR received from Nano1 - clearing EEPROM & turning LEDs OFF.");
          eepromHandler.clear(ledcolor); // clear eeprom storage and (if implemented) ledcolor
          // ensure local memory is OFF
          for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
              ledcolor[r][c] = 0;

          patternchanged = true;
          // forward CLEAR to downstream
          sendClearToRS485();
           refreshled();
  delay(10);

  //Serial.println("[CMD] Sending CLEAR_EEPROM_MODE to downstream (Nano3).");
  digitalWrite(DE, HIGH);
  digitalWrite(RE, HIGH);
  delayMicroseconds(200);
  RS485Serial.println("CLEAR_EEPROM_MODE");
  RS485Serial.flush();
  delay(2);
  digitalWrite(DE, LOW);
  digitalWrite(RE, LOW);
  delay(3);
  //Serial.println("[RS485 TX] CLEAR_EEPROM_MODE sent.");

  //Serial.println("[CMD] EEPROM_CLEARED and downstream notified.");
   }
        // support REQUEST_PATTERN
        else if (inputbuffer == "REQUEST_PATTERN") {
          Serial.println("[CMD] REQUEST_PATTERN received - forwarding current pattern.");
          forwardpatterntoRS485();
          Serial.println("[CMD] PATTERN_SENT");
        }
        // END -> finalize and forward pattern
        else if (inputbuffer == "END") {
          Serial.println("[CMD] END received - forwarding current pattern to downstream.");
          eepromHandler.save(ledcolor); // ensure saved
          forwardpatterntoRS485();
          patternchanged = false; // reset flag after forward
          Serial.println("[CMD] END handling complete.");
        }
        // LOADEEPROM (backwards-compatible) -> load and forward
        else if (inputbuffer == "LOADEEPROM") {
          Serial.println("[CMD] LOADEEPROM received - loading EEPROM and forwarding.");
          eepromHandler.load(ledcolor);
          patternchanged = true;
          forwardpatterntoRS485();
          Serial.println("[CMD] LOADEEPROM handling complete.");
        }
        else {
          int spaceindex = inputbuffer.indexOf(' ');
          if (spaceindex > 0) {
            ledno = inputbuffer.substring(0, spaceindex).toInt();
            color = inputbuffer.substring(spaceindex + 1).toInt();
            if (ledno >= 1 && ledno <= 9 && color >= 0 && color <= 4) {
              int row = (ledno - 1) / 3;
              int col = (ledno - 1) % 3;
            //ledcolor[row][col] = color;
            // ledcolor[row][col] = (color + 1) % 5;
             ledcolor[row][col] = (ledcolor[row][col] + 1) % 5;
    
              patternchanged = true;

              // save to eeprom
              eepromHandler.save(ledcolor);
             // Serial.print("[CMD] LED updated: ");
              Serial.print(ledno);
              Serial.print(" -> ");
              Serial.println(color);
            //  Serial.println("[EEPROM] Pattern saved after update.");
            } else {
            //  Serial.println("[WARN] Received invalid LED index or color - ignored.");
            }
          } else {
          //  Serial.println("[WARN] Unknown command received - ignored.");
          }
        }

        inputbuffer = "";
      }
    } else {
      inputbuffer += data;
      if (inputbuffer.length() > 40) {
        inputbuffer = "";
      //  Serial.println("[WARN] Input buffer overflow - clearing.");
      }
    }
  } // while Serial.available

  updatingdata = false;

  if (patternchanged) {
    Serial.println("[STATE] patternchanged -> refreshled will show updated pattern.");
    refreshled();
  } else {
    Serial.println("[STATE] no patternchanged.");
  }
}
/*
//multiplexing
void refreshled() {
  if (updatingdata) return; // while parsing incoming serial, avoid racing

  // scan each row
  for (int r = 0; r < 3; r++) {
    // make sure all rows are off before changing column outputs
    for (int i = 0; i < 3; i++) digitalWrite(rowpins[i], LOW);
    //delayMicroseconds(50); // small settle time

    // turn off all columns first to avoid ghosting
    for (int c = 0; c < 3; c++) {
      digitalWrite(colred[c], LOW);
      digitalWrite(colgreen[c], LOW);
      digitalWrite(colblue[c], LOW);
    }
    delayMicroseconds(30);


    // set column outputs for this row
    for (int c = 0; c < 3; c++) {
      switch (ledcolor[r][c]) {
        case 1: // RED
          digitalWrite(colred[c], HIGH);
          break;
        case 2: // GREEN
          digitalWrite(colgreen[c], HIGH);
          break;
        case 3: // BLUE
          digitalWrite(colblue[c], HIGH);
          break;
        case 4: // AMBER (RED+GREEN)
          digitalWrite(colred[c], HIGH);
          digitalWrite(colgreen[c], HIGH);
          break;
        default: // OFF -> all columns LOW
          break;
      }
    }

    // enable this row for a short time (adjust for brightness)
    digitalWrite(rowpins[r], HIGH);
    delayMicroseconds(200); // row on-time (try 200..400 to tune)
    digitalWrite(rowpins[r], LOW);

    // clear columns to avoid bleed into next row
    for (int c = 0; c < 3; c++) {
      digitalWrite(colred[c], LOW);
      digitalWrite(colgreen[c], LOW);
      digitalWrite(colblue[c], LOW);
    }
  }
  */
/*
  // tuned multiplex refresh (drop-in replacement)
void refreshled() {
  // avoid racing with serial parsing or RS485 forward which may call refresh as well
  if (updatingdata || rs485sending) return;

  // make sure ALL rows off and ALL columns off up front
  for (int i = 0; i < 3; i++) {
    digitalWrite(rowpins[i], LOW);
    digitalWrite(colred[i], LOW);
    digitalWrite(colgreen[i], LOW);
    digitalWrite(colblue[i], LOW);
  }

  // small settle to let lines stop ringing or float
  delayMicroseconds(50); // try 30..100 if needed

  // scan each row
  for (int r = 0; r < 3; r++) {
    // ensure rows still off and columns cleared before we set columns for this row
    for (int i = 0; i < 3; i++) {
      digitalWrite(rowpins[i], LOW);
    }
    for (int c = 0; c < 3; c++) {
      digitalWrite(colred[c], LOW);
      digitalWrite(colgreen[c], LOW);
      digitalWrite(colblue[c], LOW);
    }

    // tiny settle
    delayMicroseconds(20);

    // set column outputs for this row only
    for (int c = 0; c < 3; c++) {
      // ensure default OFF first
      // then set only the required lines HIGH
      switch (ledcolor[r][c]) {
        case 1: // RED
          digitalWrite(colred[c], HIGH);
          break;
        case 2: // GREEN
          digitalWrite(colgreen[c], HIGH);
          break;
        case 3: // BLUE
          digitalWrite(colblue[c], HIGH);
          break;
        case 4: // AMBER (RED+GREEN)
          digitalWrite(colred[c], HIGH);
          digitalWrite(colgreen[c], HIGH);
          break;
        default: // OFF -> nothing HIGH
          break;
      }
    }

    // tiny settle AFTER driving column outputs and BEFORE enabling row
    delayMicroseconds(20);

    // enable this row for a short time (adjust for brightness)
    digitalWrite(rowpins[r], HIGH);
    delayMicroseconds(300); // increase if dim; try 200..600 to tune brightness vs ghosting
    digitalWrite(rowpins[r], LOW);

    // immediately clear columns to avoid bleed into next row
    for (int c = 0; c < 3; c++) {
      digitalWrite(colred[c], LOW);
      digitalWrite(colgreen[c], LOW);
      digitalWrite(colblue[c], LOW);
    }

    // a tiny gap between rows
    delayMicroseconds(20);
  }
}
*/
/*
void refreshled() {
  if (updatingdata || rs485sending) return;

  // Pre-turn off everything
  for (int i = 0; i < 3; i++) {
    digitalWrite(rowpins[i], LOW);
    digitalWrite(colred[i], LOW);
    digitalWrite(colgreen[i], LOW);
    digitalWrite(colblue[i], LOW);
  }
  
  // Longer initial settle
  delayMicroseconds(200);
  
  for (int r = 0; r < 3; r++) {
    // DOUBLE CLEAR: Extra safety for ghost-prone column 3
    for (int c = 0; c < 3; c++) {
      digitalWrite(colred[c], LOW);
      digitalWrite(colgreen[c], LOW);
      digitalWrite(colblue[c], LOW);
    }
    for (int i = 0; i < 3; i++) {
      digitalWrite(rowpins[i], LOW);
    }
    
    delayMicroseconds(100); // Settle after clear
    
    // Set columns
    for (int c = 0; c < 3; c++) {
      if (ledcolor[r][c] == 1) digitalWrite(colred[c], HIGH);
      else if (ledcolor[r][c] == 2) digitalWrite(colgreen[c], HIGH);
      else if (ledcolor[r][c] == 3) digitalWrite(colblue[c], HIGH);
      else if (ledcolor[r][c] == 4) {
        digitalWrite(colred[c], HIGH);
        digitalWrite(colgreen[c], HIGH);
      }
    }
    
    delayMicroseconds(20);
    digitalWrite(rowpins[r], HIGH);
    delayMicroseconds(350);
    digitalWrite(rowpins[r], LOW);
    delayMicroseconds(80);
  }
}
*/

void refreshled() {
  if (updatingdata || rs485sending) return;

  // Use direct port manipulation for faster, more precise control
  // This eliminates Arduino digitalWrite overhead
  
  for (int r = 0; r < 3; r++) {
    // STEP 1: Turn OFF ALL rows and columns simultaneously
    for (int i = 0; i < 3; i++) {
      digitalWrite(rowpins[i], LOW);
      digitalWrite(colred[i], LOW);
      digitalWrite(colgreen[i], LOW);
      digitalWrite(colblue[i], LOW);
    }
    
    // STEP 2: Extended settling time - CRITICAL for ghost elimination
    delayMicroseconds(300); // Increased to 300μs
    
    // STEP 3: Set columns for current row
    for (int c = 0; c < 3; c++) {
      switch (ledcolor[r][c]) {
        case 1: 
          digitalWrite(colred[c], HIGH);
          digitalWrite(colgreen[c], LOW);  // Explicitly set others LOW
          digitalWrite(colblue[c], LOW);
          break;
        case 2: 
          digitalWrite(colred[c], LOW);
          digitalWrite(colgreen[c], HIGH);
          digitalWrite(colblue[c], LOW);
          break;
        case 3: 
          digitalWrite(colred[c], LOW);
          digitalWrite(colgreen[c], LOW);
          digitalWrite(colblue[c], HIGH);
          break;
        case 4: 
          digitalWrite(colred[c], HIGH);
          digitalWrite(colgreen[c], HIGH);
          digitalWrite(colblue[c], LOW);  // Explicitly set blue LOW
          break;
        default: 
          digitalWrite(colred[c], LOW);
          digitalWrite(colgreen[c], LOW);
          digitalWrite(colblue[c], LOW);
          break;
      }
    }
    
    // STEP 4: Tiny settle before enabling row
    delayMicroseconds(50);
    
    // STEP 5: Enable ONLY current row
    digitalWrite(rowpins[r], HIGH);
    
    // STEP 6: Keep row ON for shorter time (reduces ghost visibility)
    delayMicroseconds(250); // Reduced from 350 to 250
    
    // STEP 7: Turn OFF current row FIRST
    digitalWrite(rowpins[r], LOW);
    
    // STEP 8: Immediately clear columns after turning off row
    for (int c = 0; c < 3; c++) {
      digitalWrite(colred[c], LOW);
      digitalWrite(colgreen[c], LOW);
      digitalWrite(colblue[c], LOW);
    }
    
    // STEP 9: Extended gap between rows
    delayMicroseconds(150);
  }
}
