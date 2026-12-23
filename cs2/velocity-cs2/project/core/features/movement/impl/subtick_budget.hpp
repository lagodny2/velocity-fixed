#pragma once

namespace features::movement::detail {

// Conservative local policy while bhop owns two timed button events.
// This does not describe the engine's protocol limit.
constexpr int movement_subtick_count( bool bhop, int existing, int preferred, bool needs_initial_move )
{
	if ( existing < 0 || preferred <= 0 ) return 0;
	if ( !bhop ) return preferred;
	const int available = 16 - 2 - ( needs_initial_move ? 1 : 0 ) - existing;
	return available <= 0 ? 0 : ( preferred < available ? preferred : available );
}

}
