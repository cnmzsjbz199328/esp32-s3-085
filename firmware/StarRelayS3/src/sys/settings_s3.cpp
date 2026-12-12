// S3 settings and credentials. Loop-task only; no credentials are logged.
#include "settings.h"
#include <Preferences.h>
#include <esp_random.h>
#include <string.h>
namespace sys {
namespace {
Preferences prefs;
bool opened=false,loaded=false;
Settings cached;
bool open(){ if(!opened) opened=prefs.begin("s3relay",false); return opened; }
}
void settingsBegin(){ open(); }
Settings settingsGet(){
    if(loaded)return cached;
    Settings s;
    if(open()) {
        uint8_t b[5]={};
        if(prefs.getBytesLength("ui_v1")==sizeof(b) && prefs.getBytes("ui_v1",b,sizeof(b))==sizeof(b) &&
           b[0]==1 && b[1]>=5 && b[1]<=100 && (unsigned)(b[3]|(b[4]<<8))<=3600) {
            s.brightness=b[1]; s.led_max=b[2]; s.dim_after_s=b[3]|(b[4]<<8); cached=s;loaded=true;return s;
        }
        s.brightness=prefs.getUChar("brightness",80);
        s.led_max=prefs.getUChar("led_max",80);
        s.dim_after_s=prefs.getUShort("off_s",600);
        if(s.brightness<5 || s.brightness>100) s.brightness=80;
        if(s.dim_after_s>3600) s.dim_after_s=600;
    }
    cached=s;loaded=true;return s;
}
bool settingsPut(const Settings &s){
    if(s.brightness<5 || s.brightness>100 || s.dim_after_s>3600 || !open()) return false;
    // One atomic blob is the commit marker; reads prefer it over legacy keys.
    const uint8_t b[]={1,s.brightness,s.led_max,(uint8_t)s.dim_after_s,(uint8_t)(s.dim_after_s>>8)};
    if(prefs.putBytes("ui_v1",b,sizeof(b))!=sizeof(b))return false;
    cached=s;loaded=true;return true;
}
bool nvsGetBlob(const char *key,void *out,size_t len){return open()&&prefs.getBytesLength(key)==len&&prefs.getBytes(key,out,len)==len;}
bool nvsPutBlob(const char *key,const void *data,size_t len){return open()&&prefs.putBytes(key,data,len)==len;}
uint32_t nvsGetU32(const char *key,uint32_t def){return open()?prefs.getUInt(key,def):def;}
bool nvsPutU32(const char *key,uint32_t v){return open()&&prefs.putUInt(key,v)==sizeof(v);}
void nvsRemove(const char *key){if(open()) prefs.remove(key);}
bool wifiCredsGet(char *ssid,size_t sn,char *pass,size_t pn){
    uint8_t b[98]={};
    if(!nvsGetBlob("wifi_v1",b,sizeof(b))||b[0]!=1||!b[1]) return false;
    b[33]=0; b[97]=0;
    strlcpy(ssid,(const char*)b+1,sn); strlcpy(pass,(const char*)b+34,pn); return true;
}
bool wifiCredsPut(const char *ssid,const char *pass){
    if(!ssid||!pass||!ssid[0]||strlen(ssid)>32||strlen(pass)>63) return false;
    uint8_t b[98]={1}; strlcpy((char*)b+1,ssid,33); strlcpy((char*)b+34,pass,64);
    return nvsPutBlob("wifi_v1",b,sizeof(b));
}
void wifiCredsClear(){nvsRemove("wifi_v1");}
void apPassword(char *out,size_t cap){
    char p[12]={};
    if(open()) prefs.getString("ap_pass",p,sizeof(p));
    if(strlen(p)!=8){snprintf(p,sizeof(p),"%08u",(unsigned)(esp_random()%100000000)); if(open()) prefs.putString("ap_pass",p);}
    strlcpy(out,p,cap);
}
bool settingsFactoryReset(){if(!open()||!prefs.clear())return false;loaded=false;return true;}
} // namespace sys
