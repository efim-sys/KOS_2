#include "KOS/KOS.h"
#include "KUI/KUI.h"

#include "CGM_common.h"

#include "CGM_fs.h"

enum {  SELECT_NONE = 0, 
        SELECT_SENDER = 1, 
        SELECT_RECEIVER = 2, 
        SELECT_UNPAIR = 3,
        SELECT_RMLOG = 4
     };

int selection = SELECT_NONE;
SemaphoreHandle_t select_sm = xSemaphoreCreateBinary();

// ======================== Главная задача ========================
void CGM_main(void *arg) {
    KOS::initSD();
    
    while(true) {
        DeviceInfo *device = read_device();

        KUI::window = {
            KUI::Element(ELEMENT_BUTTON, "Receiver", NULL, TFT_GREEN, [](){ selection = SELECT_RECEIVER; xSemaphoreGive(select_sm); }),
            KUI::Element(ELEMENT_BUTTON, "Sender", NULL, TFT_YELLOW, [](){ selection = SELECT_SENDER; xSemaphoreGive(select_sm); }),
            KUI::Element(ELEMENT_TEXT, (device) ? "Paired with\n"+String(device->name) : "Not paired", NULL, TFT_WHITE, NULL),
        };

        if(device) {
            KUI::window.push_back(KUI::Element(ELEMENT_BUTTON, "Unpair", NULL, TFT_PINK, 
                [](){ selection = SELECT_UNPAIR; xSemaphoreGive(select_sm); }));
        }
        KUI::window.push_back(KUI::Element(ELEMENT_BUTTON, "Remove today's log", NULL, TFT_RED, 
                [](){ selection = SELECT_RMLOG; xSemaphoreGive(select_sm); }));

        KUI::initWindow();
        KOS::autoSleep::enable = false;

        xSemaphoreTake(select_sm, portMAX_DELAY);

        USBSerial.printf("Free SRAM heap {%s}: %u bytes\n", __func__, heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

        switch (selection) {
            case SELECT_RECEIVER: CGM_receiver(); break;
            case SELECT_SENDER:   CGM_sender();   break;
            case SELECT_UNPAIR:   remove(conf_filename); break;
            case SELECT_RMLOG:    rm_log(); break;
        }

        free(device);
    }
}

void CGM_init() {
    xTaskCreate(CGM_main, "CGM_app", 16384, NULL, 5, NULL);
}
