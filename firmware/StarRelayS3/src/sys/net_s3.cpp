// S3 STA and explicit provisioning AP. WebServer handlers execute in netLoop,
// so all radio/NVS changes stay in the loop task, outside ESP-NOW callbacks.
#include "net.h"
#include "settings.h"
#include "platform_s3.h"
#include "../ui/ui.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <esp_wifi.h>
namespace sys {
namespace {
WebServer server(80);
NetStatus status={};
bool lent=false, ap=false, connecting=false, suspended=false, save_new=false, request=false;
bool restore_ap=false, restore_sta=false, station_enabled=false;
uint32_t started=0, next_retry=0;
char candidate_ssid[33]={},candidate_pass[65]={},form_token[17]={};
constexpr uint32_t kConnectMs=15000;
void error(const char *s){strlcpy(status.last_error,s,sizeof(status.last_error));}
void startConnect(const char *ssid,const char *pass,bool save){
    WiFi.mode(ap?WIFI_AP_STA:WIFI_STA);
    WiFi.setSleep(false);
    WiFi.disconnect(false,false);
    WiFi.begin(ssid,pass);
    connecting=true; save_new=save; started=millis(); station_enabled=true;
    status.state=NetState::Connecting; status.last_error[0]=0;
    strlcpy(status.ssid,ssid,sizeof(status.ssid));
    Serial.println("[NET] connecting (credentials hidden)");
}
void stopAp(){
    if(!ap) return;
    server.stop(); WiFi.softAPdisconnect(true); ap=false;
    status.ap_on=false;
    Serial.println("[NET] setup AP stopped");
}
void startAp(){
    if(lent||ap) return;
    uint8_t mac[6];esp_read_mac(mac,ESP_MAC_WIFI_STA);
    snprintf(status.ap_ssid,sizeof(status.ap_ssid),"S3Relay-%02X%02X",mac[4],mac[5]);
    apPassword(status.ap_pass,sizeof(status.ap_pass));
    WiFi.mode(station_enabled?WIFI_AP_STA:WIFI_AP);
    if(!WiFi.softAP(status.ap_ssid,status.ap_pass)){error("Setup AP failed");return;}
    snprintf(form_token,sizeof(form_token),"%08x%08x",(unsigned)esp_random(),(unsigned)esp_random());
    ap=true;status.ap_on=true;
    strlcpy(status.ap_ip,WiFi.softAPIP().toString().c_str(),sizeof(status.ap_ip));
    if(!station_enabled) status.state=NetState::ApOnly;
    server.begin();ui::wake();
    Serial.println("[NET] setup AP ready (password only on display)");
}
bool onAp(){return ap && !lent && server.client().localIP()==WiFi.softAPIP();}
void setupRoutes(){
    server.on("/",HTTP_GET,[]{
        if(!onAp()){server.send(403,"text/plain","Open setup from the device Wi-Fi");return;}
        server.sendHeader("Cache-Control","no-store");
        String html=F("<!doctype html><meta name='viewport' content='width=device-width'><title>Star Relay Wi-Fi</title><style>body{font:18px system-ui;background:#081124;color:#fff;max-width:28em;margin:3em auto;padding:1em}input,button{font:inherit;display:block;margin:1em 0;padding:.6em;max-width:90%}</style><h1>Connect Star Relay</h1><p>Local setup. Your password stays on this device.</p><form method='post' action='/connect'><label>Network name<input name='ssid' maxlength='32' required autocomplete='off'></label><label>Password<input name='pass' type='password' maxlength='63' autocomplete='new-password'></label><input type='hidden' name='token' value='");
        html+=form_token;
        html+=F("'><button>Save and connect</button></form><p>Close setup on the device when finished.</p>");
        server.send(200,"text/html",html);ui::wake();
    });
    server.on("/connect",HTTP_POST,[]{
        if(!onAp()||server.arg("token")!=form_token){server.send(403,"text/plain","Reopen setup form");return;}
        if(connecting||request){server.send(409,"text/plain","Connection in progress");return;}
        String ssid=server.arg("ssid"),pass=server.arg("pass");
        if(ssid.isEmpty()||ssid.length()>32||pass.length()>63){server.send(400,"text/plain","Invalid network name or password length");return;}
        netRequestConnect(ssid.c_str(),pass.c_str());
        server.sendHeader("Cache-Control","no-store");
        server.send(202,"text/html","<meta name='viewport' content='width=device-width'><h1>Connecting</h1><p>Check the device for success. Credentials are saved only after a successful connection.</p>");
        ui::wake();
    });
    server.onNotFound([]{server.send(404,"text/plain","Not found");});
}
}
void netBegin(bool){
    WiFi.persistent(false);setupRoutes();
    char ssid[33],pass[65];
    if(wifiCredsGet(ssid,sizeof(ssid),pass,sizeof(pass)))startConnect(ssid,pass,false);
    else {WiFi.mode(WIFI_OFF);status.state=NetState::Off;}
}
void netLoop(uint32_t now){
    if(lent||suspended) return;
    if(ap) server.handleClient();
    if(request){request=false;startConnect(candidate_ssid,candidate_pass,true);}
    const bool online=station_enabled&&WiFi.status()==WL_CONNECTED;
    if(online){
        if(status.state!=NetState::Connected){
            if(save_new&&!wifiCredsPut(candidate_ssid,candidate_pass)) error("Connected; save failed");
            connecting=save_new=false;
            memset(candidate_pass,0,sizeof(candidate_pass));
            status.state=NetState::Connected;++status.connects;
            Serial.println("[NET] connected (credentials hidden)");ui::dirty();
        }
        strlcpy(status.ip,WiFi.localIP().toString().c_str(),sizeof(status.ip));status.rssi=WiFi.RSSI();
    }else if(connecting&&(int32_t)(now-started)>= (int32_t)kConnectMs){
        connecting=save_new=false;status.state=NetState::Failed;error("Connection timed out");
        memset(candidate_pass,0,sizeof(candidate_pass));WiFi.disconnect(false,false);next_retry=now+30000;
        Serial.println("[NET] connection failed; setup AP policy unchanged");ui::dirty();
    }else if(!connecting&&station_enabled){
        if(status.state==NetState::Connected){status.state=NetState::Failed;++status.disconnects;next_retry=now+5000;status.ip[0]=0;}
        if((int32_t)(now-next_retry)>=0){
            char ssid[33],pass[65];
            if(wifiCredsGet(ssid,sizeof(ssid),pass,sizeof(pass)))startConnect(ssid,pass,false);
            else station_enabled=false;
            next_retry=now+30000;
        }
    }
    if(ap)status.ap_clients=WiFi.softAPgetStationNum();
}
NetStatus netStatus(){status.lent=lent;return status;}
const char *netStateName(NetState s){switch(s){case NetState::Off:return "off";case NetState::ApOnly:return "setup AP";case NetState::Connecting:return "joining";case NetState::Connected:return "online";default:return "failed";}}
bool netOnline(){return !lent&&status.state==NetState::Connected;}
void netRequestConnect(const char *ssid,const char *pass){
    if(lent||suspended||!ssid||!pass||!ssid[0]||strlen(ssid)>32||strlen(pass)>63){error("Network request refused");return;}
    strlcpy(candidate_ssid,ssid,sizeof(candidate_ssid));strlcpy(candidate_pass,pass,sizeof(candidate_pass));request=true;
}
void netRequestAp(){if(!lent&&!suspended)startAp();}
void netCloseConfig(){if(lent)return;stopAp();if(!station_enabled){WiFi.mode(WIFI_OFF);status.state=NetState::Off;}}
void netRequestOff(){if(lent)return;request=connecting=save_new=station_enabled=false;stopAp();WiFi.disconnect(true,false);WiFi.mode(WIFI_OFF);status.state=NetState::Off;status.ip[0]=0;memset(candidate_pass,0,sizeof(candidate_pass));}
void netRequestForget(){if(lent)return;netRequestOff();wifiCredsClear();}
void netSuspend(){if(lent)return;netRequestOff();suspended=true;}
void netResume(){suspended=false;char ssid[33],pass[65];if(wifiCredsGet(ssid,sizeof(ssid),pass,sizeof(pass)))startConnect(ssid,pass,false);}
bool netConfigActive(){return ap;}
bool netConfigBusy(){return request||connecting&&save_new;}
bool netAcquireRadio(uint8_t channel,char *err,size_t cap){
    if(lent||netConfigBusy()){snprintf(err,cap,"Wi-Fi setup busy");return false;}
    restore_ap=ap;restore_sta=station_enabled;stopAp();
    connecting=false;WiFi.disconnect(false,false);WiFi.mode(WIFI_STA);WiFi.setSleep(false);
    esp_err_t e=esp_wifi_set_channel(channel,WIFI_SECOND_CHAN_NONE);
    if(e!=ESP_OK){snprintf(err,cap,"Channel refused: %s",esp_err_to_name(e));netReleaseRadio();return false;}
    lent=true;status.lent=true;
    Serial.printf("[NET] radio on for co-op: channel %u\n",channel);return true;
}
void netReleaseRadio(){
    lent=false;status.lent=false;WiFi.mode(WIFI_OFF);status.state=NetState::Off;
    station_enabled=false;
    if(restore_sta){char ssid[33],pass[65];if(wifiCredsGet(ssid,sizeof(ssid),pass,sizeof(pass)))startConnect(ssid,pass,false);}
    if(restore_ap)startAp();
    restore_sta=restore_ap=false;
    Serial.println("[NET] radio off; previous Wi-Fi policy restored");
}
bool netRadioLent(){return lent;}
} // namespace sys
