#include "agent.hpp"
#include <iostream>
#include <string>
#include <vector>

// ── helpers ──────────────────────────────────────────────────────────

static std::string trim(const std::string& s) {
    auto a = s.find_first_not_of(" \t\n\r");
    if (a == std::string::npos) return "";
    auto b = s.find_last_not_of(" \t\n\r");
    return s.substr(a, b - a + 1);
}

static std::string strip_think_tags(const std::string& text) {
    std::string result = text;
    while (true) {
        auto start = result.find("<think>");
        if (start == std::string::npos) break;
        auto end = result.find("</think>", start);
        if (end == std::string::npos) {
            result.erase(start);
            break;
        }
        result.erase(start, end - start + 8);
    }
    auto end = result.find("</think>");
    if (end != std::string::npos) {
        result.erase(0, end + 8);
    }
    return trim(result);
}

// ── inline tool call parser ──────────────────────────────────────────

struct InlineToolCall {
    std::string name;
    json args;
    size_t start_pos; // position in text where <tool_call> begins
    size_t end_pos;   // position after </tool_call> (or end of string)
    bool truncated;   // true if closing tags missing
};

// Parse <tool_call>...<function=NAME><parameter=K>V</parameter>...</function></tool_call>
// Also handles JSON format: <tool_call>{"name":"...","arguments":{...}}</tool_call>
static std::vector<InlineToolCall> parse_inline_tool_calls(const std::string& text) {
    std::vector<InlineToolCall> calls;
    size_t search_from = 0;

    while (true) {
        auto tc_start = text.find("<tool_call>", search_from);
        if (tc_start == std::string::npos) break;

        auto tc_end = text.find("</tool_call>", tc_start);
        std::string block;
        size_t block_end;
        bool truncated = false;

        if (tc_end != std::string::npos) {
            block = text.substr(tc_start + 11, tc_end - tc_start - 11);
            block_end = tc_end + 12;
        } else {
            // Unclosed — response was truncated
            block = text.substr(tc_start + 11);
            block_end = text.size();
            truncated = true;
        }

        InlineToolCall call;
        call.start_pos = tc_start;
        call.end_pos = block_end;
        call.truncated = truncated;

        // Try JSON format first: {"name":"write_file","arguments":{...}}
        std::string trimmed = trim(block);
        if (!trimmed.empty() && trimmed[0] == '{') {
            auto parsed = json::parse(trimmed, nullptr, false);
            if (!parsed.is_discarded() && parsed.contains("name")) {
                call.name = parsed["name"].get<std::string>();
                if (parsed.contains("arguments")) {
                    if (parsed["arguments"].is_string()) {
                        call.args = json::parse(parsed["arguments"].get<std::string>(), nullptr, false);
                        if (call.args.is_discarded()) call.args = json::object();
                    } else {
                        call.args = parsed["arguments"];
                    }
                }
                calls.push_back(call);
                search_from = block_end;
                continue;
            }
        }

        // XML parameter format: <function=NAME><parameter=K>V</parameter>...</function>
        auto func_start = block.find("<function=");
        if (func_start != std::string::npos) {
            auto name_start = func_start + 10;
            auto name_end = block.find('>', name_start);
            if (name_end != std::string::npos) {
                call.name = block.substr(name_start, name_end - name_start);
                call.args = json::object();

                // Parse each <parameter=KEY>VALUE</parameter>
                size_t psearch = name_end + 1;
                while (true) {
                    auto pstart = block.find("<parameter=", psearch);
                    if (pstart == std::string::npos) break;

                    auto pname_start = pstart + 11;
                    auto pname_end = block.find('>', pname_start);
                    if (pname_end == std::string::npos) {
                        call.truncated = true;
                        break;
                    }

                    std::string pname = block.substr(pname_start, pname_end - pname_start);
                    auto pval_start = pname_end + 1;
                    auto pval_end = block.find("</parameter>", pval_start);

                    if (pval_end != std::string::npos) {
                        std::string val = block.substr(pval_start, pval_end - pval_start);
                        // Trim a single leading/trailing newline (common formatting)
                        if (!val.empty() && val.front() == '\n') val.erase(0, 1);
                        if (!val.empty() && val.back() == '\n') val.pop_back();
                        call.args[pname] = val;
                        psearch = pval_end + 12;
                    } else {
                        // Parameter not closed — truncated
                        // Take what we have but mark as truncated
                        std::string val = block.substr(pval_start);
                        if (!val.empty() && val.front() == '\n') val.erase(0, 1);
                        call.args[pname] = val;
                        call.truncated = true;
                        break;
                    }
                }

                // If function name was found, add the call
                if (!call.name.empty()) {
                    calls.push_back(call);
                }
            }
        }

        search_from = block_end;
    }

    return calls;
}

// ── Agent ────────────────────────────────────────────────────────────

Agent::Agent(const std::string& base_url, int port, const std::string& model)
    : client_(base_url, port, model) {
    system_prompt_ =
        "You are a helpful assistant with access to tools. "
        "You can execute shell commands, read and write files, and list directories. "
        "When the user asks you to perform a task that requires interacting with the "
        "filesystem or running commands, use the appropriate tool. "
        "Always explain what you're doing before using a tool.";

    messages_ = json::array();
    messages_.push_back({
        {"role", "system"},
        {"content", system_prompt_}
    });
}

void Agent::run() {
    std::cout << "Agent ready. Model connected to local MLX server.\n"
              << "Commands: /quit, /clear, /history\n\n";

    std::string line;
    while (true) {
        std::cout << "\033[1;32myou>\033[0m ";
        if (!std::getline(std::cin, line)) break;

        if (line.empty()) continue;
        if (line == "/quit") break;
        if (line == "/clear") {
            messages_ = json::array();
            messages_.push_back({{"role", "system"}, {"content", system_prompt_}});
            std::cout << "(conversation cleared)\n\n";
            continue;
        }
        if (line == "/history") {
            for (const auto& m : messages_) {
                std::string role = m["role"];
                if (role == "system") continue;
                std::cout << "\033[1m[" << role << "]\033[0m ";
                if (m.contains("content") && !m["content"].is_null()) {
                    std::cout << m["content"].get<std::string>();
                }
                if (m.contains("tool_calls")) {
                    for (const auto& tc : m["tool_calls"]) {
                        std::cout << "[call " << tc["function"]["name"].get<std::string>() << "]";
                    }
                }
                std::cout << "\n";
            }
            std::cout << "\n";
            continue;
        }

        messages_.push_back({{"role", "user"}, {"content", line}});

        try {
            json tools_schema = tools_.to_openai_schema();
            json response = client_.chat_completion(messages_, tools_schema);
            handle_response(response);
        } catch (const std::exception& e) {
            std::cerr << "\033[1;31mError:\033[0m " << e.what() << "\n\n";
        }
    }

    std::cout << "Goodbye.\n";
}

std::string Agent::execute_tool(const std::string& name, const json& args) {
    std::cout << "\033[1;33m[tool: " << name << "]\033[0m ";

    // Show args, but truncate content for display
    json display_args = args;
    for (auto& [key, val] : display_args.items()) {
        if (val.is_string() && val.get<std::string>().size() > 200) {
            display_args[key] = val.get<std::string>().substr(0, 200) + "...";
        }
    }
    std::cout << display_args.dump() << "\n";

    std::string result = tools_.execute(name, args);

    const size_t max_len = 8192;
    if (result.size() > max_len) {
        result = result.substr(0, max_len) + "\n... (truncated)";
    }

    std::cout << "\033[2m" << result.substr(0, 500);
    if (result.size() > 500) std::cout << "\n... (" << result.size() << " chars)";
    std::cout << "\033[0m\n";

    return result;
}

void Agent::handle_response(const json& response) {
    json current_choice = response["choices"][0];

    int max_iterations = 20; // safety limit
    for (int i = 0; i < max_iterations; i++) {
        // 1. Try formal OpenAI-style tool_calls
        if (process_tool_calls(current_choice)) {
            json tools_schema = tools_.to_openai_schema();
            json new_response = client_.chat_completion(messages_, tools_schema);
            current_choice = new_response["choices"][0];
            continue;
        }

        // 2. Try inline tool calls in text content
        if (process_inline_tool_calls(current_choice)) {
            json tools_schema = tools_.to_openai_schema();
            json new_response = client_.chat_completion(messages_, tools_schema);
            current_choice = new_response["choices"][0];
            continue;
        }

        // No tool calls found — we're done
        break;
    }

    // Final text response
    const auto& msg = current_choice["message"];
    if (msg.contains("content") && !msg["content"].is_null()) {
        std::string content = msg["content"].get<std::string>();
        // Don't re-add if already added by inline tool call processing
        if (messages_.empty() || messages_.back().value("content", "") != content) {
            messages_.push_back({{"role", "assistant"}, {"content", content}});
        }
        std::string display = strip_think_tags(content);
        if (!display.empty()) {
            std::cout << "\033[1;34massistant>\033[0m " << display << "\n\n";
        }
    }
}

bool Agent::process_tool_calls(const json& choice) {
    const auto& msg = choice["message"];

    if (!msg.contains("tool_calls") || msg["tool_calls"].empty()) {
        return false;
    }

    // Add assistant message with tool_calls to history
    json assistant_msg = {{"role", "assistant"}};
    if (msg.contains("content") && !msg["content"].is_null()) {
        assistant_msg["content"] = msg["content"];
    } else {
        assistant_msg["content"] = nullptr;
    }
    assistant_msg["tool_calls"] = msg["tool_calls"];
    messages_.push_back(assistant_msg);

    for (const auto& tc : msg["tool_calls"]) {
        std::string tool_name = tc["function"]["name"].get<std::string>();
        std::string tool_id = tc["id"].get<std::string>();
        json args = json::parse(tc["function"]["arguments"].get<std::string>(), nullptr, false);
        if (args.is_discarded()) args = json::object();

        std::string result = execute_tool(tool_name, args);

        messages_.push_back({
            {"role", "tool"},
            {"tool_call_id", tool_id},
            {"content", result}
        });
    }

    return true;
}

bool Agent::process_inline_tool_calls(const json& choice) {
    const auto& msg = choice["message"];

    if (!msg.contains("content") || msg["content"].is_null()) {
        return false;
    }

    std::string content = msg["content"].get<std::string>();
    auto calls = parse_inline_tool_calls(content);
    if (calls.empty()) return false;

    // Show text before the first tool call
    std::string before = strip_think_tags(content.substr(0, calls[0].start_pos));
    if (!before.empty()) {
        std::cout << "\033[1;34massistant>\033[0m " << before << "\n";
    }

    // Add assistant message to history (the raw text including inline tool calls)
    messages_.push_back({{"role", "assistant"}, {"content", content}});

    // Execute each tool call and collect results
    std::string tool_results;
    bool any_truncated = false;

    for (auto& tc : calls) {
        if (tc.truncated) {
            any_truncated = true;
            std::cout << "\033[1;31m[truncated tool call: " << tc.name << " — not executed]\033[0m\n";
            tool_results += "[Tool '" + tc.name + "']: NOT EXECUTED — your response was truncated mid-tool-call. "
                           "The output was cut off before the tool call was complete. "
                           "Please retry with shorter content, or break the task into smaller steps.\n";
            continue;
        }

        std::string result = execute_tool(tc.name, tc.args);
        tool_results += "[Tool '" + tc.name + "' result]: " + result + "\n";
    }

    if (any_truncated) {
        tool_results += "\nIMPORTANT: Your previous response was truncated. "
                       "One or more tool calls were incomplete and could not be executed. "
                       "Please break large file writes into smaller pieces, or write less content at once.";
    }

    // Feed results back as a user message (since we're not using formal tool_calls,
    // the model won't understand tool-role messages)
    messages_.push_back({
        {"role", "user"},
        {"content", tool_results}
    });

    return true;
}
