#include "CGM_common.h"

int targetMgdl = 126;

BLECharacteristic *pCharacteristic;
bool deviceConnected = false;
uint8_t txCounter = 0xB9;

int send_period[] = {5, 15, 60, 120, 180};
int period_id = 1;

void set_sender_menu() {
    KUI::window = {
        KUI::Element(ELEMENT_TEXT, "Sender is ready...\nWaiting for connection...", NULL, TFT_WHITE, NULL),
        KUI::Element(ELEMENT_TEXT, "Counter=0x" + String(txCounter, 16), NULL, TFT_CYAN, NULL),
        KUI::Element(ELEMENT_TEXT, "Sugar=" + String(targetMgdl) + "mg/dL", NULL, TFT_GREEN, NULL),
        KUI::Element(ELEMENT_BUTTON, "+", NULL, TFT_GREEN, [](){ targetMgdl++; set_sender_menu(); }),
        KUI::Element(ELEMENT_BUTTON, "-", NULL, TFT_RED, [](){ targetMgdl--; set_sender_menu(); }),
        KUI::Element(ELEMENT_BUTTON, "Period: "+String(send_period[period_id])+" sec", NULL, TFT_MAGENTA, []()
        {
            period_id++; 
            period_id %= sizeof(send_period)/sizeof(int);

            set_sender_menu();
        }),
        KUI::Element(ELEMENT_SWITCH, "Autosleep", NULL, TFT_GOLD, NULL, &fonts::DejaVu18, &KOS::autoSleep::enable)
    };
    KUI::requestWindowUpdate();
}

void CGM_sender() {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    char sn[16];
    uint32_t randNum = esp_random();
    snprintf(sn, sizeof(sn), "SN%010u", (unsigned int)randNum);
    BLEDevice::init(sn);
    BLEDevice::setPower(ESP_PWR_LVL_N24);
    USBSerial.printf("Device started with SN: %s\n", sn);

    BLEServer *pServer = BLEDevice::createServer();
    class MyServerCallbacks : public BLEServerCallbacks {
        void onConnect(BLEServer *pServer) { deviceConnected = true; }
        void onDisconnect(BLEServer *pServer) {
            deviceConnected = false;
            BLEDevice::startAdvertising();
        }
    };
    pServer->setCallbacks(new MyServerCallbacks());

    BLEService *pService = pServer->createService(serviceUUID);
    pCharacteristic = pService->createCharacteristic(
        charUUID,
        BLECharacteristic::PROPERTY_READ |
        BLECharacteristic::PROPERTY_NOTIFY |
        BLECharacteristic::PROPERTY_INDICATE);
    pCharacteristic->addDescriptor(new BLE2902());
    pService->start();

    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    BLEAdvertisementData oAdvData;
    oAdvData.setFlags(0x06);
    oAdvData.setManufacturerData("\x43\x47\x01\x02");
    oAdvData.setName(sn);
    pAdvertising->setAdvertisementData(oAdvData);

    BLEAdvertisementData oScanRes;
    oScanRes.setCompleteServices(serviceUUID);
    pAdvertising->setScanResponseData(oScanRes);
    pAdvertising->setMinInterval(800);
    pAdvertising->setMaxInterval(800);
    pAdvertising->start();

    KUI::window = { KUI::Element(ELEMENT_TEXT, "Sender is ready...\nWaiting for connection...", NULL, TFT_WHITE, NULL) };
    KUI::requestWindowUpdate();

    while (1) {
        if (deviceConnected) {
            set_sender_menu();

            int value = targetMgdl * 673 / 100;

            uint8_t packet[18] = {
                0x07, txCounter++, 0x01, 0x01,
                0x00, (value >> 8) & 0xFF, value & 0xFF, 0x46, 0x4C, 0x04, 0x1C, 0x48
            };

            digitalWrite(LED_PIN, HIGH);
            pCharacteristic->setValue(packet, sizeof(packet));
            pCharacteristic->notify();
            USBSerial.printf("Data sent! Counter: %02X\n", packet[1]);

            delay(200);
            digitalWrite(LED_PIN, LOW);
            delay(send_period[period_id]*1000 - 200);

        } else {
            KUI::window = { KUI::Element(ELEMENT_TEXT, "Sender is ready...\nWaiting for connection...", NULL, TFT_WHITE, NULL) };
            KUI::requestWindowUpdate();
            delay(100);
        }
    }
}