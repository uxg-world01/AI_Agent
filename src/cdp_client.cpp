#include "cdp_client.hpp"
#include <httplib.h>
#include <iostream>
#include <chrono>

CdpClient::CdpClient() = default;

CdpClient::~CdpClient() {
    disconnect();
}

json CdpClient::get_tabs(const std::string& host, int port) {
    httplib::Client cli(host, port);
    cli.set_connection_timeout(3);
    auto res = cli.Get("/json");
    if (!res || res->status != 200) {
        return json::array();
    }
    return json::parse(res->body);
}

bool CdpClient::connect(const std::string& host, int port, int tab_index) {
    auto tabs = get_tabs(host, port);
    if (tabs.empty()) {
        std::cerr << "No Chrome tabs found. Is Chrome running with --remote-debugging-port=" << port << "?\n";
        return false;
    }

    // Find page-type tabs
    std::vector<json> pages;
    for (auto& tab : tabs) {
        if (tab.value("type", "") == "page") {
            pages.push_back(tab);
        }
    }

    if (pages.empty()) {
        std::cerr << "No page tabs found.\n";
        return false;
    }

    if (tab_index < 0 || tab_index >= (int)pages.size()) {
        std::cerr << "Tab index " << tab_index << " out of range (0-" << pages.size() - 1 << ")\n";
        return false;
    }

    std::string ws_url = pages[tab_index].value("webSocketDebuggerUrl", "");
    if (ws_url.empty()) {
        std::cerr << "No webSocketDebuggerUrl found for tab.\n";
        return false;
    }

    return connect_ws(ws_url);
}

bool CdpClient::connect_ws(const std::string& ws_url) {
    disconnect();

    ws_.setUrl(ws_url);
    ws_.setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) {
        if (msg->type == ix::WebSocketMessageType::Message) {
            auto data = json::parse(msg->str, nullptr, false);
            if (data.is_discarded()) return;

            std::lock_guard<std::mutex> lock(mutex_);
            if (data.contains("id")) {
                responses_[data["id"].get<int>()] = data;
                cv_.notify_all();
            } else if (data.contains("method")) {
                events_[data["method"].get<std::string>()] = data;
                cv_.notify_all();
            }
        } else if (msg->type == ix::WebSocketMessageType::Open) {
            connected_ = true;
            cv_.notify_all();
        } else if (msg->type == ix::WebSocketMessageType::Close) {
            connected_ = false;
        } else if (msg->type == ix::WebSocketMessageType::Error) {
            std::cerr << "WebSocket error: " << msg->errorInfo.reason << "\n";
            connected_ = false;
        }
    });

    ws_.start();

    // Wait for connection
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!connected_ && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    return connected_;
}

void CdpClient::disconnect() {
    if (connected_) {
        ws_.stop();
        connected_ = false;
    }
}

bool CdpClient::is_connected() const {
    return connected_;
}

json CdpClient::send(const std::string& method, const json& params) {
    int id = next_id_++;
    json msg = {{"id", id}, {"method", method}, {"params", params}};
    ws_.send(msg.dump());

    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait_for(lock, std::chrono::seconds(30), [&] {
        return responses_.count(id) > 0;
    });

    if (responses_.count(id)) {
        json resp = std::move(responses_[id]);
        responses_.erase(id);
        return resp;
    }

    return {{"error", {{"message", "Timeout waiting for response"}}}};
}

json CdpClient::wait_for_event(const std::string& event, int timeout_ms) {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] {
        return events_.count(event) > 0;
    });

    if (events_.count(event)) {
        json ev = std::move(events_[event]);
        events_.erase(event);
        return ev;
    }

    return {};
}

json CdpClient::enable_domain(const std::string& domain) {
    return send(domain + ".enable");
}
