#include <M5Cardputer.h>
#include "Engine.h"
#include "Systems.h"
#include "Simplify.h"
#include "Screen.h"
#include "Help.h"
#include "ConverterScreen.h"
#include "GraphScreen.h"
#include "SettingsScreen.h"

// Nested expressions keep polynomial coefficients on the calculator task stack.
SET_LOOP_TASK_STACK_SIZE(64 * 1024);

M5Canvas frame(&M5Cardputer.Display);
String expression, previous, lastSolved, result;
int caret = 0, errorAt = -1, battery = -1;
bool dark = true, degrees = false, hasAnswer = false;
double answer = 0;

enum Panel { Calculator, Functions, Settings, Convert, Plot };
V2Converter converter;
int focusIcon = -1;
Panel panel = Calculator, menuOwner = Calculator;
Graph::State graph;
String graphInput = "Sin(x)";
int graphCaret = 6;
bool graphEditor() { return panel == Plot || (panel == Functions && menuOwner == Plot); }
int activeIcon() { return panel == Plot ? 2 : panel == Convert ? 1 : panel == Settings ? 3 : 0; }
CalcScreen::Motion caretMotion(10, 90);
CalcScreen::Motion converterCaretMotion(10, 90), graphCaretMotion(35, 90);
CalcScreen::Motion graphReveal(GraphScreen::width - 1, 190);
CalcScreen::Motion converterGlyph(0, 95), graphGlyph(0, 95), converterResult(0, 135);
int converterFirst = -1, graphFirst = -1;
int converterInsertion = -1, graphInsertion = -1, graphInsertionEnd = -1;
void rise(CalcScreen::Motion& motion, int offset) {
    motion.snap(offset);
    motion.move(0, millis());
}
CalcScreen::Motion focusX(5, 125);
CalcScreen::Motion focusWidth(0, 105);
CalcScreen::Motion unitX(240,145);
CalcScreen::Motion functionX(240, 145);
CalcScreen::Motion resultOffset(0, 135);
uint32_t lastFrame;
int resultPage = 0;
int insertedStart = -1, insertedEnd = -1;
CalcScreen::Motion glyphOffset(0, 95);
struct Category {
    const char* title;
    int count;
    const char* items[7];
};
const Category categories[] = {
    {"Trig", 4, {"Sin", "Cos", "Tan", "Rad"}},
    {"Math", 7, {"Sqrt", "Log", "Ln", "Abs", "Floor", "Ceil", "Round"}},
    {"Num", 2, {"Gcd", "Lcm"}},
    {"Const", 3, {"Pi", "E", "Ans"}},
    {"Mode", 1, {"DEG / RAD"}}
};
constexpr int categoryCount = sizeof(categories) / sizeof(categories[0]);
int category = 0, item = 0;
QuickHelp::Overlay help;
bool blink = true, dirty = true;
uint32_t lastBlink, lastBattery, lastActivity;
bool dimmed = false;

uint32_t previewAt;
bool previewPending=false;
String banner;
uint32_t bannerAt;
void applyOptions(){
    static int level=-1,zoom=-1;
    const auto& o=Options::cfg;
    if(level!=o.brightness){level=o.brightness;M5Cardputer.Display.setBrightness(Options::brightness[level]);}
    CalcScreen::highlightMode=o.highlight;
    dark=(CalcScreen::current.paper >> 11)<16;
    if(zoom!=o.zoom){
        zoom=o.zoom; graph.setContext(degrees,answer,hasAnswer);graph.resetView();
        if(zoom!=1)graph.zoom(zoom==2);
    }
}
void edited() {
    if(Options::cfg.live){previewPending=true;previewAt=millis()+180;}
    if (graphEditor()) { graph.error = -1; graphInsertion = -1; return; }
    insertedStart = insertedEnd = -1;
    resultPage = 0;
    result = "";
    errorAt = -1;
}

void insertToken(String token, bool pair) {
    String& input = graphEditor() ? graphInput : expression;
    int& cursor = graphEditor() ? graphCaret : caret;
    if (input.length() + token.length() + (pair ? 2 : 0) > 128) return;
    if (pair) token += "()";
    input = input.substring(0, cursor) + token + input.substring(cursor);
    cursor += token.length() - (pair ? 1 : 0);
    edited();
    if (graphEditor()) {
        graphInsertion = cursor - token.length() + (pair ? 1 : 0);
        graphInsertionEnd = graphInsertion + token.length();
        rise(graphGlyph, 3);
        return;
    }
    insertedStart = cursor - token.length() + (pair ? 1 : 0);
    insertedEnd = insertedStart + token.length();
    glyphOffset.snap(3);
    glyphOffset.move(0, millis());
}

void eraseLeft() {
    String& input = graphEditor() ? graphInput : expression;
    int& cursor = graphEditor() ? graphCaret : caret;
    if (!cursor) return;
    const Category& constants = categories[3];
    for (int i = 0; i < constants.count; ++i) {
        const char* token = constants.items[i];
        const int length = strlen(token);
        for (int start = max(0, cursor - length); start < cursor; ++start) {
            if (strncmp(input.c_str() + start, token, length) == 0) {
                input.remove(start, length);
                cursor = start;
                edited();
                return;
            }
        }
    }
    int open = cursor - 1;
    if (input[open] == ')') {
        int depth = 1;
        while (--open >= 0) {
            if (input[open] == ')') ++depth;
            if (input[open] == '(' && --depth == 0) break;
        }
    } else {
        while (open < (int)input.length() && isalpha(input[open])) ++open;
    }
    if (open > 0 && input[open] == '(') {
        int start = open;
        while (start && isalpha(input[start - 1])) --start;
        String name = input.substring(start, open);
        bool function = false;
        for (int k = 0; k < 3; ++k)
            for (int j = 0; j < categories[k].count; ++j)
                if (name == categories[k].items[j]) function = true;
        int depth = 1;
        for (int i = open + 1; function && i < (int)input.length(); ++i) {
            if (input[i] == '(') ++depth;
            if (input[i] == ')' && --depth == 0) {
                input.remove(i, 1);
                input.remove(start, open - start + 1);
                cursor = cursor > open + 1 ? start + i - open - 1 : start;
                edited();
                return;
            }
        }
    }
    input.remove(--cursor, 1);
    edited();
}

void solve(bool preview) {
    if (!expression.length()) return;
    resultPage = 0;
    resultOffset.snap(6);
    resultOffset.move(0, millis());
    String label;
    Engine::Result value;
    if (Engine::systemSeparator(expression) >= 0) {
        char secondVariable = 0;
        double secondValue = 0;
        value = Engine::solveSystem(expression, degrees, answer, hasAnswer, label, secondVariable, secondValue);
        if (value.error < 0 && isfinite(value.value)) {
            char pair[64];
            snprintf(pair, sizeof(pair), "= %.10g, %c = %.10g", value.value, secondVariable, secondValue);
            label += pair;
        }
    } else {
        Engine::Solutions solutions{};
        value = Engine::Parser(expression.c_str(), degrees, answer, hasAnswer).run(&label, &solutions);
        if (value.error >= 0 && !value.overflow && expression.indexOf('=') < 0) {
            auto simplified = Engine::simplify(expression.c_str(), degrees, answer, hasAnswer);
            if (simplified.supported) {
                label = simplified.value;
                if (simplified.domain.length()) {
                    label += "   ";
                    label += simplified.domain;
                }
                value = {NAN, -1};
            }
        }
    }
    errorAt = value.error;
    if (errorAt >= 0) {
        if (errorAt >= (int)expression.length()) errorAt = expression.length() - 1;
        if (!preview) caret = errorAt;
        result = value.overflow ? String("Number too large") : "Error @" + String(errorAt + 1);
        return;
    }
    if(!preview){previous=lastSolved;lastSolved=expression;}
    if (!isfinite(value.value)) {
        result = label;
        return;
    }
    if(!preview){answer=value.value;hasAnswer=true;}
    char number[32];
    snprintf(number, sizeof(number), "= %.10g", value.value);
    result = label.length() ? label : String(number);
}

void handleKey(char key, bool enter) {
    int dx = (key == '/') - (key == ',');
    int dy = (key == '.') - (key == ';');
    if (focusIcon >= 0) {
        if (dx) focusIcon = (focusIcon + dx + 4) % 4;
        if (enter) {
            if(panel==Settings && focusIcon!=3 && !SetupUI::leave()){focusIcon=-1;return;}
            if(focusIcon==3){SetupUI::mask=0;Options::listThemes();if(SetupUI::tab==2)SetupUI::row=SetupUI::activeThemeRow();}
            previewPending=false;
            panel = focusIcon == 1 ? Convert : focusIcon == 2 ? Plot : focusIcon == 3 ? Settings : Calculator;
            converterFirst = graphFirst = -1;
            focusIcon = -1;
        }
        return;
    }
    if (panel == Convert) {
        if (converter.menuOpen) {
            if (enter) converter.selectUnit(Options::cfg.live);
            else converter.navigateMenu(key);
        } else if (enter) {
            converter.calculate();
        } else {
            const int before = converter.input.length();
            converter.edit(key, Options::cfg.live);
            if ((int)converter.input.length() > before) {
                converterInsertion = converter.cursor - 1;
                rise(converterGlyph, 3);
            }
        }
        return;
    }
    if (panel == Functions) {
        if (dx) {
            category = (category + dx + categoryCount) % categoryCount;
            item = 0;
        }
        const Category& group = categories[category];
        item = (item + dy + group.count) % group.count;
        if (enter) {
            if (category == 4) {degrees = !degrees; if(Options::cfg.live){previewPending=true;previewAt=millis();}}
            else insertToken(group.items[item], category < 3);
            panel = menuOwner;
        }
    } else if (panel == Settings) {
        SetupUI::key(dx,dy,enter,false);
        applyOptions();
    } else if (enter && panel == Plot) {
        if (graph.submit(graphInput, degrees, answer, hasAnswer)) {
            graphReveal.snap(-1);
            graphReveal.move(GraphScreen::width - 1, millis());
        } else {
            graphReveal.snap(GraphScreen::width - 1);
            graphCaret = constrain(graph.error, 0, (int)graphInput.length());
        }
    } else if (enter) solve(false);
    else if (dy && panel == Calculator && result.length() > CalcScreen::resultPageChars)
        resultPage = constrain(resultPage + dy, 0, (int)(result.length() - 1) / CalcScreen::resultPageChars);
    else if (dx && panel == Plot) graphCaret = constrain(graphCaret + dx, 0, (int)graphInput.length());
    else if (dx) caret = constrain(caret + dx, 0, (int)expression.length());
    else if (key == '(') insertToken("", true);
    else if (key == ')' && panel == Plot && graphInput[graphCaret] == ')') ++graphCaret;
    else if (key == ')' && panel == Calculator && expression[caret] == ')') ++caret;
    else if (key == '?') insertToken("/", false);
    else if (key == '>') insertToken(".", false);
    else if (key == '<') insertToken(",", false);
    else if (isdigit(key) || islower(key) || (key && strchr("+-*^!%) =", key)))
        insertToken(String(key), false);
}

void render(uint32_t now) {
    if (graphEditor()) {
        graph.setContext(degrees, answer, hasAnswer);
        drawGraph(frame, graph, graphInput, graphCaret, blink && focusIcon < 0 && panel == Plot, dark, degrees, battery,
                  graphCaretMotion, graphFirst, now, graphInsertion, graphInsertionEnd, graphGlyph.value(now), graphReveal.value(now));
    } else if (panel == Convert) drawConverter(frame, converter, blink && focusIcon < 0 && !converter.menuOpen, dark, degrees, battery,
                  converterCaretMotion, converterFirst, now, converterInsertion, converterInsertion + 1, converterGlyph.value(now), converterResult.value(now));
    else if(panel!=Settings) drawCalculator(frame, expression, caret, blink && focusIcon < 0 && panel == Calculator,
                   caretMotion, now, insertedStart, insertedEnd, glyphOffset.value(now),
                   previous, result, resultPage, resultOffset.value(now), errorAt, dark, degrees, battery);
    const auto& palette=CalcScreen::current;
    const uint16_t bg=palette.bar, fg=palette.ink, accent=palette.accent;
    if (panel != Functions && !(panel==Settings && SetupUI::dialog!=SetupUI::None))
        CalcScreen::footer(frame, palette,
                           activeIcon(), focusIcon,
                           focusX.value(now), focusWidth.value(now));
    frame.setTextDatum(TL_DATUM);
    frame.setFont(&Plex::SemiBold10);
    frame.setTextSize(1);
    frame.setTextColor(fg);
    const bool fn = panel != Convert && panel != Settings && functionX.value(now) < QuickHelp::screenWidth;
    if (panel==Settings) SetupUI::draw(frame);
    if (fn) {
        int x=functionX.value(now),width=QuickHelp::panelWidth;
        frame.fillRect(x,0,width,135,bg);
        frame.setTextColor(accent);
        frame.drawString(categories[category].title,x+8,6);
        frame.drawString("<   >",x+width-39,6);
        for(int i=0;i<categories[category].count;++i){
            int y=20+i*16;
            if(i==item)frame.drawRoundRect(x+3,y,width-6,16,4,accent);
            frame.setTextColor(i==item?accent:fg);
            frame.drawString(categories[category].items[i],x+10,y+4);
        }
    }
    if (panel == Convert && unitX.value(now) < 240) drawConverterPicker(frame, converter, dark, unitX.value(now));
    const QuickHelp::Context helpContext = focusIcon >= 0 ? QuickHelp::Navigation :
        panel == Convert ? (converter.menuOpen ? QuickHelp::Units : QuickHelp::Conversion) :
        panel == Plot ? QuickHelp::GraphHelp :
        panel == Functions ? QuickHelp::FunctionMenu :
        panel == Settings ? QuickHelp::SettingsMenu : QuickHelp::Expression;
    help.draw(frame, helpContext, bg, fg, accent, now);
    if(banner.length()){
        frame.setFont(&Plex::Regular10);frame.setTextDatum(TL_DATUM);
        frame.fillRect(0,0,240,18,bg);frame.setTextColor(fg);frame.drawString(banner,6,2);
    }
    frame.pushSprite(0, 0);
    lastFrame = now;
    dirty = false;
}

void setup() {
    M5Cardputer.begin(M5.config(), true);
    M5Cardputer.Display.setRotation(1);
    Options::begin();
    degrees=Options::cfg.deg;applyOptions();SetupUI::startup();
    if(SetupUI::dialog!=SetupUI::None)panel=Settings;
    frame.setColorDepth(16);
    if (!frame.createSprite(240, 135)) {
        frame.setColorDepth(8);
        frame.createSprite(240, 135);
    }
    battery = M5Cardputer.Power.getBatteryLevel();
    lastActivity = millis();
}

void loop() {
    M5Cardputer.update();
    const uint32_t now = millis();
    static Keyboard_Class::KeysState prior;
    static uint32_t repeatAt;
    static char repeatKey = 0;
    auto editing = [] { return focusIcon < 0 && (panel == Calculator || panel == Plot || (panel == Convert && !converter.menuOpen)); };
    auto erase = [] { if (panel == Convert) { converterInsertion = -1; converter.backspace(Options::cfg.live); } else eraseLeft(); };
    auto keys = M5Cardputer.Keyboard.keysState();
    if (M5Cardputer.Keyboard.isChange()) {
        repeatKey = 0;
        lastActivity = now;
        blink = dirty = true;
        lastBlink = now;
        if (dimmed) {
            dimmed = false;
            M5Cardputer.Display.setBrightness(Options::brightness[Options::cfg.brightness]);
            if (keys.opt && !prior.opt) help.press(now);
        } else if(panel==Settings && SetupUI::dialog!=SetupUI::None){
            if(keys.enter && !prior.enter)SetupUI::key(0,0,true,false);
            else if((keys.del&&!prior.del)||(keys.tab&&!prior.tab))SetupUI::key(0,0,false,true);
            else for(char key:keys.word){
                if(std::find(prior.word.begin(),prior.word.end(),key)==prior.word.end())
                    SetupUI::key((key=='/')-(key==','),(key=='.')-(key==';'),false,false);
            }
            if(SetupUI::boot && SetupUI::dialog==SetupUI::None){
                SetupUI::boot=false;degrees=Options::cfg.deg;panel=Calculator;
            }
            applyOptions();
        } else if (keys.opt || prior.opt) {
            if (!prior.opt) help.press(now);
            else if (!keys.opt) help.release(now);
        } else if (keys.tab && !prior.tab) {
            if (panel == Convert) converter.closeMenu();
            if (panel == Functions) panel = menuOwner;
            focusIcon = focusIcon >= 0 ? -1 : activeIcon();
        } else if (focusIcon < 0 && keys.fn && !prior.fn && panel == Convert) {
            converter.toggleMenu();
        } else if (focusIcon < 0 && keys.fn && !prior.fn && (panel == Calculator || panel == Plot || panel == Functions)) {
            if (panel == Functions) panel = menuOwner;
            else { menuOwner = panel; panel = Functions; }
        } else if (focusIcon < 0 && keys.del && !prior.del && editing()) {
            erase();
            repeatKey = 8;
            repeatAt = now + 420;
        } else if (keys.enter && !prior.enter) {
            handleKey(0, true);
        } else if (!keys.fn && !keys.tab && keys.word.size() > prior.word.size()) {
            for (char key : keys.word) {
                if (std::find(prior.word.begin(), prior.word.end(), key) != prior.word.end()) continue;
                const bool arrow = key == ',' || key == '/';
                if (keys.ctrl) {
                    if (panel == Plot && editing()) {
                        if (key == '+' || key == '=') graph.zoom(true);
                        else if (key == '_' || key == '-') graph.zoom(false);
                    }
                    if (panel == Convert && editing() && (arrow || key == '<' || key == '?'))
                        converter.scrollResult(key == '/' || key == '?' ? 1 : -1, converterLastScroll(frame, converter));
                } else {
                    handleKey(key, false);
                    if (arrow && editing()) {
                        repeatKey = key;
                        repeatAt = now + 420;
                    }
                }
            }
        }
        prior = keys;
    }
    // Read the chord continuously so pressing Ctrl before or after the arrow works.
    static int heldX = 0, heldY = 0;
    static uint32_t lastPan = 0;
    int dx = 0, dy = 0;
    if (panel == Plot && editing() && keys.ctrl && !keys.opt && !keys.tab && !keys.fn && !dimmed) {
        for (char key : keys.word) {
            if (key == '<' || key == ',') --dx;
            if (key == '?' || key == '/') ++dx;
            if (key == ':' || key == ';') ++dy;
            if (key == '>' || key == '.') --dy;
        }
    }
    const bool changedDirection = dx != heldX || dy != heldY;
    heldX = dx;
    heldY = dy;
    if ((dx || dy) && (changedDirection || now - lastPan >= 13)) {
        graph.panPixels(dx, dy, GraphScreen::width, GraphScreen::height);
        dirty = true;
        lastActivity = lastPan = now;
    }
    if (repeatKey && editing() && !keys.opt && !dimmed && (int32_t)(now - repeatAt) >= 0) {
        if (repeatKey == 8) erase();
        else handleKey(repeatKey, false);
        lastActivity = now;
        repeatAt = now + 65;
        blink = dirty = true;
        lastBlink = now;
    }
    if(previewPending && int32_t(now-previewAt)>=0){
        previewPending=false;
        if(Options::cfg.live && graphEditor())graph.submit(graphInput,degrees,answer,hasAnswer);
        else if(Options::cfg.live && panel==Calculator)solve(true);
        dirty=true;
    }
    if(Options::message.length()){banner=Options::message;Options::message="";bannerAt=now;dirty=true;}
    if(banner.length() && now-bannerAt>=2200){banner="";dirty=true;}
    if (converter.resultAnimationPending) {
        converter.resultAnimationPending = false;
        rise(converterResult, 6);
        dirty = true;
    }
    if (help.update(now)) dirty = true;
    if (!dimmed && Options::cfg.timeout!=4 && now - lastActivity > Options::seconds[Options::cfg.timeout]*1000UL) {
        dimmed = true;
        M5Cardputer.Display.setBrightness(0);
    }
    if (!dimmed && now - lastBattery >= 30000) {
        battery = M5Cardputer.Power.getBatteryLevel();
        lastBattery = now;
        dirty = true;
    }
    if (editing() && !keys.opt && now - lastBlink >= 500) {
        lastBlink = now;
        blink = !blink;
        dirty = true;
    }
    if (focusIcon >= 0) {
        const int targetX = 5 + 23 * focusIcon;
        if (!focusWidth.value(now)) focusX.snap(targetX);
        else focusX.move(targetX, now);
    }
    focusWidth.move(focusIcon >= 0 ? 21 : 0, now);
    unitX.move(panel == Convert && converter.menuOpen ? 116 : 240, now);
    functionX.move(QuickHelp::screenWidth - (panel == Functions ? QuickHelp::panelWidth : 0), now);
    if (now - lastFrame >= 16 && (graphReveal.active(lastFrame) || graphCaretMotion.active(lastFrame) || converterCaretMotion.active(lastFrame) ||
        converterResult.active(lastFrame) || converterGlyph.active(lastFrame) || graphGlyph.active(lastFrame) || unitX.active(lastFrame) || caretMotion.active(lastFrame) || focusX.active(lastFrame) ||
        focusWidth.active(lastFrame) || functionX.active(lastFrame) || glyphOffset.active(lastFrame) || resultOffset.active(lastFrame))) dirty = true;
    if (dirty && !dimmed) render(now);
    delay(5);
}
