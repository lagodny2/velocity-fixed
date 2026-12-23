#include <core/pch.hpp>
#include <core/memory.hpp>
#include <core/settings.hpp>
#include <game/systems.hpp>
#include <game/steam.hpp>
#include <ui/render_mgr.hpp>
#include <external/preview_ui/preview_projection.hpp>
namespace rendering {
namespace detail {
		struct avatar_cache
		{
			struct entry
			{
				Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture{};
				bool attempted{};
			};

			std::unordered_map<std::uint64_t, entry> m_entries{};

			[[nodiscard]] ID3D11ShaderResourceView* get( std::uint64_t steam_id )
			{
				if ( !steam_id )
					return nullptr;

				auto it = this->m_entries.find( steam_id );
				if ( it != this->m_entries.end( ) )
				{
					return it->second.texture.Get( );
				}

				steam::friends::initialize( );
				steam::utils::initialize( );

				auto& e = this->m_entries[ steam_id ];
				e.attempted = true;

				const auto image_handle = steam::friends::get_medium_friend_avatar( steam_id );
				if ( image_handle <= 0 )
				{
					return nullptr;
				}

				std::uint32_t w{}, h{};
				if ( !steam::utils::get_image_size( image_handle, &w, &h ) || !w || !h )
				{
					return nullptr;
				}

				std::vector<std::uint8_t> rgba( w * h * 4 );
				if ( !steam::utils::get_image_rgba( image_handle, rgba.data( ), static_cast< int >( rgba.size( ) ) ) )
				{
					return nullptr;
				}

				e.texture = xdraw::create_srv_from_rgba( rgba.data( ), static_cast< int >( w ), static_cast< int >( h ) );
				return e.texture.Get( );
			}
		};

		static avatar_cache g_avatar_cache{};

}
ID3D11ShaderResourceView* get_player_avatar(std::uint64_t id) { return detail::g_avatar_cache.get(id); }
#include <external/preview_ui/esp_preview.inc>
}
