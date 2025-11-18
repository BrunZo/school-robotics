const int ledPin = 13;
const int interruptPin = 2;
volatile bool state = false;

void setup() {
  pinMode(ledPin, OUTPUT);
  pinMode(interruptPin, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(interruptPin), blinkLed, FALLING);
}

void loop() {
  digitalWrite(ledPin, state);
}

void blinkLed() {
  state = !state;
}
