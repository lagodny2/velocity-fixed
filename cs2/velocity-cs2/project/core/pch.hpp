#pragma once
#include <pch/pch.hpp>
#include <core/settings.hpp>
#include <core/rendering/rendering.hpp>
namespace rendering {
inline xdraw::color hud_accent() { return settings::g_misc.m_hud_accent.color.value; }
}
