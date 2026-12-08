#pragma once

#include <string>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <map>
#include <nlohmann/json.hpp>
#include <ixwebsocket/IXWebSocket.h>

using json = nlohmann::json;

class CdpClient {
public:
    CdpClient();
    ~CdpClient();

    // Discover and connect to Chrome's debug WebSocket
    bool connect(const std::string& host = "localhost", int port = 9222, int tab_index = 0);
    void disconnect();
    bool is_connected() const;

    // Send a CDP command and wait for the response
    json send(const std::string& method, const json& params = json::object());

    // Wait for a specific event (e.g. "Page.loadEventFired")
    json wait_for_event(const std::string& event, int timeout_ms = 30000);

    // Enable a CDP domain
    json enable_domain(const std::string& domain);

    // Get list of tabs from Chrome
    static json get_tabs(const std::string& host = "localhost", int port = 9222);

    // Connect to a specific WebSocket URL directly
    bool connect_ws(const std::string& ws_url);

private:
    ix::WebSocket ws_;
    std::atomic<int> next_id_{1};
    std::atomic<bool> connected_{false};

    std::mutex mutex_;
    std::condition_variable cv_;
    std::map<int, json> responses_;
    std::map<std::string, json> events_;
};
