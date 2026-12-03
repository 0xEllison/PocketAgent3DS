#pragma once
#include "core.hpp"
namespace pocket {
struct Glyph { uint32_t cp; uint16_t rows[16]; };
struct Color { uint8_t r,g,b; };
class Painter {
public:
    bool loadFont(const std::string& path);
    void bind(uint8_t* pixels,int width);
    void rect(int x,int y,int w,int h,Color c);
    void text(int x,int y,const std::string& text,Color c,int max_width=10000);
private:
    void pixel(int x,int y,Color c);
    std::vector<Glyph> font;
    uint8_t* framebuffer=nullptr;
    int width=400;
};
struct ChatLine { std::string text; bool assistant; };
struct View {
    bool settings=false,busy=false,diagnostics=false;
    std::vector<std::string> diagnosticLines;
    int diagnosticScroll=0;
    int selected=0,scroll=0;
    std::string draft,status="欢迎使用。先按 Y 配置接口并保存。";
    Config config;
    std::vector<ChatLine> lines;
};
void rebuildLines(View& v,const History& history);
void paintTop(Painter& p,const View& v);
void paintBottom(Painter& p,const View& v);
}
