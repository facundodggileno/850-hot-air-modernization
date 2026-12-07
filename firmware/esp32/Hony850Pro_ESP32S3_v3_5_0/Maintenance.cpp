#include "Maintenance.h"
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <math.h>
#if __has_include("NetworkSecrets.h")
#include "NetworkSecrets.h"
#endif
namespace {
struct Status {float raw=NAN,estimate=NAN;bool zc=false,stand=false,safe=false;Hardware::ZcStats z={};uint32_t period=0,stamp=0;};
Status snapshot;
portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
bool launched=false;
Status readStatus(){portENTER_CRITICAL(&lock);Status s=snapshot;portEXIT_CRITICAL(&lock);return s;}
bool safeNow(){const Status s=readStatus();return s.safe && uint32_t(millis()-s.stamp)<750;}
String num(float x){return isfinite(x)?String(x,1):String("null");}
void networkTask(void*){
 Preferences p;
 String ssid,pass,ota;
 if(p.begin("hony-net",false)){
#if defined(HONY_WIFI_SSID) && defined(HONY_WIFI_PASSWORD) && defined(HONY_OTA_PASSWORD)
   if(strlen(HONY_WIFI_SSID)>0 && strlen(HONY_OTA_PASSWORD)>=12){
     p.putString("ssid",HONY_WIFI_SSID);p.putString("pass",HONY_WIFI_PASSWORD);p.putString("ota",HONY_OTA_PASSWORD);
   }
#endif
   ssid=p.getString("ssid","");pass=p.getString("pass","");ota=p.getString("ota","");
   p.end();
 }
 if(ssid.isEmpty() || ota.length()<12){Serial.println("WIFI: missing local credentials; reboot to exit");vTaskDelete(nullptr);return;}
 WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(ssid.c_str(),pass.c_str());
 WebServer server(80);
 server.on("/",HTTP_GET,[&](){
   if(!server.authenticate("hony",ota.c_str())){server.requestAuthentication(DIGEST_AUTH);return;}
   server.send(200,"text/html","<!doctype html><meta name='viewport' content='width=device-width'><title>Hony 850 Pro</title><h1>Hony 850 Pro v3.5.0</h1><p>Maintenance: heater locked OFF until reboot.</p><pre id='s'></pre><script>async function update(){try{document.getElementById('s').textContent=JSON.stringify(await (await fetch('/status')).json(),null,2)}catch(e){}setTimeout(update,1000)}update()</script>");
 });
 server.on("/status",HTTP_GET,[&](){
   if(!server.authenticate("hony",ota.c_str())){server.requestAuthentication(DIGEST_AUTH);return;}
   const Status s=readStatus();String j="{\"raw_c\":"+num(s.raw)+",\"estimated_c\":"+num(s.estimate);
   j+=",\"zc_ok\":"+String(s.zc?"true":"false")+",\"zc_period_us\":"+String(s.period);
   j+=",\"missed\":"+String(s.z.missed)+",\"recovered\":"+String(s.z.recovered);
   j+=",\"hard_faults\":"+String(s.z.hardFaults)+",\"last_anomaly_us\":"+String(s.z.lastAnomalyUs);
   j+=",\"stand\":"+String(s.stand?"true":"false")+",\"ota_safe\":"+String(safeNow()?"true":"false")+",\"heater_locked_off\":true}";
   server.send(200,"application/json",j);
 });
 bool started=false,otaStarted=false;
 const bool partitionOK=esp_ota_get_next_update_partition(nullptr)!=nullptr;
 ArduinoOTA.setHostname("hony850pro");ArduinoOTA.setPassword(ota.c_str());
 ArduinoOTA.onStart([](){Serial.println("OTA START: maintenance latch active");});
 ArduinoOTA.onError([](ota_error_t e){Serial.printf("OTA ERROR %u; heater stays locked until reboot\n",(unsigned)e);});
 for(;;){
   if(WiFi.status()==WL_CONNECTED){
     if(!started){server.begin();started=true;Serial.print("WIFI IP: ");Serial.println(WiFi.localIP());}
     if(partitionOK && safeNow()){
       if(!otaStarted){ArduinoOTA.begin();otaStarted=true;}
       ArduinoOTA.handle(); // may block; thermal/power loop runs independently, locked off
     }else if(otaStarted){ArduinoOTA.end();otaStarted=false;}
     server.handleClient();
   }else if(started){server.stop();started=false;if(otaStarted){ArduinoOTA.end();otaStarted=false;}}
   vTaskDelay(pdMS_TO_TICKS(20));
 }
}
}
namespace Maintenance {
void publish(float raw,float estimated,bool zcOK,Hardware::ZcStats z,uint32_t period,bool stand,bool safe){
 portENTER_CRITICAL(&lock);snapshot={raw,estimated,zcOK,stand,safe,z,period,millis()};portEXIT_CRITICAL(&lock);
}
void start(){
 if(launched)return;
 launched=xTaskCreatePinnedToCore(networkTask,"hony-network",8192,nullptr,1,nullptr,0)==pdPASS;
 if(!launched)Serial.println("WIFI TASK FAILED; heater remains locked OFF");
}
}
