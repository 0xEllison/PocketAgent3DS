#include "network.hpp"
#include <curl/curl.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace pocket;
int main(int argc,char** argv) {
    if(argc!=4 || !std::getenv("POCKET_TEST_TOKEN"))return 2;
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)return 3;
    Config c;c.url=argv[1];c.url_mode="endpoint";c.api_key=std::getenv("POCKET_TEST_TOKEN");c.model="fixture-model";c.timeout_seconds=10;
    if((std::string(argv[3])=="delayed" || std::string(argv[3])=="slow-tls"))c.timeout_seconds=45;
    std::atomic<bool> cancel{false};std::thread canceller;
    if(std::string(argv[3])=="cancel")canceller=std::thread([&]{std::this_thread::sleep_for(std::chrono::milliseconds(300));cancel.store(true);});
    History h={{"user","上一问"},{"assistant","上一答"}};
    auto r=chatRequest(c,h,"请用中文回答：你好",argv[2],cancel);
    if(std::string(argv[3])=="timeout" && r.error.find("正文已发出")==std::string::npos)return 4;
    if(canceller.joinable())canceller.join();
    // Never print response bodies, URLs, headers, credentials or raw error buffers.
    std::printf("%d %ld %d %d\n",r.ok?1:0,r.http_status,r.curl_code,r.reply=="你好，掌机！"?1:0);
    curl_global_cleanup();return 0;
}
