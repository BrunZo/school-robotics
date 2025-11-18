// ---------------------------- INCLUDES ----------------------------

#include <SPI.h>
#include <SFE_BMP180.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include <WiFi.h>
#include "AsyncMqttClient.h"
#include <Wire.h>
#include "time.h"
#include "Arduino.h"

#include <DNSServer.h>
#include <AsyncTCP.h>
#include "ESPAsyncWebServer.h"
#include <Preferences.h>
#include <ESP32Time.h>

// ---------------------------- MQ5, MQ7, BMP, TEMT----------------------------

#define MQ5_PIN     32
#define MQ7_PIN     33
#define TEMT_PIN    35
#define THRESHOLD 1000

double  t1_value = 0;
double  p1_value = 0;
int     g5_value = 0;
int     g7_value = 0;
int     luz_value = 0;

void read_mq5() {
  int r = analogRead(MQ5_PIN);
  if (!r) {
    Serial.println("Error reading sensor MQ5!");
  } else
    g5_value = r;
}

void read_mq7() {
  int r = analogRead(MQ7_PIN);
  if (!r) {
    Serial.println("Error reading sensor MQ7!");
  } else
    g7_value = r;
}

void read_temt() {
  int r = analogRead(TEMT_PIN);
  luz_value = r;
}

// Protocolo BMP180

SFE_BMP180 bmp180;
int estado_bmp = 0;
int foo = 0;
int bar = 0;

void read_bmp() {
  if (estado_bmp == 0) {
    foo = millis();
    bar = bmp180.startTemperature();
    Serial.println(bar);
    if (bar != 0)
      estado_bmp = 1;
  } else if (estado_bmp == 1) {
    if (bar != 0 && millis() - foo >= bar)
      estado_bmp = 2;
  } else if (estado_bmp == 2) {
    bar = bmp180.getTemperature(t1_value);
    if (bar != 0) {
      foo = millis();
      bar = bmp180.startPressure(3);
    }
    estado_bmp = 3;
  } else if (estado_bmp == 3) {
    bar = bmp180.getPressure(p1_value, t1_value);
    if (bar != 0)
      estado_bmp = 0;
  }
}

// ---------------------------- OLED & BUZZER ----------------------------

struct tm timeinfo;
ESP32Time rtc;

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_MOSI   23
#define OLED_CLK    18
#define OLED_DC     16
#define OLED_CS     5
#define OLED_RESET  17

#define BUZZER_PIN  25

Adafruit_SSD1306 oled_display(SCREEN_WIDTH, SCREEN_HEIGHT,
                              OLED_MOSI, OLED_CLK, OLED_DC, OLED_RESET, OLED_CS);

void draw_data() {
  oled_display.clearDisplay();
  oled_display.setTextSize(1);
  oled_display.setTextColor(SSD1306_WHITE);
  oled_display.setCursor(0, 0);
  oled_display.print("t1: ");
  oled_display.println(t1_value);
  oled_display.print("p1: ");
  oled_display.println(p1_value);
  oled_display.print("g5: ");
  oled_display.println(g5_value);
  oled_display.print("g7: ");
  oled_display.println(g7_value);
  oled_display.print("luz: ");
  oled_display.println(luz_value);
  oled_display.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
  oled_display.display();
}

const int buzzerFreq = 555;

void tone(byte pin, int freq) {
  ledcSetup(0, 2000, 8);
  ledcAttachPin(pin, 0);
  ledcWriteTone(0, freq);
}

// ---------------------------- WIFI ----------------------------

#define MQTT_HOST IPAddress(10, 162, 24, 31)
#define MQTT_PORT 1883
#define MQTT_USERNAME "esp32"
#define MQTT_PASSWORD "<mqtt-server-pass>"
#define MQTT_PUB "/esp32/datos_sensores"

const char* ssid_ = "<wifi-name>";
const char* password_ = "<wifi-pass>";

const char name_device = 12;

unsigned long       now = millis();
unsigned long       last_envio = 0;
unsigned long       last_lectura = 0;
const unsigned long interval_envio = 30000;     // Envia cada medio minuto
const unsigned long interval_lectura = 100;     // Lee cada décima de segundo
int                 i = 0;

long unsigned int timestamp;
const char*       ntpServer = "south-america.pool.ntp.org";
const long        gmtOffset_sec = -10800;
const int         daylightOffset_sec = 0;
char              mqtt_payload[150];

AsyncMqttClient   mqttClient;
TimerHandle_t     mqttReconnectTimer;
TimerHandle_t     wifiReconnectTimer;

typedef struct {
  long time;
  float t1;
  float p1;
  float g5;
  float g7;
  float luz;
  bool alarma;
  float ruido;
} datos;

const int valor_max_struct = 1000;
datos datos_struct [valor_max_struct];
datos aux2;

int   i_entra = 0;
int   i_saca = 0;
bool  flag_vacio = 1;

// Inicializa el WiFi con protocolo MQTT
void setup_mqtt() {
  // Timers para reconctar al WiFi o MQTT
  mqttReconnectTimer = xTimerCreate("mqttTimer", pdMS_TO_TICKS(2000), pdFALSE, (void*)0, reinterpret_cast<TimerCallbackFunction_t>(connectToMqtt));
  wifiReconnectTimer = xTimerCreate("wifiTimer", pdMS_TO_TICKS(2000), pdFALSE, (void*)0, reinterpret_cast<TimerCallbackFunction_t>(connectToWifi));
  WiFi.onEvent(WiFiEvent);
  mqttClient.onConnect(onMqttConnect);
  mqttClient.onDisconnect(onMqttDisconnect);
  mqttClient.onPublish(onMqttPublish);
  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setCredentials(MQTT_USERNAME, MQTT_PASSWORD);
}

// Esta es la función vieja que usábamos para iniciar el WiFi
void connectToWifi() {
  Serial.println("Connecting to Wi-Fi...");
  WiFi.begin(ssid_, password_);
}

void connectToMqtt() {
  Serial.println("Connecting to MQTT...");
  mqttClient.connect();
}

// Escucha a los eventos del WiFi (conectarse, desconectarse, etc.) para imprimirlo en el serial
void WiFiEvent(WiFiEvent_t event) {
  Serial.printf("[WiFi-event] event: %d\n", event);
  switch (event) {
    case SYSTEM_EVENT_STA_GOT_IP:
      Serial.println("WiFi connected");
      Serial.println("IP address: ");
      Serial.println(WiFi.localIP());
      connectToMqtt();
      break;
    case SYSTEM_EVENT_STA_DISCONNECTED:
      Serial.println("WiFi lost connection");
      xTimerStop(mqttReconnectTimer, 0);
      xTimerStart(wifiReconnectTimer, 0);
      break;
  }
}

void onMqttConnect(bool sessionPresent) {
  Serial.println("Connected to MQTT.");
  Serial.print("Session present: ");
  Serial.println(sessionPresent);
}

void onMqttDisconnect(AsyncMqttClientDisconnectReason reason) {
  Serial.println("Disconnected from MQTT.");
  if (WiFi.isConnected()) {
    xTimerStart(mqttReconnectTimer, 0);
  }
}

void onMqttPublish(uint16_t packetId) {
  Serial.print("Publish acknowledged.");
  Serial.print("  packetId: ");
  Serial.println(packetId);
}

// ---------------------------- AP-WIFI ----------------------------

Preferences preferences;
DNSServer dnsServer;
AsyncWebServer server(80);

String ssid;
String password;
String Token_tel;
String Id_tel;

char ap_ssid[30] = "<ap-name>";
char ap_password[30] = "<ap-pass>";
char ap_token[50];
char ap_Id_tel[20];

bool is_setup_done = false;
bool valid_ssid_received = false;
bool valid_password_received = false;
bool wifi_timeout = false;

// HTML para página que se va a abrir preguntando por los datos de la red a seleccionar
const char index_html[] PROGMEM = R"rawliteral(
  <!DOCTYPE HTML><html><head>
    <title>Captive Portal Demo</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    </head><body>
    <h3>Captive Portal Demo</h3>
    <br><br>
    <form action="/get">
      <br>
      SSID: <input type="text" name="ssid">
      <br>
      Password: <input type="text" name="password">
      <br>
      Token_tel: <input type="text" name="Token_tel">
      <br>
      Id_tel: <input type="number" name="Id_tel">
      <input type="submit" value="Submit">
    </form>
  </body></html>
)rawliteral";
  
void StartCaptivePortal(void);

class CaptiveRequestHandler : public AsyncWebHandler {
  public:
    CaptiveRequestHandler() { }
    virtual ~CaptiveRequestHandler() { }
    bool canHandle(AsyncWebServerRequest *request) {
      return true;
    }
    void handleRequest(AsyncWebServerRequest *request) {
      request->send_P(200, "text/html", index_html);
    }
};

// Inicializa el servidor para ingresar datos de red
void setupServer() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest * request) {
    request->send_P(200, "text/html", index_html);
    Serial.println("Client Connected");
  });
  server.on("/get", HTTP_GET, [](AsyncWebServerRequest * request) { // en caso de que el formulario recibido tenga datos, los guarda en las variables
    String inputMessage;
    String inputParam;
    if (request->hasParam("ssid")) {
      inputMessage = request->getParam("ssid")->value();
      inputParam = "ssid";
      ssid = inputMessage;
      Serial.println(inputMessage);
      valid_ssid_received = true;
    }
    if (request->hasParam("password")) {
      inputMessage = request->getParam("password")->value();
      inputParam = "password";
      password = inputMessage;
      Serial.println(inputMessage);
      valid_password_received = true;
    }
    if (request->hasParam("Token_tel")) {
      inputMessage = request->getParam("Token_tel")->value();
      inputParam = "Token_tel";
      Token_tel = inputMessage;
      Serial.println(inputMessage);
      valid_password_received = true;
    }
    if (request->hasParam("Id_tel")) {
      inputMessage = request->getParam("Id_tel")->value();
      inputParam = "Id_tel";
      Id_tel = inputMessage;
      Serial.println(inputMessage);
      valid_password_received = true;
    }
    request->send(200, "text/html", "The values entered by you have been successfully sent to the device. It will now attempt WiFi connection");
  });
}

// Inicia la esp32 como un router
void WiFiSoftAPSetup() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP("WIFI-meca-grupo12-brunito"); // nombre del router iniciado
  Serial.print(F("AP IP address: "));
  Serial.println(WiFi.softAPIP());
}

// Establece la conexión con datos guardados o proporcionados
void WiFiStationSetup(String rec_ssid, String rec_password, String rec_Id_tel, String rec_Token_tel) {
  rec_ssid.toCharArray(ap_ssid, rec_ssid.length() + 1);
  rec_password.toCharArray(ap_password, rec_password.length() + 1);
  rec_Token_tel.toCharArray(ap_token, rec_Token_tel.length() + 1);
  rec_Id_tel.toCharArray(ap_Id_tel, rec_Id_tel.length() + 1);

  wifi_timeout = false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(ap_ssid, ap_password); // se conecta con los datos mandados

  uint32_t t1 = millis();
  while (WiFi.status() != WL_CONNECTED) { // espera a que se conecté, si está más de 50 segundos sin conectarse aborta el proceso y vuelve a pedir datos
    delay(2000);
    Serial.print(F("."));
    if (millis() - t1 > 50000) {
      Serial.println(F("Timeout connecting to WiFi. The SSID and Password seem incorrect."));
      valid_ssid_received = false;
      valid_password_received = false;
      is_setup_done = false;
      preferences.putBool("is_setup_done", is_setup_done);
      StartCaptivePortal();
      wifi_timeout = true;
      break;
    }
  }
  if (!wifi_timeout) { // si se pudo conectar correctamente, guarda los datos de conexión en el esp32 para futuras conexiones
    is_setup_done = true;
    Serial.print(F("WiFi connected to: "));
    Serial.println(rec_ssid);
    Serial.print(F("IP address: "));
    Serial.println(WiFi.localIP());
    preferences.putBool("is_setup_done", is_setup_done);
    preferences.putString("rec_ssid", rec_ssid);
    preferences.putString("rec_password", rec_password);
    preferences.putString("rec_Token_tel", rec_Token_tel);
    preferences.putString("rec_Id_tel", rec_Id_tel);
  }
}

// Lanza el servidor para ingresar datos de red
void StartCaptivePortal() {
  Serial.println(F("Setting up AP Mode"));
  WiFiSoftAPSetup(); // inicia el esp32 como router
  Serial.println(F("Setting up Async WebServer"));
  setupServer(); // lanza el servidor
  Serial.println(F("Starting DNS Server"));
  dnsServer.start(53, "*", WiFi.softAPIP());
  server.addHandler(new CaptiveRequestHandler()).setFilter(ON_AP_FILTER);
  server.begin();
  dnsServer.processNextRequest();
}

// Inicializa el AP-WiFi
void setup_apwifi() {
  preferences.begin("my-pref", false); // inicia las preferencias para buscar si la red está guardada
  // preferences.clear();

  // Si la red está guardada, la va a usar
  is_setup_done = preferences.getBool("is_setup_done", false);
  ssid = preferences.getString("rec_ssid", "");
  ssid.toCharArray(ap_ssid, ssid.length() + 1);
  password = preferences.getString("rec_password", "");
  password.toCharArray(ap_password, password.length() + 1);
  Token_tel = preferences.getString("rec_Token_tel", "");
  Token_tel.toCharArray(ap_token, Token_tel.length() + 1);
  Id_tel = preferences.getString("rec_Id_tel", "");
  Id_tel.toCharArray(ap_Id_tel, Id_tel.length() + 1);
  
  if (!is_setup_done)
    StartCaptivePortal(); // inicio de servidor para pedir datos
  else {
    Serial.println("Using saved SSID and Password to attempt WiFi Connection!");
    Serial.print(F("Saved SSID is: "));
    Serial.println(ssid);
    Serial.print(F("Saved Password is: "));
    Serial.println(password);
    Serial.print(F("Saved token is: "));
    Serial.println(Token_tel);
    Serial.print(F("Saved id is: "));
    Serial.println(Id_tel);
    WiFiStationSetup(ssid, password, Id_tel, Token_tel); // inicia la conexión con los datos guardados
  }

  // Escucha el envío de datos mientras no tenga conexión a internet
  while (!is_setup_done) {
    dnsServer.processNextRequest();
    delay(10);
    if (valid_ssid_received && valid_password_received) {
      Serial.println(F("Attempting WiFi Connection!"));
      WiFiStationSetup(ssid, password, Id_tel, Token_tel); // inicia la conexión con los datos proporcionados
    }
  }
}

// ---------------------------- HORA ----------------------------

void setup_rtc_ntp(void) {
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  timestamp = time(NULL);
  rtc.setTime(timestamp + gmtOffset_sec);
}

void pedir_hora(void) {
  if (!getLocalTime(&timeinfo)) {
    timestamp = rtc.getEpoch() - gmtOffset_sec;
    timeinfo = rtc.getTimeStruct();
    Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
  } else {
    Serial.print("NTP Time:");
    timestamp = time(NULL);
    Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
  }
  return;
}

// ---------------------------- ENVIO ----------------------------

void fun_envio_mqtt() {
  fun_saca();
  if (flag_vacio == 0) { // Si hay valores nuevos
    snprintf(mqtt_payload, 150, "%u&%ld&%.2f&%.2f&%.2f&%.2f&%.2f&%.2f&%u", name_device,
             aux2.time, aux2.t1, aux2.g5, aux2.g7, aux2.p1, aux2.luz, aux2.ruido, aux2.alarma);

    aux2.time = 0; aux2.t1 = 0; aux2.p1 = 0;
    aux2.g5 = 0; aux2.g7 = 0; aux2.luz = 0;
    aux2.alarma = 0; aux2.ruido = 0;

    Serial.print("Publish message: ");
    Serial.println(mqtt_payload);
    uint16_t packetIdPub1 = mqttClient.publish(MQTT_PUB, 1, true, mqtt_payload);
  }
  else
    Serial.println("No hay valores nuevos.");
}

void fun_saca() {
  if (i_saca != i_entra) {
    aux2.time = datos_struct[i_saca].time;
    aux2.t1 = datos_struct[i_saca].t1;
    aux2.p1 = datos_struct[i_saca].p1;
    aux2.g5 = datos_struct[i_saca].g5;
    aux2.g7 = datos_struct[i_saca].g7;
    aux2.luz = datos_struct[i_saca].luz;
    aux2.alarma = datos_struct[i_saca].alarma;
    aux2.ruido = datos_struct[i_saca].ruido;
    flag_vacio = 0;

    Serial.println(i_saca);
    if (i_saca >= valor_max_struct - 1)
      i_saca = 0;
    else
      i_saca++;

    Serial.print("Saco valores de la struct con i_saca=");
    Serial.println(i_saca);
  }
  else
    flag_vacio = 1;
  return;
}

void fun_entra(void) {
  if (i_entra >= valor_max_struct)
    i_entra = 0;

  pedir_hora();
  datos_struct[i_entra].time = timestamp;
  datos_struct[i_entra].t1 = t1_value;
  datos_struct[i_entra].p1 = p1_value;
  datos_struct[i_entra].g5 = g5_value;
  datos_struct[i_entra].g7 = g7_value;
  datos_struct[i_entra].luz = luz_value;
  datos_struct[i_entra].ruido = 1;
  datos_struct[i_entra].alarma = 1;
  i_entra++;

  Serial.print("Saco valores de la struct i_entra=");
  Serial.println(i_entra);
}

void setup() {
  Serial.begin(115200);

  pinMode(MQ7_PIN, INPUT);
  pinMode(MQ5_PIN, INPUT);
  pinMode(TEMT_PIN, INPUT);

  if (!oled_display.begin(SSD1306_SWITCHCAPVCC))
    Serial.println(F("SSD1306 allocation failed!"));

  if (bmp180.begin())
    Serial.println("BMP180 started!");
  else
    Serial.println("BMP180 start failed!");

  oled_display.clearDisplay();
  oled_display.display();
  delay(1000);

  setup_apwifi();
  setup_mqtt();
  setup_rtc_ntp();
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
}

void loop() {
  now = millis();
  if (now - last_envio > interval_envio) {
    Serial.println("Enviando al servidor...");
    fun_envio_mqtt();
    last_envio = now;
  }
  if (now - last_lectura > interval_lectura) {
    read_mq5(); read_mq7();
    read_temt(); read_bmp();
    draw_data();

    if (g5_value > 1000 || g7_value > 150) {
      tone(BUZZER_PIN, buzzerFreq);
    } else {
      tone(BUZZER_PIN, 0);
    }

    fun_entra();
    last_lectura = now;
  }
}
