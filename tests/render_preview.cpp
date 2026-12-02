#include "ui.hpp"
#include <cstdio>
using namespace pocket;
static void save(Painter& p,const View& view,bool top,const char* path) {
    int w=top?400:320;std::vector<uint8_t> bytes(w*240*3);
    p.bind(bytes.data(),w);if(top)paintTop(p,view);else paintBottom(p,view);
    FILE* f=std::fopen(path,"wb");std::fprintf(f,"P6\n%d 240\n255\n",w);
    for(int y=0;y<240;++y)for(int x=0;x<w;++x) {
        auto b=&bytes[3*(x*240+239-y)];uint8_t rgb[]={b[2],b[1],b[0]};std::fwrite(rgb,1,3,f);
    }
    std::fclose(f);
}
int main() {
    Painter p;if(!p.loadFont("romfs/font.paf"))return 1;
    View v;History h;commitExchange(h,"你好！这台 New 3DS 能用中文聊天吗？","你好，可以！我通过 HTTPS 接收你的消息，并返回中文回复。\n\n按 A 输入，按 X 发送。上下键滚动历史。系统键盘能否输入中文，取决于主机地区；也可以从 SD 卡导入文本。");
    rebuildLines(v,h);v.draft="请给我一个学习计划。";v.status="回复完成。上下键滚动，L/R 翻页。";
    save(p,v,true,"docs/preview-top.ppm");save(p,v,false,"docs/preview-bottom.ppm");
    v.settings=true;v.selected=2;v.config.api_key="fixture-only";v.status="修改后选 [保存并返回]。";
    save(p,v,true,"docs/preview-settings-top.ppm");save(p,v,false,"docs/preview-settings-bottom.ppm");return 0;
}
