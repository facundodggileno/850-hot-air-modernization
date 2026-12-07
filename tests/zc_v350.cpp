#include <cassert>
#include "../firmware/esp32/Hony850Pro_ESP32S3_v3_5_0/ZeroCrossLogic.h"
int main(){
 ZcTracker z;z.edge(10000);z.edge(20000);z.edge(30000);assert(z.healthy(30000));
 assert(!z.healthy(43000));assert(!z.fatal(43000));z.edge(50000);
 assert(z.missed==1&&!z.healthy(50000)&&!z.fatal(50000));
 z.edge(60000);assert(!z.healthy(60000));z.edge(70000);assert(z.healthy(70000)&&z.recovered==1);
 z.edge(90000);assert(z.fatal(90000));z.edge(100000);z.edge(110000);assert(z.healthy(110000));assert(z.fatal(110000));
 ZcTracker x;x.edge(10000);x.edge(20000);x.edge(30000);assert(x.fatal(66000));
 ZcTracker y;y.edge(0xffffc000);y.edge(0xffffe710);y.edge(0x00000e20);assert(y.healthy(0x00000e20));
}
