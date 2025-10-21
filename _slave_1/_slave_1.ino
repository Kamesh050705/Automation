#include <esp_now.h>
#include <WiFi.h>
#include <NewPing.h>

// MAC address of the master device
uint8_t masterAddress[] = {0xa0, 0xb7, 0x65, 0x28, 0xa4, 0x68}; // Replace with your master's MAC address

// Constants for water levels and thresholds
const int WaterMax1 = 24; // Threshold for treated tank
const int WaterMax2 = 7; // Threshold for untreated tank
const int WaterMax3 = 24; // Threshold for overhead tank

const int WaterMin1 = 36; // Minimum for treated tank
const int WaterMin2 = 25; // Minimum for untreated tank
const int WaterMin3 = 36; // Minimum for overhead tank

// Define ultrasonic sensor pins
#define TRIG_PIN1 19  // U.Sensor 1
#define ECHO_PIN1 21
#define TRIG_PIN2 40 // U.Sensor 2
#define ECHO_PIN2 42
#define TRIG_PIN3 5 // U.Sensor 3
#define ECHO_PIN3 18
#define MAX_DISTANCE 200 // Maximum distance to check (in cm)

// Define float sensor pins
#define FLOAT_SENSOR1_PIN 7  // Float sensor for treated tank
#define FLOAT_SENSOR2_PIN 9  // XKC-Y25-PNP Non-Contact Liquid Level Sensor for untreated tank
#define FLOAT_SENSOR3_PIN 8  // Float sensor for overhead tank

// Create NewPing objects for ultrasonic sensors
NewPing sonar1(TRIG_PIN1, ECHO_PIN1, MAX_DISTANCE);
NewPing sonar2(TRIG_PIN2, ECHO_PIN2, MAX_DISTANCE);
NewPing sonar3(TRIG_PIN3, ECHO_PIN3, MAX_DISTANCE);

// Sensor readings
int waterLevel1 = 0;
int waterLevel2 = 0;
int waterLevel3 = 0;

// SensorData structure for sending data to the master
typedef struct {
    float value1;
    float value2;
    float value3;
    float value4;
    float value5;
    float value6;
} SensorData;

SensorData dataToSend;

// Function prototypes
void sendDataToMaster();
void readUltrasonicSensors();
void initializeWaterLevels();
bool checkProceedCommand();
int readFloatSensor(int pin);
void onSent(const uint8_t *mac_addr, esp_now_send_status_t status);

void setup() {
    Serial.begin(115200);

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

    // Initialize float sensor pins
    pinMode(FLOAT_SENSOR1_PIN, INPUT_PULLUP);
    pinMode(FLOAT_SENSOR2_PIN, INPUT_PULLUP); // XKC-Y25-PNP sensor
    pinMode(FLOAT_SENSOR3_PIN, INPUT_PULLUP);

    // Initialize water levels
    initializeWaterLevels();

    // Display setup confirmation
    Serial.println("Slave Board Setup Complete.");
    Serial.println("Waiting for readings...");
}

void loop() {
    // Read ultrasonic sensors and update water levels
    readUltrasonicSensors();

    // Display current readings
    Serial.println("\n--- Current Sensor Readings ---");
    Serial.print("Ultrasonic Sensor 1 (Treated Tank): ");
    Serial.println(sonar1.ping_cm());
    Serial.print("Water Level 1 (Treated Tank): ");
    Serial.println(waterLevel1);

    Serial.print("Ultrasonic Sensor 2 (Untreated Tank): ");
    Serial.println(sonar2.ping_cm());
    Serial.print("Water Level 2 (Untreated Tank): ");
    Serial.println(waterLevel2);

    Serial.print("Ultrasonic Sensor 3 (Overhead Tank): ");
    Serial.println(sonar3.ping_cm());
    Serial.print("Water Level 3 (Overhead Tank): ");
    Serial.println(waterLevel3);

    // Prepare data to send
    dataToSend.value1 = sonar1.ping_cm();
    dataToSend.value2 = sonar2.ping_cm();
    dataToSend.value3 = sonar3.ping_cm();
    dataToSend.value4 = waterLevel1;
    dataToSend.value5 = waterLevel2;
    dataToSend.value6 = waterLevel3;

    // Send data to master
    sendDataToMaster();

    // Wait for 2 minutes for master command
    unsigned long startTime = millis();
    while (millis() - startTime < 12000) { // 2 minutes
        if (checkProceedCommand()) {
            Serial.println("Proceed command received. Continuing operations...");
            break; // Exit loop if proceed command is received
        }
    }

    // If no command received, reinitialize water levels
    if (millis() - startTime >= 12000) {
        Serial.println("No proceed command received. Reinitializing water levels...");
        initializeWaterLevels();
    }
}

void initializeWaterLevels() {
    waterLevel1 = 0;
    waterLevel2 = 0;
    waterLevel3 = 0;
}

void readUltrasonicSensors() {
    int Ult = sonar1.ping_cm(); // Read from U.Sensor 1
    int Ulu = sonar2.ping_cm(); // Read from U.Sensor 2
    int Ulo = sonar3.ping_cm(); // Read from U.Sensor 3

    int Wlt = readFloatSensor(FLOAT_SENSOR1_PIN);
    Serial.println(Wlt); // Treated tank float sensor
    if (Ult <= WaterMax1) {
        if (Wlt == 1) {
            waterLevel1 = 10; // Set water level
        }
    }

    int Wlu = readFloatSensor(FLOAT_SENSOR2_PIN); 
    Serial.println(Wlu);// Untreated tank XKC-Y25-PNP sensor
    if (Ulu <= WaterMax2) {
        if (Wlu == HIGH) {
            waterLevel2 = 10; // Set water level
        }
    }

    int Wlo = readFloatSensor(FLOAT_SENSOR3_PIN); 
    Serial.println(Wlo);// Overhead tank float sensor
    if (Ulo <= WaterMax3) {
        if (Wlo == 1) {
            waterLevel3 = 10; // Set water level
        } else if (Wlo == 1 && Wlt == 1) {
            waterLevel3 = 20; // Treated and overhead tanks are full
        }
    }
}

int readFloatSensor(int pin) {
    int state = digitalRead(pin); // Read sensor state
    Serial.print("Sensor State (Pin ");
    Serial.print(pin);
    Serial.print("): ");
    Serial.println(state); // Debug log
    return state; // Return the state (1 for liquid detected, 0 for no liquid)
}

void sendDataToMaster() {
    // Send data to master
    esp_now_send(masterAddress, (uint8_t *)&dataToSend, sizeof(dataToSend));
    Serial.println("Data sent to master.");
}

bool checkProceedCommand() {
    // Placeholder for checking master commands
    // This could involve checking for received ESP-NOW messages
    return false;
}

void onSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("Send Status: ");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}
