#include <esp_now.h>
#include <WiFi.h>

// Relay pins
#define RELAY_MOTOR_1 16 // Relay for Motor 1 (treated tank)
#define RELAY_MOTOR_2 17// Relay for Motor 2 (untreated tank)

// Structure for receiving data from Slave A and Slave B
typedef struct {
    float value1; // Water level 1 (Treated tank)
    float value2; // Water level 2 (Untreated tank)
    float value3; // Water level 3 (Overhead tank)
    float value4; // Water flow (Primary)
    float value5; // Water flow (Secondary)
    float value6; // Water flow (Source)
} SlaveAData;

typedef struct {
    float value7; // Water flow calculation
    float value8; // Flow rate at primary and source
    float value9; // Flow rate at secondary
} SlaveBData;

SlaveAData slaveAData;
SlaveBData slaveBData;

// Function to control motors based on Slave A data
void processSlaveAData() {
    // Motor control for treated tank
    if (slaveAData.value4 == 10) {
        digitalWrite(RELAY_MOTOR_1, HIGH); // Turn on Motor 1
        Serial.println("Motor 1 ON: Running for 1 minutes or until WaterMin1 is reached.");
        delay(30000); // Run for 5 minutes
        digitalWrite(RELAY_MOTOR_1, LOW);
        Serial.println("Motor 1 OFF.");
    } else {
        digitalWrite(RELAY_MOTOR_1, LOW); // Ensure Motor 1 is off
    }
    Serial.printf("Water level of treated tank: %.2f\n", slaveAData.value1);

    // Motor control for untreated tank
    if (slaveAData.value5 == 10) {
        digitalWrite(RELAY_MOTOR_2, HIGH); // Turn on Motor 2
        Serial.println("Motor 2 ON: Running for 1 minutes or until WaterMin2 is reached.");
        delay(30000); // Run for 5 minutes
        digitalWrite(RELAY_MOTOR_2, LOW);
        Serial.println("Motor 2 OFF.");
    } else {
        digitalWrite(RELAY_MOTOR_2, LOW); // Ensure Motor 2 is off
    }
    Serial.printf("Water level of untreated tank: %.2f\n", slaveAData.value2);

    // Handle overhead tank levels
    if (slaveAData.value6 == 10) {
        Serial.println("Overhead tank is full. Motor 1 OFF.");
        digitalWrite(RELAY_MOTOR_1, LOW);
    } else if (slaveAData.value6 == 20) {
        Serial.println("Overhead tank and treated tanks are full. Motor 1 OFF. Directing water to soak pit.");
        digitalWrite(RELAY_MOTOR_1, LOW);
    } else {
        Serial.println("Overhead tank water level is normal.");
    }
    Serial.printf("Water level of overhead tank: %.2f\n", slaveAData.value3);
}

// Function to process water flow data from Slave B
void processSlaveBData() {
    if (slaveBData.value7 == 1000) {
        Serial.println("Water is entering the filtering system.");
    } else if (slaveBData.value7 == 2000) {
        Serial.println("Water is moving towards the planted filter.");
    } else if (slaveBData.value7 == 3000) {
        Serial.println("Water flow in the filtering system is stopped or overloaded.");
    } else if (slaveBData.value7 == 4000) {
        Serial.println("No water flow at source: Possible blockage in primary filter.");
    } else if (slaveBData.value7 == 5000) {
        Serial.println("No water flow in secondary: Possible blockage in secondary filters.");
    } else if (slaveBData.value7 == 6000) {
        Serial.println("High water flow detected: Filtering functions might be compromised.");
    } else if (slaveBData.value7 == 7000) {
        Serial.println("High water flow detected across secondary filters.");
    } else if (slaveBData.value7 == 8000) {
        Serial.println("High water flow detected at source. Turning Motor 2 OFF.");
        digitalWrite(RELAY_MOTOR_2, LOW); // Turn off Motor 2
    }
    Serial.printf("Flow rate at primary and source: %.2f\n", slaveBData.value8);
    Serial.printf("Flow rate at secondary: %.2f\n", slaveBData.value9);
    

}

// Function to handle received data
void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    if (len == sizeof(SlaveAData)) {
        memcpy(&slaveAData, data, sizeof(SlaveAData));
        Serial.println("Data received from Slave A.");
        processSlaveAData();
    } else if (len == sizeof(SlaveBData)) {
        memcpy(&slaveBData, data, sizeof(SlaveBData));
        Serial.println("Data received from Slave B.");
        processSlaveBData();
    } else {
        Serial.println("Unknown data received.");
    }
}

void setup() {
    Serial.begin(115200);

    // Initialize relay pins
    pinMode(RELAY_MOTOR_1, OUTPUT);
    pinMode(RELAY_MOTOR_2, OUTPUT);
    digitalWrite(RELAY_MOTOR_1, LOW); // Ensure motors are off initially
    digitalWrite(RELAY_MOTOR_2, LOW);

    // Initialize WiFi for ESP-NOW
    WiFi.mode(WIFI_STA);
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }

    // Register callback for receiving data
    esp_now_register_recv_cb(onReceive);

    Serial.println("Master setup complete. Ready to receive data.");
}

void loop() {
    // No actions needed in loop, all processing is done in callback
    delay(1000);
}