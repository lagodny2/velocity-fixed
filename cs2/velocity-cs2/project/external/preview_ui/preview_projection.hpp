#pragma once

#include <array>
#include <atomic>
#include <d3d11.h>
#include <cstdint>
#include <mutex>

namespace preview_projection
{
	struct point { float u{}, v{}; bool valid{}; };
	struct snapshot
	{
		std::array<point, 27> bones{};
		std::uint64_t time_ms{};
		float hidden_scale{ 1.0f }, hidden_offset_u{}, hidden_offset_v{};
		bool hidden_aligned{};
	};
	inline std::mutex mutex{};
	inline snapshot latest{};
	inline std::atomic<ID3D11ShaderResourceView*> occluded_texture{};
	inline std::atomic<std::uintptr_t> visible_pawn{};
	inline std::atomic<std::uintptr_t> occluded_pawn{};

	inline void set_occluded_texture( ID3D11ShaderResourceView* view )
	{
		if ( view ) view->AddRef( );
		auto* previous = occluded_texture.exchange( view, std::memory_order_acq_rel );
		if ( previous ) previous->Release( );
	}

	inline void publish( const snapshot& value )
	{
		std::lock_guard lock( mutex );
		latest = value;
	}

	inline snapshot get( )
	{
		std::lock_guard lock( mutex );
		return latest;
	}
}
