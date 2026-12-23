#pragma once
#include <utilities/command_pass.hpp>
#include <utilities/proto/proto.hpp>
#include <optional>
#include <vector>

namespace input_policy {
// Own values, never protobuf pointers: native input may rebuild the arena.
template<class T> struct message_value {
    std::optional<T> value;
    void capture(const T* p) { if (p) value = *p; else value.reset(); }
    bool compatible(const T* p) const { return !value || p; }
    void restore(T* p) const { if (value && p) *p = *value; }
};

struct history_output {
    proto::input_history_entry scalar{};
    message_value<proto::msg_qangle> view, target_angle;
    message_value<proto::interpolation_info_cl> client_interp;
    message_value<proto::interpolation_info> server0, server1, player;
    message_value<proto::msg_vector> shoot, target_head, target_position;

    void capture(proto::input_history_entry& e) {
        scalar = e;
        // Do not retain native addresses, even in otherwise unused fields.
        scalar.m_view_angles = nullptr; scalar.m_cl_interp = nullptr;
        scalar.m_sv_interp0 = scalar.m_sv_interp1 = scalar.m_player_interp = nullptr;
        scalar.m_shoot_position = scalar.m_target_head_pos_check = scalar.m_target_abs_pos_check = nullptr;
        scalar.m_target_abs_ang_check = nullptr;
        view.capture(e.view_angles()); client_interp.capture(e.cl_interp());
        server0.capture(e.sv_interp0()); server1.capture(e.sv_interp1()); player.capture(e.player_interp());
        shoot.capture(e.shoot_position()); target_head.capture(e.target_head_pos_check());
        target_position.capture(e.target_abs_pos_check()); target_angle.capture(e.target_abs_ang_check());
    }
    bool compatible(proto::input_history_entry& e) const {
        return view.compatible(e.view_angles()) && client_interp.compatible(e.cl_interp()) &&
            server0.compatible(e.sv_interp0()) && server1.compatible(e.sv_interp1()) &&
            player.compatible(e.player_interp()) && shoot.compatible(e.shoot_position()) &&
            target_head.compatible(e.target_head_pos_check()) && target_position.compatible(e.target_abs_pos_check()) &&
            target_angle.compatible(e.target_abs_ang_check());
    }
    void restore(proto::input_history_entry& e) const {
        view.restore(e.mutable_view_angles()); client_interp.restore(e.mutable_cl_interp());
        server0.restore(e.mutable_sv_interp0()); server1.restore(e.mutable_sv_interp1()); player.restore(e.mutable_player_interp());
        shoot.restore(e.mutable_shoot_position()); target_head.restore(e.mutable_target_head_pos_check());
        target_position.restore(e.mutable_target_abs_pos_check()); target_angle.restore(e.mutable_target_abs_ang_check());
        e.m_has_bits = scalar.m_has_bits;
        e.m_cached_size = 0;
        e.m_render_tick_count = scalar.m_render_tick_count;
        e.m_render_tick_fraction = scalar.m_render_tick_fraction;
        e.m_player_tick_count = scalar.m_player_tick_count;
        e.m_player_tick_fraction = scalar.m_player_tick_fraction;
        e.m_frame_number = scalar.m_frame_number;
        e.m_target_ent_index = scalar.m_target_ent_index;
    }
};

class command_output {
    command_pass identity;
    std::uint64_t held{}, changed{}, scroll{};
    float forward{}, left{}, up{};
    int selection{}, attack1{}, attack2{};
    message_value<proto::msg_qangle> angles;
    std::vector<proto::subtick_move_step> steps;
    std::vector<history_output> history;
public:
    void reset() { identity.reset(); }

    template<class Cmd> void capture(Cmd& cmd, std::uintptr_t owner, std::uintptr_t pawn) {
        reset();
        auto* base = cmd.csgo_user_cmd.mutable_base();
        const int count = cmd.csgo_user_cmd.input_history_size();
        if (!base || count < 0 || count > 128 || base->subtick_moves_size() < 0 || base->subtick_moves_size() > 64) return;
        held = cmd.buttons.value; changed = cmd.buttons.value_changed; scroll = cmd.buttons.value_scroll;
        forward = base->forwardmove(); left = base->leftmove(); up = base->upmove();
        selection = base->weaponselect(); angles.capture(base->viewangles());
        attack1 = cmd.csgo_user_cmd.attack1_start_history_index();
        attack2 = cmd.csgo_user_cmd.attack2_start_history_index();
        steps.clear(); history.clear();
        for (int i = 0; i < base->subtick_moves_size(); ++i) {
            auto* step = base->mutable_subtick_moves(i);
            if (!step) return;
            steps.push_back(*step);
        }
        for (int i = 0; i < count; ++i) {
            auto* entry = cmd.csgo_user_cmd.mutable_input_history(i);
            if (!entry) return;
            history.emplace_back(); history.back().capture(*entry);
        }
        identity.complete(owner, pawn, cmd.command_number);
    }

    template<class Cmd, class Allocate> bool restore(Cmd& cmd, std::uintptr_t owner, std::uintptr_t pawn, Allocate allocate) const {
        if (!identity.repeated(owner, pawn, cmd.command_number)) return false;
        auto* base = cmd.csgo_user_cmd.mutable_base();
        // A weapon selection is fresh native input, even within the same command.
        if (!base || selection != base->weaponselect() || !angles.compatible(base->viewangles()) ||
            cmd.csgo_user_cmd.input_history_size() != static_cast<int>(history.size())) return false;
        for (std::size_t i = 0; i < history.size(); ++i) {
            auto* e = cmd.csgo_user_cmd.mutable_input_history(static_cast<int>(i));
            if (!e || !history[i].compatible(*e)) return false;
        }
        auto* list = base->mutable_subtick_moves();
        list->clear();
        for (const auto& saved : steps) {
            auto* step = allocate(list);
            if (!step) { list->clear(); return false; }
            *step = saved;
        }
        for (std::size_t i = 0; i < history.size(); ++i)
            history[i].restore(*cmd.csgo_user_cmd.mutable_input_history(static_cast<int>(i)));
        angles.restore(base->mutable_viewangles());
        base->set_forwardmove(forward); base->set_leftmove(left); base->set_upmove(up);
        cmd.buttons.value = held; cmd.buttons.value_changed = changed; cmd.buttons.value_scroll = scroll;
        cmd.csgo_user_cmd.set_attack1_start_history_index(attack1);
        cmd.csgo_user_cmd.set_attack2_start_history_index(attack2);
        return true;
    }
};
}
