#pragma once
#include "Hardware.h"
namespace Maintenance {
void start();
void publish(float raw,float estimated,bool zcOK,Hardware::ZcStats z,uint32_t period,bool stand,bool safe);
}
