#include <esp_now.h>
#include <WiFi.h>

// Constants for water flow thresholds
const int Wmax1 = 150; // Max threshold for WFS1
const int Wmax2 = 150; // Max threshold for WFS2
const int Wmin1 = 0;   // Min threshold for WFS1
const int Wmin2 = 0;   // Min threshold for WFS2

// Calibration factors (pulses per liter)
const float calibrationFactor1 = 450.0; // WFS1 calibration factor
const float calibrationFactor2 = 450.0; // WFS2 calibration factor

// Sensor pins
#define WFS1_PIN 5  // Water Flow Sensor 1
#define WFS2_PIN 18 // Water Flow Sensor 2

// Variables to store readings
volatile int pulseCount1 = 0; // Pulse count for WFS1
volatile int pulseCount2 = 0; // Pulse count for WFS2
float wlp = 0;                // Water flow in LPM for WFS1
float wls = 0;                // Water flow in LPM for WFS2
int waterFlow = 0;            // Final water flow variable

// Master MAC Address (replace with actual address)
uint8_t masterAddress[] = {0xa0, 0xb7, 0x65, 0x28, 0xa4, 0x68}; // Replace with your master's MAC address

// SensorData structure for sending data to the master
typedef struct {
    float value7; // Water flow calculation
    float value8; // Flow rate from WFS1 (LPM)
    float value9; // Flow rate from WFS2 (LPM)
} SensorData;

SensorData dataToSend;

// Function prototypes
void IRAM_ATTR pulseCounter1();
void IRAM_ATTR pulseCounter2();
void readWaterFlowSensors();
void calculateWaterFlow();
void sendDataToMaster();
bool checkProceedCommand();
void initializeFlowValues();
void onSent(const uint8_t *mac_addr, esp_now_send_status_t status);

void setup() {
    Serial.begin(115200);

    // Initialize WFS pins
    pinMode(WFS1_PIN, INPUT_PULLUP);
    pinMode(WFS2_PIN, INPUT_PULLUP);

    // Attach interrupts for flow sensors
    attachInterrupt(digitalPinToInterrupt(WFS1_PIN), pulseCounter1, RISING);
    attachInterrupt(digitalPinToInterrupt(WFS2_PIN), pulseCounter2, RISING);

    // Initialize WiFi for ESP-NOW
    WiFi.mode(WIFI_STA);
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }

    esp_now_register_send_cb(onSent);

    // Register the master as a peer
    esp_now_peer_info_t peerInfo;
    memcpy(peerInfo.peer_addr, masterAddress, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("Failed to add peer");
        return;
    }

    // Initialize flow values
    initializeFlowValues();

    Serial.println("Slave B setup complete.");
}

void loop() {
    // Read water flow sensors and calculate flow rates
    readWaterFlowSensors();
    calculateWaterFlow();

    // Display sensor readings and calculated water flow
    Serial.println("\n--- Current Sensor Readings ---");
    Serial.print("Water Flow Sensor 1 (LPM): ");
    Serial.println(wlp);
    Serial.print("Water Flow Sensor 2 (LPM): ");
    Serial.println(wls);
    Serial.print("Calculated Water Flow State: ");
    Serial.println(waterFlow);

    // Prepare data to send
    dataToSend.value7 = waterFlow;
    dataToSend.value8 = wlp;
    dataToSend.value9 = wls;

    // Send data to master
    sendDataToMaster();

    // Wait for proceed command
    unsigned long startTime = millis();
    while (millis() - startTime < 12000) { // 2 minutes
        if (checkProceedCommand()) {
            Serial.println("Proceed command received. Continuing operations...");
            break;
        }
    }

    // If no command received, reinitialize flow values
    if (millis() - startTime >= 12000) {
        Serial.println("No proceed command received. Reinitializing flow values...");
        initializeFlowValues();
    }
}

void initializeFlowValues() {
    wlp = 0;
    wls = 0;
    waterFlow = 0;
}

void readWaterFlowSensors() {
    // Reset pulse counters and wait for 1 second to capture pulses
    delay(1000);
    float duration = 1.0; // Measurement duration in seconds
    wlp = (pulseCount1 / calibrationFactor1) * 60.0 / duration; // Convert pulses to LPM
    wls = (pulseCount2 / calibrationFactor2) * 60.0 / duration; // Convert pulses to LPM

    // Reset pulse counts for the next measurement
    pulseCount1 = 0;
    pulseCount2 = 0;
}

void calculateWaterFlow() {
    // Determine water flow state based on thresholds
    if (Wmax1 >= wlp && wlp >= Wmin1) {
        waterFlow = 1000;
    } else if (Wmax2 >= wls && wls >= Wmin2) {
        waterFlow = 2000;
    } else if (wlp < Wmin1 && wls >= Wmin2) {
        waterFlow = 3000;
    } else if (wlp < Wmin1 && wls < Wmin2) {
        waterFlow = 4000;
    } else if (wlp >= Wmin1 && wls <= Wmin2) {
        waterFlow = 5000;
    } else if (wlp >= Wmax1 && wls >= Wmax2) {
        waterFlow = 6000;
    } else if (Wmax1 >= wlp && wls >= Wmax2) {
        waterFlow = 7000;
    } else if (wlp >= Wmax1 && Wmax2 >= wls) {
        waterFlow = 8000;
    }
}

void sendDataToMaster() {
    esp_now_send(masterAddress, (uint8_t *)&dataToSend, sizeof(dataToSend));
    Serial.println("Data sent to master.");
}

bool checkProceedCommand() {
    // Placeholder for checking master commands
    // This could involve checking for received ESP-NOW messages
    return false;
}

void IRAM_ATTR pulseCounter1() {
    pulseCount1++;
}

void IRAM_ATTR pulseCounter2() {
    pulseCount2++;
}

void onSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("Send Status: ");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}
