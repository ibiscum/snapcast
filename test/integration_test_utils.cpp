#include "integration_test_utils.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <thread>

#ifdef HAS_FLAC
#include <FLAC/stream_encoder.h>
#endif

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace integration_test
{

std::string readFile(const fs::path& path)
{
    std::ifstream in(path);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string tempPathSuffix()
{
#ifndef _WIN32
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::to_string(getpid()) + "-" + std::to_string(now);
#else
    return "win";
#endif
}

uint16_t freePort()
{
#ifndef _WIN32
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        throw std::runtime_error("socket() failed while selecting free port");

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(0);

    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
    {
        ::close(fd);
        throw std::runtime_error("bind() failed while selecting free port");
    }

    socklen_t len = sizeof(addr);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len) != 0)
    {
        ::close(fd);
        throw std::runtime_error("getsockname() failed while selecting free port");
    }

    const auto port = static_cast<uint16_t>(ntohs(addr.sin_port));
    ::close(fd);
    return port;
#else
    throw std::runtime_error("freePort is only implemented on POSIX test runners");
#endif
}

static std::string httpPostJsonrpc(uint16_t port, const json& payload)
{
#ifndef _WIN32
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

    const auto body_offset = (response.compare(body_start, 4, "\r\n\r\n") == 0) ? 4U : 2U;
    if ((expected_total != std::string::npos) && (response.size() >= expected_total))
        return response.substr(body_start + body_offset, expected_total - (body_start + body_offset));
    return response.substr(body_start + body_offset);
#else
    std::ignore = port;
    std::ignore = payload;
    throw std::runtime_error("httpPostJsonrpc is only implemented on POSIX test runners");
#endif
}

json rpcCall(uint16_t port, const std::string& method, const json& params)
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

#ifndef _WIN32
bool processAlive(pid_t pid)
{
    return (::kill(pid, 0) == 0);
}

ChildProcess::ChildProcess(const fs::path& binary, const std::vector<std::string>& args, const fs::path& log_path)
{
    const int log_fd = ::open(log_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (log_fd < 0)
        throw std::runtime_error("open() failed for process log: " + log_path.string() + ", errno=" + std::to_string(errno));

    pid_ = ::fork();
    if (pid_ < 0)
    {
        ::close(log_fd);
        throw std::runtime_error("fork() failed");
    }

    if (pid_ == 0)
    {
        ::dup2(log_fd, STDOUT_FILENO);
        ::dup2(log_fd, STDERR_FILENO);
        ::close(log_fd);

        std::vector<char*> argv;
        argv.reserve(args.size() + 2);
        const auto binary_str = binary.string();
        argv.push_back(const_cast<char*>(binary_str.c_str()));
        for (const auto& arg : args)
            argv.push_back(const_cast<char*>(arg.c_str()));
        argv.push_back(nullptr);
        ::execv(binary.c_str(), argv.data());
        _exit(127);
    }

    ::close(log_fd);
}

ChildProcess::~ChildProcess()
{
    (void)terminate();
}

pid_t ChildProcess::pid() const
{
    return pid_;
}

std::optional<int> ChildProcess::poll()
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

int ChildProcess::waitForExit(int timeout_ms)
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

int ChildProcess::terminate()
{
    if ((pid_ <= 0) || exited_)
        return -1;

    ::kill(pid_, SIGTERM);
    return waitForExit();
}
#endif

void waitForStatusEndpoint(uint16_t port, ChildProcess& process, std::chrono::seconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::string last_error;
    while (std::chrono::steady_clock::now() < deadline)
    {
#ifndef _WIN32
        if (auto code = process.poll(); code.has_value())
            throw std::runtime_error("process exited before status endpoint became ready: " + std::to_string(*code));
#endif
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

    throw std::runtime_error("timed out waiting for status endpoint, last error: " + last_error);
}

bool waitForClientConnectionState(uint16_t port, const std::string& client_id, bool expected_connected, std::chrono::seconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline)
    {
        const auto groups = rpcCall(port, "Server.GetStatus").at("server").at("groups");
        for (const auto& group : groups)
        {
            for (const auto& client : group.at("clients"))
            {
                if (client.at("id").get<std::string>() == client_id)
                    return client.at("connected").get<bool>() == expected_connected;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    return false;
}

bool waitForAnyClientConnectionState(uint16_t port, bool expected_connected, std::chrono::seconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline)
    {
        const auto groups = rpcCall(port, "Server.GetStatus").at("server").at("groups");
        for (const auto& group : groups)
        {
            for (const auto& client : group.at("clients"))
            {
                if (client.at("connected").get<bool>() == expected_connected)
                    return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    return false;
}

bool waitForStreamState(uint16_t port, const std::string& stream_name, const std::string& expected_state, std::chrono::seconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline)
    {
        const auto streams = rpcCall(port, "Server.GetStatus").at("server").at("streams");
        for (const auto& stream : streams)
        {
            if ((stream.at("id").get<std::string>() == stream_name) && (stream.at("status").get<std::string>() == expected_state))
                return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    return false;
}

fs::path resolveSiblingBinary(const std::string& binary_name, const char* env_override)
{
    if (env_override != nullptr)
    {
        const char* explicit_path = std::getenv(env_override);
        if (explicit_path && (*explicit_path != '\0'))
            return fs::path(explicit_path);
    }

#ifndef _WIN32
    std::array<char, 4096> exe_path_buf{};
    const auto n = ::readlink("/proc/self/exe", exe_path_buf.data(), exe_path_buf.size() - 1);
    if (n <= 0)
        throw std::runtime_error("readlink(/proc/self/exe) failed");
    exe_path_buf[static_cast<size_t>(n)] = '\0';
    return fs::path(exe_path_buf.data()).parent_path() / binary_name;
#else
    throw std::runtime_error("resolveSiblingBinary is only implemented on POSIX test runners");
#endif
}

fs::path generateFlacFixtureOnDemand(const fs::path& output_path, uint32_t sample_rate, uint32_t channels, uint32_t bits_per_sample, uint32_t frames)
{
#ifdef HAS_FLAC
    if ((channels == 0) || (bits_per_sample == 0) || (frames == 0))
        throw std::runtime_error("invalid FLAC fixture parameters");

    fs::create_directories(output_path.parent_path());
    FLAC__StreamEncoder* encoder = FLAC__stream_encoder_new();
    if (encoder == nullptr)
        throw std::runtime_error("FLAC__stream_encoder_new failed");

    auto cleanup = [&encoder]()
    {
        if (encoder != nullptr)
        {
            FLAC__stream_encoder_delete(encoder);
            encoder = nullptr;
        }
    };

    if (!FLAC__stream_encoder_set_channels(encoder, channels) || !FLAC__stream_encoder_set_bits_per_sample(encoder, bits_per_sample) ||
        !FLAC__stream_encoder_set_sample_rate(encoder, sample_rate) || !FLAC__stream_encoder_set_compression_level(encoder, 5))
    {
        cleanup();
        throw std::runtime_error("failed to configure FLAC encoder");
    }

    const FLAC__StreamEncoderInitStatus init_status = FLAC__stream_encoder_init_file(encoder, output_path.c_str(), nullptr, nullptr);
    if (init_status != FLAC__STREAM_ENCODER_INIT_STATUS_OK)
    {
        const std::string msg = FLAC__StreamEncoderInitStatusString[init_status] ? FLAC__StreamEncoderInitStatusString[init_status]
                                                                                 : "unknown";
        cleanup();
        throw std::runtime_error("FLAC encoder init failed: " + msg);
    }

    std::vector<FLAC__int32> interleaved(static_cast<size_t>(frames) * channels);
    const int32_t amplitude = (1 << (bits_per_sample - 2)) - 1;
    for (uint32_t frame = 0; frame < frames; ++frame)
    {
        const int32_t sample = ((frame / 96U) % 2U == 0U) ? amplitude : -amplitude;
        for (uint32_t channel = 0; channel < channels; ++channel)
            interleaved[static_cast<size_t>(frame) * channels + channel] = sample;
    }

    if (!FLAC__stream_encoder_process_interleaved(encoder, interleaved.data(), frames))
    {
        cleanup();
        throw std::runtime_error("FLAC encoder failed while processing samples");
    }
    if (!FLAC__stream_encoder_finish(encoder))
    {
        cleanup();
        throw std::runtime_error("FLAC encoder finish failed");
    }
    cleanup();

    return output_path;
#else
    std::ignore = output_path;
    std::ignore = sample_rate;
    std::ignore = channels;
    std::ignore = bits_per_sample;
    std::ignore = frames;
    throw std::runtime_error("FLAC support is not enabled in this build");
#endif
}

} // namespace integration_test
