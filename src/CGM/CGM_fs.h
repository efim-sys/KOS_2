#include "CGM_common.h"

#define LOG_FOLDER "/sdcard/cgm_logs"
#define LOG_FILE (LOG_FOLDER "/%04d%02d%02d.tsv")

const char conf_filename[] = "/spiffs/CGM_conf.bin";

struct DeviceInfo {
    esp_bd_addr_t mac;
    char name[32];
    uint8_t addrType;
    bool isCGM;
    int rssi;
};

extern SemaphoreHandle_t save_device_semaphore;
extern int packet_sz;

void save_device(void *param);
DeviceInfo *read_device();
int append_log(struct tm *timeinfo, int sugar, uint8_t *data);
void rm_log();