#pragma once

#include "llm_client.hpp"
#include "tools.hpp"
#include <string>

class Agent {
public:
    Agent(const std::string& base_url, int port, const std::string& model);

    void run();

private:
    LLMClient client_;
    ToolRegistry tools_;
    json messages_;
    std::string system_prompt_;

    void handle_response(const json& response);
    bool process_tool_calls(const json& choice);
    bool process_inline_tool_calls(const json& choice);
    std::string execute_tool(const std::string& name, const json& args);
};
