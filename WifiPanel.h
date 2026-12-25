#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include "WebPage.h"

namespace WifiPanel {
enum Phase { Form, Connecting, Checking, Online };
Phase phase = Form;
bool join = false, manual = false, editing = false, deg = false;
String fields[2][4];
String message;
int row = 0, page = 0;
uint32_t started, refreshed;
IPAddress address;
struct Visitor { IPAddress ip; uint32_t seen = 0; };
Visitor visitors[8];

class Host : public WebServer {
public:
    bool listening() { return bool(_server); }
};
Host host;

void visit() {
    IPAddress ip = host.client().remoteIP();
    Visitor* oldest = visitors;
    for (auto& v : visitors) {
        if (v.ip == ip) { oldest = &v; break; }
        if (millis() - v.seen > millis() - oldest->seen) oldest = &v;
    }
    *oldest = {ip, millis()};
    host.sendHeader("Cache-Control","no-store");
}

void servePage() {
    visit();
    auto p = CalcScreen::current;
    String css;
    for (uint16_t color : {p.paper,p.bar,p.ink,p.muted,p.line,p.accent}) {
        char hex[9];
        snprintf(hex,sizeof(hex),"#%02x%02x%02x", (color>>11)*255/31,
                 ((color>>5)&63)*255/63, (color&31)*255/31);
        css += hex;
    }
    String html(webPage);
    html.replace("@colors@",css);
    html.replace("@mode@",deg ? "DEG":"RAD");
    host.send(200,"text/html; charset=utf-8",html);
}

void calculate() {
    visit();
    String input = host.arg("q"), last = host.arg("ans"), label;
    if (!input.length() || input.length()>128 || last.length()>32) {
        host.send(400,"text/plain","Check input");
        return;
    }
    char* end;
    double answer = strtod(last.c_str(), &end);
    auto value = evaluateFormula(input, deg, answer, last.length() && !*end && isfinite(answer), label);
    if (value.error >= 0) label = value.overflow ? String("Number too large") : "Error @" + String(value.error+1);
    else if (isfinite(value.value)) {
        char number[32];
        snprintf(number,sizeof(number),"%.17g",value.value);
        host.sendHeader("X-Answer",number);
    }
    host.send(200,"text/plain; charset=utf-8",label);
}

void load() {
    static bool registered = false;
    if (!registered) {
        host.on("/",HTTP_GET,servePage);
        host.on("/solve",HTTP_POST,calculate);
        host.on("/ping",HTTP_GET,[]{ visit(); host.send(204); });
        registered = true;
    }
    Preferences prefs;
    prefs.begin("calc_wifi",false);
    join = prefs.getBool("join",false);
    for (int i=0;i<2;i++) {
        fields[i][0]=prefs.getString(i?"ssid":"ap",i?"":"adv_calc");
        fields[i][1]=prefs.getString(i?"pass":"key","");
        fields[i][2]=prefs.getString(i?"port":"apport","8080");
        fields[i][3]=prefs.getString(i?"ip":"apip",i?"1.200":"4.1");
    }
    manual=prefs.getBool("manual",false);
    row=0;
    message="";
}

void save() {
    Preferences prefs;
    if (!prefs.begin("calc_wifi",false)) { message="Save failed"; return; }
    prefs.putBool("join",join);
    prefs.putBool("manual",manual);
    for (int i=0;i<2;i++) {
        prefs.putString(i?"ssid":"ap",fields[i][0]);
        prefs.putString(i?"pass":"key",fields[i][1]);
        prefs.putString(i?"port":"apport",fields[i][2]);
        prefs.putString(i?"ip":"apip",fields[i][3]);
    }
}

void stop(String reason="") {
    if (phase==Online) host.close();
    WiFi.mode(WIFI_OFF);
    phase=Form;
    message=reason;
    editing=false;
}
void leave() {
    stop();
    save();
    for (auto& f:fields) f[1]="";
}

void listen() {
    host.begin(fields[join][2].toInt());
    if (!host.listening()) { stop("Port unavailable"); return; }
    for(auto& v:visitors) v.seen=0;
    page=0;
    WiFi.setSleep(false);
    phase=Online;
    refreshed=millis();
}

void start(bool degrees) {
    String* f=fields[join];
    if (!f[0].length()) { message="Enter network name"; return; }
    if (f[1].length() && f[1].length()<8) { message="Password: 8-63 or blank"; return; }
    if (f[2].toInt()<1 || f[2].toInt()>65535) { message="Port: 1-65535"; return; }
    address=IPAddress(192,168,4,1);
    if (manual && (!address.fromString("192.168."+f[3]) || !address[3] || address[3]==255)) {
        message="Check IP address"; return;
    }
    save();
    deg=degrees;
    WiFi.persistent(false);
    const char* pass=f[1].length()?f[1].c_str():nullptr;
    if (join) {
        WiFi.mode(WIFI_STA);
        WiFi.setMinSecurity(pass?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN);
        WiFi.config(INADDR_NONE,INADDR_NONE,INADDR_NONE);
        WiFi.begin(f[0].c_str(),pass);
        phase=Connecting;
        started=millis();
    } else {
        if (!WiFi.mode(WIFI_AP) || !WiFi.softAPConfig(address,address,IPAddress(255,255,255,0))
            || !WiFi.softAP(f[0].c_str(),pass)) { stop("Cannot create network"); return; }
        listen();
    }
}

// Access the ARP table only on the TCP/IP thread.
esp_err_t probe(void* context) {
    auto* net=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!net) return ESP_FAIL;
    auto* iface=static_cast<struct netif*>(esp_netif_get_netif_impl(net));
    if (!iface) return ESP_FAIL;
    ip4_addr_t ip;
    ip.addr=uint32_t(address);
    if (!context) return etharp_request(iface,&ip)==ERR_OK ? ESP_OK : ESP_FAIL;
    struct eth_addr* mac;
    const ip4_addr_t* found;
    *static_cast<bool*>(context)=etharp_find_addr(iface,&ip,&mac,&found)>=0;
    return ESP_OK;
}

bool tick() {
    uint32_t elapsed=millis()-started;
    if (phase==Form) return false;
    if (phase==Connecting) {
        if (!WiFi.isConnected()) {
            if (elapsed<16000) return false;
            stop("Connection failed"); return true;
        }
        IPAddress local=WiFi.localIP();
        if (!manual || address==local) { address=local; listen(); }
        else if (address==WiFi.gatewayIP() || ((uint32_t(address)^uint32_t(local)) & uint32_t(WiFi.subnetMask())))
            stop("Outside LAN or gateway");
        else if (esp_netif_tcpip_exec(probe,nullptr)!=ESP_OK) stop("IP check failed");
        else { phase=Checking; started=millis(); }
        return true;
    }
    if (join && !WiFi.isConnected()) {
        if (phase == Online) host.close();
        phase = Connecting;
        started = millis();
        WiFi.reconnect();
        return true;
    }
    if (phase==Checking) {
        if (elapsed<1200) return false;
        bool used=false;
        if (esp_netif_tcpip_exec(probe,&used)!=ESP_OK) stop("IP check failed");
        else if (used) stop("IP already in use");
        else if (!WiFi.config(address,WiFi.gatewayIP(),WiFi.subnetMask()) || WiFi.localIP()!=address)
            stop("IP setup failed");
        else listen();
        return true;
    }
    host.handleClient();
    if (millis()-refreshed<1000) return false;
    refreshed=millis();
    return true;
}

void key(char k,bool enter,bool degrees) {
    message="";
    int dy=(k=='.')-(k==';');
    if (phase!=Form) {
        if (enter || k==96) stop();
        else if (dy) page=constrain(page+dy,0,2);
        return;
    }
    if (editing) {
        const bool ipField = row == 4 && manual;
        String& text = fields[join][row == 4 ? (ipField ? 3 : 2) : row - 1];
        if (enter || k==96) editing=false;
        else if (k==8) { if(text.length()) text.remove(text.length()-1); }
        else if (row<=2 && k>=32 && k<=126 && text.length()<(row==1?32:63)) text+=k;
        else if (ipField && (k=='.'||k=='>') && text.indexOf('.')<0 && text.length()<7) text+='.';
        else if (isDigit(k) && text.length()<(ipField?7:5)) text+=k;
        return;
    }
    if (dy) row=(row+dy+6)%6;
    if (enter || k==',' || k=='/') {
        if (row==0) join=enter?!join:k=='/';
        else if (row==3) manual=enter?!manual:k=='/';
        else if (enter && row==5) start(degrees);
        else if (enter) editing=true;
    }
}

void draw(M5Canvas& c) {
    auto p=CalcScreen::current;
    c.fillSprite(p.paper);
    c.setTextDatum(TL_DATUM);
    c.setTextSize(1);
    c.setFont(&Plex::SemiBold10);
    String* f=fields[join];
    auto line=[&](String text,int x,int y,uint16_t color){
        c.setTextColor(color);
        c.drawString(text,x,y);
    };
    if (phase!=Form) {
        line(phase==Online?"Wi-Fi host":phase==Checking?"Checking IP":"Connecting",9,4,p.accent);
        line(f[0],9,20,p.ink);
        if (phase==Online) {
            line("http://"+address.toString()+":"+f[2],9,36,p.accent);
            int count=0;
            for(auto& v:visitors) if(v.seen && millis()-v.seen<16000) count++;
            page=min(page,max(0,(count-1)/3));
            line("Active browsers ("+String(count)+")",9,52,p.muted);
            int i=-page*3;
            for(auto& v:visitors) if(v.seen && millis()-v.seen<16000) {
                if(i>=0 && i<3) line(v.ip.toString(),14,67+i*15,p.ink);
                i++;
            }
        }
        line("OK  Stop",175,4,p.ink);
        return;
    }
    for(int i=0;i<2;i++){
        int x=6+i*116;
        c.fillRoundRect(x,2,112,17,4,i==join?p.accent:p.bar);
        line(i?"Join Wi-Fi":"Create AP",x+25,4,i==join?p.paper:p.ink);
    }
    if(row==0)c.drawRoundRect(4,0,232,21,5,p.ink);
    String password;
    for(size_t i=0;i<f[1].length();i++)password+='*';
    String values[]={f[0],password,manual?"Custom IP":"Auto IP",manual?"192.168."+f[3]:f[2],"Start host"};
    const char* labels[]={"Network","Password","Address",manual?"IP":"Port",""};
    int ys[]={21,38,63,80,97};
    for(int i=0;i<5;i++){
        int y=ys[i];
        bool active=row==i+1;
        if(active)c.drawRoundRect(6,y,228,14,4,p.accent);
        line(labels[i],11,y+1,p.muted);
        String text=values[i];
        if(active && editing) text+="_";
        while(c.textWidth(text)>150)text.remove(0,1);
        line(text,i==4?88:78,y+1,active?p.accent:p.ink);
    }
    c.setFont(&Plex::Regular10);
    if (message.length()) line(message, 11, 52, p.warning);
    else {
        c.drawFastVLine(78, 54, 6, p.line);
        line("Blank = open network", 84, 51, p.muted);
    }
}
}
