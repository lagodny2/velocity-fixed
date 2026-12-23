#pragma once
#include <cstddef>
#include <cstdint>

namespace memory {
constexpr bool readable_user_range( std::uintptr_t address, std::size_t size )
{
	constexpr std::uintptr_t end = 0x7fffffffffffULL;
	return size && address >= 0x10000ULL && address < end && size <= end - address;
}

// Every field is copied through a guarded reader. Once any read fails, the
// snapshot is rejected and no further pointer in that chain is followed.
template <typename Reader>
struct checked_snapshot {
	Reader reader{};
	bool valid{true};
	template <typename T> T read( std::uintptr_t address )
	{
		if ( !valid ) return {};
		if ( !readable_user_range( address, sizeof(T) ) ) { valid = false; return {}; }
		const auto value = reader.template operator()<T>( address );
		if ( !value ) { valid = false; return {}; }
		return *value;
	}
};
}
