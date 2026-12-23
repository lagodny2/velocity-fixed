#pragma once
#include <cstdint>
#include <cmath>
#include <type_traits>
#include <utility>
#include <external/darkside_movement/command_movement.hpp>

namespace bhop_policy {

// Replaying a command must make the same decision; only predicted airborne
// landings use this policy, and the feature is disabled by default.
constexpr bool skip_legit_landing( std::uint32_t command )
{
	command ^= command >> 16;
	command *= 0x7feb352du;
	command ^= command >> 15;
	command *= 0x846ca68bu;
	command ^= command >> 16;
	return command % 100u < 15u;
}

template <typename List>
bool retain_jump_events( List& list )
{
	const int count = list.size( );
	if ( count < 0 || count > 256 || ( count && ( !list.m_rep ||
		count > list.m_rep->allocated_size || count > list.m_total_size ) ) ) return false;
	int retained = 0;
	for ( int i = 0; i < count; ++i )
	{
		auto* step = list.mutable_at( i );
		if ( !step || !( step->button( ) & ( 1ull << 1 ) ) ||
			!std::isfinite( step->when( ) ) || step->when( ) < 0.0f || step->when( ) >= 1.0f ) continue;
		step->set_button( 1ull << 1 );
		step->m_has_bits.clear( 0x78u );
		step->m_analog_forward_delta = step->m_analog_left_delta = 0.0f;
		step->m_pitch_delta = step->m_yaw_delta = 0.0f;
		const auto entry = list.m_rep->elements[retained];
		list.m_rep->elements[retained] = list.m_rep->elements[i];
		list.m_rep->elements[i] = entry;
		++retained;
	}
	list.m_current_size = retained;
	return true;
}

template <typename RawStep>
struct step_adapter
{
	RawStep* raw{};
	auto button( ) const { return raw->button( ); }
	void set_button( std::uint64_t value ) { raw->set_button( value ); }
	void clear_button( ) { raw->set_button( 0 ); raw->m_has_bits.clear( 1u ); }
	void clear_pressed( ) { raw->m_pressed = false; raw->m_has_bits.clear( 2u ); }
};

template <typename RawCommand>
struct command_adapter
{
	using raw_base = std::remove_pointer_t<decltype( std::declval<RawCommand&>( ).csgo_user_cmd.mutable_base( ) )>;
	using raw_step = std::remove_pointer_t<decltype( std::declval<raw_base&>( ).mutable_subtick_moves( 0 ) )>;
	struct base_adapter
	{
		raw_base* raw{};
		step_adapter<raw_step> step{};
		int subtick_moves_size( ) const { return raw->subtick_moves_size( ); }
		auto* mutable_subtick_moves( int index ) { step.raw = raw->mutable_subtick_moves( index ); return &step; }
	};
	struct pb_adapter
	{
		RawCommand& raw;
		base_adapter base{};
		bool has_base( ) const { return raw.csgo_user_cmd.has_base( ); }
		auto* mutable_base( ) { base.raw = raw.csgo_user_cmd.mutable_base( ); return base.raw ? &base : nullptr; }
	} pb;
	using mask = std::remove_reference_t<decltype( std::declval<RawCommand&>( ).buttons.value )>;
	struct buttons_adapter { mask& m_button_state; mask& m_button_state2; mask& m_button_state3; } m_button_state;
	explicit command_adapter( RawCommand& raw ) : pb{ raw },
		m_button_state{ raw.buttons.value, raw.buttons.value_changed, raw.buttons.value_scroll } {}
};

// Invoke the copied source directly; only field names and protobuf methods are bridged.
template <typename Command>
bool apply( Command& command, bool grounded, bool jump_held )
{
	command_adapter<Command> view{ command };
	return command_movement::bunnyhop( view, grounded, jump_held );
}

}
