#pragma once
#include <stdint.h>
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
// Caller serializes access. Only accepted edges (noise <7 ms rejected upstream).
// 50 Hz: 10 ms nominal. Suppress drive immediately; allow one isolated 20 ms gap.
struct ZcTracker {
  uint32_t last=0, lastGapAt=0, missed=0, recovered=0, hardFaults=0, lastAnomaly=0;
  uint8_t good=0;
  bool seen=false, recovering=false, hard=false, hadGap=false;
  void IRAM_ATTR markHard(uint32_t delta) {
    if(!hard) ++hardFaults;
    hard=true;lastAnomaly=delta;recovering=true;good=0;
  }
  void IRAM_ATTR edge(uint32_t now) {
    if(!seen){seen=true;last=now;return;}
    const uint32_t d=now-last;last=now;
    if(d>=8000 && d<=12000){
      if(good<2) ++good;
      if(good>=2 && recovering){recovering=false;++recovered;}
      return;
    }
    lastAnomaly=d;
    if(d>=16000 && d<=24000){
      ++missed;
      if(recovering || (hadGap && uint32_t(now-lastGapAt)<250000)) markHard(d);
      else {recovering=true;good=0;}
      lastGapAt=now;hadGap=true;
    }else markHard(d);
  }
  bool IRAM_ATTR healthy(uint32_t now) const {
    return seen && good>=2 && !recovering && uint32_t(now-last)<=12000;
  }
  bool IRAM_ATTR fatal(uint32_t now) {
    if(seen && uint32_t(now-last)>35000 && !hard) markHard(now-last);
    return hard || !seen;
  }
};
