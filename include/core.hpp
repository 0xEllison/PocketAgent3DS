#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pocket {
constexpr size_t MAX_PROMPT = 4096;
constexpr size_t MAX_REPLY = 16384;
constexpr size_t MAX_BODY = 131072;
constexpr size_t MAX_CONTEXT = 32768;
constexpr size_t MAX_MESSAGES = 12;
struct Config {
    std::string url = "https://api.openai.com/v1";
    std::string url_mode = "auto"; // auto, base, endpoint
    std::string api_key;
    std::string model = "gpt-4o-mini";
    int timeout_seconds = 60;
    int max_tokens = 512; // 0 omits this optional parameter
    bool custom_ca = false;
};
struct Message { std::string role, content; };
using History = std::vector<Message>;
bool validUtf8(const std::string& text);
uint32_t nextCodepoint(const std::string& text, size_t& pos);
size_t utf16Length(const std::string& text);
int cellWidth(uint32_t cp);
std::vector<std::string> wrapText(const std::string& text, int pixels);
bool endpointUrl(const Config& config, std::string& endpoint, std::string& error);
bool validateConfig(const Config& config, bool require_key, std::string& error);
bool parseConfig(const std::string& json, Config& config, std::string& error);
std::string serializeConfig(const Config& config);
bool readFile(const std::string& path, size_t limit, std::string& data);
bool loadConfig(const std::string& path, Config& config, std::string& error);
bool saveConfig(const std::string& path, const Config& config, std::string& error);
bool buildRequest(const Config& config, const History& history,
                  const std::string& prompt, std::string& body, std::string& error);
bool parseReply(const std::string& body, std::string& reply, std::string& error);
void commitExchange(History& history, const std::string& prompt, const std::string& reply);
}
