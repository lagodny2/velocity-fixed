#include <pch/pch.hpp>
#include <core/settings.hpp>
#include <core/rendering/rendering.hpp>
#include <utilities/logging/logging.hpp>
#include "discord_presence.hpp"
#include <atomic>
#include <chrono>
#include <ctime>
#include <mutex>
#include <thread>

namespace features::misc::discord_presence {
namespace {
constexpr const char* client_id = "1554733253632720926";
constexpr const char* default_image = "https://raw.githubusercontent.com/gumballpanties-sudo/botox-assets/main/misc/KDUzwZf.png";
struct state { bool enabled{}; std::string map, image; };
std::mutex state_mutex;
std::mutex lifecycle_mutex;
state current;
std::thread worker;
std::atomic_bool stopping{};
std::atomic_bool shutdown_started{};

bool send(HANDLE pipe, std::uint32_t op, const std::string& payload)
{
    if (payload.size() > 65536) return false;
    std::uint32_t header[2]{op, static_cast<std::uint32_t>(payload.size())};
    std::string frame(reinterpret_cast<const char*>(header), sizeof(header));
    frame += payload;
    DWORD written{};
    return WriteFile(pipe, frame.data(), static_cast<DWORD>(frame.size()), &written, nullptr)
        && written == frame.size();
}

void run()
{
    HANDLE pipe = INVALID_HANDLE_VALUE;
    const auto started = static_cast<std::int64_t>(std::time(nullptr));
    std::string sent;
    bool ready = false;
    int retry = 0;
    std::uint64_t nonce = 0;
    const auto close = [&] { if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe); pipe = INVALID_HANDLE_VALUE; ready = false; sent.clear(); };
    try { while (!stopping.load()) {
        state value;
        { std::lock_guard lock(state_mutex); value = current; }
        if (!value.enabled) { close(); retry = 0; }
        else if (pipe == INVALID_HANDLE_VALUE) {
            if (--retry <= 0) {
                retry = 15;
                for (int i = 0; i < 10 && pipe == INVALID_HANDLE_VALUE; ++i) {
                    const auto path = std::string("\\\\.\\pipe\\discord-ipc-") + std::to_string(i);
                    pipe = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
                }
                if (pipe != INVALID_HANDLE_VALUE && !send(pipe, 0, nlohmann::json{{"v",1},{"client_id",client_id}}.dump())) close();
            }
        } else {
            for (;;) {
                std::uint32_t header[2]{}; DWORD peeked{}, available{}, read{};
                if (!PeekNamedPipe(pipe, header, sizeof(header), &peeked, &available, nullptr)) { close(); break; }
                if (peeked < sizeof(header)) break;
                if (header[1] > 65536) { close(); break; }
                if (available < sizeof(header) + header[1]) break;
                if (!ReadFile(pipe, header, sizeof(header), &read, nullptr) || read != sizeof(header)) { close(); break; }
                std::string body(header[1], '\0');
                if (!body.empty() && (!ReadFile(pipe, body.data(), header[1], &read, nullptr) || read != header[1])) { close(); break; }
                if (header[0] == 1) ready = true;
                else if (header[0] == 3 && !send(pipe, 4, body)) { close(); break; }
                else if (header[0] == 2) { close(); break; }
            }
            if (ready && pipe != INVALID_HANDLE_VALUE) {
                nlohmann::json activity = {{"details", value.map.empty() ? "in menu" : "playing on " + value.map},
                    {"timestamps", {{"start", started}}}, {"assets", {{"large_image", value.image.empty() ? default_image : value.image}, {"large_text", "botox"}}}};
                const auto fingerprint = activity.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
                if (fingerprint != sent) {
                    nlohmann::json msg = {{"cmd","SET_ACTIVITY"},{"args",{{"pid",GetCurrentProcessId()},{"activity",activity}}},{"nonce",std::to_string(++nonce)}};
                    if (send(pipe, 1, msg.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))) sent = fingerprint; else close();
                }
            }
        }
        for (int i = 0; i < 4 && !stopping.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(250));
    } } catch (const std::exception& error) {
        logging::console::print("[discord-rpc] worker stopped: {}", error.what());
    } catch (...) {
        logging::console::print("[discord-rpc] worker stopped unexpectedly");
    }
    close();
}
}

void update()
{
    if (shutdown_started.load()) return;
    const auto& cfg = settings::g_misc.m_discord_presence;
    { std::lock_guard lock(state_mutex); current = {cfg.enabled.value, rendering::widgets::s_map_name, cfg.image.value}; }
    if (cfg.enabled.value) {
        std::lock_guard lock(lifecycle_mutex);
        if (!shutdown_started.load() && !worker.joinable()) {
            try { stopping = false; worker = std::thread(run); }
            catch (const std::exception& error) { logging::console::print("[discord-rpc] cannot start: {}", error.what()); }
        }
    }
}

void shutdown()
{
    shutdown_started = true;
    std::lock_guard lock(lifecycle_mutex);
    stopping = true;
    if (worker.joinable()) worker.join();
}
}
