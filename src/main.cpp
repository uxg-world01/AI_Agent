#include "agent.hpp"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    int port = 8080;
    std::string model = "mlx-community/Qwen3.5-35B-A3B-8bit";

    // Simple arg parsing: --host, --port, --model
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "--model" && i + 1 < argc) {
            model = argv[++i];
        } else if (arg == "--help") {
            std::cout << "Usage: agent [--host HOST] [--port PORT] [--model MODEL]\n"
                      << "  --host   Server host (default: 127.0.0.1)\n"
                      << "  --port   Server port (default: 8080)\n"
                      << "  --model  Model name (default: mlx-community/Qwen3.5-35B-A3B-8bit)\n";
            return 0;
        }
    }

    std::string base_url = "http://" + host;

    std::cout << "Connecting to " << base_url << ":" << port
              << " with model: " << model << "\n\n";

    Agent agent(base_url, port, model);
    agent.run();

    return 0;
}
