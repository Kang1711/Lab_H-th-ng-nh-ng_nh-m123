#define SDA_PIN GPIO_NUM_11
#define SCL_PIN GPIO_NUM_12
// #define DHT_PIN 18
#define LED_BLINK GPIO_NUM_48
#define FAN_PIN GPIO_NUM_18

#include <WiFi.h>
#include <Arduino_MQTT_Client.h>
#include <ThingsBoard.h>
#include "DHT20.h"
#include "Wire.h"
#include <ArduinoOTA.h>
// #include <DHT.h>

constexpr char WIFI_SSID[] = "Pnt";
constexpr char WIFI_PASSWORD[] = "123456789";

constexpr char TOKEN[] = "qs5w15eiwe96lq2lc4pb";

constexpr char THINGSBOARD_SERVER[] = "app.coreiot.io";
constexpr uint16_t THINGSBOARD_PORT = 1883U;

constexpr uint16_t MAX_MESSAGE_SIZE = 4096U;
constexpr uint32_t SERIAL_DEBUG_BAUD = 115200U;

WiFiClient wifiClient;
Arduino_MQTT_Client mqttClient(wifiClient);
ThingsBoard tb(mqttClient, MAX_MESSAGE_SIZE);

DHT20 dht20;
// DHT dht(DHT_PIN, DHT11);

volatile bool ledBlinkState = false;
volatile bool fanState = false;

RPC_Response setFanSwitchState(const RPC_Data &data)
{
  Serial.println("Received Switch state");
  fanState = data;
  Serial.print("Switch state change: ");
  Serial.println(fanState);
  digitalWrite(FAN_PIN, fanState);
  return RPC_Response("setFanSwitchValue", fanState);
}

const std::array<RPC_Callback, 1U> callbacks = {
    RPC_Callback{"setFanSwitchValue", setFanSwitchState}};

void InitWiFi()
{
  Serial.println("Connecting to WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED)
  {
    vTaskDelay(500 / portTICK_PERIOD_MS);
    Serial.print(".");
  }
  Serial.println("WiFi Connected!");
}

void TaskWiFiReconnect(void *pvParameters)
{
  while (1)
  {
    if (WiFi.status() != WL_CONNECTED)
    {
      Serial.println("Reconnecting to WiFi...");
      WiFi.disconnect();
      InitWiFi();
    }
    vTaskDelay(5000 / portTICK_PERIOD_MS);
  }
}

void TaskCoreIOTConnect(void *pvParameters) {
  while (1) {
    if (!tb.connected()) {
      Serial.println("Connecting to CoreIOT...");
      if (tb.connect(THINGSBOARD_SERVER, TOKEN, THINGSBOARD_PORT)) {
        Serial.println("Connected to CoreIOT!");
        tb.sendAttributeData("macAdress", WiFi.macAddress().c_str());

        Serial.println("Subscribing for RPC calls...");
        if (tb.RPC_Subscribe(callbacks.cbegin(), callbacks.cend())) {
          Serial.println("RPC Subscription successful!");
        } else{
          Serial.println("Failed to subscribe for RPC calls!");
        }
      } else {
        Serial.println("Failed to connect to CoreIOT");
      }
    }
    vTaskDelay(5000 / portTICK_PERIOD_MS);
  }
}

void TaskLedBlink(void *pvParameters) {
  while (1) {
    ledBlinkState = !ledBlinkState;  
    digitalWrite(LED_BLINK, ledBlinkState ? HIGH : LOW);
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void TaskSendTelemetry(void *pvParameters) {
    while (1) {
        dht20.read();
        float temperature = dht20.getTemperature();
        float humidity = dht20.getHumidity();

        // float temperature = dht.readTemperature();
        // float humidity = dht.readHumidity();

        if (!isnan(temperature) && !isnan(humidity)) {
            Serial.printf("Temperature: %.2f°C, Humidity: %.2f%%\n", temperature, humidity);
            tb.sendTelemetryData("temperature", temperature);
            tb.sendTelemetryData("humidity", humidity);
        }
        else {
            Serial.println("Failed to read from DHT sensor!");
        }
        vTaskDelay(5000 / portTICK_PERIOD_MS);
    }
}

void TaskThingsBoardLoop(void *pvParameters) {
  while (1) {
    tb.loop();
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(SERIAL_DEBUG_BAUD);

  InitWiFi();
  Wire.begin(SDA_PIN, SCL_PIN);
  dht20.begin();
  // dht.begin();

  pinMode(LED_BLINK, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);

  xTaskCreate(TaskWiFiReconnect, "WiFiReconnect", 4096, NULL, 1, NULL);
  xTaskCreate(TaskCoreIOTConnect, "CoreIOTConnect", 4096, NULL, 1, NULL);
  xTaskCreate(TaskLedBlink, "LedBlink", 1024, NULL, 1, NULL);
  xTaskCreate(TaskSendTelemetry, "SendTelemetry", 4096, NULL, 1, NULL);
  xTaskCreate(TaskThingsBoardLoop, "ThingsBoardLoop", 4096, NULL, 1, NULL);
}

void loop() {

}
