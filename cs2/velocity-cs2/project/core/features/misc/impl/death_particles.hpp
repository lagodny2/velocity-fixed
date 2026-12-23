#pragma once
#include <cstdint>

namespace xdraw { struct draw_list; }
namespace features::misc::death_particles {
	void spawn( std::uintptr_t victim, int type );
	void update( );
	void render( xdraw::draw_list& draw_list );
	void reset( );
}
