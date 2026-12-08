#include "llm_client.hpp"
#include <httplib.h>
#include <iostream>
#include <stdexcept>

LLMClient::LLMClient(const std::string& base_url, int port, const std::string& model)
    : base_url_(base_url), port_(port), model_(model) {}

json LLMClient::chat_completion(const json& messages, const json& tools) {
    httplib::Client cli(base_url_ + ":" + std::to_string(port_));
    cli.set_connection_timeout(5);
    cli.set_read_timeout(300);

    json body;
    body["model"] = model_;
    body["messages"] = messages;
    body["max_tokens"] = 16384;

    if (!tools.empty()) {
        body["tools"] = tools;
        body["tool_choice"] = "auto";
    }

    auto res = cli.Post("/v1/chat/completions",
                        body.dump(),
                        "application/json");

    if (!res) {
        throw std::runtime_error("HTTP request failed: " + httplib::to_string(res.error()));
    }

    if (res->status != 200) {
        throw std::runtime_error("API error " + std::to_string(res->status) + ": " + res->body);
    }

    return json::parse(res->body);
}
