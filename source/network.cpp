#include "network.hpp"
#include <curl/curl.h>
#include <cstdio>
#include <limits>

namespace pocket {
struct Transfer { std::string body; std::atomic<bool>* cancel; bool oversized=false; };
static size_t receive(char* p,size_t size,size_t n,void* ctx) {
    auto& t=*static_cast<Transfer*>(ctx);
    if (t.cancel->load(std::memory_order_relaxed) || (size && n>std::numeric_limits<size_t>::max()/size)) return 0;
    size_t bytes=size*n;
    if (bytes>MAX_BODY-t.body.size()) { t.oversized=true; return 0; }
    t.body.append(p,bytes); return bytes;
}
static int progress(void* ctx,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return static_cast<Transfer*>(ctx)->cancel->load(std::memory_order_relaxed) ? 1 : 0;
}
static std::string httpError(long code) {
    if (code==401 || code==403) return "认证失败，请检查 Key、模型权限和服务商设置";
    if (code==404) return "端点不存在，请检查 URL 及 URL 模式";
    if (code==429) return "请求受限或额度不足，请稍后重试并检查账户";
    if (code>=500) return "服务器异常，请稍后重试";
    if (code>=300 && code<400) return "服务器重定向被拒绝，请直接填写最终 HTTPS 地址";
    return "接口拒绝请求，请检查模型名及 max_tokens（可设为 0 省略）";
}
NetResult chatRequest(const Config& c,const History& h,const std::string& prompt,
                      const std::string& ca_file,std::atomic<bool>& cancel) {
    NetResult r; std::string url,body;
    if (!endpointUrl(c,url,r.error) || !buildRequest(c,h,prompt,body,r.error)) return r;
    FILE* ca=std::fopen(ca_file.c_str(),"rb");
    if (!ca) { r.error="CA 文件无法读取，请检查内置资源或 SD 卡自定义证书"; return r; }
    std::fclose(ca);
    if (cancel.load()) { r.error="已取消"; return r; }
    CURL* curl=curl_easy_init(); if (!curl) { r.error="网络内存分配失败"; return r; }
    curl_slist* headers=nullptr;
    std::string auth="Authorization: Bearer "+c.api_key;
    const std::string values[]={"Content-Type: application/json","Accept: application/json","Expect:",auth};
    for (const auto& value:values) {
        auto next=curl_slist_append(headers,value.c_str());
        if (!next) { curl_slist_free_all(headers); curl_easy_cleanup(curl); r.error="请求头内存不足"; return r; }
        headers=next;
    }
    Transfer transfer{{},&cancel,false};
    CURLcode setup=CURLE_OK;
    auto set=[&](CURLoption opt,auto value) { auto e=curl_easy_setopt(curl,opt,value); if(e!=CURLE_OK && setup==CURLE_OK) setup=e; };
    set(CURLOPT_URL,url.c_str());
    set(CURLOPT_PROTOCOLS_STR,"https");
    set(CURLOPT_REDIR_PROTOCOLS_STR,"https");
    set(CURLOPT_FOLLOWLOCATION,0L); // Never forward Authorization across redirects.
    set(CURLOPT_PROXY,""); // Do not inherit ambient proxies.
    set(CURLOPT_HTTPHEADER,headers);
    set(CURLOPT_POST,1L);
    set(CURLOPT_POSTFIELDS,body.data());
    set(CURLOPT_POSTFIELDSIZE_LARGE,static_cast<curl_off_t>(body.size()));
    set(CURLOPT_SSL_VERIFYPEER,1L);
    set(CURLOPT_SSL_VERIFYHOST,2L);
    set(CURLOPT_CAINFO,ca_file.c_str());
    set(CURLOPT_SSLVERSION,static_cast<long>(CURL_SSLVERSION_TLSv1_2));
    // The connect phase includes TLS. Give it the user-selected total budget.
    set(CURLOPT_CONNECTTIMEOUT,static_cast<long>(c.timeout_seconds));
    set(CURLOPT_TIMEOUT,static_cast<long>(c.timeout_seconds));
    // A non-streaming model may produce no bytes until the whole reply is ready.
    // Keep the configured total deadline, including that silent interval.
    set(CURLOPT_NOSIGNAL,1L);
    set(CURLOPT_HTTP_VERSION,static_cast<long>(CURL_HTTP_VERSION_1_1));
    set(CURLOPT_USERAGENT,"PocketAgent3DS/0.2.0");
    set(CURLOPT_WRITEFUNCTION,&receive);
    set(CURLOPT_WRITEDATA,&transfer);
    set(CURLOPT_XFERINFOFUNCTION,&progress);
    set(CURLOPT_XFERINFODATA,&transfer);
    set(CURLOPT_NOPROGRESS,0L);
    // Deliberately no verbose/debug callbacks or raw server-error logging.
    CURLcode code=setup==CURLE_OK ? curl_easy_perform(curl) : setup;
    curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&r.http_status);
    std::string timeoutDetail;
    if (code==CURLE_OPERATION_TIMEDOUT) {
        curl_off_t dns=0, tcp=0, tls=0, sent=0, total=0;
        curl_easy_getinfo(curl,CURLINFO_NAMELOOKUP_TIME_T,&dns);
        curl_easy_getinfo(curl,CURLINFO_CONNECT_TIME_T,&tcp);
        curl_easy_getinfo(curl,CURLINFO_APPCONNECT_TIME_T,&tls);
        curl_easy_getinfo(curl,CURLINFO_SIZE_UPLOAD_T,&sent);
        curl_easy_getinfo(curl,CURLINFO_TOTAL_TIME_T,&total);
        const char* stage="未记录解析完成";
        if (dns>0) stage="已解析";
        if (tcp>0) stage="TCP 已连接";
        if (tls>0) stage="TLS 已完成";
        if (sent>0) stage="已上传部分正文";
        if (sent==static_cast<curl_off_t>(body.size())) stage="正文已发出";
        if (r.http_status) stage="已收到响应头";
        timeoutDetail="POST "+std::to_string(total/1000)+"ms/"+std::to_string(c.timeout_seconds)+"s "+stage;
        if (tcp>0 && !tls && !sent && !r.http_status)
            timeoutDetail+=" TCP@"+std::to_string(tcp/1000)+"ms";
    }
    r.curl_code=static_cast<int>(code);
    curl_easy_cleanup(curl); curl_slist_free_all(headers);
    if (cancel.load()) r.error="已取消；服务端可能已计费，请勿连续重试";
    else if (transfer.oversized) r.error="响应超过 128 KiB，已停止接收";
    else if (code==CURLE_OPERATION_TIMEDOUT) r.error=timeoutDetail;
    else if (code==CURLE_PEER_FAILED_VERIFICATION || code==CURLE_SSL_CACERT_BADFILE)
        r.error="证书验证失败，请检查主机日期、CA 文件和服务器证书链";
    else if (code==CURLE_COULDNT_RESOLVE_HOST) r.error="DNS 解析失败，请检查 Wi-Fi 和域名";
    else if (code==CURLE_SSL_CONNECT_ERROR) r.error="TLS 握手失败，请检查服务端 TLS 1.2 兼容性和主机日期";
    else if (code!=CURLE_OK) r.error="网络传输失败，请检查 Wi-Fi；错误码见状态栏";
    else if (r.http_status<200 || r.http_status>=300) r.error=httpError(r.http_status);
    else r.ok=parseReply(transfer.body,r.reply,r.error);
    return r;
}
}
