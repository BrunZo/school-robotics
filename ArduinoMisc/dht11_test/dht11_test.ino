#include "DHT.h"
#include <WiFi.h>
#include <HTTPClient.h>

const char* ssid = "<wifi-name>";
const char* password = "<wifi-pass>";

#define DHTPIN 15
DHT dht(DHTPIN, DHT11);

void setup() {
  Serial.begin(9600);
  dht.begin();
  WiFi.begin(ssid, password);
  Serial.println("Connecting");
  while(WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Connected to WiFi network with IP Address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  delay(2000);
  int h = (int) dht.readHumidity();
  int t = (int) dht.readTemperature();
  if (isnan(h) || isnan(t)) {
    Serial.println("Failed to read from DHT sensor!");
    return;
  }
  Serial.print("Humidity: ");
  Serial.print(h);
  Serial.print("%  Temperature: ");
  Serial.print(t);
  Serial.println("°C");
 
  if(WiFi.status() == WL_CONNECTED){
    WiFiClient client;
    HTTPClient http;
    http.begin(client, "192.168.124.185:5000/micasa/set-temperature/");        
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    String httpRequestData = "t=10";
    int httpResponseCode = http.POST(httpRequestData);
    Serial.print("HTTP Response code: ");
    Serial.println(httpResponseCode);
    http.end();
  } else
    Serial.println("WiFi Disconnected");
}
