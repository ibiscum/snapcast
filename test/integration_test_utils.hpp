#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#ifndef _WIN32
#include <sys/types.h>
#endif

namespace integration_test
{

namespace fs = std::filesystem;
using json = nlohmann::json;

std::string readFile(const fs::path& path);
std::string tempPathSuffix();
uint16_t freePort();

json rpcCall(uint16_t port, const std::string& method, const json& params = json::object());

#ifndef _WIN32
bool processAlive(pid_t pid);
#endif

class ChildProcess
{
public:
#ifndef _WIN32
    ChildProcess(const fs::path& binary, const std::vector<std::string>& args, const fs::path& log_path);
    ~ChildProcess();

    [[nodiscard]] pid_t pid() const;
    [[nodiscard]] std::optional<int> poll();
    int waitForExit(int timeout_ms = 10000);
    int terminate();

private:
    pid_t pid_{-1};
    bool exited_{false};
#endif
};

void waitForStatusEndpoint(uint16_t port, ChildProcess& process, std::chrono::seconds timeout = std::chrono::seconds(10));
bool waitForClientConnectionState(uint16_t port, const std::string& client_id, bool expected_connected,
                                  std::chrono::seconds timeout = std::chrono::seconds(6));
bool waitForAnyClientConnectionState(uint16_t port, bool expected_connected, std::chrono::seconds timeout = std::chrono::seconds(6));
bool waitForStreamState(uint16_t port, const std::string& stream_name, const std::string& expected_state,
                        std::chrono::seconds timeout = std::chrono::seconds(6));

fs::path resolveSiblingBinary(const std::string& binary_name, const char* env_override);

fs::path generateFlacFixtureOnDemand(const fs::path& output_path, uint32_t sample_rate = 48000, uint32_t channels = 2,
                                     uint32_t bits_per_sample = 16, uint32_t frames = 48000);

} // namespace integration_test
