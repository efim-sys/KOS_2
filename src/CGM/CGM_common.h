#pragma once

#include "KOS/KOS.h"
#include "KUI/KUI.h"

#include <inttypes.h>
#include "time.h"

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>

#define LED_PIN 45

#define SERVICE_UUID "00001000-1212-efde-1523-785feabcd123"
#define CHARACTERISTIC_UUID "00001001-1212-efde-1523-785feabcd123"
#define CCCD_UUID "00002902-0000-1000-8000-00805f9b34fb"

static BLEUUID serviceUUID(SERVICE_UUID);
static BLEUUID charUUID(CHARACTERISTIC_UUID);
static BLEUUID cccdUUID(CCCD_UUID);

void CGM_receiver();
void CGM_sender();