#pragma once
#include <atomic>
#include <cstdint>

namespace memory {
template <typename T>
struct retrying_pointer {
	std::atomic<T*> pointer{nullptr};
	std::atomic<std::uint64_t> next_retry{0};
	template <typename Resolve> T* get( std::uint64_t now, Resolve resolve )
	{
		if ( auto* value = pointer.load(std::memory_order_acquire) ) return value;
		auto due = next_retry.load(std::memory_order_relaxed);
		if ( now >= due && next_retry.compare_exchange_strong(due, now + 1000, std::memory_order_relaxed) )
		{
			if ( auto* value = resolve() ) pointer.store(value, std::memory_order_release);
		}
		return pointer.load(std::memory_order_acquire);
	}
	void invalidate( ) { pointer.store(nullptr, std::memory_order_release); }
};
}
