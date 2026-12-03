#include "diagnostics.hpp"
#include <curl/curl.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <algorithm>
#include <memory>
#ifdef __3DS__
#include <3ds.h>
#endif

namespace pocket {
namespace {
std::string address(in_addr ip) {
    char buf[INET_ADDRSTRLEN]{};
    return inet_ntop(AF_INET, &ip, buf, sizeof(buf)) ? buf : "未知";
}

void interfaceInfo(const ReportLine& report) {
#ifdef __3DS__
    in_addr local{};
    bool hasIp = SOCU_GetIPInfo(&local, nullptr, nullptr) == 0 && local.s_addr != 0;
    report("本机 IP  " + (hasIp ? address(local) : "未获取"));
    SOCU_DNSTableEntry table[32]{};
    socklen_t length = sizeof(table);
    std::string servers;
    if (SOCU_GetNetworkOpt(SOL_CONFIG, NETOPT_DNS_TABLE, table, &length) == 0) {
        size_t count = std::min<size_t>(length, sizeof(table)) / sizeof(table[0]);
        for (size_t i = 0; i < count; ++i) {
            if (table[i].family == AF_INET && table[i].ip.s_addr) {
                if (!servers.empty()) servers += ", ";
                servers += address(table[i].ip);
            }
        }
    }
    report("系统 DNS  " + (servers.empty() ? "未读取到 IPv4 地址" : servers));
#else
    report("主机测试：跳过 3DS IP / DNS 配置读取");
#endif
}

int cancelled(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return static_cast<std::atomic<bool>*>(context)->load() ? 1 : 0;
}

void probe(const std::string& url, const std::string& ca, bool tcpOnly,
           std::atomic<bool>& cancel, const ReportLine& report) {
    if (cancel.load()) return;
    // Callers supply canonical HTTPS URLs (or the fixed numeric TCP target).
    auto start = url.find("://") + 3;
    std::string authority = url.substr(start, url.find('/', start) - start);
    size_t colon = authority.find(':');
    std::string host = authority.substr(0, colon);
    std::string port = colon == std::string::npos ? "443" : authority.substr(colon + 1);
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> mapping(nullptr, curl_slist_free_all);
    if (!tcpOnly) {
        report("解析 " + host);
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* list = nullptr;
        int rc = getaddrinfo(host.c_str(), nullptr, &hints, &list);
        if (rc != 0 || !list) { report("DNS 解析失败 " + std::to_string(rc)); return; }
        std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> owner(list, freeaddrinfo);
        std::string ip = address(reinterpret_cast<sockaddr_in*>(list->ai_addr)->sin_addr);
        report("IPv4  " + ip);
        std::string entry = host + ":" + port + ":" + ip;
        mapping.reset(curl_slist_append(nullptr, entry.c_str()));
        if (!mapping) { report("内存不足"); return; }
    }
    if (cancel.load()) return;
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> easy(curl_easy_init(), curl_easy_cleanup);
    if (!easy) { report("网络初始化失败"); return; }
    CURL* handle = easy.get();
    CURLcode rc = CURLE_OK;
    auto set = [&](CURLoption option, auto val) {
        if (rc == CURLE_OK) rc = curl_easy_setopt(handle, option, val);
    };
    set(CURLOPT_URL, url.c_str());
    set(CURLOPT_PROXY, "");
    set(CURLOPT_PROTOCOLS_STR, tcpOnly ? "http" : "https");
    set(CURLOPT_CONNECTTIMEOUT, 12L);
    set(CURLOPT_TIMEOUT, 20L);
    set(CURLOPT_NOSIGNAL, 1L);
    set(CURLOPT_XFERINFOFUNCTION, &cancelled);
    set(CURLOPT_XFERINFODATA, &cancel);
    set(CURLOPT_NOPROGRESS, 0L);
    if (tcpOnly) {
        // Plain CONNECT_ONLY completes the TCP handshake and sends no HTTP data.
        set(CURLOPT_CONNECT_ONLY, 1L);
    } else {
        set(CURLOPT_RESOLVE, mapping.get());
        set(CURLOPT_CAINFO, ca.c_str());
        set(CURLOPT_SSL_VERIFYPEER, 1L);
        set(CURLOPT_SSL_VERIFYHOST, 2L);
        set(CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2));
        set(CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
        set(CURLOPT_FOLLOWLOCATION, 0L);
        set(CURLOPT_NOBODY, 1L); // HEAD: no model call, no response body.
    }
    if (rc == CURLE_OK) rc = curl_easy_perform(handle);
    if (cancel.load()) return;
    curl_off_t total = 0, tcp = 0, tls = 0;
    long http = 0;
    curl_easy_getinfo(handle, CURLINFO_TOTAL_TIME_T, &total);
    curl_easy_getinfo(handle, CURLINFO_CONNECT_TIME_T, &tcp);
    curl_easy_getinfo(handle, CURLINFO_APPCONNECT_TIME_T, &tls);
    curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &http);
    std::string ms = std::to_string(total / 1000) + " ms";
    if (rc == CURLE_OK) {
        report(tcpOnly ? "TCP 可达  " + ms : "HTTP " + std::to_string(http) + "  " + ms);
    } else {
        std::string stage = "TCP 连接";
        if (tls) stage = "等待 HTTP";
        else if (tcp || rc == CURLE_SSL_CONNECT_ERROR || rc == CURLE_PEER_FAILED_VERIFICATION ||
                 rc == CURLE_SSL_CACERT_BADFILE) stage = "TLS";
        report(stage + " 失败  curl " + std::to_string(rc) + "  " + ms);
    }
}
}

void testNetwork(const std::string& api, const std::string& publicCa,
                 const std::string& apiCa, std::atomic<bool>& cancel, const ReportLine& report) {
    interfaceInfo(report);
    if (cancel.load()) return;
    report("TCP Ping  223.5.5.5:443");
    probe("http://223.5.5.5:443/", "", true, cancel, report);
    if (cancel.load()) return;
    report("百度 HTTPS");
    probe("https://www.baidu.com/", publicCa, false, cancel, report);
    if (cancel.load()) return;
    report("API HTTPS");
    if (api.empty()) report("API 地址无效，跳过");
    else probe(api, apiCa, false, cancel, report);
}
}
