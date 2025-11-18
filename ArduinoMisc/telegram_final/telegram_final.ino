#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

#define WIFI_SSID "<wifi-name>"
#define WIFI_PASS "<wifi-pass>"

#define BOTtoken "<bot-token>"
#define CHAT_ID "<chat-id>"

WiFiClientSecure client;
UniversalTelegramBot bot(BOTtoken, client);

#define LEDPIN 2
bool led_state = LOW;

#include "DHT.h"
#define DHTPIN 15
DHT dht(DHTPIN, DHT11);
int mt = 23; int Mt = 25;
float h; float t;
bool alert = false;

#define NOTHING 0
#define AWAIT_MAX 1
#define AWAIT_MIN 2
int bot_state = NOTHING;

String dht_string(float h, float t) {
  return "Humidity: " + String(h) + "% Temperature" + String(t) + "°C";
}

void read_dht() {
  h = dht.readHumidity();
  t = dht.readTemperature();
  if (isnan(h) || isnan(t)) {
    Serial.println("Failed to read from DHT sensor!");
    return;
  }
  Serial.println(dht_string(h, t));
}

void pop_alerts() {
  if (t > Mt) {
    if (!alert) {
      bot.sendMessage(CHAT_ID, "Temperatura máxima superada: " + String(t) + "°C > " + String(Mt) + "°C", "");
      alert = true;
    }
  } else if (t < mt) {
    if (!alert) {
      bot.sendMessage(CHAT_ID, "Temperature mínima superada: " + String(t) + "°C < " + String(mt) + "°C", "");
      alert = true;
    }
  } else
    alert = false;
}

void led_on() {
  led_state = HIGH;
  digitalWrite(LEDPIN, led_state);
}

void led_off() {
  led_state = LOW;
  digitalWrite(LEDPIN, led_state);
}

void handle_new_messages(int num_new_messages) {
  for (int i = 0; i < num_new_messages; i++) {
    String chat_id = String(bot.messages[i].chat_id);
    String text = bot.messages[i].text;
    String from_name = bot.messages[i].from_name;
    if (bot_state = NOTHING) {
      if (text == "/led_on") {
        bot.sendMessage(chat_id, "LED encendido", "");
        led_on();
      }
      else if (text == "/led_off") {
        bot.sendMessage(chat_id, "LED apagado", "");
        led_off();
      }
      else if (text == "/t") {
        bot.sendMessage(chat_id, dht_string(h, t), "");
      }
      else if (text == "/Mt") {
        bot_state = AWAIT_MAX;   
        bot.sendMessage(chat_id, "Ingrese temperatura máxima:", "");
      }
      else if (text == "/mt") {
        bot_state = AWAIT_MIN;
        bot.sendMessage(chat_id, "Ingrese temperatura mínima:", "");
      }
    }
    else if (bot_state == AWAIT_MAX) {
      Mt = text.toInt();
      bot_state = NOTHING;
      alert = false;
      return;     
    }
    else if (bot_state == AWAIT_MIN) {
      mt = text.toInt();
      bot_state = NOTHING;
      alert = false;
      return;     
    }
  }
}

void receive_messages() {
  int num_new_messages = bot.getUpdates(bot.last_message_received + 1);
  while (num_new_messages) {
    Serial.println("Respuesta recibida");
    handle_new_messages(num_new_messages);
    num_new_messages = bot.getUpdates(bot.last_message_received + 1);
  }
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(LEDPIN, OUTPUT);
  digitalWrite(LEDPIN, led_state);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  client.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  Serial.print("Connecting to WiFi.");
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println(WiFi.localIP());
  bot.sendMessage(CHAT_ID, "Bot started", "");
}

void loop() {
  read_dht();
  pop_alerts();
  receive_messages();
}
