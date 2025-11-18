#include <SPI.h>
#include <SFE_BMP180.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define MQ7 4
#define MQ5 2
#define TEMT 12
#define BUZZER 14

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_MOSI   23
#define OLED_CLK    18
#define OLED_DC     16
#define OLED_CS     5
#define OLED_RESET  17

#define THRESHOLD 1000

SFE_BMP180 bmp180;

Adafruit_SSD1306 oled_display(SCREEN_WIDTH, SCREEN_HEIGHT,
                         OLED_MOSI, OLED_CLK, OLED_DC, OLED_RESET, OLED_CS);

const int buzzerFreq = 555;

void setup() {
  Serial.begin(115200);

    if (!oled_display.begin(SSD1306_SWITCHCAPVCC))
    Serial.println(F("SSD1306 allocation failed!"));

  if (bmp180.begin())
    Serial.println("BMP180 started!");
  else
    Serial.println("BMP180 start failed!");

  oled_display.clearDisplay();
  oled_display.display();
  delay(1000);

  pinMode(MQ7, INPUT);
  pinMode(MQ5, INPUT);
  pinMode(TEMT, INPUT);
}

void loop() {
  drawData();
}

void tone(byte pin, int freq) {
  ledcSetup(0, 2000, 8);
  ledcAttachPin(pin, 0);
  ledcWriteTone(0, freq);
}

int readMQ7() {
  int r = analogRead(MQ7);
  if (!r) {
    Serial.println("Error reading sensor MQ7!");
    return -1;
  } else {
    if (r >= THRESHOLD)
      buzzerSound();
    return r;
  }
}

int readMQ5() {
  int r = analogRead(MQ5);
  if (!r) {
    Serial.println("Error reading sensor MQ5!");
    return -1;
  } else {
    if (r >= THRESHOLD)
      buzzerSound();
    return r;
  }
}

int readTemt() {
  int r = analogRead(TEMT);
  int light = r * 0.0976;
  return light;
}

void buzzerSound() {
  tone(BUZZER, buzzerFreq);
}

int mq5 = 0;
int mq7 = 0;
int temt = 0;
double temp = 0;
double pres = 0;

int estadoBmp = 0;
int foo = 0;
int bar = 0;

void drawData() {
  mq5 = readMQ5();
  mq7 = readMQ7();
  temt = readTemt();

  if (estadoBmp == 0) {
    foo = millis();
    bar = bmp180.startTemperature();
    estadoBmp = 1;
  } else if (estadoBmp == 1) {
    if (bar != 0 && millis() - foo >= bar)
      estadoBmp = 2;
  } else if (estadoBmp == 2) {
    bar = bmp180.getTemperature(temp);
    if (bar != 0) {
      foo = millis();
      bar = bmp180.startPressure(3);
    }
    estadoBmp = 3;
  } else if (estadoBmp == 3) {
    bar = bmp180.getPressure(pres, temp);
    if (bar != 0)
      estadoBmp = 0;
  }

  oled_display.clearDisplay();
  oled_display.setTextSize(1);
  oled_display.setTextColor(SSD1306_WHITE);
  oled_display.setCursor(0, 0);
  oled_display.print("mq5: ");
  oled_display.println(mq5);
  oled_display.print("mq7: ");
  oled_display.println(mq7);
  oled_display.print("temt: ");
  oled_display.println(temt);
  oled_display.print("temp: ");
  oled_display.println(temp);
  oled_display.print("pres: ");
  oled_display.println(pres);
  oled_display.display();
}
