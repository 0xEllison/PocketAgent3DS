#pragma once
#include "core.hpp"
#include <atomic>
namespace pocket {
struct NetResult {
    bool ok=false;
    long http_status=0;
    int curl_code=0;
    std::string reply, error;
};
// curl_global_init and socInit must have completed before starting this call.
NetResult chatRequest(const Config& config,const History& history,const std::string& prompt,
                      const std::string& ca_file,std::atomic<bool>& cancel);
}
