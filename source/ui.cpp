#include "ui.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace pocket {
static constexpr Color BG{13,22,31},PANEL{24,39,51},FG{226,236,239},MUTED{146,169,183},ACCENT{92,222,184},BLUE{135,194,244};
bool Painter::loadFont(const std::string& path) {
    static_assert(sizeof(Glyph)==36,"Font record layout changed");
    FILE* f=std::fopen(path.c_str(),"rb"); if(!f) return false;
    char magic[4]; uint32_t count=0;
    bool ok=std::fread(magic,1,4,f)==4 && std::memcmp(magic,"PAF1",4)==0 &&
        std::fread(&count,4,1,f)==1 && count>=95 && count<=65536;
    if(ok) { font.resize(count); ok=std::fread(font.data(),sizeof(Glyph),count,f)==count; }
    std::fclose(f);
    if(ok) for(size_t i=0;i<font.size();++i) if(font[i].cp>65535 || (i && font[i-1].cp>=font[i].cp)) {ok=false;break;}
    if(!ok) font.clear();
    return ok;
}
void Painter::bind(uint8_t* pixels,int w) { framebuffer=pixels; width=w; }
void Painter::pixel(int x,int y,Color c) {
    if(!framebuffer || x<0 || x>=width || y<0 || y>=240) return;
    // libctru GSP_BGR8: column-major, origin bottom left, rotated 90 degrees.
    auto p=framebuffer+3*(x*240+(239-y)); p[0]=c.b;p[1]=c.g;p[2]=c.r;
}
void Painter::rect(int x,int y,int w,int h,Color c) {
    for(int px=std::max(0,x);px<std::min(width,x+w);++px)
        for(int py=std::max(0,y);py<std::min(240,y+h);++py) pixel(px,py,c);
}
void Painter::text(int x,int y,const std::string& s,Color c,int max_width) {
    int start=x;
    for(size_t i=0;i<s.size();) {
        uint32_t cp=nextCodepoint(s,i);
        if(cp=='\n') break;
        if(cp<32 || cp==127) continue;
        int w=cellWidth(cp); if(x+w>start+max_width) break;
        auto find=[&](uint32_t code) { return std::lower_bound(font.begin(),font.end(),code,[](const Glyph& g,uint32_t v){return g.cp<v;}); };
        auto glyph=find(cp);
        if(glyph==font.end() || glyph->cp!=cp) glyph=find('?');
        if(glyph!=font.end()) for(int row=0;row<16;++row) for(int col=0;col<w;++col)
            if(glyph->rows[row]&(0x8000>>col)) pixel(x+col,y+row,c);
        x+=w;
    }
}
void rebuildLines(View& v,const History& h) {
    v.lines.clear();
    for(auto& m:h) {
        bool a=m.role=="assistant";
        v.lines.push_back({a ? "AI / 助手" : "YOU / 你",a});
        for(auto& line:wrapText(m.content,384)) v.lines.push_back({line,a});
        v.lines.push_back({"",a});
    }
    v.scroll=std::max(0,static_cast<int>(v.lines.size())-10);
}
static void lines(Painter& p,int x,int y,const std::string& s,int width,int count,Color c) {
    auto wrapped=wrapText(s,width);
    for(int i=0;i<count && i<static_cast<int>(wrapped.size());++i) p.text(x,y+i*18,wrapped[i],c,width);
}
static std::string value(const View& v,int i) {
    const auto& c=v.config;
    switch(i) {
        case 0:return c.url;
        case 1:return c.url_mode;
        case 2:return c.api_key.empty() ? "未设置" : "已设置（隐藏）";
        case 3:return c.model;
        case 4:return std::to_string(c.timeout_seconds)+" 秒";
        case 5:return std::to_string(c.max_tokens);
        case 6:return c.custom_ca ? "SD /3ds/PocketAgent/cacert.pem" : "内置 Mozilla CA";
        default:return "验证配置后写入 SD 卡";
    }
}
void paintTop(Painter& p,const View& v) {
    p.rect(0,0,400,240,BG);p.rect(0,0,400,28,PANEL);
    p.text(8,6,"POCKET AGENT / 0.2.0",ACCENT);
    if (v.diagnostics) {
        p.text(8,34,"网络测试",ACCENT);
        for (int i=0; i<9 && v.diagnosticScroll+i<int(v.diagnosticLines.size()); ++i)
            p.text(8,56+i*18,v.diagnosticLines[v.diagnosticScroll+i],FG,384);
        p.text(8,222,"上下滚动查看结果",MUTED);
        return;
    }
    if(v.settings) {
        p.text(8,36,"接口设置",ACCENT);
        lines(p,8,60,value(v,v.selected),384,4,FG);
        const char* hints[]={
            "仅 HTTPS。base 地址如 https://服务/v1；完整端点可选择 endpoint 模式。",
            "A 切换：auto 自动识别 /chat/completions；base 追加路径；endpoint 原样使用。",
            "A 输入或替换；X 清空。Key 以明文保存在 SD 卡，不显示、不写日志。",
            "填写服务商实际可用的模型名称。",
            "总超时 10～180 秒，含 TCP、TLS 和等待回复。同步 DNS 可能延迟取消。",
            "0 省略 max_tokens；默认 512。某些模型不接受此参数，请设 0。",
            "A 切换内置/自定义 CA。始终校验证书和主机名，不支持关闭验证。",
            "A 保存并返回。接口配置变化会清空上下文，避免发送到另一个服务。"};
        lines(p,8,140,hints[v.selected],384,4,MUTED);
        p.text(8,221,"B 放弃修改  |  START 退出",MUTED);
        return;
    }
    if(v.lines.empty()) {
        p.text(8,38,"让掌机连接你的 AI",FG);
        lines(p,8,68,"1. 按 Y 设置 HTTPS URL、Key 和模型\n2. 按 A 使用系统键盘输入\n3. 按 X 发送，等待中文回复\n\n中文输入取决于主机地区。可触摸\n[SD 导入]读取 UTF-8 inbox.txt。",384,8,MUTED);
    } else {
        int start=std::max(0,std::min(v.scroll,std::max(0,int(v.lines.size())-10)));
        for(int n=0;n<10 && start+n<int(v.lines.size());++n)
            p.text(8,34+n*18,v.lines[start+n].text,v.lines[start+n].assistant ? FG : BLUE,384);
    }
    p.rect(0,216,400,24,PANEL);
    p.text(8,221,v.busy ? "请求中 · B 取消" : "上下滚动 / L R 翻页",v.busy ? ACCENT : MUTED);
    if(!v.lines.empty()) p.text(288,221,std::to_string(v.scroll+1)+"/"+std::to_string(v.lines.size()),MUTED,104);
}
static void button(Painter& p,int x,int y,int w,const std::string& label) {
    p.rect(x,y,w,32,PANEL);p.text(x+8,y+8,label,ACCENT,w-12);
}
void paintBottom(Painter& p,const View& v) {
    p.rect(0,0,320,240,BG);p.rect(0,0,320,26,PANEL);
    if (v.diagnostics) {
        p.text(8,5,v.busy ? "网络测试中" : "网络测试结果",ACCENT,304);
        lines(p,8,34,"TCP Ping 测连接时间。HTTP 有状态码表示收到响应，401/405 也算可达。",304,4,FG);
        button(p,8,134,148,v.busy ? "B 取消测试" : "B 返回聊天");
        if (!v.busy) button(p,164,134,148,"A 重新测试");
        lines(p,8,175,v.status,304,3,MUTED);
        return;
    }
    if(v.settings) {
        p.text(8,5,"设置 / 按 A 编辑 / X 清空 Key",ACCENT,304);
        const char* labels[]={"URL 地址","URL 模式","API Key","模型名称","总超时","max_tokens","CA 证书","保存并返回"};
        for(int i=0;i<8;++i) {
            if(i==v.selected) p.rect(4,28+i*22,312,22,PANEL);
            p.text(8,31+i*22,(i==v.selected ? "> " : "  ")+std::string(labels[i]),i==v.selected ? ACCENT : FG,300);
        }
        lines(p,8,206,v.status,304,2,MUTED);return;
    }
    p.text(8,5,v.busy ? "正在请求 · 可取消" : "草稿 / A 编辑 / X 发送",ACCENT,304);
    lines(p,8,32,v.draft.empty() ? "触摸这里输入文字……" : v.draft,304,3,v.draft.empty()?MUTED:FG);
    button(p,8,96,148,"A 写消息");button(p,164,96,148,v.busy ? "B 取消" : "X 发送");
    button(p,8,134,148,"Y 设置");button(p,164,134,148,"SD 导入");
    lines(p,8,170,v.status,304,3,MUTED);
    p.text(8,224,"B 网络测试   SELECT 新建   START 退出",MUTED,304);
}
}
