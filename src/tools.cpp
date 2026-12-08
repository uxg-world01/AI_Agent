#include "tools.hpp"
#include <array>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <stdexcept>

namespace fs = std::filesystem;

static std::string exec_command(const std::string& cmd) {
    std::array<char, 4096> buffer;
    std::string result;
    std::string full_cmd = cmd + " 2>&1";

    FILE* pipe = popen(full_cmd.c_str(), "r");
    if (!pipe) return "Error: failed to run command";

    while (fgets(buffer.data(), buffer.size(), pipe) != nullptr) {
        result += buffer.data();
    }

    int status = pclose(pipe);
    if (status != 0) {
        result += "\n[exit code: " + std::to_string(WEXITSTATUS(status)) + "]";
    }
    return result;
}

static std::string read_file(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return "Error: cannot open file: " + path;
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static std::string write_file(const std::string& path, const std::string& content) {
    std::ofstream f(path);
    if (!f.is_open()) return "Error: cannot write to file: " + path;
    f << content;
    return "File written: " + path;
}

static std::string list_files(const std::string& path) {
    std::string dir = path.empty() ? "." : path;
    if (!fs::exists(dir)) return "Error: directory not found: " + dir;

    std::string result;
    for (const auto& entry : fs::directory_iterator(dir)) {
        result += entry.path().filename().string();
        if (entry.is_directory()) result += "/";
        result += "\n";
    }
    return result.empty() ? "(empty directory)" : result;
}

ToolRegistry::ToolRegistry() {
    register_builtins();
}

void ToolRegistry::register_tool(Tool tool) {
    index_[tool.name] = tools_.size();
    tools_.push_back(std::move(tool));
}

std::string ToolRegistry::execute(const std::string& name, const json& args) {
    auto it = index_.find(name);
    if (it == index_.end()) {
        return "Error: unknown tool: " + name;
    }
    return tools_[it->second].executor(args);
}

json ToolRegistry::to_openai_schema() const {
    json arr = json::array();
    for (const auto& t : tools_) {
        arr.push_back({
            {"type", "function"},
            {"function", {
                {"name", t.name},
                {"description", t.description},
                {"parameters", t.parameters}
            }}
        });
    }
    return arr;
}

void ToolRegistry::register_builtins() {
    register_tool({
        "shell",
        "Execute a shell command and return its output (stdout + stderr).",
        {
            {"type", "object"},
            {"properties", {
                {"command", {
                    {"type", "string"},
                    {"description", "The shell command to execute"}
                }}
            }},
            {"required", json::array({"command"})}
        },
        [](const json& args) -> std::string {
            return exec_command(args.at("command").get<std::string>());
        }
    });

    register_tool({
        "read_file",
        "Read the contents of a file at the given path.",
        {
            {"type", "object"},
            {"properties", {
                {"path", {
                    {"type", "string"},
                    {"description", "Path to the file to read"}
                }}
            }},
            {"required", json::array({"path"})}
        },
        [](const json& args) -> std::string {
            return read_file(args.at("path").get<std::string>());
        }
    });

    register_tool({
        "write_file",
        "Write content to a file, creating or overwriting it.",
        {
            {"type", "object"},
            {"properties", {
                {"path", {
                    {"type", "string"},
                    {"description", "Path to the file to write"}
                }},
                {"content", {
                    {"type", "string"},
                    {"description", "Content to write to the file"}
                }}
            }},
            {"required", json::array({"path", "content"})}
        },
        [](const json& args) -> std::string {
            return write_file(
                args.at("path").get<std::string>(),
                args.at("content").get<std::string>()
            );
        }
    });

    register_tool({
        "list_files",
        "List files and directories in the given path.",
        {
            {"type", "object"},
            {"properties", {
                {"path", {
                    {"type", "string"},
                    {"description", "Directory path to list (defaults to current directory)"}
                }}
            }},
            {"required", json::array()}
        },
        [](const json& args) -> std::string {
            std::string path = args.contains("path") ? args["path"].get<std::string>() : ".";
            return list_files(path);
        }
    });
}
