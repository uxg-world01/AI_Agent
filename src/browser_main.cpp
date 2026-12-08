#include "browser.hpp"
#include <iostream>
#include <sstream>
#include <string>

static void print_help() {
    std::cout << "Commands:\n"
              << "  go <url>              Navigate to URL\n"
              << "  html                  Print page HTML\n"
              << "  text                  Print page inner text\n"
              << "  md                    Print page as Markdown\n"
              << "  screenshot <file>     Save screenshot as PNG\n"
              << "  select <selector>     List matching elements\n"
              << "  click <selector> [n]  Click element (n defaults to 0)\n"
              << "  eval <js>             Evaluate JavaScript\n"
              << "  url                   Print current URL\n"
              << "  tabs                  List open tabs\n"
              << "  switch <index>        Switch to tab\n"
              << "  help                  Show this help\n"
              << "  quit                  Exit\n";
}

int main(int argc, char* argv[]) {
    std::string host = "localhost";
    int port = 9222;
    int tab = 0;

    // Simple arg parsing
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if ((arg == "--port" || arg == "-p") && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if ((arg == "--host" || arg == "-h") && i + 1 < argc) {
            host = argv[++i];
        } else if ((arg == "--tab" || arg == "-t") && i + 1 < argc) {
            tab = std::stoi(argv[++i]);
        }
    }

    Browser browser;
    std::cout << "Connecting to Chrome at " << host << ":" << port << "...\n";

    if (!browser.connect(host, port, tab)) {
        std::cerr << "Failed to connect. Make sure Chrome is running with:\n"
                  << "  open -a \"Google Chrome\" --args --remote-debugging-port=" << port << "\n";
        return 1;
    }

    std::string url = browser.current_url();
    std::cout << "Connected. Current page: " << url << "\n";
    print_help();

    std::string line;
    std::cout << "\n> ";
    while (std::getline(std::cin, line)) {
        if (line.empty()) {
            std::cout << "> ";
            continue;
        }

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "quit" || cmd == "exit" || cmd == "q") {
            break;
        } else if (cmd == "help") {
            print_help();
        } else if (cmd == "go") {
            std::string url;
            iss >> url;
            if (url.empty()) {
                std::cerr << "Usage: go <url>\n";
            } else {
                std::cout << "Navigating to " << url << "...\n";
                if (browser.navigate(url)) {
                    std::cout << "Loaded: " << browser.current_url() << "\n";
                } else {
                    std::cerr << "Navigation failed.\n";
                }
            }
        } else if (cmd == "html") {
            std::cout << browser.get_html() << "\n";
        } else if (cmd == "text") {
            std::cout << browser.get_text() << "\n";
        } else if (cmd == "md") {
            std::string md = browser.get_markdown();
            if (md.empty()) {
                std::cerr << "Markdown conversion failed (Turndown.js may not have loaded).\n";
            } else {
                std::cout << md << "\n";
            }
        } else if (cmd == "screenshot") {
            std::string path;
            iss >> path;
            if (path.empty()) path = "screenshot.png";
            if (browser.screenshot(path)) {
                std::cout << "Saved: " << path << "\n";
            }
        } else if (cmd == "select") {
            std::string rest;
            std::getline(iss >> std::ws, rest);
            if (rest.empty()) {
                std::cerr << "Usage: select <css-selector>\n";
            } else {
                auto elements = browser.list_elements(rest);
                if (elements.empty()) {
                    std::cout << "No elements found.\n";
                } else {
                    for (auto& el : elements) {
                        std::cout << "[" << el.index << "] <" << el.tag << ">";
                        if (!el.id.empty()) std::cout << " #" << el.id;
                        if (!el.class_name.empty()) std::cout << " ." << el.class_name;
                        if (!el.text.empty()) std::cout << " \"" << el.text << "\"";
                        std::cout << "\n";
                    }
                }
            }
        } else if (cmd == "click") {
            std::string selector;
            int index = 0;

            // Parse: rest of line may be "selector index" or just "selector"
            std::string rest;
            std::getline(iss >> std::ws, rest);
            if (rest.empty()) {
                std::cerr << "Usage: click <css-selector> [index]\n";
            } else {
                // Check if last token is a number
                auto last_space = rest.rfind(' ');
                if (last_space != std::string::npos) {
                    std::string last_tok = rest.substr(last_space + 1);
                    try {
                        index = std::stoi(last_tok);
                        selector = rest.substr(0, last_space);
                    } catch (...) {
                        selector = rest;
                    }
                } else {
                    selector = rest;
                }

                if (browser.click(selector, index)) {
                    std::cout << "Clicked " << selector << "[" << index << "]\n";
                }
            }
        } else if (cmd == "eval") {
            std::string rest;
            std::getline(iss >> std::ws, rest);
            if (rest.empty()) {
                std::cerr << "Usage: eval <javascript>\n";
            } else {
                auto result = browser.eval(rest);
                std::cout << result.dump(2) << "\n";
            }
        } else if (cmd == "url") {
            std::cout << browser.current_url() << "\n";
        } else if (cmd == "tabs") {
            auto tabs = browser.list_tabs();
            int i = 0;
            for (auto& tab : tabs) {
                if (tab.value("type", "") == "page") {
                    std::cout << "[" << i << "] " << tab.value("title", "(untitled)")
                              << "\n    " << tab.value("url", "") << "\n";
                    i++;
                }
            }
        } else if (cmd == "switch") {
            int idx;
            if (iss >> idx) {
                if (browser.switch_tab(idx)) {
                    std::cout << "Switched to tab " << idx << ": " << browser.current_url() << "\n";
                }
            } else {
                std::cerr << "Usage: switch <index>\n";
            }
        } else {
            std::cerr << "Unknown command: " << cmd << ". Type 'help' for commands.\n";
        }

        std::cout << "> ";
    }

    std::cout << "Bye.\n";
    return 0;
}
