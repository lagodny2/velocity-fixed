#include <core/pch.hpp>
#include <core/memory.hpp>
#include <core/checked_snapshot.hpp>
#include <game/addresses.hpp>
#include <core/logging.hpp>

#include <game/systems.hpp>

namespace systems {
    namespace {
        struct guarded_model_reader {
            template<typename T> std::optional<T> operator()(std::uintptr_t address) const {
                return memory::safe_read<T>(address);
            }
        };
    }


    hitboxes::set hitboxes::query( std::uintptr_t game_scene_node, bool seh )
    {
        set result{};
        static_cast<void>(seh); // Retained for callers; every field now uses guarded reads.
        memory::checked_snapshot<guarded_model_reader> snapshot{};
        if (!memory::is_valid_address(game_scene_node)) return result;

        const auto query_layout = [&](std::ptrdiff_t offset) -> set {
        set result{};
        memory::checked_snapshot<guarded_model_reader> snapshot{};
        const auto model_handle = snapshot.read<std::uintptr_t>(game_scene_node + offset);
        if (!model_handle) return result;
        const auto cmodel = snapshot.read<std::uintptr_t>( model_handle );
        if ( !cmodel )
        {
            return result;
        }

        const auto render_mesh_array = snapshot.read<std::uintptr_t>( cmodel + 0x78 );
        if ( !render_mesh_array )
        {
            return result;
        }

        const auto render_meshes = snapshot.read<std::uintptr_t>( render_mesh_array );
        if ( !render_meshes )
        {
            return result;
        }

        std::uintptr_t hitbox_set{};

        const auto set_count = snapshot.read<int>( render_meshes + 0x174 );
        if ( set_count > 0 && set_count <= 32 )
        {
            const auto storage_flags = snapshot.read<std::uint32_t>( render_meshes + 0x164 );
            hitbox_set = ( storage_flags & 0x7fffffff )
                ? snapshot.read<std::uintptr_t>( render_meshes + 0x168 )
                : render_meshes + 0x168;
        }

        if ( !hitbox_set )
        {
            hitbox_set = snapshot.read<std::uintptr_t>( render_meshes + 0x150 );
        }

        if ( !hitbox_set )
        {
            return result;
        }

        const auto count = snapshot.read<int>( hitbox_set + 0x28 );
        if ( count <= 0 || count > 20 )
        {
            return result;
        }

        const auto array_ptr = snapshot.read<std::uintptr_t>( hitbox_set + 0x30 );
        if ( !array_ptr )
        {
            return result;
        }

        const auto remap_count = snapshot.read<int>( cmodel + 0x220 );
        const auto remap_table = snapshot.read<std::uintptr_t>( cmodel + 0x228 );
        const auto mesh_a = snapshot.read<std::uintptr_t>( cmodel + 0x240 );
        const auto mesh_b = snapshot.read<std::uintptr_t>( cmodel + 0x2F0 );

        constexpr auto k_hitbox_stride{ 0x70 };

        for ( auto i = 0; i < count; ++i )
        {
            const auto base = array_ptr + static_cast< std::size_t >( i ) * k_hitbox_stride;

            auto bone = -1;

            if ( remap_table && mesh_a && mesh_b && remap_count > 0 )
            {
                const auto hb_idx = snapshot.read<std::uint16_t>( base + 0x48 );
                const auto ofs_a = snapshot.read<std::uint16_t>( mesh_a );
                const auto ofs_b = snapshot.read<std::uint16_t>( mesh_b );
                const auto slot = static_cast< std::size_t >( hb_idx + ofs_a + ofs_b );

                if ( slot < static_cast< std::size_t >( remap_count ) )
                {
                    bone = snapshot.read<std::int16_t>( remap_table + 2 * slot );
                }
            }

            if ( bone < 0 )
            {
                continue;
            }

            const auto radius = snapshot.read<float>( base + 0x30 );
            if ( !std::isfinite(radius) || radius < 0.0f || radius > 100.0f )
            {
                continue;
            }

            auto& hb = result.entries[ result.count++ ];
            hb.index = i;
            hb.bone = bone;
            hb.mins = snapshot.read<math::vector3>( base + 0x18 );
            hb.maxs = snapshot.read<math::vector3>( base + 0x24 );
            hb.radius = radius;
            hb.shape_type = snapshot.read<std::uint8_t>( base + 0x3C );
            hb.translation_only = snapshot.read<std::uint8_t>( base + 0x3D ) != 0;
            const auto finite = [](const math::vector3& v) {
                return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
            };
            if (!finite(hb.mins) || !finite(hb.maxs)) --result.count;
        }

        return snapshot.valid ? result : set{};
        };
        auto first = query_layout(0x1E0);
        return first.count ? first : query_layout(0x210);
    }

	int hitboxes::hitgroup_from_hitbox( int hitbox )
	{
		switch ( hitbox )
		{
		case 0:  return 1;
		case 1:  return 8;
		case 2:  return 3;
		case 3:  return 3;
		case 4:  return 2;
		case 5:  return 2;
		case 6:  return 2;
		case 7:  return 7;
		case 8:  return 6;
		case 9:  return 7;
		case 10: return 6;
		case 11: return 7;
		case 12: return 6;
		case 13: return 5;
		case 14: return 4;
		case 15: return 5;
		case 16: return 5;
		case 17: return 4;
		case 18: return 4;
		default: return 0;
		}
	}

	const char* hitboxes::hitgroup_to_name( int hitgroup )
	{
		constexpr const char* k_names[ ]{ "body", "head", "chest", "stomach", "left arm", "right arm", "left leg", "right leg", "neck" };
		return hitgroup < 9 ? k_names[ hitgroup ] : "body";
	}

}
