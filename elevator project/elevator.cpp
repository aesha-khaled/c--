const int IN1 = 10;                
const int IN2 = 11;                
const int BTN[3] = {2, 3, 4};      
const int GREEN_LED = A4;        
const int RED_LED = A3;          

const unsigned long HOLD_TIME = 1000;             

const unsigned long UP_TIME_PER_FLOOR = 4150;       
const unsigned long DOWN_TIME_PER_FLOOR = 3700;    

int currentFloor = 1;             
void setStatus(bool moving) {
  digitalWrite(RED_LED, moving ? HIGH : LOW);
  digitalWrite(GREEN_LED, moving ? LOW : HIGH);
}

void motorStop() { digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW); }
void motorUp()   { digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW); }
void motorDown() { digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); }

void setup() {
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  motorStop();

  for (int i = 0; i < 3; i++) pinMode(BTN[i], INPUT_PULLUP);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  setStatus(false);
}

bool heldOneSecond(int pin) {
  if (digitalRead(pin) != LOW) return false;
  unsigned long start = millis();
  while (millis() - start < HOLD_TIME) {
    if (digitalRead(pin) != LOW) return false;
  }
  return true;
}

void moveToFloor(int target) {
  if (target == currentFloor) return;

  int floors = abs(target - currentFloor);
  setStatus(true);                                  

  if (target > currentFloor) {
    motorUp();
    delay(floors * UP_TIME_PER_FLOOR);
  } else {
    motorDown();
    delay(floors * DOWN_TIME_PER_FLOOR);
  }

  motorStop();
  delay(1000);

  currentFloor = target;
  setStatus(false);                                 
}

void loop() {
  for (int i = 0; i < 3; i++) {
    if (heldOneSecond(BTN[i])) {
      moveToFloor(i + 1);
      while (digitalRead(BTN[i]) == LOW) {}        
    }
  }
}