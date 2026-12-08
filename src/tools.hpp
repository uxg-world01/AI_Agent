#pragma once

#include <string>
#include <vector>
#include <functional>
#include <unordered_map>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

struct Tool {
    std::string name;
    std::string description;
    json parameters;  // JSON Schema for function parameters
    std::function<std::string(const json&)> executor;
};

class ToolRegistry {
public:
    ToolRegistry();

    void register_tool(Tool tool);
    std::string execute(const std::string& name, const json& args);
    json to_openai_schema() const;

private:
    std::vector<Tool> tools_;
    std::unordered_map<std::string, size_t> index_;

    void register_builtins();
};
