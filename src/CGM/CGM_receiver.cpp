#include "CGM_common.h"
#include "sensor_functions.h"
#include "CGM_fs.h"


#define MAX_SCAN_DEVICES 100   // увеличено для хранения всех устройств
int (*unpack_function)(uint8_t *d) = unpack_poctech;
bool use_ns = true;

int     packet_sz = 12;  // Automatically changes in operation

DeviceInfo ble_devices[MAX_SCAN_DEVICES];
int deviceCount = 0;            // переименовано вместо cgmCount

SemaphoreHandle_t xDeviceSelectedSemaphore = NULL;
SemaphoreHandle_t xRescanSemaphore = NULL;
int selectedDeviceIdx = -1;
bool rescanRequested = false;
int lastSugar = 0;

void onDeviceSelect() {
    selectedDeviceIdx = KUI::activeElement - 1;
    if (xDeviceSelectedSemaphore != NULL) {
        xSemaphoreGive(xDeviceSelectedSemaphore);
    }
}

void onRescan() {
    rescanRequested = true;
    if (xRescanSemaphore != NULL) {
        xSemaphoreGive(xRescanSemaphore);
    }
}

int lastRSSI = 0;   // хранит RSSI текущего подключённого устройства

void buildDeviceList() {
    KUI::window.clear();
    KUI::window.push_back(KUI::Element(ELEMENT_TEXT, "Select BLE device:", NULL, TFT_YELLOW, NULL));

    if (deviceCount == 0) {
        KUI::window.push_back(KUI::Element(ELEMENT_TEXT, "No devices found", NULL, TFT_RED, NULL));
    } else {
        for (int i = 0; i < deviceCount; i++) {
            String displayName = ble_devices[i].name;
            if (displayName == "") displayName = BLEAddress(ble_devices[i].mac).toString();
            if (ble_devices[i].isCGM) {
                displayName += " [CGM]";
            }
            displayName = "RSSI="+String(ble_devices[i].rssi);
            // Цвет: зелёный для CGM, белый для остальных
            uint16_t btnColor = ble_devices[i].isCGM ? TFT_GREEN : TFT_WHITE;
            KUI::window.push_back(KUI::Element(ELEMENT_BUTTON, displayName, NULL, btnColor, onDeviceSelect));
        }
    }
    KUI::window.push_back(KUI::Element(ELEMENT_BUTTON, "RESCAN", NULL, TFT_ORANGE, onRescan));
    KUI::requestWindowUpdate();
}

void performScan() {
    deviceCount = 0;
	USBSerial.println("Scanning....");
    KUI::window = { KUI::Element(ELEMENT_TEXT, "Scanning for 5 seconds...", NULL, TFT_WHITE, NULL) };
    KUI::scrollY = 0;
    KUI::requestWindowUpdate();

    BLEScan* pScan = BLEDevice::getScan();
    pScan->setActiveScan(true);
    BLEScanResults* pResults = pScan->start(10, false);
    int total = pResults->getCount();

    for (int i = 0; i < total && deviceCount < MAX_SCAN_DEVICES; i++) {
        BLEAdvertisedDevice d = pResults->getDevice(i);
        String mData = d.getManufacturerData();

        // Проверяем, является ли устройство CGM по manufacturer data
        bool isCGM = (mData.length() >= 2 && (uint8_t)mData[0] == 0x43 && (uint8_t)mData[1] == 0x47);
		if (!isCGM)  continue;

        memcpy(ble_devices[deviceCount].mac, d.getAddress().getNative(), ESP_BD_ADDR_LEN);
        strcpy(ble_devices[deviceCount].name, d.getName().c_str());

		ble_devices[deviceCount].addrType = d.getAddressType();
		ble_devices[deviceCount].isCGM = isCGM;
		ble_devices[deviceCount].rssi = d.getRSSI();
		deviceCount++;
    }

    buildDeviceList();
}

void enableNotify(BLERemoteCharacteristic* pRemoteChar) {
    if (pRemoteChar->canNotify()) {
        BLERemoteDescriptor* pDescriptor = pRemoteChar->getDescriptor(cccdUUID);
        if (pDescriptor != nullptr) {
            uint8_t cccdValue[] = {0x01, 0x00};
            pDescriptor->writeValue(cccdValue, 2);
            USBSerial.println("CCCD written to enable notifications");
        } else {
            USBSerial.println("Failed to get CCCD descriptor");
        }
    }
}

uint8_t data_packet[64];

uint32_t last_time = 0;








void set_receiver_active_menu(String devName, KUI::Canvas *graph_canvas) {
    char s_buffer[64];

    snprintf(s_buffer, 64, "d[4-9]:\n%02x %02x %02x %02x %02x %02x", 
        data_packet[4], data_packet[5], data_packet[6], data_packet[7], data_packet[8], data_packet[9]);

    KUI::window = {
        KUI::Element(ELEMENT_TEXT, "Sensor: " + devName, NULL, TFT_CYAN, NULL),
        KUI::Element(ELEMENT_BUTTON, "Pair", NULL, TFT_YELLOW, [](){
            xSemaphoreGive(save_device_semaphore);
        }),
        KUI::Element(ELEMENT_TEXT, "Sugar: " + String(lastSugar) + " mg/dL", NULL, (lastSugar > 180) ? TFT_RED : TFT_GREEN, NULL),

        KUI::Element(ELEMENT_IMAGE, "", graph_canvas, TFT_RED),

        KUI::Element(ELEMENT_TEXT, "Value: " + String(lastSugar / 18.1, 1) + " mmol/L", NULL, TFT_YELLOW, NULL),
        KUI::Element(ELEMENT_TEXT, "RSSI: " + String(lastRSSI) + " dBm", NULL, TFT_WHITE, NULL), 
        KUI::Element(ELEMENT_TEXT, String(s_buffer), NULL, TFT_WHITE, NULL), 
        KUI::Element(ELEMENT_TEXT, "Since last_packet:\n"+String((millis()-last_time) / 1000.0f) + "s", NULL, TFT_PINK, NULL), 
        KUI::Element(ELEMENT_BUTTON, "BACK / DISCONNECT", NULL, TFT_WHITE, [](){ ESP.restart(); }),
        KUI::Element(ELEMENT_SWITCH, "Autosleep", NULL, TFT_GOLD, NULL, &fonts::DejaVu18, &KOS::autoSleep::enable),
    };
    KUI::requestWindowUpdate();
}

DeviceInfo *scan_and_select() {
    performScan();

    while (true) {
        if (xSemaphoreTake(xDeviceSelectedSemaphore, 0) == pdTRUE) {
            if (selectedDeviceIdx >= 0 && selectedDeviceIdx < deviceCount) {
                // Если выбрано не CGM – выводим предупреждение, но продолжаем
                if (!ble_devices[selectedDeviceIdx].isCGM) {
                    USBSerial.println("Warning: Selected device is not a CGM sensor. Attempting to connect anyway...");
                    KUI::window = { KUI::Element(ELEMENT_TEXT, "Warning: Not a CGM device!\nTrying to connect...", NULL, TFT_RED, NULL) };
                    KUI::requestWindowUpdate();
                    delay(2000);
                    // Не прерываем выполнение, идём на подключение
                }
                break;
            }
            performScan();
            continue;
        }
        if (xSemaphoreTake(xRescanSemaphore, 0) == pdTRUE) {
            if (rescanRequested) {
                rescanRequested = false;
                performScan();
            }
            continue;
        }
        delay(100);
    }

    return &(ble_devices[selectedDeviceIdx]);
}



#include <WiFiClientSecure.h>
#include <HTTPClient.h>

String server_url = "https://ns.c-today.ru/api/v1/entries";
const char token_filename[] = "/sdcard/nightscout.token";
char api_secret[128];

void sendDataPoint(int mgdlValue, time_t timestamp) {
    FILE *secret_file = fopen(token_filename, "r");

    if(!secret_file) {
        USBSerial.printf("[!] Положите nightscout api token в %s\n", token_filename);
        return;
    }

    fscanf(secret_file, "%s", api_secret);
    fclose(secret_file);

    USBSerial.printf("Reading token: [%s]\n", api_secret);

    WiFiClientSecure *client = new WiFiClientSecure;
    if(client) {
        
        client->setInsecure(); 

        HTTPClient http;
        
        if (http.begin(*client, server_url)) {
            http.addHeader("Content-Type", "application/json");
            http.addHeader("api-secret", api_secret); // Ваш токен

            String json = "{\"device\": \"ESP32-S3\", \"type\": \"sgv\", \"sgv\": " + String(mgdlValue) + ", \"date\": " + String((uint64_t) timestamp*1000) + ", \"direction\": \"Flat\"}";
            // USBSerial.println(json);
            int httpCode = http.POST(json);

            if (httpCode > 0) {
                // USBSerial.printf("[HTTPS] POST... code: %d\n", httpCode);
            } else {
                USBSerial.printf("[HTTPS] POST... failed, error: %s\n", http.errorToString(httpCode).c_str());
            }
            http.end();
        }
        delete client;
    }
}

#include "graph.h"

extern lgfx::LGFX_Sprite graph;
SemaphoreHandle_t graph_drawing_mutex = xSemaphoreCreateBinary();

void checkPower() {
    // Получаем мощность для режима соединения (DEFAULT)
    int pwr_default = esp_ble_tx_power_get(ESP_BLE_PWR_TYPE_DEFAULT);
    // Получаем мощность для режима сканирования (SCAN)
    int pwr_scan = esp_ble_tx_power_get(ESP_BLE_PWR_TYPE_SCAN);

    USBSerial.print("Текущая мощность (Default): ");
    USBSerial.println(pwr_default); 
    USBSerial.print("Текущая мощность (Scan): ");
    USBSerial.println(pwr_scan);
}


void CGM_receiver() {
    KUI::Canvas graph_canvas;
    init_graph(&graph, &graph_canvas);

    // vTaskDelay(portMAX_DELAY);

    KUI::window = {KUI::Element(ELEMENT_TEXT, "Synchronizing\nclock...\n(Connect to Wi-Fi in settings app)", NULL, TFT_WHITE, NULL)};
    KUI::requestWindowUpdate();

    USBSerial.printf("Free SRAM heap {%s} pre wifi: %u bytes\n", __func__,heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

    KOS::initRTC(false);
    if(!KOS::WiFiConnected()) KOS::initWiFi();

    // KOS::initSD();
    USBSerial.printf("Local time: [%s] = [%d]\n", KOS::getTimeString_c(), KOS::getUnixTime());

    if (xDeviceSelectedSemaphore == NULL) {
        xDeviceSelectedSemaphore = xSemaphoreCreateBinary();
    }
    if (xRescanSemaphore == NULL) {
        xRescanSemaphore = xSemaphoreCreateBinary();
    }


    USBSerial.printf("Free SRAM heap {%s}: %u bytes\n", __func__,heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

    BLEDevice::init("S3_CGM_Client");

    esp_power_level_t pl = ESP_PWR_LVL_P9;
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_DEFAULT, pl);
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_ADV, pl);
    esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_SCAN, pl);

    vTaskDelay(1000);    // Нужно подождать установку мощности
    checkPower();

    USBSerial.printf("Free SRAM heap {%s} BLEdevice::init(): %u bytes\n", __func__,heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

    BLEClient* pClient = BLEDevice::createClient();

    while (true) {
        DeviceInfo *target = read_device();

        if(!target) {
            USBSerial.println("not paired -> scanning");
            target = scan_and_select();
        }


        lastRSSI = 404;

        xTaskCreate(save_device, "save_device()", 2048, target, 1, NULL);        

        KUI::activeElement = 0;
        KUI::scrollY = 0;
		USBSerial.println("Connecting....");
        KUI::window = { KUI::Element(ELEMENT_TEXT, "Connecting to " + String(target->name) + "...", NULL, TFT_CYAN, NULL) };
        KUI::requestWindowUpdate();

        
        BLEAddress devAddress(target->mac);
        if (!pClient->connect(devAddress, (esp_ble_addr_type_t) target->addrType, 15000)) {
            USBSerial.println("Connection failed");
            delay(2000);
            continue;
        }

        const int max_attempt = 20;
        int attempt = 0;

        while(attempt < max_attempt) {
            if(pClient -> isConnected()) break;
            attempt++;
            delay(100);
        }

        if(attempt >= max_attempt) {
            USBSerial.println("Connection error. Trying again...");
            pClient->disconnect();
            delay(500);    //  Время на отключение и очистку
            continue;
        }

        BLERemoteService* pSvc = pClient->getService(serviceUUID);
        if (!pSvc) {
            USBSerial.println("Service not found");
            pClient->disconnect();
            delay(2000);
            continue;
        }


        BLERemoteCharacteristic* pCr = pSvc->getCharacteristic(charUUID);
        if (!pCr || !pCr->canNotify()) {
            USBSerial.println("Characteristic not suitable for notify");
            pClient->disconnect();
            delay(2000);
            continue;
        }


        enableNotify(pCr);

        // Добавляем запись CCCD для второй характеристики (Service Changed)
        BLERemoteCharacteristic* pServiceChanged = pSvc->getCharacteristic(BLEUUID("00002a05-0000-1000-8000-00805f9b34fb"));
        if (pServiceChanged && pServiceChanged->canNotify()) {
            BLERemoteDescriptor* pDesc = pServiceChanged->getDescriptor(BLEUUID((uint16_t)0x2902));
            if (pDesc) {
                uint8_t val[] = {0x01, 0x00};
                pDesc->writeValue(val, 2);
                USBSerial.println("CCCD written to Service Changed characteristic");
            } else {
                USBSerial.println("Failed to get CCCD for Service Changed");
            }
        } else {
            USBSerial.println("Service Changed characteristic not found or cannot notify");
        }


        pCr->registerForNotify([](BLERemoteCharacteristic* c, uint8_t* d, size_t l, bool n) {
            if (l >= 5 && d[0] == 0x07) {
                lastSugar = unpack_function(d);
            }

            packet_sz = l;
            USBSerial.printf("New packet_sz = %d\n", packet_sz);

            memcpy(data_packet, d, min((size_t) sizeof(data_packet), (size_t) packet_sz));
            last_time = millis();

            struct tm timeinfo;
            KOS::getTimeinfo(&timeinfo);
            append_log(&timeinfo, lastSugar, data_packet);

            char filename[256];
            snprintf(filename, sizeof(filename), LOG_FILE, 
                timeinfo.tm_year+1900, timeinfo.tm_mon+1, timeinfo.tm_mday);

            if(use_ns) sendDataPoint(lastSugar, mktime(&timeinfo));

            xSemaphoreTake(graph_drawing_mutex, 200); // block <= 200 ms
            draw_sugar_graph(&graph, filename, 0);
            xSemaphoreGive(graph_drawing_mutex);
        });

        while (pClient->isConnected()) {
            lastRSSI = pClient->getRssi();
            xSemaphoreTake(graph_drawing_mutex, 200); // block <= 200 ms
            set_receiver_active_menu(String(target->name), &graph_canvas);
            xSemaphoreGive(graph_drawing_mutex);

            vTaskDelay(1000);
        }

        USBSerial.println("Disconnected. Re-scanning...");
        delay(2000);
    }
}