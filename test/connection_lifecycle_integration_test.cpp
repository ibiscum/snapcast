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

#include "integration_test_utils.hpp"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

using namespace std::chrono_literals;

namespace
{

#ifdef _WIN32
TEST_CASE("Connection lifecycle integration requires POSIX runtime")
{
    SKIP("Integration test is supported on POSIX test runners only");
}
#else

void writeServerConfig(const std::filesystem::path& config_path, const std::filesystem::path& data_dir, uint16_t http_port, uint16_t stream_port,
                       const std::filesystem::path& fifo_path)
{
    std::ofstream out(config_path);
    REQUIRE(out.is_open());
    out << "[server]\n";
    out << "threads = 4\n";
    out << "datadir = " << data_dir.string() << "\n";
    out << "mdns_enabled = false\n";
    out << "[http]\n";
    out << "bind_to_address = 127.0.0.1\n";
    out << "port = " << http_port << "\n";
    out << "[tcp-control]\n";
    out << "enabled = false\n";
    out << "[tcp-streaming]\n";
    out << "port = " << stream_port << "\n";
    out << "[stream]\n";
    out << "source = pipe://" << fifo_path.string() << "?name=it-flac&sampleformat=48000:16:2&codec=flac&chunk_ms=20\n";
}

void writePcmFixture(const std::filesystem::path& output_path, size_t frames)
{
    std::ofstream out(output_path, std::ios::binary);
    REQUIRE(out.is_open());
    for (size_t idx = 0; idx < frames; ++idx)
    {
        const int16_t v = static_cast<int16_t>((idx * 97U) % 32000U);
        out.write(reinterpret_cast<const char*>(&v), sizeof(v));
        const int16_t iv = static_cast<int16_t>(-v);
        out.write(reinterpret_cast<const char*>(&iv), sizeof(iv));
    }
}

void feedFifoRepeatedly(const std::filesystem::path& fifo_path, const std::filesystem::path& pcm_path)
{
    std::ifstream in(pcm_path, std::ios::binary);
    REQUIRE(in.is_open());
    const std::vector<char> pcm((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    REQUIRE_FALSE(pcm.empty());

    std::ofstream fifo(fifo_path, std::ios::binary);
    REQUIRE(fifo.is_open());
    for (int i = 0; i < 80; ++i)
        fifo.write(pcm.data(), static_cast<std::streamsize>(pcm.size()));
}

TEST_CASE("Connection lifecycle skeleton covers setup teardown and key state transitions")
{
    const auto snapserver = integration_test::resolveSiblingBinary("snapserver", "SNAPCAST_SERVER_BIN");
    const auto snapclient = integration_test::resolveSiblingBinary("snapclient", "SNAPCAST_CLIENT_BIN");
    if (!std::filesystem::exists(snapserver))
        SKIP("snapserver binary not found at " + snapserver.string());
    if (!std::filesystem::exists(snapclient))
        SKIP("snapclient binary not found at " + snapclient.string());

    const auto root = std::filesystem::temp_directory_path() / ("snapcast-connection-lifecycle-" + integration_test::tempPathSuffix());
    REQUIRE(std::filesystem::create_directories(root));

    const auto server_config = root / "snapserver.conf";
    const auto server_log = root / "snapserver.log";
    const auto client_log = root / "snapclient.log";
    const auto pcm_fixture = root / "fixture.pcm";
    const auto flac_fixture = root / "fixture.flac";
    const auto fifo_path = root / "input.fifo";
    const uint16_t http_port = integration_test::freePort();
    const uint16_t stream_port = integration_test::freePort();

    writePcmFixture(pcm_fixture, 48000U / 2U);
#ifndef HAS_FLAC
    SKIP("FLAC support is not enabled in this build/runtime");
#endif
    REQUIRE_NOTHROW(integration_test::generateFlacFixtureOnDemand(flac_fixture));
    CHECK(std::filesystem::exists(flac_fixture));
    CHECK(std::filesystem::file_size(flac_fixture) > 1024);

    REQUIRE(::mkfifo(fifo_path.c_str(), 0644) == 0);
    writeServerConfig(server_config, root, http_port, stream_port, fifo_path);

    integration_test::ChildProcess server(snapserver, {"--config", server_config.string()}, server_log);
    REQUIRE_NOTHROW(integration_test::waitForStatusEndpoint(http_port, server));

    integration_test::ChildProcess client(
        snapclient,
        {"tcp://127.0.0.1:" + std::to_string(stream_port), "--player", "file:filename=" + (root / "out.pcm").string() + ",mode=w", "--logsink", "stderr"},
        client_log);

    SECTION("setup transitions")
    {
        CHECK(integration_test::waitForAnyClientConnectionState(http_port, true));

        std::thread feeder(feedFifoRepeatedly, fifo_path, pcm_fixture);
        CHECK(integration_test::waitForStreamState(http_port, "it-flac", "playing"));
        feeder.join();
    }

    SECTION("client teardown transition")
    {
        CHECK(integration_test::waitForAnyClientConnectionState(http_port, true));
        REQUIRE(client.terminate() >= 0);
        CHECK(integration_test::waitForAnyClientConnectionState(http_port, false));
    }

    SECTION("server teardown transition")
    {
        CHECK(integration_test::waitForAnyClientConnectionState(http_port, true));
        REQUIRE(server.terminate() >= 0);
        std::this_thread::sleep_for(500ms);
        CHECK_FALSE(integration_test::processAlive(server.pid()));
    }

    (void)client.terminate();
    (void)server.terminate();
    std::filesystem::remove_all(root);
}

#endif

} // namespace
