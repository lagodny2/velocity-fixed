bool c_movement::bunnyhop(c_user_cmd* cmd, bool jump_held) {
    if (!g_cfg->misc.m_bunny_hop || !cmd || !cmd->pb.has_base() || !g_ctx->m_local_pawn) return false;
    auto* pawn = g_ctx->m_local_pawn;
    if (!pawn->is_alive() || pawn->m_actual_move_type() != movetype_walk || pawn->m_water_level() >= 0.5f)
        return false;
    return command_movement::bunnyhop(*cmd, (pawn->m_flags() & FL_ONGROUND) != 0, jump_held);
}

