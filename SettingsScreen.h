#pragma once
#include "Options.h"

namespace SetupUI {
using namespace Options;
enum Dialog { None, Conflict, Welcome, PickTheme, Basics, Finish, Fallback, Reset };
static Dialog dialog=None;
static int tab=0,row=0,mask=0,basicRow=0;
static bool yes=false,boot=false, pickDark=false;
static const char* tabs[]={"Display","Calc","Themes","Reset"};
static const int counts[]={2,4,1,7};
static const char* modes[]={"Off","Functions","Brackets","All"};
inline void startup(){
    boot=true;dialog=conflict?Conflict:cfg.complete?None:Welcome;
    if(dialog==None)boot=false;
}
inline int activeThemeRow(){
    int idx=0;while(idx<themeCount && themes[idx]!=cfg.theme)++idx;
    return idx<themeCount?idx:0;
}
inline bool leave(){
    if(save())return true;
    dialog=Fallback;yes=false;return false;
}
inline void key(int dx,int dy,bool enter,bool back){
    if(dialog==Conflict){
        if(dx||dy)yes=(dx?dx:dy)>0;
        if(enter && resolveConflict(yes)){chooseTheme(cfg.theme);dialog=cfg.complete?None:Welcome;}
        return;
    }
    if(dialog==Fallback){
        if(dx||dy)yes=!yes;
        if(back){dialog=boot?Finish:None;return;}
        if(enter && yes){if(writeInternal()){message="Saved to internal memory";dialog=None;}
            else message="Internal save failed";}
        if(enter && !yes){dialog=boot?Finish:None;}
        return;
    }
    if(dialog==Reset){
        if(dx||dy)yes=!yes;
        if(enter && yes){message=Options::reset(mask)?"Selected data cleared":"Reset incomplete";mask=0;}
        if(enter||back)dialog=None;
        return;
    }
    if(dialog!=None){
        if(back && !boot){dialog=None;return;}
        if(dx||dy){if(dialog==PickTheme)pickDark=(dx?dx:dy)>0;
            if(dialog==Basics){
                if(dy)basicRow=1-basicRow;
                else if(dx && basicRow==0)cfg.live=dx>0;
                else if(dx)cfg.deg=dx>0;
            }}
        if(enter){
            if(dialog==Welcome)pickDark=String(cfg.theme)=="Dark";
            if(dialog==PickTheme){chooseTheme(pickDark?"Dark":"Light");basicRow=0;}
            if(dialog==Finish){cfg.complete=1;dialog=None;leave();
                if(dialog==None)message=mounted?"Hold Opt for help":"No SD. Hold Opt for help";}
            else dialog=Dialog(int(dialog)+1);
        }
        return;
    }
    if(dx){tab=(tab+dx+4)%4;row=tab==2?activeThemeRow():0;return;}
    if(dy){int n=tab==2?themeCount:counts[tab];row=(row+dy+n)%n;return;}
    if(!enter)return;
    if(tab==0){if(row==0)cfg.brightness=(cfg.brightness+1)%5;else cfg.timeout=(cfg.timeout+1)%5;}
    if(tab==1){
        if(row==0)cfg.live^=1;if(row==1)cfg.deg^=1;
        if(row==2)cfg.highlight=(cfg.highlight+1)%4;if(row==3)cfg.zoom=(cfg.zoom+1)%3;
    }
    if(tab==2)chooseTheme(themes[row]);
    if(tab==3){
        int available=mounted?7:2;
        if(row==0)mask=mask==available?0:available;
        else if(row<=3)mask^=available & (1<<(row-1));
        else if(row==4 && mask){dialog=Reset;yes=false;}
        else if(row==5){dialog=Welcome;boot=false;}
    }
}
inline String line(int i){
    if(tab==0)return i==0?"Brightness   "+String(brightness[cfg.brightness]*100/255)+"%":
        String("Dim after    ")+(cfg.timeout==4?String("Off"):String(seconds[cfg.timeout])+"s");
    if(tab==1){switch(i){
        case 0:return String("Calculate    ")+(cfg.live?"Live":"On OK");
        case 1:return String("Startup angle    ")+(cfg.deg?"DEG":"RAD");
        case 2:return String("Highlight    ")+modes[cfg.highlight];
        default:return String("Graph scale    ")+(cfg.zoom==0?"Wide":cfg.zoom==1?"Normal":"Close");}}
    if(tab==2)return String("Theme    ")+cfg.theme;
    const char* labels[]={"All available","SD settings","Internal settings","SD themes","Clear selected","Run setup again","History (session only)"};
    if(i>3)return labels[i];
    if(!mounted && (i==1||i==3))return String("- ")+labels[i]+" (no SD)";
    bool checked=i?(mask&(1<<(i-1))):mask==(mounted?7:2);
    return String(checked?"[x] ":"[ ] ")+labels[i];
}
inline void miniWindow(M5Canvas& c,int x,int y,int w,int h,const CalcScreen::Palette& p){
    c.fillRoundRect(x,y,w,h,4,p.paper);
    c.fillRect(x+2,y+2,w-4,10,p.bar);
    c.drawRoundRect(x,y,w,h,4,p.accent);
    for(int i=0;i<3;++i)c.fillCircle(x+6+i*5,y+7,1,p.muted);
    c.setFont(&Plex::SemiBold10);c.setTextColor(p.ink);c.drawString("3x + 2",x+7,y+14);
    c.drawFastHLine(x+6,y+29,w-12,p.line);
    c.setTextColor(p.accent);c.drawString("= 14",x+w-32,y+32);
}
inline void welcome(M5Canvas& c,const CalcScreen::Palette& p){
    c.fillSprite(p.paper);
    c.setFont(&Plex::Regular10);c.setTextColor(p.muted);
    c.drawString("Cardputer ADV",12,8);
    c.drawFastHLine(12,24,216,p.line);
    c.setFont(&Plex::SemiBold19);c.setTextColor(p.ink);c.setTextSize(1.5f);
    c.drawString("adv_calc",12,44);c.setTextSize(1);

    c.fillRoundRect(151,32,77,64,6,p.bar);
    c.drawFastHLine(158,64,63,p.line);
    c.drawFastVLine(189,38,51,p.line);
    c.drawLine(165,88,213,40,p.accent);
    c.setFont(&Plex::Regular10);c.setTextColor(p.ink);
    c.drawString("y=x",155,35);
    c.drawFastHLine(12,103,216,p.line);
    c.setFont(&Plex::SemiBold10);c.setTextColor(p.ink);
    c.drawString("Initial setup",12,113);
    c.fillRoundRect(150,109,78,21,5,p.accent);
    c.setTextColor(p.paper);c.drawString("OK  Start",161,114);
}
inline void basics(M5Canvas& c,const CalcScreen::Palette& p){
    c.setFont(&Plex::SemiBold14);c.setTextColor(p.ink);
    c.drawString("Calculator settings",10,6);
    const char* labels[]={"Calculation","Startup angle"};
    const char* choices[][2]={{"On OK","Live"},{"RAD","DEG"}};
    for(int i=0;i<2;i++){
        const int y=32+36*i;
        c.fillRoundRect(8,y,224,31,4,p.bar);
        if(basicRow==i)c.drawRoundRect(8,y,224,31,4,p.accent);
        c.setFont(&Plex::SemiBold10);c.setTextColor(p.ink);
        c.drawString(labels[i],15,y+9);
        for(int j=0;j<2;j++){
            const int x=129+49*j;
            const bool chosen=(i==0?cfg.live:cfg.deg)==j;
            if(chosen)c.fillRoundRect(x,y+5,46,21,4,p.accent);
            c.setTextColor(chosen?p.paper:p.muted);
            c.setTextDatum(MC_DATUM);c.drawString(choices[i][j],x+23,y+15);c.setTextDatum(TL_DATUM);
        }
    }
    c.setFont(&Plex::Regular10);c.setTextColor(p.muted);
    c.drawString("Up/Down Row   <> Set   OK Continue",10,114);
}
inline void themeStep(M5Canvas& c,const CalcScreen::Palette& p){
    c.setFont(&Plex::SemiBold14);c.setTextColor(p.ink);c.drawString("Choose your theme",9,5);
    for(int i=0;i<2;++i){
        int x=8+i*114;bool selected=pickDark==bool(i);
        miniWindow(c,x+4,32,100,48,i?CalcScreen::night:CalcScreen::light);
        if(selected)c.drawRoundRect(x,28,108,77,6,p.accent);
        c.setFont(&Plex::SemiBold10);c.setTextColor(selected?p.accent:p.muted);
        c.drawString(i?"Dark":"Light",x+9,85);
        if(selected)c.fillCircle(x+94,91,3,p.accent);
    }
    c.setFont(&Plex::Regular10);c.setTextColor(p.muted);c.drawString("< >  Select       OK  Apply",10,116);
}
inline void themeList(M5Canvas& c,const CalcScreen::Palette& p){
    int first=max(0,row-3);
    for(int i=first;i<themeCount && i<first+4;i++){
        int y=26+(i-first)*21;
        if(i==row)c.drawRoundRect(4,y,122,19,3,p.accent);
        String name=themes[i];if(name.endsWith(".theme"))name.remove(name.length()-6);
        if(name.length()>16)name=name.substring(0,13)+"...";
        c.setFont(&Plex::SemiBold10);c.setTextColor(p.ink);c.drawString(name,10,y+3);
        if(themes[i]==cfg.theme)c.fillCircle(118,y+9,2,p.accent);
    }
    CalcScreen::Palette preview;
    if(readPalette(themes[row],preview)){
        miniWindow(c,134,32,100,51,preview);
        c.setFont(&Plex::Regular10);c.setTextColor(p.muted);
        c.drawString(themes[row]==cfg.theme?"Applied":"OK  Apply",139,91);
    } else {c.setTextColor(p.warning);c.drawString("Invalid theme",139,51);}
}
inline void conflictPage(M5Canvas& c,const CalcScreen::Palette& p){
    c.setFont(&Plex::SemiBold14);c.setTextColor(p.ink);
    c.drawString("Choose settings to keep",8,5);
    for(int i=0;i<2;i++){
        int x=8+114*i;
        const Config& source=i?internal:sdCopy;
        bool selected=yes==bool(i);
        c.fillRoundRect(x,31,109,65,5,p.bar);
        c.drawRoundRect(x,31,109,65,5,selected?p.accent:p.line);
        c.setFont(&Plex::SemiBold10);c.setTextColor(selected?p.accent:p.ink);
        c.drawString(i?"Internal (NVS)":"SD card",x+7,37);
        c.setFont(&Plex::Regular10);c.setTextColor(p.ink);
        String theme=source.theme;
        if(theme.length()>15)theme=theme.substring(0,12)+"...";
        c.drawString(theme,x+7,54);
        c.drawString(String(source.live?"Live":"On OK")+"  "+(source.deg?"DEG":"RAD"),x+7,73);
    }
    c.setTextColor(p.ink);c.drawString(yes?"Copy internal settings to SD":"Copy SD settings to internal",9,100);
    c.setTextColor(p.muted);c.drawString("< >  Select       OK  Copy",9,117);
}
inline void draw(M5Canvas& c){
    auto p=CalcScreen::current;c.fillRect(0,0,240,dialog==None?115:135,p.paper);c.setTextDatum(TL_DATUM);
    c.setFont(&Plex::SemiBold10);c.setTextColor(p.ink);
    if(dialog==Conflict){conflictPage(c,p);return;}
    if(dialog==Welcome){welcome(c,p);return;}
    if(dialog==Basics){basics(c,p);return;}
    if(dialog==PickTheme){themeStep(c,p);return;}
    if(dialog!=None){
        const char* titles[]={"","Settings copies differ","Welcome to adv_calc","Choose theme","Calculator settings","Setup complete","Save failed","Delete selected data?"};
        c.drawString(titles[dialog],10,12);c.drawFastHLine(10,31,220,p.line);
        String value, hint="OK to continue";
        switch(dialog){
        case Conflict:value=yes?"Use internal copy":"Use SD copy";break;
        case PickTheme:value=cfg.theme;break;
        case Finish:value="Press OK to finish";break;
        case Fallback:value=yes?"Save to internal memory":"Return to settings";break;
        case Reset:{
            String items;if(mask&1)items+="SD prefs ";if(mask&2)items+="NVS prefs ";if(mask&4)items+="themes";
            c.drawString(items,10,72);value=yes?"Delete permanently":"Cancel";break;}
        default:value="Calculator, converter and graphs";break;}
        if(dialog!=Finish && dialog!=Welcome)hint="< >  Choose     OK  Confirm";
        c.setTextColor(p.accent);c.drawString(value,10,48);
        c.setTextColor(p.muted);c.drawString(hint,10,95);return;
    }
    int x=5;
    for(int i=0;i<4;i++){int w=c.textWidth(tabs[i])+14;if(i==tab)c.fillRoundRect(x,3,w,17,3,p.bar);
        c.setTextColor(i==tab?p.accent:p.muted);c.drawString(tabs[i],x+7,5);x+=w;}
    c.drawFastHLine(0,22,240,p.line);
    if(tab==2){themeList(c,p);return;}
    int first=max(0,row-3);
    for(int i=first;i<counts[tab] && i<first+4;i++){int y=26+(i-first)*21;
        if(i==row)c.drawRoundRect(5,y,230,19,3,p.accent);
        c.setTextColor(p.ink);c.drawString(line(i),11,y+3);}
    if(tab==2){c.setTextColor(p.muted);c.drawString(mounted?"SD: /adv_calc/themes":"SD themes: no card",11,64);}
}
}
