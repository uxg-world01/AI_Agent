#include "browser.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

// Base64 decode table
static const std::string base64_chars =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::vector<uint8_t> base64_decode(const std::string& encoded) {
    std::vector<uint8_t> out;
    int val = 0, bits = -8;
    for (char c : encoded) {
        if (c == '=' || c == '\n' || c == '\r') continue;
        auto pos = base64_chars.find(c);
        if (pos == std::string::npos) continue;
        val = (val << 6) + (int)pos;
        bits += 6;
        if (bits >= 0) {
            out.push_back((val >> bits) & 0xFF);
            bits -= 8;
        }
    }
    return out;
}

Browser::Browser() = default;

bool Browser::connect(const std::string& host, int port, int tab_index) {
    host_ = host;
    port_ = port;
    if (!cdp_.connect(host, port, tab_index)) return false;
    cdp_.enable_domain("Page");
    cdp_.enable_domain("DOM");
    cdp_.enable_domain("Runtime");
    return true;
}

void Browser::disconnect() {
    cdp_.disconnect();
}

bool Browser::is_connected() const {
    return cdp_.is_connected();
}

bool Browser::navigate(const std::string& url) {
    // Clear any stale load events
    cdp_.wait_for_event("Page.loadEventFired", 0);

    auto resp = cdp_.send("Page.navigate", {{"url", url}});
    if (resp.contains("error")) {
        std::cerr << "Navigate error: " << resp["error"].dump() << "\n";
        return false;
    }

    // Wait for page load
    auto ev = cdp_.wait_for_event("Page.loadEventFired", 30000);
    return !ev.is_null();
}

std::string Browser::current_url() {
    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", "window.location.href"},
        {"returnByValue", true}
    });
    if (resp.contains("result") && resp["result"].contains("result")) {
        return resp["result"]["result"].value("value", "");
    }
    return "";
}

std::string Browser::get_html() {
    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", "document.documentElement.outerHTML"},
        {"returnByValue", true}
    });
    if (resp.contains("result") && resp["result"].contains("result")) {
        return resp["result"]["result"].value("value", "");
    }
    return "";
}

std::string Browser::get_text() {
    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", "document.body.innerText"},
        {"returnByValue", true}
    });
    if (resp.contains("result") && resp["result"].contains("result")) {
        return resp["result"]["result"].value("value", "");
    }
    return "";
}

std::string Browser::get_markdown() {
    // Inject Turndown.js and convert HTML to Markdown
    std::string js = R"JS(
(async () => {
    if (typeof TurndownService === 'undefined') {
        await new Promise((resolve, reject) => {
            const s = document.createElement('script');
            s.src = 'https://unpkg.com/turndown/dist/turndown.js';
            s.onload = resolve;
            s.onerror = reject;
            document.head.appendChild(s);
        });
    }
    const td = new TurndownService({ headingStyle: 'atx', codeBlockStyle: 'fenced' });
    return td.turndown(document.body.innerHTML);
})()
)JS";

    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", js},
        {"awaitPromise", true},
        {"returnByValue", true}
    });
    if (resp.contains("result") && resp["result"].contains("result")) {
        return resp["result"]["result"].value("value", "");
    }
    return "";
}

bool Browser::screenshot(const std::string& path) {
    auto resp = cdp_.send("Page.captureScreenshot", {{"format", "png"}});
    if (!resp.contains("result") || !resp["result"].contains("data")) {
        std::cerr << "Screenshot failed.\n";
        return false;
    }

    std::string b64 = resp["result"]["data"].get<std::string>();
    auto bytes = base64_decode(b64);

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        std::cerr << "Cannot open file: " << path << "\n";
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

std::vector<ElementInfo> Browser::list_elements(const std::string& selector) {
    std::vector<ElementInfo> elements;

    // Escape selector for JS string
    std::string escaped;
    for (char c : selector) {
        if (c == '\\' || c == '\'') escaped += '\\';
        escaped += c;
    }

    std::string js = R"JS(
(() => {
    const els = document.querySelectorAll(')JS" + escaped + R"JS(');
    return Array.from(els).map((el, i) => ({
        index: i,
        tag: el.tagName.toLowerCase(),
        text: (el.innerText || el.textContent || '').substring(0, 100).trim(),
        id: el.id || '',
        className: el.className || ''
    }));
})()
)JS";

    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", js},
        {"returnByValue", true}
    });

    if (resp.contains("result") && resp["result"].contains("result") &&
        resp["result"]["result"].contains("value")) {
        auto arr = resp["result"]["result"]["value"];
        if (arr.is_array()) {
            for (auto& el : arr) {
                elements.push_back({
                    el.value("index", 0),
                    el.value("tag", ""),
                    el.value("text", ""),
                    el.value("id", ""),
                    el.value("className", "")
                });
            }
        }
    }

    return elements;
}

bool Browser::click(const std::string& selector, int index) {
    // Escape selector for JS string
    std::string escaped;
    for (char c : selector) {
        if (c == '\\' || c == '\'') escaped += '\\';
        escaped += c;
    }

    // Get element center coordinates using JS
    std::string js = R"JS(
(() => {
    const els = document.querySelectorAll(')JS" + escaped + R"JS(');
    if ()JS" + std::to_string(index) + R"JS( >= els.length) return null;
    const el = els[)JS" + std::to_string(index) + R"JS(];
    const rect = el.getBoundingClientRect();
    return { x: rect.x + rect.width / 2, y: rect.y + rect.height / 2 };
})()
)JS";

    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", js},
        {"returnByValue", true}
    });

    if (!resp.contains("result") || !resp["result"].contains("result") ||
        !resp["result"]["result"].contains("value") ||
        resp["result"]["result"]["value"].is_null()) {
        std::cerr << "Element not found at index " << index << "\n";
        return false;
    }

    double x = resp["result"]["result"]["value"]["x"].get<double>();
    double y = resp["result"]["result"]["value"]["y"].get<double>();

    // Dispatch mouse events
    cdp_.send("Input.dispatchMouseEvent", {
        {"type", "mouseMoved"}, {"x", x}, {"y", y}
    });
    cdp_.send("Input.dispatchMouseEvent", {
        {"type", "mousePressed"}, {"x", x}, {"y", y},
        {"button", "left"}, {"clickCount", 1}
    });
    cdp_.send("Input.dispatchMouseEvent", {
        {"type", "mouseReleased"}, {"x", x}, {"y", y},
        {"button", "left"}, {"clickCount", 1}
    });

    return true;
}

json Browser::eval(const std::string& js) {
    auto resp = cdp_.send("Runtime.evaluate", {
        {"expression", js},
        {"returnByValue", true},
        {"awaitPromise", true}
    });
    if (resp.contains("result") && resp["result"].contains("result")) {
        return resp["result"]["result"];
    }
    if (resp.contains("error")) {
        return resp["error"];
    }
    return resp;
}

json Browser::list_tabs() {
    return CdpClient::get_tabs(host_, port_);
}

bool Browser::switch_tab(int index) {
    auto tabs = CdpClient::get_tabs(host_, port_);
    std::vector<json> pages;
    for (auto& tab : tabs) {
        if (tab.value("type", "") == "page") {
            pages.push_back(tab);
        }
    }

    if (index < 0 || index >= (int)pages.size()) {
        std::cerr << "Tab index out of range.\n";
        return false;
    }

    std::string ws_url = pages[index].value("webSocketDebuggerUrl", "");
    if (ws_url.empty()) {
        std::cerr << "No WebSocket URL for tab.\n";
        return false;
    }

    cdp_.disconnect();
    if (!cdp_.connect_ws(ws_url)) return false;
    cdp_.enable_domain("Page");
    cdp_.enable_domain("DOM");
    cdp_.enable_domain("Runtime");
    return true;
}
