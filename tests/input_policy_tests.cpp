#include <array>
#include <cassert>
#include <cstdio>
#include "../cs2/velocity-cs2/project/utilities/input_policy.hpp"
#include "../cs2/velocity-cs2/project/utilities/command_pass.hpp"
#include "../cs2/velocity-cs2/project/core/features/movement/impl/subtick_budget.hpp"

struct bits {
	unsigned value{};
	bool test( unsigned mask ) const { return ( value & mask ) != 0; }
};
struct step {
	bits m_has_bits;
	float forward{}, left{};
	float analog_forward_delta( ) const { return forward; }
	float analog_left_delta( ) const { return left; }
};
struct list {
	struct rep { std::array<int*, 32> elements{}; } storage;
	rep* m_rep = &storage;
	int count{};
	int size( ) const { return count; }
};

int main( )
{
	input_policy::command_pass pass{};
	assert( !pass.repeated( 10, 20, 100 ) );
	pass.complete( 10, 20, 100 );
	assert( pass.repeated( 10, 20, 100 ) );
	assert( !pass.repeated( 10, 20, 101 ) );
	assert( !pass.repeated( 11, 20, 100 ) );
	assert( !pass.repeated( 10, 21, 100 ) );
	assert( !pass.repeated( 10, 20, 0 ) );
	pass.reset( );
	assert( !pass.repeated( 10, 20, 100 ) );
	using features::movement::detail::movement_subtick_count;
	assert( movement_subtick_count( true, 0, 32, false ) == 14 );
	assert( movement_subtick_count( true, 0, 16, true ) == 13 );
	assert( movement_subtick_count( true, 13, 16, true ) == 0 );
	assert( movement_subtick_count( false, 0, 32, false ) == 32 );
	assert( movement_subtick_count( true, -1, 16, false ) == 0 );
	for ( int existing = 0; existing < 40; ++existing )
		for ( int preferred = 0; preferred <= 32; ++preferred )
			for ( bool baseline : { false, true } )
			{
				const int n = movement_subtick_count( true, existing, preferred, baseline );
				assert( n >= 0 && n <= preferred );
				if ( n ) assert( existing + n + 2 + int( baseline ) <= 16 );
			}
	// Button events and yaw-only events must not suppress the initial movement.
	assert( !input_policy::changes_movement( step{ { 0x7 }, 0, 0 } ) );
	assert( !input_policy::changes_movement( step{ { 0x5b }, 0, 0 } ) );
	assert( input_policy::changes_movement( step{ { 0x18 }, 0, 0 } ) );
	assert( input_policy::changes_movement( step{ { 0x58 }, 0.25f, 0 } ) );
	assert( input_policy::changes_movement( step{ { 0x58 }, 0, -0.5f } ) );
	assert( !input_policy::changes_movement( step{ { 0x40 }, 0, 0 } ) );

	// Moving the baseline to the front must preserve event identity and order.
	for ( int n = 0; n <= 32; ++n )
	{
		list moves{};
		std::array<int, 32> payload{};
		moves.count = n;
		for ( int i = 0; i < 32; ++i )
		{
			payload[i] = 100 + i;
			moves.storage.elements[i] = &payload[i];
		}
		input_policy::prepend_last( moves );
		assert( moves.count == n );
		if ( n ) assert( moves.storage.elements[0] == &payload[n - 1] );
		for ( int i = 1; i < n; ++i ) assert( moves.storage.elements[i] == &payload[i - 1] );
		for ( int i = 0; i < 32; ++i ) assert( payload[i] == 100 + i );
		for ( int i = n; i < 32; ++i ) assert( moves.storage.elements[i] == &payload[i] );
	}
    // Native overwrite must be intercepted before it can destroy feature output.
    input_policy::command_pass completed;
    completed.complete(0x10000, 0x20000, 77);
    assert(completed.preserve_output(true, true, false, 0x10000, 0x20000, 77));
    assert(!completed.preserve_output(true, true, false, 0x10000, 0x20000, 78));
    assert(!completed.preserve_output(false, true, false, 0x10000, 0x20000, 77));
    assert(!completed.preserve_output(true, false, false, 0x10000, 0x20000, 77));
    assert(!completed.preserve_output(true, true, true, 0x10000, 0x20000, 77));
    // Reproduce a native overwrite of finalized attack/jump state.
    unsigned output = 3;
    if (!completed.preserve_output(true, true, false, 0x10000, 0x20000, 77)) output = 0;
    assert(output == 3);

	std::puts( "PASS: event budgets, movement detection, baseline ordering and ownership" );
}
