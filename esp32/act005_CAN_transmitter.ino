#include <DHT.h>
#include <SPI.h>
#include <mcp2515.h>

#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

struct can_frame canMsg;
struct can_frame receivedMsg;
MCP2515 mcp2515(5); // CS pin is GPIO 5

#define MAX_RETRIES 3
#define CAN_ACK_ID 0x037

void setup() {
    Serial.begin(115200);
    SPI.begin();
    mcp2515.reset();
    mcp2515.setBitrate(CAN_500KBPS, MCP_8MHZ);
    mcp2515.setNormalMode();

    dht.begin();
}

void loop() {
    float temperatureC = dht.readTemperature();
    float humidity = dht.readHumidity();

    if (isnan(temperatureC) || isnan(humidity)) {
        Serial.println("Failed to read from DHT11");
        delay(1000);
        return;
    }

    int16_t temperatureHundredths = static_cast<int16_t>(temperatureC * 100);
    uint16_t humidityHundredths = static_cast<uint16_t>(humidity * 100);

    canMsg.can_id = 0x036;
    canMsg.can_dlc = 4;
    canMsg.data[0] = (temperatureHundredths >> 8) & 0xFF;
    canMsg.data[1] = temperatureHundredths & 0xFF;
    canMsg.data[2] = (humidityHundredths >> 8) & 0xFF;
    canMsg.data[3] = humidityHundredths & 0xFF;

    bool messageSent = false;
    int retries = 0;

    while (!messageSent && retries < MAX_RETRIES) {
        if (mcp2515.sendMessage(&canMsg) == MCP2515::ERROR_OK) {
            Serial.print("Temperature sent: ");
            Serial.print(temperatureC);
            Serial.print(" C, humidity: ");
            Serial.print(humidity);
            Serial.println(" %");

            unsigned long startTime = millis();
            bool ackReceived = false;

            while (millis() - startTime < 500) {
                if (mcp2515.readMessage(&receivedMsg) == MCP2515::ERROR_OK) {
                    if (receivedMsg.can_id == CAN_ACK_ID) {
                        ackReceived = true;
                        break;
                    }
                }
            }

            if (ackReceived) {
                Serial.println("ACK received");
                messageSent = true;
            } else {
                Serial.println("ACK not received, retrying...");
                retries++;
            }
        } else {
            Serial.println("Error sending message, retrying...");
            retries++;
        }
    }

    if (!messageSent) {
        Serial.println("Failed to send message after retries");
    }

    delay(1000);
}
