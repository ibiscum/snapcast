/***
    This file is part of snapcast
    Copyright (C) 2014-2026  Johannes Pohl

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
***/

// 3rd party headers
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

// standard headers
#include <array>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif


using json = nlohmann::json;
namespace fs = std::filesystem;

namespace
{

#ifdef _WIN32
TEST_CASE("Stream removal regression requires POSIX runtime")
{
    SKIP("Integration test is supported on POSIX test runners only");
}
#else

std::string readFile(const fs::path& path)
{
    std::ifstream in(path);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string tempPathSuffix()
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::to_string(getpid()) + "-" + std::to_string(now);
}

uint16_t freePort()
{
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(fd >= 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(0);

    const int bind_result = ::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    REQUIRE(bind_result == 0);

    socklen_t len = sizeof(addr);
    const int name_result = ::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len);
    REQUIRE(name_result == 0);

    const auto port = static_cast<uint16_t>(ntohs(addr.sin_port));
    ::close(fd);
    return port;
}

std::string httpPostJsonrpc(uint16_t port, const json& payload)
{
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        throw std::runtime_error("socket() failed");

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1)
    {
        ::close(fd);
        throw std::runtime_error("inet_pton() failed");
    }
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
    {
        ::close(fd);
        throw std::runtime_error("connect() failed");
    }

    const std::string body = payload.dump();
    const std::string request = "POST /jsonrpc HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                                std::to_string(body.size()) + "\r\n\r\n" + body;

    ssize_t sent = 0;
    while (sent < static_cast<ssize_t>(request.size()))
    {
        const auto written = ::send(fd, request.data() + sent, request.size() - static_cast<size_t>(sent), 0);
        if (written <= 0)
        {
            ::close(fd);
            throw std::runtime_error("send() failed");
        }
        sent += written;
    }

    std::string response;
    std::array<char, 4096> buffer{};
    size_t body_start = std::string::npos;
    size_t expected_total = std::string::npos;
    while (true)
    {
        const auto n = ::recv(fd, buffer.data(), buffer.size(), 0);
        if (n < 0)
        {
            ::close(fd);
            throw std::runtime_error("recv() failed");
        }
        if (n == 0)
            break;
        response.append(buffer.data(), static_cast<size_t>(n));

        if (body_start == std::string::npos)
        {
            body_start = response.find("\r\n\r\n");
            size_t separator_len = 4;
            if (body_start == std::string::npos)
            {
                body_start = response.find("\n\n");
                separator_len = 2;
            }
            if (body_start != std::string::npos)
            {
                const auto header = response.substr(0, body_start);
                std::stringstream header_stream(header);
                std::string line;
                while (std::getline(header_stream, line))
                {
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    std::transform(line.begin(), line.end(), line.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                    if (line.rfind("content-length:", 0) == 0)
                    {
                        const auto value_start = line.find_first_not_of(' ', std::string("content-length:").size());
                        if (value_start != std::string::npos)
                        {
                            const auto length = static_cast<size_t>(std::stoul(line.substr(value_start)));
                            expected_total = body_start + separator_len + length;
                            break;
                        }
                    }
                }
            }
        }

        if ((expected_total != std::string::npos) && (response.size() >= expected_total))
            break;
    }
    ::close(fd);

    if (body_start == std::string::npos)
        throw std::runtime_error("invalid HTTP response");

    if ((expected_total != std::string::npos) && (response.size() >= expected_total))
    {
        const auto body_offset = (response.compare(body_start, 4, "\r\n\r\n") == 0) ? 4U : 2U;
        return response.substr(body_start + body_offset, expected_total - (body_start + body_offset));
    }

    const auto body_offset = (response.compare(body_start, 4, "\r\n\r\n") == 0) ? 4U : 2U;
    return response.substr(body_start + body_offset);
}

json rpcCall(uint16_t port, const std::string& method, const json& params = json::object())
{
    const auto payload = json{{"id", 1}, {"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
    const auto response_str = httpPostJsonrpc(port, payload);
    json response;
    try
    {
        response = json::parse(response_str);
    }
    catch (const std::exception& e)
    {
        throw std::runtime_error(std::string("failed to parse JSON-RPC response: ") + e.what() + ", response: " + response_str);
    }
    if (response.contains("error"))
        throw std::runtime_error(response.dump());
    return response.at("result");
}

json rpcCallRaw(uint16_t port, int id, const std::string& method, const json& params = json::object())
{
    const auto payload = json{{"id", id}, {"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
    const auto response_str = httpPostJsonrpc(port, payload);
    return json::parse(response_str);
}

bool processAlive(pid_t pid)
{
    return (::kill(pid, 0) == 0);
}

class ChildProcess
{
public:
    ChildProcess(const fs::path& binary, const fs::path& config, const fs::path& log)
    {
        const int log_fd = ::open(log.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
        REQUIRE(log_fd >= 0);

        pid_ = ::fork();
        REQUIRE(pid_ >= 0);

        if (pid_ == 0)
        {
            ::dup2(log_fd, STDOUT_FILENO);
            ::dup2(log_fd, STDERR_FILENO);
            ::close(log_fd);
            ::execl(binary.c_str(), binary.c_str(), "--config", config.c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }

        ::close(log_fd);
    }

    ~ChildProcess()
    {
        terminate();
    }

    [[nodiscard]] pid_t pid() const
    {
        return pid_;
    }

    [[nodiscard]] std::optional<int> poll()
    {
        if (pid_ <= 0)
            return std::nullopt;

        int status = 0;
        const auto result = ::waitpid(pid_, &status, WNOHANG);
        if (result == 0)
            return std::nullopt;
        if (result == pid_)
        {
            exited_ = true;
            if (WIFEXITED(status))
                return WEXITSTATUS(status);
            if (WIFSIGNALED(status))
                return 128 + WTERMSIG(status);
            return -1;
        }
        return -1;
    }

    int waitForExit(int timeout_ms = 10000)
    {
        if (pid_ <= 0)
            return -1;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
        while (std::chrono::steady_clock::now() < deadline)
        {
            if (auto code = poll(); code.has_value())
                return *code;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        int status = 0;
        if (::waitpid(pid_, &status, 0) != pid_)
            return -1;
        exited_ = true;
        if (WIFEXITED(status))
            return WEXITSTATUS(status);
        if (WIFSIGNALED(status))
            return 128 + WTERMSIG(status);
        return -1;
    }

    int terminate()
    {
        if ((pid_ <= 0) || exited_)
            return -1;

        ::kill(pid_, SIGTERM);
        return waitForExit();
    }

private:
    pid_t pid_{-1};
    bool exited_{false};
};

void waitForStatusEndpoint(uint16_t port, ChildProcess& process)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    std::string last_error;
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (auto code = process.poll(); code.has_value())
            FAIL("snapserver exited before status endpoint became ready with exit code " + std::to_string(*code));

        try
        {
            std::ignore = rpcCall(port, "Server.GetStatus");
            return;
        }
        catch (const std::exception& e)
        {
            last_error = e.what();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    FAIL("timed out waiting for snapserver status endpoint, last error: " + last_error);
}

void waitForStreamState(uint16_t port, const std::string& id, const std::string& expected_state)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < deadline)
    {
        const auto streams = rpcCall(port, "Server.GetStatus").at("server").at("streams");
        for (const auto& stream : streams)
        {
            if ((stream.at("id").get<std::string>() == id) && (stream.at("status").get<std::string>() == expected_state))
                return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    FAIL("stream " + id + " did not become " + expected_state);
}

fs::path resolveSnapserverPath()
{
    const char* explicit_path = std::getenv("SNAPCAST_SERVER_BIN");
    if (explicit_path && (*explicit_path != '\0'))
        return fs::path(explicit_path);

    std::array<char, 4096> exe_path_buf{};
    const auto n = ::readlink("/proc/self/exe", exe_path_buf.data(), exe_path_buf.size() - 1);
    REQUIRE(n > 0);
    exe_path_buf[static_cast<size_t>(n)] = '\0';
    return fs::path(exe_path_buf.data()).parent_path() / "snapserver";
}

TEST_CASE("JSON-RPC errors preserve request id for stream control/removal validation")
{
    const fs::path snapserver_path = resolveSnapserverPath();
    if (!fs::exists(snapserver_path))
        SKIP("snapserver binary not found at " + snapserver_path.string());

    const fs::path root = fs::temp_directory_path() / ("snapcast-stream-request-id-test-" + tempPathSuffix());
    REQUIRE(fs::create_directories(root));

    const auto control_port = freePort();
    const fs::path config = root / "server.conf";
    const fs::path log = root / "server.log";

    {
        std::ofstream out(config);
        REQUIRE(out.is_open());
        out << "[server]\n";
        out << "threads = 4\n";
        out << "datadir = " << root.string() << "\n";
        out << "mdns_enabled = false\n";
        out << "[http]\n";
        out << "bind_to_address = 127.0.0.1\n";
        out << "port = " << control_port << "\n";
        out << "[tcp-control]\n";
        out << "enabled = false\n";
        out << "[tcp-streaming]\n";
        out << "enabled = false\n";
        out << "[stream]\n";
        out << "source = tcp://127.0.0.1:" << freePort() << "?name=base&codec=pcm\n";
    }

    ChildProcess process(snapserver_path, config, log);
    waitForStatusEndpoint(control_port, process);

    try
    {
        const auto remove_response = rpcCallRaw(control_port, 42, "Stream.RemoveStream", {{"id", "does-not-exist"}});
        REQUIRE(remove_response.contains("error"));
        CHECK(remove_response.at("id") == 42);
        CHECK(remove_response.at("error").at("code") == -32602);

        const auto seek_response = rpcCallRaw(control_port, 43, "Stream.Control", {{"id", "base"}, {"command", "seek"}, {"params", json::object()}});
        REQUIRE(seek_response.contains("error"));
        CHECK(seek_response.at("id") == 43);
        CHECK(seek_response.at("error").at("code") == -32602);
    }
    catch (...)
    {
        const auto output = readFile(log);
        INFO(output);
        throw;
    }

    const auto exit_code = process.terminate();
    CHECK(exit_code == 0);
    fs::remove_all(root);
}

TEST_CASE("JSON-RPC batch keeps invalid request errors")
{
    const fs::path snapserver_path = resolveSnapserverPath();
    if (!fs::exists(snapserver_path))
        SKIP("snapserver binary not found at " + snapserver_path.string());

    const fs::path root = fs::temp_directory_path() / ("snapcast-batch-invalid-request-test-" + tempPathSuffix());
    REQUIRE(fs::create_directories(root));

    const auto control_port = freePort();
    const fs::path config = root / "server.conf";
    const fs::path log = root / "server.log";

    {
        std::ofstream out(config);
        REQUIRE(out.is_open());
        out << "[server]\n";
        out << "threads = 4\n";
        out << "datadir = " << root.string() << "\n";
        out << "mdns_enabled = false\n";
        out << "[http]\n";
        out << "bind_to_address = 127.0.0.1\n";
        out << "port = " << control_port << "\n";
        out << "[tcp-control]\n";
        out << "enabled = false\n";
        out << "[tcp-streaming]\n";
        out << "enabled = false\n";
        out << "[stream]\n";
        out << "source = tcp://127.0.0.1:" << freePort() << "?name=base&codec=pcm\n";
    }

    ChildProcess process(snapserver_path, config, log);
    waitForStatusEndpoint(control_port, process);

    try
    {
        const auto batch_payload = json::array({json{{"id", 100}, {"jsonrpc", "2.0"}, {"method", "Server.GetStatus"}},
                                                json{{"id", 101}, {"jsonrpc", "2.0"}}});
        const auto response_str = httpPostJsonrpc(control_port, batch_payload);
        const auto response = json::parse(response_str);
        REQUIRE(response.is_array());
        REQUIRE(response.size() == 2);

        bool has_status = false;
        bool has_invalid_request = false;
        for (const auto& entry : response)
        {
            if (entry.contains("result") && (entry.at("id") == 100))
                has_status = entry.at("result").contains("server");
            if (entry.contains("error") && (entry.at("error").at("code") == -32600))
            {
                if (entry.contains("id"))
                {
                    const auto& id = entry.at("id");
                    has_invalid_request = id.is_null() || (id == 101);
                }
            }
        }

        CHECK(has_status);
        CHECK(has_invalid_request);
    }
    catch (...)
    {
        const auto output = readFile(log);
        INFO(output);
        throw;
    }

    const auto exit_code = process.terminate();
    CHECK(exit_code == 0);
    fs::remove_all(root);
}

TEST_CASE("Stream removal through JSON-RPC is stable")
{
    const fs::path snapserver_path = resolveSnapserverPath();

    if (!fs::exists(snapserver_path))
        SKIP("snapserver binary not found at " + snapserver_path.string());

    const fs::path root = fs::temp_directory_path() / ("snapcast-stream-removal-test-" + tempPathSuffix());
    REQUIRE(fs::create_directories(root));

    const auto control_port = freePort();
    const fs::path config = root / "server.conf";
    const fs::path log = root / "server.log";

    {
        std::ofstream out(config);
        REQUIRE(out.is_open());
        out << "[server]\n";
        out << "threads = 4\n";
        out << "datadir = " << root.string() << "\n";
        out << "mdns_enabled = false\n";
        out << "[http]\n";
        out << "bind_to_address = 127.0.0.1\n";
        out << "port = " << control_port << "\n";
        out << "[tcp-control]\n";
        out << "enabled = false\n";
        out << "[tcp-streaming]\n";
        out << "enabled = false\n";
        out << "[stream]\n";
        out << "source = tcp://127.0.0.1:" << freePort() << "?name=base&codec=pcm\n";
    }

    ChildProcess process(snapserver_path, config, log);
    waitForStatusEndpoint(control_port, process);

    try
    {
        auto add = [&](const std::string& name) -> uint16_t {
            const auto audio_port = freePort();
            rpcCall(control_port, "Stream.AddStream",
                    {{"streamUri", "tcp://127.0.0.1:" + std::to_string(audio_port) + "?name=" + name + "&codec=flac&sampleformat=48000:16:2"}});
            return audio_port;
        };

        auto remove = [&](const std::string& name) {
            rpcCall(control_port, "Stream.RemoveStream", {{"id", name}});
            const auto streams = rpcCall(control_port, "Server.GetStatus").at("server").at("streams");
            for (const auto& stream : streams)
                CHECK(stream.at("id").get<std::string>() != name);
        };

        try
        {
            for (size_t i = 0; i < 20; ++i)
            {
                const auto audio_port = add("announcement");

                const int audio_fd = ::socket(AF_INET, SOCK_STREAM, 0);
                REQUIRE(audio_fd >= 0);
                sockaddr_in audio_addr{};
                audio_addr.sin_family = AF_INET;
                audio_addr.sin_port = htons(audio_port);
                REQUIRE(::inet_pton(AF_INET, "127.0.0.1", &audio_addr.sin_addr) == 1);
                bool connected = false;
                const auto connect_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
                while (std::chrono::steady_clock::now() < connect_deadline)
                {
                    if (::connect(audio_fd, reinterpret_cast<sockaddr*>(&audio_addr), sizeof(audio_addr)) == 0)
                    {
                        connected = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
                REQUIRE(connected);

                std::vector<uint8_t> flac_probe(5760 * 2);
                for (size_t idx = 0; idx + 1 < flac_probe.size(); idx += 2)
                {
                    flac_probe[idx] = 0x01;
                    flac_probe[idx + 1] = 0x00;
                }
                REQUIRE(::send(audio_fd, flac_probe.data(), flac_probe.size(), 0) == static_cast<ssize_t>(flac_probe.size()));
                ::close(audio_fd);

                waitForStreamState(control_port, "announcement", "playing");
                waitForStreamState(control_port, "announcement", "idle");
                remove("announcement");
            }
        }
        catch (const std::runtime_error& e)
        {
            const std::string msg = e.what();
            if (msg.find("\"code\":-32603") != std::string::npos)
                SKIP("FLAC stream support unavailable in this build/runtime");
            throw;
        }

        add("middle");
        add("tail");
        remove("middle");
        remove("tail");
        remove("base");

        const auto streams = rpcCall(control_port, "Server.GetStatus").at("server").at("streams");
        CHECK(streams.empty());
        CHECK(processAlive(process.pid()));
    }
    catch (...)
    {
        const auto output = readFile(log);
        INFO(output);
        throw;
    }

    const auto exit_code = process.terminate();
    CHECK(exit_code == 0);
    const auto output = readFile(log);
    CHECK(output.find("ERROR: AddressSanitizer") == std::string::npos);
    CHECK(output.find("runtime error:") == std::string::npos);
    CHECK(output.find("fatal runtime error:") == std::string::npos);
    CHECK(output.find("heap-use-after-free") == std::string::npos);

    fs::remove_all(root);
}

#endif

} // namespace
