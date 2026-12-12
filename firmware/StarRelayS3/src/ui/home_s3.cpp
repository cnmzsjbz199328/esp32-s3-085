// S3 two-entry desktop. The visual vocabulary follows the C6 ring launcher.
#include "home_s3.h"
#include "screens.h"
#include "coop_art.h"
#include "../sys/net.h"
#include "../sys/settings.h"
#include "../sys/coop_link.h"
#include "../sys/web.h"
#include "../sys/platform_s3.h"
#include <Arduino.h>
#include <esp_mac.h>
#include <math.h>
namespace ui {
namespace {
class Confirm : public Screen {
    const char *label_; void(*fn_)();
public:
    Confirm(const char *label,void(*fn)()):label_(label),fn_(fn){}
    const char *name()const override{return "confirm";}
    void event(const Event &e)override{
        if(e.ev==Ev::Long&&e.key==Key::B){pop();return;}
        if(e.ev!=Ev::Click)return;
        if(e.key==Key::A){auto fn=fn_;pop();fn();} else pop();
    }
    void render(Arduino_GFX*g,uint32_t)override{
        g->fillScreen(col::BG);drawHeader(g,"CONFIRM");textCenter(g,label_,48,col::TEXT);drawFooter(g,"A YES  B CANCEL");
    }
};
void forgetWifi(){sys::netRequestForget();toast("Network forgotten");}
void forgetPal(){toast(sys::coopForgetPal()?"Partner forgotten":"Could not save");}
void restart(){ESP.restart();}
void save(sys::Settings st){if(sys::settingsPut(st)){applySettings();wake();}else toast("SAVE FAILED");}
class Wifi : public Screen {
    int sel_=0;
public:
    const char *name()const override{return "wifi";}
    uint32_t refreshMs()const override{return 500;}
    void event(const Event&e)override{
        if(e.key==Key::B&&e.ev==Ev::Long){pop();return;}
        if(e.ev!=Ev::Click)return;
        if(e.key==Key::B){sel_=(sel_+1)%4;return;}
        if(sel_==0){if(sys::netConfigActive())sys::netCloseConfig();else sys::netRequestAp();}
        if(sel_==1)sys::netRequestOff();
        if(sel_==2){sys::netResume();wake();}
        if(sel_==3)push(new Confirm("Forget network?",forgetWifi));
    }
    void render(Arduino_GFX*g,uint32_t)override{
        auto n=sys::netStatus();g->fillScreen(col::BG);drawHeader(g,"WI-FI");
        text(g,sys::netStateName(n.state),4,17,n.state==sys::NetState::Connected?col::OK:col::MUTED);
        if(n.ap_on){
            text(g,n.ap_ssid,4,29,col::TEXT);
            char line[24];snprintf(line,sizeof(line),"Pass: %s",n.ap_pass);text(g,line,4,40,col::ACCENT);
            text(g,n.ap_ip,4,51,col::TEXT);
        }else{
            char ssid[21];snprintf(ssid,sizeof(ssid),"%.20s",n.ssid);
            text(g,ssid,4,29,col::TEXT);text(g,n.ip,4,40,col::ACCENT);
            if(n.last_error[0]){char err[21];snprintf(err,sizeof(err),"%.20s",n.last_error);text(g,err,4,51,col::BAD);}
        }
        const char* rows[]={n.ap_on?"Close setup":"Configure network","Disconnect","Reconnect","Forget network"};
        for(int i=0;i<4;++i){int y=65+i*11;if(i==sel_)g->fillRect(3,y-1,122,10,col::LINE);text(g,rows[i],6,y,col::TEXT);}
        drawFooter(g,"A SELECT  B NEXT");
    }
};
class DisplaySettings : public Screen {
    int sel_=0;
public:
    const char*name()const override{return "display_settings";}
    void event(const Event&e)override{
        if(e.key==Key::B&&e.ev==Ev::Long){pop();return;}
        if(e.ev!=Ev::Click)return;
        if(e.key==Key::B){sel_=(sel_+1)%3;return;}
        auto st=sys::settingsGet();
        if(sel_==0){st.brightness=st.brightness>=100?20:st.brightness/20*20+20;save(st);}
        if(sel_==1){const uint16_t values[]={0,60,300,600,1800};int i=0;for(;i<5&&values[i]!=st.dim_after_s;++i){}st.dim_after_s=values[(i+1)%5];save(st);}
        if(sel_==2)screenOffS3();
    }
    void render(Arduino_GFX*g,uint32_t)override{
        auto s=sys::settingsGet();char bright[12],off[12];snprintf(bright,sizeof(bright),"%u%%",s.brightness);
        if(s.dim_after_s)snprintf(off,sizeof(off),"%um",s.dim_after_s/60);else strlcpy(off,"Never",sizeof(off));
        const char* rows[]={"Brightness","Screen off","Off now"};const char* right[]={bright,off,""};
        g->fillScreen(col::BG);drawHeader(g,"DISPLAY");drawList(g,rows,right,3,sel_,25,3);drawFooter(g,"A CHANGE  B NEXT");
    }
};
class Leds : public Screen {
public:
    const char*name()const override{return "led_settings";}
    void event(const Event&e)override{
        if(e.key==Key::B){if(e.ev==Ev::Long||e.ev==Ev::Click)pop();return;}
        if(e.ev==Ev::Click){auto s=sys::settingsGet();s.led_max=s.led_max==0?40:s.led_max<80?80:s.led_max<160?160:0;save(s);}
    }
    void render(Arduino_GFX*g,uint32_t)override{
        auto s=sys::settingsGet();g->fillScreen(col::BG);drawHeader(g,"LED RING");
        char v[24];snprintf(v,sizeof(v),s.led_max?"Limit %u / 255":"OFF",s.led_max);textCenter(g,v,47,col::ACCENT);
        textCenter(g,"0 / 40 / 80 / 160",70,col::MUTED);drawFooter(g,"A CHANGE  B BACK");
    }
};
class Device : public Screen {
    int sel_=0;
public:
    const char*name()const override{return "device";}
    void event(const Event&e)override{
        if(e.key==Key::B&&e.ev==Ev::Long){pop();return;}
        if(e.ev!=Ev::Click)return;
        if(e.key==Key::B){sel_^=1;return;}
        push(sel_?new Confirm("Restart device?",restart):new Confirm("Forget partner?",forgetPal));
    }
    void render(Arduino_GFX*g,uint32_t)override{
        g->fillScreen(col::BG);drawHeader(g,"DEVICE");char l[30];
        uint8_t mac[6];esp_read_mac(mac,ESP_MAC_WIFI_STA);
        snprintf(l,sizeof(l),"S3 %02X%02X  v%s",mac[4],mac[5],sys::kFirmwareVersion);text(g,l,4,20,col::TEXT);
        snprintf(l,sizeof(l),"Protocol %u.%u / cfg %u",coop::kProtoMajor,coop::kProtoMinor,coop::kConfigVersion);text(g,l,4,34,col::MUTED);
        snprintf(l,sizeof(l),"Hash %08x",(unsigned)coop::configHash());text(g,l,4,46,col::MUTED);
        const char*rows[]={"Forget partner","Restart"};drawList(g,rows,nullptr,2,sel_,65,2);drawFooter(g,"A SELECT  B NEXT");
    }
};
class Settings : public Screen {
    int sel_=0;
public:
    const char*name()const override{return "settings";}
    void event(const Event&e)override{
        if(e.key==Key::B&&e.ev==Ev::Long){pop();return;}
        if(e.ev!=Ev::Click)return;
        if(e.key==Key::B){sel_=(sel_+1)%4;return;}
        switch(sel_){case 0:push(new Wifi);break;case 1:push(new DisplaySettings);break;case 2:push(new Leds);break;case 3:push(new Device);break;}
    }
    void render(Arduino_GFX*g,uint32_t)override{
        const char*rows[]={"Wi-Fi","Display","LED ring","Device"};
        g->fillScreen(col::BG);drawHeader(g,"SETTINGS");drawList(g,rows,nullptr,4,sel_,21,4);drawFooter(g,"A OPEN  B NEXT");
    }
};
void controller(Arduino_GFX*g,int x,int y,bool focus){
    uint16_t c=focus?relayart::white:relayart::edge;
    g->fillRoundRect(x-12,y-6,24,13,4,c);g->fillRect(x-7,y-3,2,7,col::BG);g->fillRect(x-9,y-1,6,2,col::BG);
    g->fillCircle(x+6,y-1,1,col::BG);g->fillCircle(x+9,y+2,1,col::BG);
}
void gear(Arduino_GFX*g,int x,int y,bool focus){
    uint16_t c=focus?relayart::white:relayart::edge;
    g->fillCircle(x,y,8,c);
    for(int i=0;i<8;++i){float a=i*PI/4;g->fillRect(x+(int)(10*cosf(a))-2,y+(int)(10*sinf(a))-2,4,4,c);}
    g->fillCircle(x,y,3,col::BG);
}
class HomeS3 : public Screen {
    int sel_=0;
public:
    const char*name()const override{return "home";}
    uint32_t refreshMs()const override{return 1000;}
    int ledSlot()const override{return sel_?4:0;}
    void event(const Event&e)override{
        if(e.ev!=Ev::Click)return;
        if(e.key==Key::B)sel_^=1;else push(sel_?static_cast<Screen*>(new Settings):makeCoop());
    }
    void render(Arduino_GFX*g,uint32_t)override{
        g->fillScreen(col::BG);
        for(int k=0;k<2;++k){uint16_t c=k==sel_?relayart::amber:relayart::steel;
            for(int deg=202;deg<=338;++deg){float a=(deg+k*180)*PI/180;
                int x=64+(int)(55*cosf(a)),y=63+(int)(55*sinf(a));g->fillRect(x-1,y-1,3,k==sel_?4:2,c);}}
        controller(g,64,29,sel_==0);gear(g,64,96,sel_==1);
        if(sel_==0)g->drawCircle(64,29,17,relayart::amber);else g->drawCircle(64,96,17,relayart::amber);
        textCenter(g,sel_?"SETTINGS":"GAMES",53,relayart::white);
        auto n=sys::netStatus();textCenter(g,sel_?sys::netStateName(n.state):"STAR RELAY",67,sel_?col::MUTED:relayart::cyan);
        const char*st=n.lent?"LINK":n.ap_on?"AP":sys::netOnline()?"WIFI":"OFF";
        text(g,st,128-6*(int)strlen(st)-4,3,n.lent?col::ACCENT:sys::netOnline()?col::OK:col::MUTED);
        drawFooter(g,"A OPEN  B NEXT");
    }
};
}
Screen*makeHomeS3(){return new HomeS3;}
} // namespace ui
