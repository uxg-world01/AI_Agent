#pragma once

#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class LLMClient {
public:
    LLMClient(const std::string& base_url, int port, const std::string& model);

    json chat_completion(const json& messages, const json& tools = json::array());

private:
    std::string base_url_;
    int port_;
    std::string model_;
};
