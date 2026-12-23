#include <pch/pch.hpp>
#include <core/settings.hpp>
#include <core/systems/systems.hpp>
#include <utilities/memory/memory.hpp>
#include <protection/game_addresses.hpp>
#include "clantag.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>
#pragma comment(lib, "windowsapp.lib")

namespace features::misc::clantag {
namespace {
char tag_buffer[64]{};
std::uintptr_t tracked_controller{}, server_tag{};
std::string written, key;
std::size_t phase{};
double next_step{};
std::mutex media_mutex;
std::string media_title;
std::thread media_worker;
std::atomic_bool media_stop{}, media_enabled{};

std::vector<std::string> glyphs(const std::string& text)
{
    std::vector<std::string> result;
    for (std::size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        std::size_t len = c < 0x80 ? 1 : (c >= 0xc2 && c <= 0xdf ? 2 : (c >= 0xe0 && c <= 0xef ? 3 : (c >= 0xf0 && c <= 0xf4 ? 4 : 0)));
        if (!len || i + len > text.size()) { ++i; continue; }
        bool valid = true;
        unsigned codepoint = len == 1 ? c : (c & (0x7fu >> len));
        for (std::size_t j = 1; j < len; ++j) {
            const auto part = static_cast<unsigned char>(text[i+j]);
            if ((part & 0xc0) != 0x80) { valid = false; break; }
            codepoint = (codepoint << 6) | (part & 0x3f);
        }
        static constexpr unsigned minimum[]{0, 0, 0x80, 0x800, 0x10000};
        valid = valid && codepoint >= minimum[len] && codepoint <= 0x10ffff &&
            !(codepoint >= 0xd800 && codepoint <= 0xdfff) &&
            !(codepoint < 0x20 || (codepoint >= 0x7f && codepoint <= 0x9f));
        if (valid) { result.push_back(text.substr(i, len)); i += len; }
        else ++i;
    }
    return result;
}

std::string join(const std::vector<std::string>& parts, std::size_t start, std::size_t count)
{
    std::string result;
    for (std::size_t i = 0; i < count && !parts.empty(); ++i) {
        const auto& part = parts[(start+i) % parts.size()];
        if (result.size() + part.size() > 15) break;
        result += part;
    }
    return result;
}

void media_loop()
{
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        using namespace winrt::Windows::Media::Control;
        auto manager_op = GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
        if (manager_op.wait_for(std::chrono::seconds(2)) != winrt::Windows::Foundation::AsyncStatus::Completed) {
            manager_op.Cancel(); manager_op = nullptr; winrt::uninit_apartment(); return;
        }
        auto manager = manager_op.GetResults();
        while (!media_stop.load()) {
            std::string title;
            if (media_enabled.load()) {
                try {
                    auto session = manager.GetCurrentSession();
                    if (session && session.GetPlaybackInfo() && session.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing) {
                        auto op = session.TryGetMediaPropertiesAsync();
                        if (op.wait_for(std::chrono::seconds(2)) == winrt::Windows::Foundation::AsyncStatus::Completed) {
                            auto props = op.GetResults();
                            if (props) {
                                title = winrt::to_string(props.Title());
                                const auto artist = winrt::to_string(props.Artist());
                                if (!artist.empty()) title += " - " + artist;
                            }
                        } else op.Cancel();
                    }
                } catch (...) { }
            }
            { std::lock_guard lock(media_mutex); media_title = std::move(title); }
            for (int i=0; i<10 && !media_stop.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        manager = nullptr;
        manager_op = nullptr;
        winrt::uninit_apartment();
    } catch (...) { }
}

std::string next_tag()
{
    const auto& cfg = settings::g_misc.m_name_changer;
    const auto mode = std::clamp(cfg.clantag_animation.value, 0, 4);
    const float speed = std::isfinite(cfg.clantag_speed.value) ? std::clamp(cfg.clantag_speed.value, 0.1f, 10.0f) : 1.0f;
    const float hold = std::isfinite(cfg.clantag_hold.value) ? std::clamp(cfg.clantag_hold.value, speed, 10.0f) : 2.0f;
    std::string text = cfg.clantag_text.value.empty() ? "velocity" : cfg.clantag_text.value;
    media_enabled = mode == 4;
    if (mode == 4) {
        if (!media_worker.joinable()) { try { media_stop = false; media_worker = std::thread(media_loop); } catch (...) {} }
        std::lock_guard lock(media_mutex);
        if (!media_title.empty()) text = media_title;
    }
    const auto identity = std::to_string(mode) + "\n" + text + "\n" + cfg.clantag_frames.value;
    const auto now = static_cast<double>(GetTickCount64()) / 1000.0;
    const bool reset = identity != key;
    if (reset) { key = identity; phase = 0; next_step = now + speed; }
    auto parts = glyphs(text);
    if (parts.empty()) parts = glyphs("velocity");
    if (mode == 0) return join(parts, 0, parts.size());
    if (mode == 3) {
        std::vector<std::pair<std::string,float>> frames;
        std::string token;
        const auto input = cfg.clantag_frames.value + ",";
        for (char c : input) {
            if (c != ',' && c != '\n') { if (c != '\r') token += c; continue; }
            const auto bar = token.rfind('|');
            float delay = speed;
            if (bar != std::string::npos) { char* end{}; const float v = std::strtof(token.c_str()+bar+1, &end); if (end != token.c_str()+bar+1 && std::isfinite(v)) delay = std::clamp(v, 0.1f, 10.0f); token.resize(bar); }
            const auto g = glyphs(token); auto frame = join(g, 0, g.size());
            if (!frame.empty()) frames.emplace_back(std::move(frame), delay);
            token.clear();
        }
        if (frames.empty()) return join(parts, 0, parts.size());
        phase %= frames.size();
        if (reset) next_step = now + frames[phase].second;
        if (now >= next_step) { phase = (phase+1) % frames.size(); next_step = now + frames[phase].second; }
        return frames[phase].first;
    }
    if (mode == 1) {
        const auto visible = glyphs(join(parts, 0, parts.size()));
        const auto count = visible.size();
        const auto total = count * 2 + 2;
        phase %= total;
        if (now >= next_step) { phase = (phase+1)%total; next_step = now + (phase == count ? hold : speed); }
        if (phase < count) return join(visible, 0, phase+1);
        if (phase == count) return join(visible, 0, count);
        const auto removed = phase-count;
        return removed <= count ? join(visible, removed, count-removed) : std::string{};
    }
    if (mode == 4 && join(parts, 0, parts.size()).size() == text.size()) return text;
    phase %= parts.size();
    if (now >= next_step) { phase = (phase+1)%parts.size(); next_step = now + speed; }
    return join(parts, phase, parts.size());
}

void rebuild(std::uintptr_t fn, std::uintptr_t controller)
{
    __try { memory::call<void>(fn, controller); } __except(EXCEPTION_EXECUTE_HANDLER) { }
}

void restore(std::uintptr_t local)
{
    const auto offset = SCHEMA("CCSPlayerController", "m_szClan"_hash);
    const auto fn = PATTERN(patterns::clantag_rebuild);
    if (tracked_controller && local == tracked_controller && offset &&
        memory::safe_read<std::uintptr_t>(local+offset).value_or(0) == reinterpret_cast<std::uintptr_t>(tag_buffer)) {
        if (memory::safe_write<std::uintptr_t>(local+offset, server_tag) && fn) rebuild(fn,local);
    }
    tracked_controller = 0; server_tag = 0; written.clear();
}
}

void update()
{
    const auto local = systems::g_local.get();
    const auto& cfg = settings::g_misc.m_name_changer;
    if (!cfg.clantag.value || !local.controller) { media_enabled = false; restore(local.controller); return; }
    const auto offset = SCHEMA("CCSPlayerController", "m_szClan"_hash);
    const auto fn = PATTERN(patterns::clantag_rebuild);
    if (!offset || !fn) return;
    if (tracked_controller != local.controller) { tracked_controller = local.controller; server_tag = 0; written.clear(); }
    const auto old = memory::safe_read<std::uintptr_t>(local.controller+offset);
    if (!old) return;
    const bool changed_by_game = *old != reinterpret_cast<std::uintptr_t>(tag_buffer);
    if (changed_by_game) server_tag = *old;
    const auto tag = next_tag();
    if (!changed_by_game && tag == written) return;
    strncpy_s(tag_buffer, tag.c_str(), _TRUNCATE);
    if (memory::safe_write<std::uintptr_t>(local.controller+offset, reinterpret_cast<std::uintptr_t>(tag_buffer))) {
        written = tag;
        rebuild(fn, local.controller);
    }
}

void shutdown()
{
    media_enabled = false; media_stop = true;
    if (media_worker.joinable()) media_worker.join();
    restore(systems::g_local.get().controller);
}
}
