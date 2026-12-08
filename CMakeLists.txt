cmake_minimum_required(VERSION 3.16)
project(cppdriver LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)

FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.18.3
    GIT_SHALLOW    TRUE
)

FetchContent_Declare(
    ixwebsocket
    GIT_REPOSITORY https://github.com/machinezone/IXWebSocket.git
    GIT_TAG        v11.4.5
    GIT_SHALLOW    TRUE
)

option(USE_TLS "" ON)

FetchContent_MakeAvailable(json httplib ixwebsocket)

add_executable(agent
    src/main.cpp
    src/llm_client.cpp
    src/tools.cpp
    src/agent.cpp
)

target_link_libraries(agent PRIVATE nlohmann_json::nlohmann_json httplib::httplib)

add_executable(browser
    src/browser_main.cpp
    src/cdp_client.cpp
    src/browser.cpp
)

target_link_libraries(browser PRIVATE nlohmann_json::nlohmann_json httplib::httplib ixwebsocket::ixwebsocket)
