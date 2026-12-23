#pragma once
#include <cstdint>

namespace input_policy {
struct command_pass {
	std::uintptr_t controller{}, pawn{};
	std::int64_t number{};
	bool valid{};
	bool repeated( std::uintptr_t owner, std::uintptr_t player, std::int64_t command ) const
	{
		return valid && command > 0 && owner == controller && player == pawn && command == number;
	}
    bool preserve_output(bool overwrite, bool foreground, bool menu_open, std::uintptr_t owner, std::uintptr_t player, std::int64_t command) const {
        return overwrite && foreground && !menu_open && repeated(owner, player, command);
    }
    void complete( std::uintptr_t owner, std::uintptr_t player, std::int64_t command )
	{
		controller = owner; pawn = player; number = command; valid = command > 0;
	}
	void reset( ) { valid = false; }
};
}
