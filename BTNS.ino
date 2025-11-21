#define TOTAL_BTNS 9
const int btnpins[TOTAL_BTNS] = {12,6,A2,11,5,A1,10,4,A0};
const int masterbtnpin = 9;

int btnstate[TOTAL_BTNS];
int lastbtnstate[TOTAL_BTNS];
unsigned long lastdebouncetime[TOTAL_BTNS];
const unsigned long debouncedelay = 50;

unsigned long masterbtnpressstart = 0;
bool masterbtnactive = false;
bool cleartriggered = false;
bool anybtnpressedduringhold = false;

void setup() {
  Serial.begin(9600);
  pinMode(masterbtnpin, INPUT_PULLUP);

  for(int i = 0; i < TOTAL_BTNS; i++){
    pinMode(btnpins[i], INPUT_PULLUP);
    lastbtnstate[i] = HIGH;
    btnstate[i] = HIGH;
  }

  delay(100);
}

void loop() {
  int masterbtnstate = digitalRead(masterbtnpin);

  // Master button pressed
  if(masterbtnstate == LOW){
    if(!masterbtnactive){
      masterbtnactive = true;
      masterbtnpressstart = millis();
      cleartriggered = false;
      anybtnpressedduringhold = false;
    }

    // Handle pushbuttons only if clear sequence not triggered
    if(!cleartriggered){
      for(int i = 0; i < TOTAL_BTNS; i++){
        int reading = digitalRead(btnpins[i]);

        if(reading != lastbtnstate[i]){
          lastdebouncetime[i] = millis();
        }

        if((millis() - lastdebouncetime[i]) > debouncedelay){
          if(reading != btnstate[i]){
            btnstate[i] = reading;
            if(btnstate[i] == LOW){
              anybtnpressedduringhold = true;

              int ledindex = i + 1;
              Serial.print(ledindex);
              Serial.print(" ");
              Serial.println("Sent -> ");
              Serial.print(ledindex);
              Serial.println();
            }
          }
        }

        lastbtnstate[i] = reading;
      }
    }

    // Clear EEPROM after 3s if no other button pressed
    if(!anybtnpressedduringhold && !cleartriggered && (millis() - masterbtnpressstart >= 3000)){
      cleartriggered = true;
      Serial.println("CLEAR");
      Serial.println("CLEAR_EEPROM_TRIGGERED");
    }
  }
  // Master button released
  else{
    if(masterbtnactive){
      masterbtnactive = false;

      if(!cleartriggered && anybtnpressedduringhold){
        Serial.println("END");
        Serial.println("END pattern Send Triggered");
      }
    }
  }
}
