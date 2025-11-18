int freq = 200;
int channel = 0;
int resolution = 8;
  
void setup() {
  
  Serial.begin(115200);
  pinMode(12, OUTPUT);
  ledcSetup(channel, freq, resolution);
  ledcAttachPin(12, channel);
  
}
  
void loop(){
  ledcWrite(channel, 128);
}
