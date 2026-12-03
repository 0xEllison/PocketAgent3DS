#include <3ds.h>
#include <curl/curl.h>
#include <malloc.h>
#include <sys/stat.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include "core.hpp"
#include "network.hpp"
#include "diagnostics.hpp"
#include <array>
#include "ui.hpp"

using namespace pocket;
static const char* DIR="sdmc:/3ds/PocketAgent";
static const char* CONFIG="sdmc:/3ds/PocketAgent/config.json";
struct Job {
    Config config; History history; std::string prompt,ca;
    NetResult result;
    bool testing=false;
    std::string diagnosticUrl;
    // Single producer appends immutable rows. UI sees only published entries.
    std::array<std::string,16> rows;
    std::atomic<unsigned> published{0};
    std::atomic<bool> cancel{false},done{false};
};
static void worker(void* ptr) {
    auto& j=*static_cast<Job*>(ptr);
    if (j.testing) {
        testNetwork(j.diagnosticUrl,"romfs:/cacert.pem",j.ca,j.cancel,[&](const std::string& line) {
            unsigned n=j.published.load(std::memory_order_relaxed);
            if (n<j.rows.size()) {
                j.rows[n]=line;
                j.published.store(n+1,std::memory_order_release);
            }
        });
    } else j.result=chatRequest(j.config,j.history,j.prompt,j.ca,j.cancel);
    j.done.store(true,std::memory_order_release);
}
static void aptEvent(APT_HookType hook,void* ptr) {
    if(hook==APTHOOK_ONSUSPEND || hook==APTHOOK_ONSLEEP || hook==APTHOOK_ONEXIT)
        static_cast<Job*>(ptr)->cancel.store(true,std::memory_order_relaxed);
}
static bool keyboard(std::string& text,const char* hint,int max_chars,bool secret=false,bool multiline=false) {
    SwkbdState k;
    swkbdInit(&k,secret ? SWKBD_TYPE_WESTERN : SWKBD_TYPE_NORMAL,2,max_chars);
    swkbdSetHintText(&k,hint);
    swkbdSetInitialText(&k,text.c_str());
    swkbdSetButton(&k,SWKBD_BUTTON_LEFT,"Cancel",false);
    swkbdSetButton(&k,SWKBD_BUTTON_RIGHT,"OK",true);
    swkbdSetValidation(&k,SWKBD_ANYTHING,0,0);
    swkbdSetFeatures(&k,secret ? 0 : (SWKBD_PREDICTIVE_INPUT | (multiline ? SWKBD_MULTILINE : 0)));
    if(secret) swkbdSetPasswordMode(&k,SWKBD_PASSWORD_HIDE);
    std::vector<char> buf(size_t(max_chars)*4+1,0);
    auto button=swkbdInputText(&k,buf.data(),buf.size());
    bool ok=button==SWKBD_BUTTON_RIGHT;
    if(ok) text.assign(buf.data());
    // Best-effort erase of the temporary keyboard buffer; SD persistence remains plaintext.
    volatile char* b=buf.data(); for(size_t i=0;i<buf.size();++i) b[i]=0;
    return ok;
}
static void fatal(const char* text) {
    consoleInit(GFX_TOP,nullptr);
    std::printf("Pocket Agent startup failed\n%s\nPress START to exit.\n",text);
    while(aptMainLoop()) {hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
}
int main() {
    gfxInitDefault();
    gfxSet3D(false);
    Result rom=romfsInit();
    Painter painter;
    if(R_FAILED(rom) || !painter.loadFont("romfs:/font.paf")) {
        fatal("Missing RomFS/font. Use the complete .3dsx.");
        if(R_SUCCEEDED(rom))romfsExit();
        gfxExit();return 1;
    }
    mkdir("sdmc:/3ds",0777);mkdir(DIR,0777);
    Config config; View view; History history;
    std::string status;
    loadConfig(CONFIG,config,status);
    view.status=status.empty()?"配置已读取。A 输入，X 发送。":status;
    view.config=config;
    // libctru sockets require an aligned buffer that stays alive until socExit.
    void* soc_buffer=memalign(0x1000,0x100000);
    bool sockets=soc_buffer && R_SUCCEEDED(socInit(static_cast<u32*>(soc_buffer),0x100000));
    bool curl_ready=sockets && curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;
    if(!curl_ready) view.status="网络初始化失败，无法发送；请退出后重试。";
    hidSetRepeatParameters(20,4);
    Job job; Thread thread=nullptr; aptHookCookie cookie;
    aptHook(&cookie,aptEvent,&job);
    bool exiting=false,confirm_clear=false;
    auto editSetting=[&]() {
        auto& c=view.config;
        switch(view.selected) {
            case 0: keyboard(c.url,"HTTPS base URL or full endpoint",1024);break;
            case 1: c.url_mode=c.url_mode=="auto"?"base":c.url_mode=="base"?"endpoint":"auto";break;
            case 2: keyboard(c.api_key,"API Key (hidden, saved to SD)",1024,true);break;
            case 3: keyboard(c.model,"Model name",128);break;
            case 4: {
                std::string t=std::to_string(c.timeout_seconds);
                if(keyboard(t,"Timeout seconds: 10-180",3) && !t.empty() && t.find_first_not_of("0123456789")==std::string::npos)c.timeout_seconds=std::atoi(t.c_str());
                break;
            }
            case 5: {
                std::string t=std::to_string(c.max_tokens);
                if(keyboard(t,"max_tokens: 0-2048 (0=omit)",4) && !t.empty() && t.find_first_not_of("0123456789")==std::string::npos)c.max_tokens=std::atoi(t.c_str());
                break;
            }
            case 6: c.custom_ca=!c.custom_ca;break;
            case 7:
                if(saveConfig(CONFIG,c,status)) {
                    bool changed=serializeConfig(config)!=serializeConfig(c);
                    config=c;view.settings=false;
                    if(changed){history.clear();rebuildLines(view,history);}
                    view.status=changed?"配置已保存，上下文已清空。":"配置已保存。";
                } else view.status=status;
                break;
        }
    };
    unsigned displayed=0;
    auto startTests=[&]() {
        view.diagnostics=true;
        view.diagnosticLines.clear();
        view.diagnosticScroll=0;
        displayed=0;
        job.published.store(0);
        if (!curl_ready) { view.status="网络服务未就绪，请检查 Wi-Fi 后重开。"; return; }
        if (!endpointUrl(config,job.diagnosticUrl,status)) job.diagnosticUrl.clear();
        job.ca=config.custom_ca ? std::string(DIR)+"/cacert.pem" : "romfs:/cacert.pem";
        job.testing=true;
        job.cancel.store(false);
        job.done.store(false);
        thread=threadCreate(worker,&job,128*1024,0x31,-2,false);
        view.busy=thread!=nullptr;
        view.status=view.busy ? "测试中，可按 B 取消。" : "无法创建网络线程。";
    };
    while(aptMainLoop()) {
        if(thread && job.done.load(std::memory_order_acquire)) {
            threadJoin(thread,U64_MAX);threadFree(thread);thread=nullptr;view.busy=false;
            if(job.testing) {
                view.status=job.cancel.load() ? "已取消。" : "测试完成。可拍照记录结果。";
            } else if(job.result.ok && !job.cancel.load()) {
                commitExchange(history,job.prompt,job.result.reply);view.draft.clear();rebuildLines(view,history);
                view.status="回复完成。上下键滚动，L/R 翻页。";
            } else {
                view.status=job.cancel.load()?"已取消；服务端可能已计费。草稿保留。":job.result.error;
                if(job.result.http_status)view.status+=" HTTP "+std::to_string(job.result.http_status);
                if(job.result.curl_code)view.status+=" curl "+std::to_string(job.result.curl_code);
            }
            job.history.clear();job.prompt.clear();job.config.api_key.clear();job.result.reply.clear();
        }
        if (view.diagnostics) {
            unsigned available=job.published.load(std::memory_order_acquire);
            while (displayed<available) {
                auto rows=wrapText(job.rows[displayed++],384);
                view.diagnosticLines.insert(view.diagnosticLines.end(),rows.begin(),rows.end());
                view.diagnosticScroll=std::max(0,int(view.diagnosticLines.size())-9);
            }
        }
        if(exiting && !thread)break;
        hidScanInput();u32 down=hidKeysDown(),repeat=hidKeysDownRepeat();
        if(down&KEY_START){exiting=true;job.cancel.store(true);view.status="正在取消并退出，请稍候……";}
        if(exiting){down=0;repeat=0;}
        touchPosition touch{};if(down&KEY_TOUCH)hidTouchRead(&touch);
        if (view.diagnostics) {
            bool buttonRow=(down&KEY_TOUCH) && touch.py>=134 && touch.py<166;
            if ((down&KEY_B) || (buttonRow && touch.px<160)) {
                if (thread) { job.cancel.store(true); view.status="正在取消，等待当前网络操作返回。"; }
                else { view.diagnostics=false; view.status="已返回聊天。"; }
            } else if (!thread && ((down&KEY_A) || buttonRow)) startTests();
            if (repeat&KEY_UP) --view.diagnosticScroll;
            if (repeat&KEY_DOWN) ++view.diagnosticScroll;
            view.diagnosticScroll=std::clamp(view.diagnosticScroll,0,std::max(0,int(view.diagnosticLines.size())-9));
        } else if(view.busy) {
            if((down&KEY_B) || ((down&KEY_TOUCH)&&touch.px>=164&&touch.py>=96&&touch.py<128)) {
                job.cancel.store(true);view.status="正在取消；请等网络线程结束。";
            }
        } else if(view.settings) {
            if(repeat&KEY_DOWN)view.selected=(view.selected+1)%8;
            if(repeat&KEY_UP)view.selected=(view.selected+7)%8;
            if(down&KEY_B){view.settings=false;view.config=config;view.status="已放弃未保存的修改。";}
            if((down&KEY_X)&&view.selected==2)view.config.api_key.clear();
            if((down&KEY_TOUCH)&&touch.py>=28&&touch.py<204){view.selected=(touch.py-28)/22;editSetting();}
            else if(down&KEY_A)editSetting();
        } else if ((down&KEY_B) || ((down&KEY_TOUCH) && touch.py>=221 && touch.px<100)) {
            confirm_clear=false;
            startTests();
        } else {
            bool write=down&KEY_A,send=down&KEY_X,settings=down&KEY_Y,import=false;
            if(down&KEY_TOUCH) {
                if(touch.py>=28&&touch.py<90)write=true;
                if(touch.py>=96&&touch.py<128){if(touch.px<160)write=true;else send=true;}
                if(touch.py>=134&&touch.py<166){if(touch.px<160)settings=true;else import=true;}
            }
            if(write) {
                std::string draft=view.draft;
                if(utf16Length(draft)>1024) {
                    view.status="SD 草稿超过键盘长度，请在电脑修改后重新导入。";
                } else if(keyboard(draft,"Message (Chinese input depends on region)",1024,false,true)) {
                    if(draft.size()<=MAX_PROMPT && validUtf8(draft)) {view.draft=draft;view.status="草稿就绪，按 X 发送。";}
                    else view.status="文本编码无效或超过 4096 字节。";
                }
            }
            if(settings){view.settings=true;view.config=config;view.status="修改后选 [保存并返回]。";confirm_clear=false;}
            if(import) {
                std::string data;
                if(!readFile(std::string(DIR)+"/inbox.txt",MAX_PROMPT+3,data)) view.status="inbox.txt 不存在、不可读或超过 4096 字节。";
                else {
                    if(data.compare(0,3,"\xef\xbb\xbf")==0)data.erase(0,3);
                    if(data.size()<=MAX_PROMPT && validUtf8(data)) {view.draft=data;view.status="已导入草稿，请检查后按 X 发送。";}
                    else view.status="inbox.txt 须为 UTF-8，最多 4096 字节。";
                }
            }
            if(send && !view.settings) {
                std::string unused;
                if(!curl_ready)view.status="网络初始化失败，请退出后重试。";
                else if(buildRequest(config,history,view.draft,unused,status)) {
                    job.testing=false;job.config=config;job.history=history;job.prompt=view.draft;
                    job.ca=config.custom_ca ? std::string(DIR)+"/cacert.pem" : "romfs:/cacert.pem";
                    job.cancel.store(false);job.done.store(false);
                    thread=threadCreate(worker,&job,128*1024,0x31,-2,false);
                    if(thread){view.busy=true;view.status="请求中。B 取消；失败时保留草稿。";}
                    else view.status="无法创建网络线程，内存可能不足。";
                } else view.status=status;
            }
            if(down&KEY_SELECT) {
                if(confirm_clear){history.clear();view.draft.clear();rebuildLines(view,history);confirm_clear=false;view.status="已新建对话。";}
                else {confirm_clear=true;view.status="再次按 SELECT 清空对话和草稿；其他操作取消。";}
            } else if(down)confirm_clear=false;
        }
        if(!view.settings && !view.diagnostics) {
            if(repeat&KEY_UP)--view.scroll;
            if(repeat&KEY_DOWN)++view.scroll;
            if(down&KEY_L)view.scroll-=10;
            if(down&KEY_R)view.scroll+=10;
            view.scroll=std::max(0,std::min(view.scroll,std::max(0,int(view.lines.size())-10)));
        }
        painter.bind(gfxGetFramebuffer(GFX_TOP,GFX_LEFT,nullptr,nullptr),400);paintTop(painter,view);
        painter.bind(gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,nullptr,nullptr),320);paintBottom(painter,view);
        gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
    }
    // Never tear down TLS/socket memory while a worker is still using it.
    job.cancel.store(true);
    if(thread){threadJoin(thread,U64_MAX);threadFree(thread);}
    aptUnhook(&cookie);
    if(curl_ready)curl_global_cleanup();
    if(sockets)socExit();
    std::free(soc_buffer);romfsExit();gfxExit();return 0;
}
