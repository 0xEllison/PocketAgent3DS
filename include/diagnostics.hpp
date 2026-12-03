#pragma once
#include <atomic>
#include <functional>
#include <string>

namespace pocket {
using ReportLine = std::function<void(const std::string&)>;
// API URL and CA only. No credential, message history or draft enters this module.
void testNetwork(const std::string& api, const std::string& publicCa,
                 const std::string& apiCa, std::atomic<bool>& cancel, const ReportLine& report);
}
