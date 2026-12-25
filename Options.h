#pragma once
#include <SD.h>
#include <SPI.h>
#include <Preferences.h>
#include "Screen.h"

namespace Options {
constexpr const char* file = "/adv_calc/settings.bin";
constexpr const char* backup = "/adv_calc/settings.bak";
constexpr const char* temp = "/adv_calc/settings.tmp";
struct Config {
    uint8_t version=1, brightness=2, timeout=1, live=0, deg=0, highlight=1, zoom=1, complete=0;
    char theme[32]="Light";
};
static Config cfg, sdCopy, internal, saved;
static bool mounted, conflict, sdValid, internalValid;
static String message;
static const int brightness[]={48,96,160,208,255};
static const unsigned seconds[]={30,60,120,300,0};
static const char* builtins[]={"Light","Dark","Ocean","Paper"};
static String themes[16];
static int themeCount;
inline bool valid(const Config& c){
    return c.version==1 && c.brightness<5 && c.timeout<5 && c.live<2 && c.deg<2 &&
        c.highlight<4 && c.zoom<3 && c.complete<2 && memchr(c.theme,0,sizeof(c.theme)) && c.theme[0];
}
inline bool readSD(const char* path,Config& c){
    File f=SD.open(path);
    return f && f.size()==sizeof(c) && f.read((uint8_t*)&c,sizeof(c))==sizeof(c) && valid(c);
}
inline bool writeInternal(){
    Preferences p;
    if (!p.begin("adv_calc_v2",false)) return false;
    if (p.putBytes("settings",&cfg,sizeof(cfg))!=sizeof(cfg)) return false;
    saved=internal=cfg; internalValid=true; return true;
}
inline bool writeSD(){
    if (!mounted) return false;
    SD.mkdir("/adv_calc");
    SD.remove(temp);
    File f=SD.open(temp,FILE_WRITE);
    if (!f) return false;
    bool ok=f.write((const uint8_t*)&cfg,sizeof(cfg))==sizeof(cfg);
    f.close(); Config check;
    if (!ok || !readSD(temp,check) || memcmp(&cfg,&check,sizeof(cfg))) return false;
    if (SD.exists(file)){
        if (SD.exists(backup) && !SD.remove(backup)) return false;
        if (!SD.rename(file,backup)) return false;
    }
    if (!SD.rename(temp,file)) return false;
    saved=sdCopy=cfg;sdValid=true;return true;
}
inline bool save(){
    if (!memcmp(&saved,&cfg,sizeof(cfg))) return true;
    if (!mounted) return writeInternal();
    if (!writeSD()) return false;
    // Keep an existing internal copy current after a successful card save.
    if(internalValid && memcmp(&internal,&cfg,sizeof(cfg)) && !writeInternal()){
        message="SD saved. Internal copy failed";
    }
    return true;
}
inline bool resolveConflict(bool useInternal){
    cfg=useInternal?internal:sdCopy;
    if(!(useInternal?writeSD():writeInternal())){
        message=useInternal?"SD write failed. Choose again":"NVS write failed. Choose again";
        return false;
    }
    conflict=false;
    return true;
}
inline void listThemes(){
    themeCount=0;
    for (auto name:builtins) themes[themeCount++]=name;
    if (!mounted) return;
    File dir=SD.open("/adv_calc/themes");
    if(!dir || !dir.isDirectory())return;
    for(File f=dir.openNextFile();f && themeCount<16;f=dir.openNextFile()){
        String name=f.name();
        if(!f.isDirectory() && name.endsWith(".theme") && name.length()<32)themes[themeCount++]=name;
    }
}
inline bool readPalette(const String& name, CalcScreen::Palette& palette){
    using namespace CalcScreen;
    palette=night;
    if(name=="Light")palette=light;
    else if(name=="Ocean")palette={0x0843,0x10C5,0xEFFF,0xA638,0x322C,0x47DF,0xFAE8};
    else if(name=="Paper")palette={0xFF9A,0xEF17,0x2103,0x6248,0xC591,0x9A62,0xB102};
    else if(name!="Dark"){
        File f=mounted?SD.open("/adv_calc/themes/"+name):File();
        char buf[100]={};unsigned v[7];char tail;
        bool ok=f && f.size()<sizeof(buf) && f.readBytes(buf,f.size())>0 &&
            sscanf(buf,"%x %x %x %x %x %x %x %c",v,v+1,v+2,v+3,v+4,v+5,v+6,&tail)==7;
        if(ok)for(unsigned color:v)if(color>65535)ok=false;
        if(ok && v[0]!=v[2] && v[1]!=v[2])palette={(uint16_t)v[0],(uint16_t)v[1],(uint16_t)v[2],(uint16_t)v[3],(uint16_t)v[4],(uint16_t)v[5],(uint16_t)v[6]};
        else return false;
    }
    return true;
}
inline void chooseTheme(String name){
    CalcScreen::Palette palette;
    if(!readPalette(name,palette)){name="Light";palette=CalcScreen::light;message="Theme unavailable. Using Light";}
    memset(cfg.theme,0,sizeof(cfg.theme));name.toCharArray(cfg.theme,sizeof(cfg.theme));
    CalcScreen::current=palette;
}
inline void begin(){
    SPI.begin(40,39,14,12);
    mounted=SD.begin(12,SPI,25000000);
    if(mounted){
        SD.mkdir("/adv_calc");SD.mkdir("/adv_calc/themes");
        sdValid=readSD(file,sdCopy)||readSD(backup,sdCopy);
    }
    Preferences p;
    internalValid=p.begin("adv_calc_v2",true) && p.getBytesLength("settings")==sizeof(Config) &&
        p.getBytes("settings",&internal,sizeof(Config))==sizeof(Config) && valid(internal);
    if(sdValid)cfg=sdCopy;else if(internalValid)cfg=internal;
    saved=cfg;conflict=sdValid && internalValid && memcmp(&sdCopy,&internal,sizeof(cfg));
    listThemes();chooseTheme(cfg.theme);
}
inline bool reset(unsigned mask){
    bool ok=true;
    if ((mask & 5) && (!mounted || SD.cardType()==CARD_NONE)) return false;
    if(mask&1){for(auto path:{file,temp,backup})if(mounted && SD.exists(path) && !SD.remove(path))ok=false;}
    if(mask&2){Preferences wifi; if(wifi.begin("calc_wifi",false)){if(!wifi.clear())ok=false;}else ok=false;}
    if(mask&2){Preferences p;if(p.begin("adv_calc_v2",false)){if(p.isKey("settings") && !p.remove("settings"))ok=false;}else ok=false;}
    if((mask&4)&&mounted){
        File dir=SD.open("/adv_calc/themes");
        if(dir){for(File f=dir.openNextFile();f;f=dir.openNextFile()){
            String name=f.name();bool remove=!f.isDirectory() && name.endsWith(".theme");f.close();
            if(remove && !SD.remove("/adv_calc/themes/"+name))ok=false;
        }}
        listThemes();if(String(cfg.theme).endsWith(".theme"))chooseTheme("Dark");
    }
    saved=cfg;return ok;
}
}
