#include "CGM_common.h"
#include "CGM_fs.h"

SemaphoreHandle_t save_device_semaphore = xSemaphoreCreateBinary();  

void save_device(void *param) {
    DeviceInfo *device = (DeviceInfo*) param;

    while(true) {
        xSemaphoreTake(save_device_semaphore, portMAX_DELAY);

        USBSerial.printf("Writing mac: [" ESP_BD_ADDR_STR "]\n", ESP_BD_ADDR_HEX(device->mac));

        FILE* conf_file = fopen(conf_filename, "w");
        if(!conf_file) {
            USBSerial.println("Error opening file");
            return;
        }

        USBSerial.printf("device->name=[%s]\n", device->name);

        fwrite(device, sizeof(DeviceInfo), 1, conf_file);
        fclose(conf_file);
    }
}

DeviceInfo *read_device() {
    FILE* conf_file = fopen(conf_filename, "r");
    if(!conf_file) {
        USBSerial.println("Error opening file");
        return NULL;
    }

    DeviceInfo *device = (DeviceInfo*) malloc(sizeof(DeviceInfo));
    fread(device, sizeof(DeviceInfo), 1, conf_file);

    fclose(conf_file);

    USBSerial.printf("Reading mac: [" ESP_BD_ADDR_STR "]\n", ESP_BD_ADDR_HEX(device->mac));

    return device;
}



int append_log(struct tm *timeinfo, int sugar, uint8_t *data) {
    char filename[256];

    mkdir(LOG_FOLDER, 0775);

    snprintf(filename, sizeof(filename), LOG_FILE, 
        timeinfo->tm_year+1900, timeinfo->tm_mon+1, timeinfo->tm_mday);

    USBSerial.printf("Log filename = [%s]\n", filename);

    USBSerial.printf("Free SRAM heap: %u bytes\n", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

    FILE *log = fopen(filename, "a");

    if(!log) return -USBSerial.printf("Error opening file for append\n");

    fprintf(log, "%llu\t%d\t%02x", mktime(timeinfo), sugar, data[0]);

    for(int i = 1; i < packet_sz; i++) fprintf(log, "_%02x", data[i]);

    fprintf(log, "\n");

    fclose(log);

    return 0;
}

void rm_log() {
    KOS::initRTC();

    struct tm timeinfo;
    KOS::getTimeinfo(&timeinfo);

    char filename[256];
    snprintf(filename, sizeof(filename), LOG_FILE, 
        timeinfo.tm_year+1900, timeinfo.tm_mon+1, timeinfo.tm_mday);
    
    remove(filename);
}