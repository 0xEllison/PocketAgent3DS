#include "core.hpp"
#include "cJSON.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sys/stat.h>
#ifndef __3DS__
#include <unistd.h>
#endif

namespace pocket {
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
static Json parse(const std::string& s) {
    const char* end = nullptr;
    Json j(cJSON_ParseWithLengthOpts(s.c_str(), s.size()+1, &end, true), cJSON_Delete);
    return j;
}
static std::string dump(cJSON* j) {
    char* p = cJSON_PrintUnformatted(j);
    if (!p) return {};
    std::string out(p); cJSON_free(p); return out;
}
static bool escapedNul(const std::string& s) {
    for(size_t i=0;i<s.size();++i) if(s[i]=='\\') {
        if(s.compare(i+1,5,"u0000")==0)return true;
        ++i; // Skip escaped backslashes: literal "\\u0000" is ordinary text.
    }
    return false;
}
uint32_t nextCodepoint(const std::string& s, size_t& i) {
    if (i >= s.size()) return 0;
    unsigned char c = s[i++];
    if (c < 0x80) return c;
    int n; uint32_t cp, min;
    if (c >= 0xc2 && c <= 0xdf) { n=1; cp=c&31; min=0x80; }
    else if (c >= 0xe0 && c <= 0xef) { n=2; cp=c&15; min=0x800; }
    else if (c >= 0xf0 && c <= 0xf4) { n=3; cp=c&7; min=0x10000; }
    else return 0xfffd;
    if (i+n > s.size()) { i=s.size(); return 0xfffd; }
    for (int k=0; k<n; ++k) {
        unsigned char b=s[i];
        if ((b&0xc0)!=0x80) return 0xfffd;
        ++i; cp=(cp<<6)|(b&63);
    }
    if (cp<min || cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff)) return 0xfffd;
    return cp;
}
bool validUtf8(const std::string& s) {
    for (size_t i=0; i<s.size();) {
        size_t start=i; uint32_t cp=nextCodepoint(s,i);
        if (cp==0 || (cp==0xfffd && s.substr(start,i-start)!="\xef\xbf\xbd")) return false;
    }
    return true;
}
int cellWidth(uint32_t cp) { return cp < 128 ? 8 : 16; }
size_t utf16Length(const std::string& s) {
    size_t units=0;
    for(size_t i=0;i<s.size();)units+=nextCodepoint(s,i)>0xffff ? 2 : 1;
    return units;
}
std::vector<std::string> wrapText(const std::string& s, int width) {
    std::vector<std::string> out; std::string line; int x=0;
    for (size_t i=0; i<s.size();) {
        size_t start=i; uint32_t cp=nextCodepoint(s,i);
        if (cp=='\r') continue;
        if (cp=='\n') { out.push_back(line); line.clear(); x=0; continue; }
        if (cp<32 && cp!='\t') continue;
        int w=cp=='\t' ? 16 : cellWidth(cp);
        if (x+w>width && !line.empty()) { out.push_back(line); line.clear(); x=0; }
        line += cp=='\t' ? "  " : s.substr(start,i-start); x+=w;
    }
    out.push_back(line); return out;
}
static bool safeField(const std::string& s, size_t max) {
    if (s.size()>max || !validUtf8(s)) return false;
    for (unsigned char c:s) if (c<32 || c==127) return false;
    return true;
}
bool endpointUrl(const Config& c, std::string& endpoint, std::string& error) {
    if (c.url_mode!="auto" && c.url_mode!="base" && c.url_mode!="endpoint") {
        error="URL 模式应为 auto、base 或 endpoint"; return false;
    }
    if (!safeField(c.url,1024) || c.url.compare(0,8,"https://")!=0 ||
        c.url.find_first_of(" \\?#")!=std::string::npos) {
        error="地址必须是 HTTPS，不能含空格、查询参数或片段"; return false;
    }
    size_t end=c.url.find('/',8);
    std::string authority=c.url.substr(8,end==std::string::npos ? end : end-8);
    size_t colon=authority.find(':'); std::string host=authority.substr(0,colon);
    if (host.empty() || host.front()=='.' || host.back()=='.') {
        error="服务器主机名无效"; return false;
    }
    for (unsigned char b:host) if (!((b>='a'&&b<='z')||(b>='A'&&b<='Z')||
        (b>='0'&&b<='9')||b=='.'||b=='-')) {
        error="主机名仅支持 ASCII 域名或 IPv4；不允许用户凭据"; return false;
    }
    if (colon!=std::string::npos) {
        std::string p=authority.substr(colon+1);
        if (p.empty() || p.size()>5 || p.find_first_not_of("0123456789")!=std::string::npos ||
            std::strtol(p.c_str(),nullptr,10)<1 || std::strtol(p.c_str(),nullptr,10)>65535) {
            error="端口号无效"; return false;
        }
    }
    endpoint=c.url;
    while (endpoint.size()>8 && endpoint.back()=='/') endpoint.pop_back();
    const std::string suffix="/chat/completions";
    bool complete=endpoint.size()>=suffix.size() && endpoint.compare(endpoint.size()-suffix.size(),suffix.size(),suffix)==0;
    if (c.url_mode=="base" || (c.url_mode=="auto" && !complete)) endpoint+=suffix;
    error.clear(); return true;
}
bool validateConfig(const Config& c, bool require_key, std::string& error) {
    std::string url;
    if (!endpointUrl(c,url,error)) return false;
    if (!safeField(c.model,128) || c.model.empty()) { error="模型名为空、过长或含控制字符"; return false; }
    if (!safeField(c.api_key,1024) || (require_key && c.api_key.empty())) { error="请设置 API Key（最多 1024 字节）"; return false; }
    // Bearer tokens must be printable ASCII without whitespace (prevents header injection).
    for (unsigned char b:c.api_key) if (b<=32 || b>=127) { error="API Key 必须是不含空格的 ASCII 文本"; return false; }
    if (c.timeout_seconds<10 || c.timeout_seconds>180) { error="超时范围为 10 至 180 秒"; return false; }
    if (c.max_tokens<0 || c.max_tokens>2048) { error="max_tokens 范围为 0 至 2048"; return false; }
    error.clear(); return true;
}
bool parseConfig(const std::string& data, Config& config, std::string& error) {
    if (data.size()>16384 || !validUtf8(data)) { error="配置过大或不是有效 UTF-8"; return false; }
    if (escapedNul(data)) { error="配置不能包含空字符转义"; return false; }
    auto j=parse(data);
    if (!j || !cJSON_IsObject(j.get())) { error="配置 JSON 格式错误"; return false; }
    Config c;
    const char* names[]={"url","url_mode","api_key","model"};
    std::string* fields[]={&c.url,&c.url_mode,&c.api_key,&c.model};
    for(int i=0;i<4;++i) {
        auto v=cJSON_GetObjectItemCaseSensitive(j.get(),names[i]);
        if (v) { if (!cJSON_IsString(v)) { error="配置字段类型错误"; return false; } *fields[i]=v->valuestring; }
    }
    const char* nums[]={"timeout_seconds","max_tokens"}; int* ints[]={&c.timeout_seconds,&c.max_tokens};
    for(int i=0;i<2;++i) {
        auto v=cJSON_GetObjectItemCaseSensitive(j.get(),nums[i]);
        if (v) { if (!cJSON_IsNumber(v) || v->valuedouble!=v->valueint) { error="配置数值应为整数"; return false; } *ints[i]=v->valueint; }
    }
    auto ca=cJSON_GetObjectItemCaseSensitive(j.get(),"custom_ca");
    if (ca) { if (!cJSON_IsBool(ca)) { error="custom_ca 应为布尔值"; return false; } c.custom_ca=cJSON_IsTrue(ca); }
    if (!validateConfig(c,false,error)) return false;
    config=c; return true;
}
std::string serializeConfig(const Config& c) {
    Json j(cJSON_CreateObject(),cJSON_Delete);
    if (!j) return {};
    cJSON_AddStringToObject(j.get(),"url",c.url.c_str());
    cJSON_AddStringToObject(j.get(),"url_mode",c.url_mode.c_str());
    cJSON_AddStringToObject(j.get(),"api_key",c.api_key.c_str());
    cJSON_AddStringToObject(j.get(),"model",c.model.c_str());
    cJSON_AddNumberToObject(j.get(),"timeout_seconds",c.timeout_seconds);
    cJSON_AddNumberToObject(j.get(),"max_tokens",c.max_tokens);
    cJSON_AddBoolToObject(j.get(),"custom_ca",c.custom_ca);
    return dump(j.get());
}
bool readFile(const std::string& path,size_t limit,std::string& data) {
    FILE* f=std::fopen(path.c_str(),"rb"); if (!f) return false;
    data.clear(); char b[1024]; bool ok=true;
    while(size_t n=std::fread(b,1,sizeof(b),f)) {
        if(n>limit-data.size()) { ok=false; break; } data.append(b,n);
    }
    if (std::ferror(f)) ok=false;
    std::fclose(f); if(!ok) data.clear(); return ok;
}
bool loadConfig(const std::string& path,Config& c,std::string& error) {
    std::string data;
    if (readFile(path,16384,data) && parseConfig(data,c,error)) return true;
    if (readFile(path+".bak",16384,data) && parseConfig(data,c,error)) {
        error="已恢复备份配置，请在设置中重新保存"; return true;
    }
    error="未找到有效配置，请先设置并保存"; return false;
}
bool saveConfig(const std::string& path,const Config& c,std::string& error) {
    if (!validateConfig(c,false,error)) return false;
    std::string data=serializeConfig(c), tmp=path+".tmp", bak=path+".bak";
    if (data.empty()) { error="配置序列化失败"; return false; }
    FILE* f=std::fopen(tmp.c_str(),"wb");
    if (!f) { error="SD 卡不可写，配置未保存"; return false; }
#ifndef __3DS__
    fchmod(fileno(f),0600);
#endif
    bool ok=std::fwrite(data.data(),1,data.size(),f)==data.size();
    if (std::fflush(f)!=0) ok=false;
    if (std::fclose(f)!=0) ok=false;
    if (!ok) { std::remove(tmp.c_str()); error="写入配置失败，请检查 SD 卡空间"; return false; }
    // FAT rename may not replace a file. Preserve the last good file until commit.
    struct stat st{};
    if (stat(path.c_str(),&st)==0) {
        std::remove(bak.c_str());
        if (std::rename(path.c_str(),bak.c_str())!=0) { std::remove(tmp.c_str()); error="无法备份旧配置"; return false; }
    }
    if (std::rename(tmp.c_str(),path.c_str())!=0) {
        std::rename(bak.c_str(),path.c_str()); std::remove(tmp.c_str());
        error="配置替换失败，已尝试恢复"; return false;
    }
    std::remove(bak.c_str()); error.clear(); return true;
}
bool buildRequest(const Config& c,const History& history,const std::string& prompt,std::string& body,std::string& error) {
    if (!validateConfig(c,true,error)) return false;
    if (prompt.empty() || prompt.size()>MAX_PROMPT || !validUtf8(prompt) ||
        prompt.find_first_not_of(" \n\r\t")==std::string::npos) { error="请输入有效文本（最多 4096 字节）"; return false; }
    Json j(cJSON_CreateObject(),cJSON_Delete); if (!j) { error="内存不足"; return false; }
    cJSON_AddStringToObject(j.get(),"model",c.model.c_str());
    cJSON_AddBoolToObject(j.get(),"stream",false);
    if (c.max_tokens) cJSON_AddNumberToObject(j.get(),"max_tokens",c.max_tokens);
    auto arr=cJSON_AddArrayToObject(j.get(),"messages");
    if (!arr) { error="内存不足"; return false; }
    auto add=[&](const std::string& role,const std::string& content) {
        auto m=cJSON_CreateObject(); if (!m) return false;
        if (!cJSON_AddStringToObject(m,"role",role.c_str()) || !cJSON_AddStringToObject(m,"content",content.c_str())) { cJSON_Delete(m); return false; }
        return bool(cJSON_AddItemToArray(arr,m));
    };
    for (const auto& m:history) if (!add(m.role,m.content)) { error="内存不足"; return false; }
    if (!add("user",prompt)) { error="内存不足"; return false; }
    body=dump(j.get());
    if (body.empty() || body.size()>65536) { error="请求过大，请新建对话"; return false; }
    error.clear(); return true;
}
bool parseReply(const std::string& body,std::string& reply,std::string& error) {
    if (body.size()>MAX_BODY || !validUtf8(body)) { error="回复过大或编码错误"; return false; }
    if (escapedNul(body)) { error="回复包含不支持的空字符转义"; return false; }
    auto j=parse(body);
    auto choices=j ? cJSON_GetObjectItemCaseSensitive(j.get(),"choices") : nullptr;
    auto first=cJSON_IsArray(choices) ? cJSON_GetArrayItem(choices,0) : nullptr;
    auto msg=cJSON_GetObjectItemCaseSensitive(first,"message");
    auto content=cJSON_GetObjectItemCaseSensitive(msg,"content");
    if (!cJSON_IsString(content) || !content->valuestring[0]) { error="接口未返回文本 content；请使用 Chat Completions 文本模型"; return false; }
    std::string out=content->valuestring;
    if (!validUtf8(out) || out.size()>MAX_REPLY) { error="回复超过 16 KiB 或编码无效，请降低 max_tokens"; return false; }
    reply=out; error.clear(); return true;
}
void commitExchange(History& h,const std::string& prompt,const std::string& reply) {
    h.push_back({"user",prompt}); h.push_back({"assistant",reply});
    auto bytes=[&]() { size_t n=0; for(auto& m:h) n+=m.content.size(); return n; };
    while(h.size()>2 && (h.size()>MAX_MESSAGES || bytes()>MAX_CONTEXT)) h.erase(h.begin(),h.begin()+2);
}
}
