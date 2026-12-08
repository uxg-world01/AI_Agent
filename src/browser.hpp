#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "cdp_client.hpp"

using json = nlohmann::json;

struct ElementInfo {
    int index;
    std::string tag;
    std::string text;
    std::string id;
    std::string class_name;
};

class Browser {
public:
    Browser();

    bool connect(const std::string& host = "localhost", int port = 9222, int tab_index = 0);
    void disconnect();
    bool is_connected() const;

    // Navigation
    bool navigate(const std::string& url);
    std::string current_url();

    // Content extraction
    std::string get_html();
    std::string get_text();
    std::string get_markdown();

    // Screenshot
    bool screenshot(const std::string& path);

    // Element interaction
    std::vector<ElementInfo> list_elements(const std::string& selector);
    bool click(const std::string& selector, int index = 0);

    // JavaScript evaluation
    json eval(const std::string& js);

    // Tab management
    json list_tabs();
    bool switch_tab(int index);

private:
    CdpClient cdp_;
    std::string host_;
    int port_;
};
