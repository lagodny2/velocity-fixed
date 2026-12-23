#include <core/pch.hpp>
#include <algorithm>
#include <cstring>
#include <cmath>
#include <limits>

#include <core/memory.hpp>
#include <game/addresses.hpp>
#include <core/logging.hpp>
#include <core/math.hpp>
#include <core/fnv1a.hpp>

#include <game/systems.hpp>
#include <ui/render_mgr.hpp>
#include <game/game_addresses.hpp>
#include <features/features.hpp>
#include <external/preview_ui/preview_projection.hpp>

namespace systems
{
    static bool preview_has_match_player( )
    {
        const auto local = systems::g_local.get( );
        if ( !local.controller || !local.pawn || ( local.team != 2 && local.team != 3 ) ) return false;
        const auto* name = systems::g_entities.get_schema_name( local.pawn );
        const auto text = name ? memory::safe_read<std::array<char, 15>>( reinterpret_cast<std::uintptr_t>( name ) ) : std::nullopt;
        constexpr std::array<char, 15> expected{ 'C','_','C','S','P','l','a','y','e','r','P','a','w','n','\0' };
        return text && *text == expected;
    }

    static bool preview_projection_build_supported( )
    {
        const auto base = addresses::modules::client;
        const auto dos = base ? memory::safe_read<IMAGE_DOS_HEADER>( base ) : std::nullopt;
        if ( !dos || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000 ) return false;
        const auto nt = memory::safe_read<IMAGE_NT_HEADERS64>( base + dos->e_lfanew );
        return nt && nt->Signature == IMAGE_NT_SIGNATURE && nt->FileHeader.TimeDateStamp == 0x6b208d87;
    }

    static std::uintptr_t preview_find_child( std::uintptr_t root, const char* name = "ExampleModelPreview" )
    {
        const auto table = root ? memory::safe_read<std::uintptr_t>( root ).value_or( 0 ) : 0;
        const auto function = table ? memory::safe_read<std::uintptr_t>( table + 47 * sizeof( std::uintptr_t ) ).value_or( 0 ) : 0;
        const auto module = addresses::modules::panorama;
        const auto size = module ? memory::get_module_size( module ) : 0;
        if ( !function || !size || function < module || function - module >= size ) return 0;
        const auto prefix = memory::safe_read<std::array<std::uint8_t, 5>>( function );
        if ( !prefix || *prefix != std::array<std::uint8_t, 5>{ 0x48, 0x89, 0x5c, 0x24, 0x08 } ) return 0;
        __try { return memory::call_vfunc<std::uintptr_t>( root, 47, name ); }
        __except ( EXCEPTION_EXECUTE_HANDLER ) { return 0; }
    }

    static std::uintptr_t preview_resolve_handle( std::uint32_t handle )
    {
        __try { return systems::g_entities.lookup( handle ); }
        __except ( EXCEPTION_EXECUTE_HANDLER ) { return 0; }
    }

    static bool preview_script_target_valid( std::uintptr_t engine )
    {
        const auto vtable = engine ? memory::safe_read<std::uintptr_t>( engine ).value_or( 0 ) : 0;
        const auto function = vtable ? memory::safe_read<std::uintptr_t>( vtable + 77 * sizeof( std::uintptr_t ) ).value_or( 0 ) : 0;
        const auto module = addresses::modules::panorama;
        const auto size = module ? memory::get_module_size( module ) : 0;
        return function && size && function >= module && function - module < size;
    }

    static void preview_retire_old_panel( std::uintptr_t engine, std::uintptr_t root )
    {
        if ( !engine || !root || !preview_script_target_valid( engine ) ) return;
        const auto table = memory::safe_read<std::uintptr_t>( root ).value_or( 0 );
        const auto first = table ? memory::safe_read<std::uintptr_t>( table ).value_or( 0 ) : 0;
        const auto module = addresses::modules::panorama;
        const auto size = module ? memory::get_module_size( module ) : 0;
        if ( !first || !size || first < module || first - module >= size ) return;
        static constexpr const char script[] = R"PANORAMA(
(function(){var r=$.GetContextPanel();var p=r?r.FindChildTraverse('ExampleModelPreviewRoot'):null;if(p)p.DeleteAsync(0.0);})();
)PANORAMA";
        __try { memory::call_vfunc<void>( engine, 77, reinterpret_cast<void*>( root ), script, "", static_cast<std::uint64_t>( 1 ) ); }
        __except ( EXCEPTION_EXECUTE_HANDLER ) {}
    }

	static constexpr const char k_preview_script[ ] = R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    if (!root)
        return;
    var old = root.FindChildTraverse('ExampleModelPreviewRoot');
    if (old) {
        try { old.DeleteAsync(0.0); } catch (e) {}
    }
    var container = $.CreatePanel('Panel', root, 'ExampleModelPreviewRoot', {
        hittest: false,
        style: 'width: 1024px; height: 1024px; opacity: 0.01; brightness: 0.0; wash-color: #00000000; position: 0px 0px 0px; z-index: -99999;'
    });
    if (!container)
        return;
    var sequence = 'ct_main_menu_knife_idle';
    var model = 'agents/models/ctm_sas/ctm_sas_variantf.vmdl';
    var weaponDefIndex = 42; // Knife
    var panel = $.CreatePanel('MapPlayerPreviewPanel', container, 'ExampleModelPreview', {
        map: 'ui/buy_menu',
        camera: 'cam_loadoutmenu_ct',
        'require-composition-layer': true,
        'composition-layer-texture-name': 'example_model_preview',
        playermodel: model,
        playername: 'vanity_character',
        animgraphcharactermode: 'main-menu',
        pose_sequence: sequence,
        player: true,
        mouse_rotate: true,
        sync_spawn_addons: true,
        'transparent-background': true,
        'pin-fov': 'vertical',
        csm_split_plane0_distance_override: '120.0',
        hittest: false,
        style: 'width: 100%; height: 100%;'
    });
    if (!panel)
        return;
    var hidden = $.CreatePanel('MapPlayerPreviewPanel', container, 'OccludedModelPreview', {
        map: 'ui/buy_menu', camera: 'cam_loadoutmenu_ct',
        'require-composition-layer': true,
        'composition-layer-texture-name': 'velocity_occluded_preview',
        playermodel: model, playername: 'vanity_character',
        animgraphcharactermode: 'main-menu', pose_sequence: sequence,
        player: true, mouse_rotate: true, sync_spawn_addons: true,
        'transparent-background': true, 'pin-fov': 'vertical',
        csm_split_plane0_distance_override: '120.0', hittest: false,
        style: 'width: 100%; height: 100%;'
    });
    try {
        if (panel.EquipPlayerWithItem && typeof BigInt === 'function') {
            var itemId = BigInt('0xF000000000000000') | BigInt(weaponDefIndex);
            panel.EquipPlayerWithItem(itemId);
            if (hidden && hidden.EquipPlayerWithItem) hidden.EquipPlayerWithItem(itemId);
        }
    } catch (e) {}
    var replay = function () {
        try {
            if (!panel)
                return;
            if (panel.IsValid && !panel.IsValid())
                return;
            if (panel.PlaySequence)
                panel.PlaySequence(sequence);
            if (hidden && (!hidden.IsValid || hidden.IsValid()) && hidden.PlaySequence)
                hidden.PlaySequence(sequence);
            $.Schedule(8.0, replay);
        } catch (e) {}
    };
    var keepAliveFlip = false;
    var keepAlive = function () {
        try {
            if (!panel)
                return;
            if (panel.IsValid && !panel.IsValid())
                return;
            keepAliveFlip = !keepAliveFlip;
            panel.style.opacity = keepAliveFlip ? '1.0' : '0.999';
            if (hidden && (!hidden.IsValid || hidden.IsValid())) hidden.style.opacity = panel.style.opacity;
            $.Schedule(0.5, keepAlive);
        } catch (e) {}
    };
    $.Schedule(0.20, replay);
    $.Schedule(0.5, keepAlive);
})();
)PANORAMA";

	static constexpr const char k_ready_script[ ] = R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    var p = root ? root.FindChildTraverse('ExampleModelPreview') : null;
    if (!p)
        return;
    var host = root.FindChildTraverse('ExampleModelPreviewRoot');
    if (host) host.style.visibility = 'visible';
    if (p.SetReadyForDisplay)
        p.SetReadyForDisplay(true);
    var hidden = root.FindChildTraverse('OccludedModelPreview');
    if (hidden && hidden.SetReadyForDisplay) hidden.SetReadyForDisplay(true);
})();
)PANORAMA";

	static constexpr const char k_kick_script[ ] = R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    var p = root ? root.FindChildTraverse('ExampleModelPreview') : null;
    if (!p)
        return;
    var host = root.FindChildTraverse('ExampleModelPreviewRoot');
    if (host) host.style.visibility = 'visible';
    if (p.SetReadyForDisplay)
        p.SetReadyForDisplay(true);
    if (p.PlaySequence)
        p.PlaySequence('t_main_menu_rifle_awp_lookat');
    var hidden = root.FindChildTraverse('OccludedModelPreview');
    if (hidden && hidden.SetReadyForDisplay) hidden.SetReadyForDisplay(true);
    if (hidden && hidden.PlaySequence) hidden.PlaySequence('t_main_menu_rifle_awp_lookat');
})();
)PANORAMA";

	static constexpr const char k_pause_script[ ] = R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    var p = root ? root.FindChildTraverse('ExampleModelPreview') : null;
    if (p && p.SetReadyForDisplay)
        p.SetReadyForDisplay(false);
    var hidden = root ? root.FindChildTraverse('OccludedModelPreview') : null;
    if (hidden && hidden.SetReadyForDisplay) hidden.SetReadyForDisplay(false);
    var host = root ? root.FindChildTraverse('ExampleModelPreviewRoot') : null;
    if (host) host.style.visibility = 'collapse';
})();
)PANORAMA";

	bool model_preview::initialize( )
	{
		m_initialized = true;
		m_current_texture.store( nullptr, std::memory_order_release );
		m_preview_pawn = 0;
		m_camera = 0;
		m_camera_pawn = 0;
		m_camera_class_hash = 0;
		m_script_injected = false;
		m_ui_engine = 0;
		m_script_panel = 0;
		m_init_throttle = 0;
		m_camera_walk_throttle = 0;
		m_state_assert_throttle = 0;
		m_missing_frames = 0;
		m_missing_since_ms = 0;
		m_missing_retries = 0;
		m_was_in_match = false;
		m_menu_was_open = true;
		m_show_window = true;
		m_team = 0;
		m_context_swap_active = false;
		m_context_swap_started_ms = 0;
        m_context_swap_frames = 0;
		std::fill( std::begin( m_world_to_clip ), std::end( m_world_to_clip ), 0.0f );
		return true;
	}

	void model_preview::cancel_context_swap( )
	{
		if ( !m_context_swap_active )
		{
			return;
		}
		m_context_swap_active = false;
		m_context_swap_started_ms = 0;
		__try
		{
			if ( const auto cmd_fn = PATTERN( patterns::engine_client_cmd ) )
			{
				memory::call<void>( cmd_fn, addresses::globals::source2engine_to_client, 0, "cancelselect", 0x7ffef001 );
			}
		}
		__except ( EXCEPTION_EXECUTE_HANDLER )
		{
		}
	}

	std::uintptr_t model_preview::find_script_panel( ) const
	{
		const auto try_root = [ ]( std::uintptr_t global ) -> std::uintptr_t
		{
			if ( !global )
			{
				return 0;
			}
			const auto root = memory::safe_read<std::uintptr_t>( global ).value_or( 0 );
			if ( !root )
			{
				return 0;
			}
			const auto panel = memory::safe_read<std::uintptr_t>( root + 0x8 ).value_or( 0 );
			const auto vtable = panel ? memory::safe_read<std::uintptr_t>( panel ).value_or( 0 ) : 0;
			if ( vtable && memory::safe_read<std::uintptr_t>( vtable ).value_or( 0 ) )
			{
				return panel;
			}
			return 0;
		};

		const bool in_match = m_was_in_match || !rendering::g_widgets.s_map_name.empty( ) || preview_has_match_player( );

		if ( in_match )
		{
			if ( const auto hud = try_root( addresses::globals::hud ) )
			{
				return hud;
			}
			if ( const auto csgo_hud = try_root( addresses::globals::csgo_hud_panel ) )
			{
				return csgo_hud;
			}
		}

		const auto main_menu = try_root( addresses::globals::main_menu_panel );
		if ( main_menu )
		{
			return main_menu;
		}

		if ( const auto hud = try_root( addresses::globals::hud ) )
		{
			return hud;
		}

		return try_root( addresses::globals::csgo_hud_panel );
	}

	bool model_preview::create_panel( )
	{
		if ( m_script_injected )
		{
			return true;
		}
		if ( !addresses::globals::panorama )
		{
			return false;
		}
		const auto script_panel = find_script_panel( );
		if ( !script_panel )
		{
			return false;
		}
		const auto ui_engine = memory::call_vfunc<std::uintptr_t>( addresses::globals::panorama, 13 );
		if ( !ui_engine || !preview_script_target_valid( ui_engine ) )
		{
			return false;
		}
		m_ui_engine = ui_engine;
		m_script_panel = script_panel;

		if ( m_kind == preview_kind::visuals_player )
		{
			auto script = xorstr( k_preview_script );
			memory::call_vfunc<void>(
				m_ui_engine,
				77,
				reinterpret_cast<void*>( m_script_panel ),
				static_cast<const char*>( script.crypt_get( ) ),
				"",
				static_cast<std::uint64_t>( 1 ) );
			m_script_injected = true;
			return true;
		}

		const char* container_name = "SkinAgentPreviewRoot";
		const char* panel_name = "SkinAgentPreview";
		const char* texture_name = "skin_agent_preview";
		const char* seq = ( m_team == 3 ) ? "ct_main_menu_knife_idle" : "t_main_menu_knife_idle";
		const char* cam = ( m_team == 3 ) ? "cam_vanityloadout" : "cam_vanityloadout";
		const char* model = ( !m_last_custom_model.empty( ) )
			? m_last_custom_model.c_str( )
			: ( ( m_team == 3 ) ? "agents/models/ctm_sas/ctm_sas_variantf.vmdl" : "agents/models/tm_leet/tm_leet_variantg.vmdl" );

		char script[ 2048 ];
		std::snprintf( script, sizeof( script ), R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    if (!root) return;
    var old = root.FindChildTraverse('%s');
    if (old) {
        try { old.DeleteAsync(0.0); } catch (e) {}
    }
    var container = $.CreatePanel('Panel', root, '%s', {
        hittest: false,
        style: 'width: 1024px; height: 1024px; opacity: 0.01; position: 0px 0px 0px; z-index: -99999;'
    });
    if (!container) return;

    var panel = $.CreatePanel('MapPlayerPreviewPanel', container, '%s', {
        map: 'ui/buy_menu',
        camera: '%s',
        'require-composition-layer': true,
        'composition-layer-texture-name': '%s',
        playermodel: '%s',
        playername: 'vanity_character',
        animgraphcharactermode: 'buy-menu',
        pose_sequence: '%s',
        player: true,
        mouse_rotate: true,
        sync_spawn_addons: true,
        'transparent-background': true,
        'pin-fov': 'vertical',
        csm_split_plane0_distance_override: '120.0',
        hittest: false,
        style: 'width: 100%%; height: 100%%;'
    });
    if (!panel) return;
    try {
        if (panel.SetHideStaticGeometry) panel.SetHideStaticGeometry(true);
        if (panel.SetHideParticles) panel.SetHideParticles(true);
        if (panel.SetTransparentBackground) panel.SetTransparentBackground(true);
        if (panel.SetReadyForDisplay) panel.SetReadyForDisplay(true);
        if (panel.SetWorkshopPreviewIdleAnimation) panel.SetWorkshopPreviewIdleAnimation(true);
        panel.style.opacity = '1.0';
        panel.style.visibility = 'visible';
    } catch (e) {}
})();
)PANORAMA", container_name, container_name, panel_name, cam, texture_name, model, seq );

		memory::call_vfunc<void>(
			m_ui_engine,
			77,
			reinterpret_cast<void*>( m_script_panel ),
			script,
			"",
			static_cast<std::uint64_t>( 1 ) );
		m_script_injected = true;
		return true;
	}

	void model_preview::find_preview_camera( )
	{
		if ( m_kind == preview_kind::visuals_player )
		{
			// CUI_Player3dPanel owns the matrix used by its render pass. This
			// layout is gated to the exact client build inspected here.
			if ( !preview_projection_build_supported( ) || !m_script_panel || find_script_panel( ) != m_script_panel )
			{
				preview_projection::publish( {} );
				return;
			}
			auto child = m_camera_pawn;
			auto client_panel = m_camera;
			const auto child_client = child ? memory::safe_read<std::uintptr_t>( child + 8 ).value_or( 0 ) : 0;
			const auto client_child = client_panel ? memory::safe_read<std::uintptr_t>( client_panel + 8 ).value_or( 0 ) : 0;
			const auto name_ptr = child ? memory::safe_read<std::uintptr_t>( child + 0x10 ).value_or( 0 ) : 0;
			const auto name = name_ptr ? memory::safe_read<std::array<char, 20>>( name_ptr ) : std::nullopt;
			constexpr std::array<char, 20> expected_name{ 'E','x','a','m','p','l','e','M','o','d','e','l','P','r','e','v','i','e','w','\0' };
			if ( !child || !client_panel || child_client != client_panel || client_child != child || !name || *name != expected_name )
			{
				m_camera = 0;
				m_camera_pawn = 0;
				if ( ( ++m_camera_walk_throttle % 30 ) != 1 ) { preview_projection::publish( {} ); return; }
				child = preview_find_child( m_script_panel );
				client_panel = child ? memory::safe_read<std::uintptr_t>( child + 8 ).value_or( 0 ) : 0;
				const auto client_table = client_panel ? memory::safe_read<std::uintptr_t>( client_panel ).value_or( 0 ) : 0;
				const auto module = addresses::modules::client;
				const auto size = module ? memory::get_module_size( module ) : 0;
				if ( !client_panel || !size || client_table < module || client_table - module >= size ||
					memory::safe_read<std::uintptr_t>( client_panel + 8 ).value_or( 0 ) != child )
				{ preview_projection::publish( {} ); return; }
				m_camera_pawn = child;
				m_camera = client_panel;
			}

			const auto active_index = memory::safe_read<int>( client_panel + 0x8ec ).value_or( -1 );
			const auto entry_count = memory::safe_read<int>( client_panel + 0x8f0 ).value_or( 0 );
			const auto entries = memory::safe_read<std::uintptr_t>( client_panel + 0x8f8 ).value_or( 0 );
			const auto matrix = memory::safe_read<std::array<float, 16>>( client_panel + 0x2f8 );
			if ( active_index < 0 || entry_count <= 0 || entry_count > 64 || active_index >= entry_count || !entries || !matrix ) { preview_projection::publish( {} ); return; }
			for ( float value : *matrix ) if ( !std::isfinite( value ) ) { preview_projection::publish( {} ); return; }
			const auto handle = memory::safe_read<std::uint32_t>( entries + static_cast<std::uintptr_t>( active_index ) * 160 ).value_or( 0xffffffff );
			const auto pawn = preview_resolve_handle( handle );
			const auto identity = pawn ? memory::safe_read<std::uintptr_t>( pawn + 0x10 ).value_or( 0 ) : 0;
			if ( !identity || memory::safe_read<std::uint32_t>( identity + 0x10 ).value_or( 0xffffffff ) != handle )
			{ preview_projection::publish( {} ); return; }
			preview_projection::visible_pawn.store( pawn, std::memory_order_release );
			const auto second_child = preview_find_child( m_script_panel, "OccludedModelPreview" );
			const auto second_panel = second_child ? memory::safe_read<std::uintptr_t>( second_child + 8 ).value_or( 0 ) : 0;
			const auto second_vtable = second_panel ? memory::safe_read<std::uintptr_t>( second_panel ).value_or( 0 ) : 0;
			const auto client_module = addresses::modules::client;
			const auto client_size = client_module ? memory::get_module_size( client_module ) : 0;
			std::uintptr_t second_pawn = 0;
			if ( second_panel && client_size && second_vtable >= client_module && second_vtable - client_module < client_size &&
				memory::safe_read<std::uintptr_t>( second_panel + 8 ).value_or( 0 ) == second_child )
			{
				const auto index = memory::safe_read<int>( second_panel + 0x8ec ).value_or( -1 );
				const auto count = memory::safe_read<int>( second_panel + 0x8f0 ).value_or( 0 );
				const auto list = memory::safe_read<std::uintptr_t>( second_panel + 0x8f8 ).value_or( 0 );
				if ( index >= 0 && count > 0 && count <= 64 && index < count && list )
				{
					const auto second_handle = memory::safe_read<std::uint32_t>( list + static_cast<std::uintptr_t>( index ) * 160 ).value_or( 0xffffffff );
					const auto candidate = preview_resolve_handle( second_handle );
					const auto second_identity = candidate ? memory::safe_read<std::uintptr_t>( candidate + 0x10 ).value_or( 0 ) : 0;
					if ( second_identity && candidate != pawn && memory::safe_read<std::uint32_t>( second_identity + 0x10 ).value_or( 0xffffffff ) == second_handle ) second_pawn = candidate;
				}
			}
			preview_projection::occluded_pawn.store( second_pawn, std::memory_order_release );
			const auto node = memory::safe_read<std::uintptr_t>( pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 );
			const auto cache = node ? memory::safe_read<std::uintptr_t>( node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash ) + 0x80 ).value_or( 0 ) : 0;
			if ( !cache ) { preview_projection::publish( {} ); return; }
			static_assert( sizeof( bones::data ) == 32 );
			preview_projection::snapshot result{};
			int valid_points = 0;
			for ( std::size_t i = 0; i < result.bones.size( ); ++i )
			{
				const auto bone = memory::safe_read<bones::data>( cache + i * sizeof( bones::data ) );
				if ( !bone ) continue;
				const auto& pos = bone->position;
				if ( !std::isfinite( pos.x ) || !std::isfinite( pos.y ) || !std::isfinite( pos.z ) ) continue;
				const auto& m = *matrix;
				const float w = m[12] * pos.x + m[13] * pos.y + m[14] * pos.z + m[15];
				if ( !std::isfinite( w ) || w < 0.001f ) continue;
				const float u = 0.5f + 0.5f * ( m[0] * pos.x + m[1] * pos.y + m[2] * pos.z + m[3] ) / w;
				const float v = 0.5f - 0.5f * ( m[4] * pos.x + m[5] * pos.y + m[6] * pos.z + m[7] ) / w;
				if ( !std::isfinite( u ) || !std::isfinite( v ) || u < -0.5f || u > 1.5f || v < -0.5f || v > 1.5f ) continue;
				result.bones[i] = { u, v, true };
				++valid_points;
			}
			if ( valid_points >= 6 )
			{
				result.time_ms = GetTickCount64( );
				// Each composition layer has its own camera. Align their real
				// projected bones before compositing the two images.
				const auto second_node = second_pawn ? memory::safe_read<std::uintptr_t>( second_pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 ) : 0;
				const auto second_cache = second_node ? memory::safe_read<std::uintptr_t>( second_node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash ) + 0x80 ).value_or( 0 ) : 0;
				const auto second_matrix = second_panel ? memory::safe_read<std::array<float, 16>>( second_panel + 0x2f8 ) : std::nullopt;
				if ( second_cache && second_matrix )
				{
					float vmin_u = 1e9f, vmax_u = -1e9f, vmin_v = 1e9f, vmax_v = -1e9f;
					float hmin_u = 1e9f, hmax_u = -1e9f, hmin_v = 1e9f, hmax_v = -1e9f;
					int paired = 0;
					for ( std::size_t i = 0; i < result.bones.size( ); ++i )
					{
						if ( !result.bones[i].valid ) continue;
						const auto b = memory::safe_read<bones::data>( second_cache + i * sizeof( bones::data ) );
						if ( !b ) continue;
						const auto& m = *second_matrix; const auto& q = b->position;
						const float z = m[12]*q.x + m[13]*q.y + m[14]*q.z + m[15];
						if ( !std::isfinite( z ) || z < 0.001f ) continue;
						const float u = 0.5f + 0.5f * ( m[0]*q.x + m[1]*q.y + m[2]*q.z + m[3] ) / z;
						const float v = 0.5f - 0.5f * ( m[4]*q.x + m[5]*q.y + m[6]*q.z + m[7] ) / z;
						if ( !std::isfinite( u ) || !std::isfinite( v ) || u < -1.5f || u > 2.5f || v < -1.5f || v > 2.5f ) continue;
						vmin_u = std::min( vmin_u, result.bones[i].u ); vmax_u = std::max( vmax_u, result.bones[i].u );
						vmin_v = std::min( vmin_v, result.bones[i].v ); vmax_v = std::max( vmax_v, result.bones[i].v );
						hmin_u = std::min( hmin_u, u ); hmax_u = std::max( hmax_u, u );
						hmin_v = std::min( hmin_v, v ); hmax_v = std::max( hmax_v, v );
						++paired;
					}
					if ( paired >= 6 && vmax_v - vmin_v > 0.2f && hmax_v - hmin_v > 0.2f )
					{
						const float scale = ( vmax_v - vmin_v ) / ( hmax_v - hmin_v );
						if ( std::isfinite( scale ) && scale >= 0.5f && scale <= 2.0f )
						{
							result.hidden_scale = scale;
							result.hidden_offset_u = 0.5f * ( vmin_u + vmax_u - scale * ( hmin_u + hmax_u ) );
							result.hidden_offset_v = 0.5f * ( vmin_v + vmax_v - scale * ( hmin_v + hmax_v ) );
							result.hidden_aligned = std::isfinite( result.hidden_offset_u ) && std::isfinite( result.hidden_offset_v );
						}
					}
				}
#if defined(DEV)
				static std::uint64_t next_alignment_log{};
				if ( GetTickCount64( ) >= next_alignment_log )
				{
					next_alignment_log = GetTickCount64( ) + 15000;
					logging::console::print( "[preview-align] second={} aligned={} scale={:.2f} dx={:.2f} dy={:.2f}", second_pawn != 0, result.hidden_aligned, result.hidden_scale, result.hidden_offset_u, result.hidden_offset_v );
				}
#endif
#if defined(DEV)
				static std::uintptr_t logged_pawn{};
				if ( logged_pawn != pawn )
				{
					logged_pawn = pawn;
					logging::console::print( "[preview-projection] pawn={:#x} panel={:#x} points={}", pawn, client_panel, valid_points );
				}
#endif
			}
			preview_projection::publish( result );
			return;
		}

		const auto pawn = m_preview_pawn;
		if ( !pawn || !memory::is_valid_address( pawn ) )
		{
			return;
		}

		if ( !m_camera )
		{
			if ( ( ++m_camera_walk_throttle % 60 ) != 1 )
			{
				return;
			}
			m_camera = 0;
			m_camera_class_hash = 0;
			m_camera_pawn = pawn;
			math::vector3 pawn_origin{};
			auto have_pawn = false;
			if ( const auto pawn_node = memory::safe_read<std::uintptr_t>( pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 ) )
			{
				if ( memory::is_valid_address( pawn_node ) )
				{
					pawn_origin = memory::safe_read<math::vector3>( pawn_node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) ).value_or( math::vector3{} );
					have_pawn = true;
				}
			}

			if ( !have_pawn )
			{
				return;
			}

			std::uintptr_t best = 0;
			std::uint32_t best_hash = 0;
			float best_facing = std::numeric_limits<float>::lowest( );
			auto best_active = false;
			for ( auto i = 0; i < 0x4000; ++i )
			{
				const auto ent = systems::g_entities.get_by_index( i );
				if ( !ent )
				{
					continue;
				}
				const auto* name = systems::g_entities.get_schema_name( ent );
				if ( !name || !name[ 0 ] )
				{
					continue;
				}
				const auto hash = fnv1a::runtime_hash( name );
				const auto is_point_camera = hash == "C_PointCamera"_hash;
				const auto is_point_camera_vfov = hash == "C_PointCameraVFOV"_hash;
				const auto is_path_node = hash == "C_CSGO_MapPreviewCameraPathNode"_hash;
				if ( !is_point_camera && !is_point_camera_vfov && !is_path_node )
				{
					continue;
				}
				const auto node = memory::safe_read<std::uintptr_t>( ent + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 );
				if ( !node )
				{
					continue;
				}
				const auto origin = memory::safe_read<math::vector3>( node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) ).value_or( math::vector3{} );
				const auto angles = memory::safe_read<math::vector3>( node + SCHEMA( "CGameSceneNode", "m_angAbsRotation"_hash ) ).value_or( math::vector3{} );
				auto active = false;
				if ( is_point_camera || is_point_camera_vfov )
				{
					active = memory::safe_read<bool>( ent + SCHEMA( "C_PointCamera", "m_bActive"_hash ) ).value_or( false );
				}
				auto facing = 0.0f;
				auto dist = std::numeric_limits<float>::max( );
				if ( have_pawn )
				{
					const auto to_pawn = pawn_origin - origin;
					dist = to_pawn.length( );
					if ( dist > 0.001f )
					{
						math::vector3 forward{};
						math::helpers::angle_vectors_left( angles, &forward );
						facing = forward.dot( to_pawn / dist );
					}
				}
				if ( !best || ( active && !best_active ) || ( active == best_active && facing > best_facing ) )
				{
					best = ent;
					best_hash = hash;
					best_facing = facing;
					best_active = active;
				}
			}
			if ( best )
			{
				m_camera = best;
				m_camera_class_hash = best_hash;
			}
			if ( !m_camera )
			{
				return;
			}
		}

		const auto vtable = memory::safe_read<std::uintptr_t>( m_camera ).value_or( 0 );
		if ( !vtable || !memory::safe_read<std::uintptr_t>( vtable ).value_or( 0 ) )
		{
			m_camera = 0;
			m_camera_class_hash = 0;
			return;
		}

		const auto node = memory::safe_read<std::uintptr_t>( m_camera + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 );
		if ( !node || !memory::is_valid_address( node ) )
		{
			return;
		}

		const auto origin = memory::safe_read<math::vector3>( node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) ).value_or( math::vector3{} );
		const auto angles = memory::safe_read<math::vector3>( node + SCHEMA( "CGameSceneNode", "m_angAbsRotation"_hash ) ).value_or( math::vector3{} );

		auto fov = 75.0f;
		if ( m_camera_class_hash == "C_PointCamera"_hash || m_camera_class_hash == "C_PointCameraVFOV"_hash )
		{
			fov = memory::safe_read<float>( m_camera + SCHEMA( "C_PointCamera", "m_FOV"_hash ) ).value_or( 75.0f );
		}
		else
		{
			fov = memory::safe_read<float>( m_camera + SCHEMA( "C_CSGO_MapPreviewCameraPathNode", "m_flFOV"_hash ) ).value_or( 75.0f );
		}
		if ( !std::isfinite( fov ) || fov < 1.0f || fov > 179.0f )
		{
			fov = 75.0f;
		}

		math::vector3 forward{}, left{}, up{};
		math::helpers::angle_vectors_left( angles, &forward, &left, &up );

		const auto right = math::vector3{ -left.x, -left.y, -left.z };
		const auto f = 1.0f / std::tanf( math::helpers::deg_to_rad( fov ) * 0.5f );

		m_world_to_clip[ 0 ] = right.x * f;
		m_world_to_clip[ 1 ] = right.y * f;
		m_world_to_clip[ 2 ] = right.z * f;
		m_world_to_clip[ 3 ] = -right.dot( origin ) * f;
		m_world_to_clip[ 4 ] = up.x * f;
		m_world_to_clip[ 5 ] = up.y * f;
		m_world_to_clip[ 6 ] = up.z * f;
		m_world_to_clip[ 7 ] = -up.dot( origin ) * f;
		m_world_to_clip[ 8 ] = 0.0f;
		m_world_to_clip[ 9 ] = 0.0f;
		m_world_to_clip[ 10 ] = 1.0f;
		m_world_to_clip[ 11 ] = 0.0f;
		m_world_to_clip[ 12 ] = forward.x;
		m_world_to_clip[ 13 ] = forward.y;
		m_world_to_clip[ 14 ] = forward.z;
		m_world_to_clip[ 15 ] = -forward.dot( origin );
	}

	void model_preview::update( )
	{
        std::optional<team_request> pending;
        { std::lock_guard lock(m_request_mutex); pending.swap(m_pending_team); }
        if (pending) apply_team(pending->team, pending->model, pending->agent, pending->weapon, pending->paint, pending->glove, pending->glove_paint);
		if ( !m_initialized )
		{
			return;
		}

		// Keep the match context through death and team selection. Level teardown
		// clears it; the lobby's preview pawn is not evidence of a match.
		const bool in_match = m_was_in_match || !rendering::g_widgets.s_map_name.empty( ) || preview_has_match_player( );
		if ( m_kind == preview_kind::visuals_player && in_match != m_was_in_match )
		{
			logging::console::print( "[preview] match transition: {} map={}", in_match, rendering::g_widgets.s_map_name );
			const auto next_panel = find_script_panel( );
			if ( m_script_injected && m_script_panel && next_panel && m_script_panel != next_panel )
				preview_retire_old_panel( m_ui_engine, m_script_panel );
			on_level_change( );
			m_was_in_match = in_match;
			m_missing_retries = 0;
			m_init_throttle = 0;
		}

		static int s_diag_frame = 0;
		const bool diag_tick = ( ( ++s_diag_frame % 300 ) == 0 );
		if ( diag_tick )
		{
			logging::console::print(
				"[previewD] kind={} menu={} injected={} panel={:#x} engine={:#x} pawn={:#x} tex={} cam={:#x}",
				m_kind == preview_kind::visuals_player ? 0 : 1,
				rendering::g_menu.is_open( ),
				m_script_injected,
				m_script_panel,
				m_ui_engine,
				m_preview_pawn,
				has_texture( ),
				m_camera );
		}

		const auto menu_open = rendering::g_menu.is_open( );
		if ( menu_open != m_menu_was_open )
		{
			m_menu_was_open = menu_open;
			set_ready_for_display( menu_open, true );
		}
		else if ( menu_open && ( ++m_state_assert_throttle % 60 ) == 0 )
		{
			set_ready_for_display( true, false );
		}

		if ( !menu_open )
		{
			// Keep the elapsed time while the menu is closed, so a panel lost
			// during map loading can be retried promptly when the menu opens.
			if ( m_kind == preview_kind::visuals_player && m_script_injected && !has_texture( ) )
			{
				if ( !m_missing_since_ms ) m_missing_since_ms = GetTickCount64( );
			}
			else if ( has_texture( ) )
			{
				m_missing_since_ms = 0;
			}
			return;
		}

		if ( m_kind == preview_kind::visuals_player && m_script_injected && !has_texture( ) )
		{
			const auto now = GetTickCount64( );
			if ( !m_missing_since_ms ) m_missing_since_ms = now;
			if ( now - m_missing_since_ms >= 4000 && m_missing_retries < 2 )
			{
				++m_missing_retries;
				logging::console::print( "[preview] missing texture, retry {} in_match={}", m_missing_retries, in_match );
				m_script_injected = false;
				m_script_panel = 0;
				m_preview_pawn = 0;
				m_camera = 0;
				m_camera_pawn = 0;
				m_init_throttle = 0;
				m_missing_since_ms = now;
			}
		}
		else if ( has_texture( ) )
		{
			m_missing_since_ms = 0;
			m_missing_retries = 0;
		}

		{
			if ( in_match && !m_script_injected )
			{
				if ( !m_context_swap_active )
				{
					m_context_swap_active = true;
					m_context_swap_frames = 0;
					if ( const auto cmd_fn = PATTERN( patterns::engine_client_cmd ) )
					{
						memory::call<void>( cmd_fn, addresses::globals::source2engine_to_client, 0, "buymenu", 0x7ffef001 );
					}
				}
				else if ( ++m_context_swap_frames >= 30 )
				{
					m_context_swap_active = false;
					if ( const auto cmd_fn = PATTERN( patterns::engine_client_cmd ) )
					{
						memory::call<void>( cmd_fn, addresses::globals::source2engine_to_client, 0, "cancelselect", 0x7ffef001 );
					}
				}
			}
			else if ( m_context_swap_active )
			{
				m_context_swap_active = false;
				if ( const auto cmd_fn = PATTERN( patterns::engine_client_cmd ) )
				{
					memory::call<void>( cmd_fn, addresses::globals::source2engine_to_client, 0, "cancelselect", 0x7ffef001 );
				}
			}

			if ( m_context_swap_active && m_context_swap_frames < 12 )
			{
				return;
			}
		}

		const auto active_panel = find_script_panel( );
		if ( active_panel && m_script_panel && active_panel != m_script_panel )
		{
			m_script_injected = false;
			m_script_panel = 0;
			m_preview_pawn = 0;
			m_camera = 0;
			m_camera_pawn = 0;
		}

		if ( !m_script_injected )
		{
			++m_init_throttle;
			if ( m_init_throttle > 10 && ( m_init_throttle % 60 ) != 0 )
			{
				return;
			}
			if ( !create_panel( ) )
			{
				return;
			}
		}

		find_preview_camera( );
	}

	void model_preview::set_ready_for_display( bool ready, bool kick )
	{
		if ( !m_ui_engine || !m_script_panel || !memory::is_valid_address( m_script_panel ) ||
			!addresses::globals::panorama || find_script_panel( ) != m_script_panel ||
			memory::call_vfunc<std::uintptr_t>( addresses::globals::panorama, 13 ) != m_ui_engine ||
            !preview_script_target_valid( m_ui_engine ) )
		{
			return;
		}

		if ( m_kind == preview_kind::visuals_player )
		{
			auto kick_obj = xorstr( k_kick_script );
			auto ready_obj = xorstr( k_ready_script );
			auto pause_obj = xorstr( k_pause_script );
			const auto* script = ready
				? ( kick ? kick_obj.crypt_get( ) : ready_obj.crypt_get( ) )
				: pause_obj.crypt_get( );
			memory::call_vfunc<void>(
				m_ui_engine,
				77,
				reinterpret_cast<void*>( m_script_panel ),
				static_cast<const char*>( script ),
				"",
				static_cast<std::uint64_t>( 1 ) );
			return;
		}

		const char* container_name = "SkinAgentPreviewRoot";
		const char* panel_name = "SkinAgentPreview";

		char script[ 1024 ];
		if ( ready )
		{
			std::snprintf( script, sizeof( script ), R"PANORAMA(
(function () {
    var node = $.GetContextPanel();
    if (!node) return;
    var host = node.FindChildTraverse('%s');
    if (!host) {
        for (var i = 0; i < 24; ++i) {
            var parent = node.GetParent ? node.GetParent() : null;
            if (!parent) break;
            node = parent;
        }
        host = node.FindChildTraverse('%s');
    }
    if (!host) return;
    host.style.visibility = 'visible';
    var p = host.FindChildTraverse('%s');
    if (!p) return;
    try {
        if (p.SetReadyForDisplay) p.SetReadyForDisplay(true);
        if (p.SetWorkshopPreviewIdleAnimation) p.SetWorkshopPreviewIdleAnimation(true);
        p.style.opacity = '1.0';
        p.style.visibility = 'visible';
    } catch (e) {}
})();
)PANORAMA", container_name, container_name, panel_name );
		}
		else
		{
			std::snprintf( script, sizeof( script ), R"PANORAMA(
(function () {
    var node = $.GetContextPanel();
    if (!node) return;
    var host = node.FindChildTraverse('%s');
    if (!host) {
        for (var i = 0; i < 24; ++i) {
            var parent = node.GetParent ? node.GetParent() : null;
            if (!parent) break;
            node = parent;
        }
        host = node.FindChildTraverse('%s');
    }
    if (!host) return;
    var p = host.FindChildTraverse('%s');
    if (p && p.SetReadyForDisplay) {
        try {
            p.SetReadyForDisplay(false);
            if (p.SetWorkshopPreviewIdleAnimation) p.SetWorkshopPreviewIdleAnimation(false);
        } catch (e) {}
    }
    host.style.visibility = 'collapse';
})();
)PANORAMA", container_name, container_name, panel_name );
		}

		memory::call_vfunc<void>(
			m_ui_engine,
			77,
			reinterpret_cast<void*>( m_script_panel ),
			script,
			"",
			static_cast<std::uint64_t>( 1 ) );
	}

	void model_preview::clear_texture( )
	{
		__try
		{
			if ( m_kind == preview_kind::visuals_player )
				preview_projection::set_occluded_texture( nullptr );
			auto* prev = static_cast< ID3D11ShaderResourceView* >( m_current_texture.exchange( nullptr, std::memory_order_acq_rel ) );
			if ( prev )
			{
				prev->Release( );
			}
		}
		__except ( EXCEPTION_EXECUTE_HANDLER )
		{
		}
	}

	void model_preview::reset( )
	{
		clear_texture( );
		if ( m_kind == preview_kind::visuals_player )
		{
			preview_projection::set_occluded_texture( nullptr );
			preview_projection::visible_pawn.store( 0, std::memory_order_release );
			preview_projection::occluded_pawn.store( 0, std::memory_order_release );
		}
		m_preview_pawn = 0;
		m_camera = 0;
		m_camera_pawn = 0;
		m_camera_class_hash = 0;
		m_script_injected = false;
		m_ui_engine = 0;
		m_script_panel = 0;
		m_camera_walk_throttle = 0;
		m_state_assert_throttle = 0;
		m_missing_frames = 0;
		m_missing_since_ms = 0;
		cancel_context_swap( );
		m_menu_was_open = true;
		m_init_throttle = 0;
		std::fill( std::begin( m_world_to_clip ), std::end( m_world_to_clip ), 0.0f );
	}

	void model_preview::on_level_change( )
	{
		cancel_context_swap( );
		m_was_in_match = false;
		clear_texture( );
		if ( m_kind == preview_kind::visuals_player )
		{
			preview_projection::set_occluded_texture( nullptr );
			preview_projection::visible_pawn.store( 0, std::memory_order_release );
			preview_projection::occluded_pawn.store( 0, std::memory_order_release );
		}
		m_preview_pawn = 0;
		m_camera = 0;
		m_camera_pawn = 0;
		m_camera_class_hash = 0;
		m_camera_walk_throttle = 0;
		m_script_injected = false;
		m_script_panel = 0;
		m_missing_frames = 0;
		m_missing_since_ms = 0;
		std::fill( std::begin( m_world_to_clip ), std::end( m_world_to_clip ), 0.0f );
	}

	void model_preview::shutdown( )
	{
		reset( );
		m_initialized = false;
	}

	bool model_preview::on_generate_primitives(
		std::uintptr_t owner_entity,
		std::uint32_t owner_hash,
		std::uintptr_t scene_object,
		std::uintptr_t primitive_buffer,
		void( __fastcall* original_fn )( std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t ),
		std::uintptr_t a1,
		std::uintptr_t scene_view )
	{
		if ( !m_initialized || !owner_entity )
		{
			return false;
		}

		if ( !rendering::g_menu.is_open( ) )
		{
			return false;
		}

		if ( owner_hash != "C_CSGO_PreviewPlayer"_hash )
		{
			return false;
		}

		const auto game_scene_node = memory::safe_read<std::uintptr_t>(
			owner_entity + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 );
		if ( !game_scene_node || !memory::is_valid_address( game_scene_node ) )
		{
			return false;
		}
		const auto model_state = game_scene_node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash );
		const auto model_name_ptr = memory::safe_read<std::uintptr_t>(
			model_state + SCHEMA( "CModelState", "m_ModelName"_hash ) ).value_or( 0 );
		if ( !model_name_ptr || !memory::is_valid_address( model_name_ptr ) )
		{
			return false;
		}
		const auto pawn_model = memory::read_string( model_name_ptr, 128 );
		if ( pawn_model.empty( ) )
		{
			return false;
		}

		std::string expect_stem;
		{
			auto path = ( !m_last_custom_model.empty( ) )
				? m_last_custom_model
				: std::string( ( m_team == 3 || m_kind == preview_kind::visuals_player ) ? "agents/models/ctm_sas/ctm_sas_variantf.vmdl" : "agents/models/tm_leet/tm_leet_variantg.vmdl" );
			const auto slash = path.find_last_of( "/\\" );
			if ( slash != std::string::npos )
			{
				path.erase( 0, slash + 1 );
			}
			const auto dot = path.find( ".vmdl" );
			if ( dot != std::string::npos )
			{
				path.erase( dot );
			}
			expect_stem = path;
		}

		const auto visible_preview = preview_projection::visible_pawn.load( std::memory_order_acquire );
		const auto hidden_preview = preview_projection::occluded_pawn.load( std::memory_order_acquire );
		const bool occluded_pass = m_kind == preview_kind::visuals_player && hidden_preview && owner_entity == hidden_preview;
		if ( m_kind == preview_kind::visuals_player )
		{
			if ( visible_preview && hidden_preview && owner_entity != visible_preview && owner_entity != hidden_preview ) return false;
			if ( systems::g_agent_preview.preview_pawn( ) && systems::g_agent_preview.preview_pawn( ) == owner_entity )
			{
				return false;
			}
		}
		else
		{
			if ( systems::g_model_preview.preview_pawn( ) && systems::g_model_preview.preview_pawn( ) == owner_entity )
			{
				return false;
			}
		}

		if ( pawn_model.find( expect_stem ) == std::string::npos )
		{
			return false;
		}

		if ( !occluded_pass ) m_preview_pawn = owner_entity;

#if defined( DEV )
		// Record each newly bound preview once; the associated render view and
		// bone cache are needed to identify the actual preview projection.
		static std::atomic<std::uintptr_t> logged_preview[ 3 ]{};
		static std::atomic<std::uint64_t> last_preview_log_ms[ 3 ]{};
		const auto preview_slot = m_kind == preview_kind::visuals_player ? ( occluded_pass ? 1 : 0 ) : 2;
		const auto now = GetTickCount64( );
		auto last_log = last_preview_log_ms[ preview_slot ].load( std::memory_order_relaxed );
		if ( logged_preview[ preview_slot ].load( std::memory_order_relaxed ) != owner_entity &&
			now - last_log >= 1000 && last_preview_log_ms[ preview_slot ].compare_exchange_strong( last_log, now, std::memory_order_relaxed ) )
		{
			logged_preview[ preview_slot ].store( owner_entity, std::memory_order_relaxed );
			const auto cache = memory::safe_read<std::uintptr_t>( model_state + 0x80 ).value_or( 0 );
			const auto count = memory::safe_read<int>( model_state + 0x8c ).value_or( 0 );
			logging::console::print( "[preview-bind] kind={} pawn={:#x} node={:#x} scene={:#x} view={:#x} bones={:#x} count={}",
				preview_slot, owner_entity, game_scene_node, scene_object, scene_view, cache, count );
		}
#endif

		if ( m_kind != preview_kind::visuals_player )
		{

			original_fn( a1, scene_object, scene_view, primitive_buffer );
			return true;
		}

		const auto& chams_cfg = settings::g_esp.m_player.m_chams;
		const auto subtab = rendering::g_menu.get_subtab( );
		const settings::esp::chams_config* target{ nullptr };

		if ( subtab == 0 )
		{
			target = &chams_cfg.enemy;
		}
		else if ( subtab == 1 )
		{
			target = &chams_cfg.team;
		}
		else
		{
			target = &chams_cfg.local;
		}

		if ( !target || !target->enabled.value )
		{
			return false;
		}

		const auto apply_preview_chams = [ & ]( const settings::esp::chams_config& cfg )
		{
			const auto& layer = occluded_pass ? cfg.secondary : cfg.primary;
			if ( layer.enabled.value )
			{
				features::esp::player::g_chams.apply_layer( primitive_buffer, original_fn, a1, scene_object, scene_view, layer.color, layer.material );
			}
			else
			{
				original_fn( a1, scene_object, scene_view, primitive_buffer );
			}

			if ( cfg.overlay.enabled.value )
			{
				features::esp::player::g_chams.apply_overlay( primitive_buffer, original_fn, a1, scene_object, scene_view, cfg.overlay.color, cfg.overlay.material );
			}
		};

		apply_preview_chams( *target );
		return true;
	}

	void model_preview::set_preview_texture( void* srv )
	{
		if ( !srv )
		{
			return;
		}

		__try
		{
			auto* view = static_cast< ID3D11ShaderResourceView* >( srv );
			auto* prev = static_cast< ID3D11ShaderResourceView* >( m_current_texture.exchange( view, std::memory_order_acq_rel ) );
			if ( prev && prev != view )
			{
				prev->Release( );
			}
		}
		__except ( EXCEPTION_EXECUTE_HANDLER )
		{
		}
	}

	void model_preview::set_team(int team, const std::string& model, int agent, int weapon, int paint, int glove, int glove_paint) {
        std::lock_guard lock(m_request_mutex);
        m_pending_team = team_request{team, model, agent, weapon, paint, glove, glove_paint};
    }

    void model_preview::apply_team( int team, const std::string& custom_model, int agent_def, int weapon_def, int weapon_paint, int glove_def, int glove_paint )
	{
		if ( this->m_team == team && this->m_last_team == team && this->m_last_custom_model == custom_model &&
		     this->m_last_agent_def == agent_def && this->m_last_weapon_def == weapon_def &&
		     this->m_last_weapon_paint == weapon_paint && this->m_last_glove_def == glove_def &&
		     this->m_last_glove_paint == glove_paint )
		{
			return;
		}

        const bool model_changed = (m_last_custom_model != custom_model) || (m_team != team);
		this->m_team = team;
		this->m_last_team = team;
		this->m_last_custom_model = custom_model;
		this->m_last_agent_def = agent_def;
		this->m_last_weapon_def = weapon_def;
		this->m_last_weapon_paint = weapon_paint;
		this->m_last_glove_def = glove_def;
		this->m_last_glove_paint = glove_paint;

		if ( m_kind != preview_kind::visuals_player )
		{

			this->m_last_custom_model = custom_model;
			this->m_team = team;
			if ( !this->m_script_injected || model_changed )
			{
				this->m_script_injected = false;
				create_panel( );
			}
			m_last_team = team;
			m_last_agent_def = agent_def;
			m_last_weapon_def = weapon_def;
			m_last_weapon_paint = weapon_paint;
			m_last_glove_def = glove_def;
			m_last_glove_paint = glove_paint;
		}

		// The player/ESP preview panel has its own fixed model + knife loadout
		// from k_preview_script. Running the agent loadout script against it
		// calls RemoveCharacterModel() and replaces the preview with unrelated
		// gear (usually removing the model entirely), so leave it alone here.
		if ( m_kind == preview_kind::visuals_player )
		{
			return;
		}

		if ( !m_ui_engine || !m_script_panel )
		{
			return;
		}

		const char* container_name = ( m_kind == preview_kind::visuals_player ) ? "ExampleModelPreviewRoot" : "SkinAgentPreviewRoot";
		const char* panel_name = ( m_kind == preview_kind::visuals_player ) ? "ExampleModelPreview" : "SkinAgentPreview";
		const char* team_str = ( team == 3 ) ? "ct" : "t";

		char script[ 2560 ];
		std::snprintf( script, sizeof( script ), R"PANORAMA(
(function () {
    var node = $.GetContextPanel();
    if (!node) return;
    var host = node.FindChildTraverse('%s');
    if (!host) {
        for (var i = 0; i < 24; ++i) {
            var parent = node.GetParent ? node.GetParent() : null;
            if (!parent) break;
            node = parent;
        }
        host = node.FindChildTraverse('%s');
    }
    if (!host) return;
    var panel = host.FindChildTraverse('%s');
    if (!panel) return;
    try {
        var hideGeo = function () {
            try {
                if (panel.SetHideStaticGeometry) panel.SetHideStaticGeometry(true);
                if (panel.SetHideParticles) panel.SetHideParticles(true);
                if (panel.SetTransparentBackground) panel.SetTransparentBackground(true);
            } catch (e) {}
        };
        hideGeo();
        $.Schedule(0.1, hideGeo);
        $.Schedule(0.5, hideGeo);

        var teamStr = '%s';
        var agDef = %d;
        var wDef = %d;
        var wPaint = %d;
        var gDef = %d;
        var gPaint = %d;

        var charId = '';
        if (agDef > 0 && typeof InventoryAPI !== 'undefined' && InventoryAPI.GetFauxItemIDFromDefAndPaintIndex) {
            charId = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(agDef, 0);
        } else if (typeof LoadoutAPI !== 'undefined' && LoadoutAPI.GetItemID) {
            charId = LoadoutAPI.GetItemID(teamStr, 'customplayer');
        }

        var weaponId = '';
        if (wDef > 0 && typeof InventoryAPI !== 'undefined' && InventoryAPI.GetFauxItemIDFromDefAndPaintIndex) {
            weaponId = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(wDef, wPaint);
        } else if (typeof LoadoutAPI !== 'undefined' && LoadoutAPI.GetItemID) {
            weaponId = LoadoutAPI.GetItemID(teamStr, 'rifle1') || LoadoutAPI.GetItemID(teamStr, 'secondary0');
        }

        var glovesId = '';
        if (gDef > 0 && typeof InventoryAPI !== 'undefined' && InventoryAPI.GetFauxItemIDFromDefAndPaintIndex) {
            glovesId = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(gDef, gPaint);
        } else if (typeof LoadoutAPI !== 'undefined' && LoadoutAPI.GetItemID) {
            glovesId = LoadoutAPI.GetItemID(teamStr, 'clothing_hands');
        }

        if (panel.RemoveCharacterModel) panel.RemoveCharacterModel();
        if (typeof CharacterAnims !== 'undefined' && CharacterAnims.PlayAnimsOnPanel) {
            CharacterAnims.PlayAnimsOnPanel({
                panel: panel,
                team: teamStr,
                charItemId: charId || '',
                weaponItemId: weaponId || '',
                glovesItemId: glovesId || '',
                petItemId: '',
                cameraPreset: 26
            });
        }
        if (panel.SetReadyForDisplay) panel.SetReadyForDisplay(true);
        panel.style.opacity = '1.0';
        panel.style.visibility = 'visible';
    } catch (e) {}
})();
)PANORAMA", container_name, container_name, panel_name, team_str, agent_def, weapon_def, weapon_paint, glove_def, glove_paint );

		memory::call_vfunc<void>(
			m_ui_engine,
			77,
			reinterpret_cast<void*>( m_script_panel ),
			script,
			"",
			static_cast<std::uint64_t>( 1 ) );
	}

	void model_preview::equip_weapon( int )
	{
	}

	bool model_preview::world_to_uv( const math::vector3& world, float& u, float& v ) const
	{
		const float w = m_world_to_clip[ 12 ] * world.x + m_world_to_clip[ 13 ] * world.y + m_world_to_clip[ 14 ] * world.z + m_world_to_clip[ 15 ];
		if ( w < 0.001f )
		{
			return false;
		}

		const float inv_w = 1.0f / w;
		const float clip_x = ( m_world_to_clip[ 0 ] * world.x + m_world_to_clip[ 1 ] * world.y + m_world_to_clip[ 2 ] * world.z + m_world_to_clip[ 3 ] ) * inv_w;
		const float clip_y = ( m_world_to_clip[ 4 ] * world.x + m_world_to_clip[ 5 ] * world.y + m_world_to_clip[ 6 ] * world.z + m_world_to_clip[ 7 ] ) * inv_w;

		u = 0.5f + 0.5f * clip_x;
		v = 0.5f - 0.5f * clip_y;
		return true;
	}

	math::vector2 model_preview::uv_to_screen( float u, float v, const math::vector2& min, const math::vector2& max ) const
	{
		return {
			min.x + ( max.x - min.x ) * u,
			min.y + ( max.y - min.y ) * v
		};
	}

	std::uintptr_t weapon_preview::find_script_panel( ) const
	{
		const auto try_root = [ ]( std::uintptr_t global ) -> std::uintptr_t
		{
			if ( !global ) return 0;
			const auto root = memory::safe_read<std::uintptr_t>( global ).value_or( 0 );
			if ( !root ) return 0;
			const auto panel = memory::safe_read<std::uintptr_t>( root + 0x8 ).value_or( 0 );
			const auto vtable = panel ? memory::safe_read<std::uintptr_t>( panel ).value_or( 0 ) : 0;
			if ( vtable && memory::safe_read<std::uintptr_t>( vtable ).value_or( 0 ) )
				return panel;
			return 0;
		};

		const bool in_match = !rendering::g_widgets.s_map_name.empty( );
		if ( in_match )
		{
			if ( const auto hud = try_root( addresses::globals::hud ) ) return hud;
			if ( const auto csgo_hud = try_root( addresses::globals::csgo_hud_panel ) ) return csgo_hud;
		}

		if ( const auto main_menu = try_root( addresses::globals::main_menu_panel ) ) return main_menu;
		if ( const auto hud = try_root( addresses::globals::hud ) ) return hud;
		return try_root( addresses::globals::csgo_hud_panel );
	}

	static inline const char* get_weapon_inspect_camera( int def_index )
	{
		if ( def_index >= 500 && def_index <= 526 ) return "cam_melee";
		if ( def_index >= 5027 && def_index <= 5035 ) return "cam_gloves";

		switch ( def_index )
		{
		case 9:  return "cam_7";
		case 40: return "cam_7";
		case 14: return "cam_7";
		case 60: return "cam_7";
		case 11: return "cam_6";
		case 38: return "cam_6";
		case 35: return "cam_6";
		case 28: return "cam_6";
		case 7:  return "cam_5";
		case 16: return "cam_5";
		case 10: return "cam_5";
		case 39: return "cam_5";
		case 25: return "cam_5";
		case 8:  return "cam_4";
		case 13: return "cam_4";
		case 23: return "cam_4";
		case 24: return "cam_4";
		case 26: return "cam_4";
		case 27: return "cam_4";
		case 29: return "cam_4";
		case 64: return "cam_3";
		case 61: return "cam_3";
		case 2:  return "cam_3";
		case 30: return "cam_3";
		case 1:  return "cam_2";
		case 3:  return "cam_2";
		case 4:  return "cam_2";
		case 32: return "cam_2";
		case 36: return "cam_2";
		case 63: return "cam_2";
		case 31: return "cam_1";
		default: break;
		}
		return "cam_4";
	}

	bool weapon_preview::create_panel( )
	{
		if ( m_script_injected ) return true;
		if ( !addresses::globals::panorama ) return false;
		const auto script_panel = find_script_panel( );
		if ( !script_panel ) return false;
		const auto ui_engine = memory::call_vfunc<std::uintptr_t>( addresses::globals::panorama, 13 );
		if ( !ui_engine ) return false;

		m_ui_engine = ui_engine;
		m_script_panel = script_panel;

		static constexpr const char k_weapon_preview_init_script[ ] = R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    if (!root) return;
    var old = root.FindChildTraverse('SkinWeaponPreviewRoot');
    if (old) {
        try { old.DeleteAsync(0.0); } catch (e) {}
    }
    var container = $.CreatePanel('Panel', root, 'SkinWeaponPreviewRoot', {
        hittest: false,
        style: 'width: 1024px; height: 1024px; opacity: 0.01; position: 0px 0px 0px; z-index: -99998;'
    });
    if (!container) return;

    var panel = $.CreatePanel('MapItemPreviewPanel', container, 'SkinWeaponPreview', {
        map: 'ui/buy_menu',
        camera: 'cam_default',
        'require-composition-layer': true,
        'composition-layer-texture-name': 'skin_weapon_preview',
        'pin-fov': 'vertical',
        'transparent-background': false,
        'disable-depth-of-field': true,
        'panzoom_enabled': true,
        'hide_while_waiting_for_composite_materials': true,
        initial_entity: 'item',
        player: false,
        mouse_rotate: true,
        hittest: false,
        style: 'width: 100%; height: 100%;'
    });
    if (!panel) return;
    try {
        var fauxId = BigInt('0xF000000000000000') | BigInt(7);
        panel.SetActiveItem(0);
        panel.SetItemItemId(fauxId, '');
        if (panel.SetReadyForDisplay) panel.SetReadyForDisplay(true);
        panel.style.opacity = '1.0';
        panel.style.visibility = 'visible';
    } catch (e) {}
})();
)PANORAMA";

		memory::call_vfunc<void>(
			m_ui_engine,
			77,
			reinterpret_cast<void*>( m_script_panel ),
			k_weapon_preview_init_script,
			"",
			static_cast<std::uint64_t>( 1 ) );
		m_script_injected = true;
		return true;
	}

	bool weapon_preview::initialize( )
	{
		m_initialized = true;
		m_current_texture.store( nullptr, std::memory_order_release );
		m_script_injected = false;
		m_ui_engine = 0;
		m_script_panel = 0;
		m_last_def_index = -1;
		m_last_paint_kit = -1;
		m_init_throttle = 0;
		m_state_throttle = 0;
		m_menu_was_open = true;
		return true;
	}

	void weapon_preview::update( )
	{
		if ( !m_initialized ) return;
		const auto menu_open = rendering::g_menu.is_open( ) && rendering::g_menu.get_tab() == 2;
		if ( !menu_open ) return;

		static int s_diag_frame = 0;
		if ( ( ++s_diag_frame % 300 ) == 0 )
		{
			logging::console::print(
				"[wpnD] injected={} panel={:#x} engine={:#x} tex={} def={} pk={}",
				m_script_injected, m_script_panel, m_ui_engine, has_texture( ), m_last_def_index, m_last_paint_kit );
		}

		const auto active_panel = find_script_panel( );
		if ( active_panel && m_script_panel && active_panel != m_script_panel )
		{
			m_script_injected = false;
			m_script_panel = 0;
			m_last_def_index = -1;
			m_last_paint_kit = -1;
		}

		if ( !m_script_injected )
		{
			++m_init_throttle;
			if ( m_init_throttle > 10 && ( m_init_throttle % 60 ) != 0 ) return;
			create_panel( );
		}
	}

	void weapon_preview::inspect_weapon( int def_index, int paint_kit, const std::vector<int>& sticker_kits, int charm_kit )
	{
		static int s_last_def = -1;
		static int s_last_pk = -1;
		static int s_last_charm = -1;
		static std::size_t s_last_stk_hash = 0;

		std::size_t stk_hash = 0;
		for ( auto s : sticker_kits ) stk_hash = ( stk_hash * 31 ) + static_cast<std::size_t>( s );

		if ( s_last_def == def_index && s_last_pk == paint_kit && s_last_charm == charm_kit && s_last_stk_hash == stk_hash )
			return;

		if ( !m_ui_engine || !m_script_panel )
		{
			create_panel( );
			if ( !m_ui_engine || !m_script_panel )
				return;
		}

		s_last_def = def_index;
		s_last_pk = paint_kit;
		s_last_charm = charm_kit;
		s_last_stk_hash = stk_hash;

		logging::console::print(
			"[wpnD] inspect def={} pk={} stickers={} charm={}",
			def_index, paint_kit, sticker_kits.size( ), charm_kit );

		const bool is_knife = ( def_index >= 500 && def_index <= 526 );
		const bool is_glove = ( def_index >= 5027 && def_index <= 5035 );
		const int active_slot = is_knife ? 8 : ( is_glove ? 7 : 0 );
		const char* cam = get_weapon_inspect_camera( def_index );

		std::string sticker_js = "[";
		for ( std::size_t i = 0; i < sticker_kits.size(); ++i )
		{
			if ( i > 0 ) sticker_js += ",";
			sticker_js += std::to_string( sticker_kits[i] );
		}
		sticker_js += "]";

		char script[ 3584 ];
		std::snprintf( script, sizeof( script ), R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    if (!root) return;
    var host = root.FindChildTraverse('SkinWeaponPreviewRoot');
    if (!host) {
        host = $.CreatePanel('Panel', root, 'SkinWeaponPreviewRoot', {
            hittest: false,
            style: 'width: 1024px; height: 1024px; opacity: 0.01; position: 0px 0px 0px; z-index: -99998;'
        });
    }
    if (!host) return;

    var panel = host.FindChildTraverse('SkinWeaponPreview');
    if (!panel) {
        panel = $.CreatePanel('MapItemPreviewPanel', host, 'SkinWeaponPreview', {
            map: 'ui/buy_menu',
            camera: '%s',
            'require-composition-layer': true,
            'composition-layer-texture-name': 'skin_weapon_preview',
            'pin-fov': 'vertical',
            'transparent-background': false,
            'disable-depth-of-field': true,
            'panzoom_enabled': true,
            'hide_while_waiting_for_composite_materials': true,
            initial_entity: 'item',
            player: false,
            mouse_rotate: false,
            hittest: false,
            style: 'width: 100%%; height: 100%%;'
        });
    }
    if (!panel) return;
    try {
        var hideGeo = function() {
            try {
                if (panel.SetHideStaticGeometry) panel.SetHideStaticGeometry(true);
                if (panel.SetHideParticles) panel.SetHideParticles(true);
            } catch(e) {}
        };
        hideGeo();
        $.Schedule(0.05, hideGeo);
        $.Schedule(0.2, hideGeo);
        var fauxId = '';
        if (typeof InventoryAPI !== 'undefined' && InventoryAPI.GetFauxItemIDFromDefAndPaintIndex) {
            fauxId = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(%d, %d);
        }
        if (!fauxId) {
            try {
                var pkNum = BigInt(%d);
                var defNum = BigInt(%d);
                fauxId = (BigInt('0xF000000000000000') | (pkNum * BigInt(65536)) | defNum).toString();
            } catch (e) {}
        }
        fauxId = String(fauxId);
        if (panel.RemoveItemModel) panel.RemoveItemModel();
        panel.SetActiveItem(%d);
        panel.SetItemItemId(fauxId, '');

        var stickers = %s;
        var charm = %d;
        if (typeof InventoryAPI !== 'undefined' && InventoryAPI.PreviewStickerInModelPanel) {
            for (var s = 0; s < stickers.length; ++s) {
                if (stickers[s] > 0) {
                    var sDef = InventoryAPI.GetItemDefinitionIndexFromDefinitionName('sticker');
                    var sKit = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(sDef, stickers[s]);
                    InventoryAPI.PreviewStickerInModelPanel(sKit, s, panel);
                }
            }
            if (charm > 0) {
                var cDef = InventoryAPI.GetItemDefinitionIndexFromDefinitionName('keychain');
                var cKit = InventoryAPI.GetFauxItemIDFromDefAndPaintIndex(cDef, charm);
                InventoryAPI.PreviewStickerInModelPanel(cKit, 0, panel);
            }
        }

        if (panel.TransitionToCamera) panel.TransitionToCamera('%s', 0.0);
        if (panel.SetReadyForDisplay) panel.SetReadyForDisplay(true);
        panel.style.opacity = '1.0';
        panel.style.visibility = 'visible';
    } catch (e) {}
})();
)PANORAMA", cam, def_index, paint_kit, paint_kit, def_index, active_slot, sticker_js.c_str(), charm_kit, cam );

		memory::call_vfunc<void>(
			m_ui_engine,
			77,
			reinterpret_cast<void*>( m_script_panel ),
			script,
			"",
			static_cast<std::uint64_t>( 1 ) );
	}

	void weapon_preview::set_rotation( float pitch, float yaw )
	{
		if ( !m_ui_engine || !m_script_panel ) return;
		char script[ 512 ];
		std::snprintf( script, sizeof( script ), R"PANORAMA(
(function () {
    var root = $.GetContextPanel();
    if (!root) return;
    var host = root.FindChildTraverse('SkinWeaponPreviewRoot');
    if (!host) return;
    var panel = host.FindChildTraverse('SkinWeaponPreview');
    if (!panel) return;
    try {
        if (panel.SetModelRotation) panel.SetModelRotation(%.2f, %.2f, 0.0);
        if (panel.SetModelRotationTarget) panel.SetModelRotationTarget(%.2f, %.2f, 0.0);
        if (panel.SetRotation) panel.SetRotation(%.2f, %.2f, 0.0);
        if (panel.FireEntityInput) {
            panel.FireEntityInput('item', 'SetAngles', String(%.2f) + ' ' + String(%.2f) + ' 0');
        }
    } catch (e) {}
})();
)PANORAMA", pitch, yaw, pitch, yaw, pitch, yaw, pitch, yaw );

		memory::call_vfunc<void>(
			m_ui_engine,
			77,
			reinterpret_cast<void*>( m_script_panel ),
			script,
			"",
			static_cast<std::uint64_t>( 1 ) );
	}

	void weapon_preview::set_preview_texture( void* srv )
	{
		if ( !srv ) return;
		__try
		{
			auto* view = static_cast< ID3D11ShaderResourceView* >( srv );
			auto* prev = static_cast< ID3D11ShaderResourceView* >( m_current_texture.exchange( view, std::memory_order_acq_rel ) );
			if ( prev && prev != view )
			{
				prev->Release( );
			}
		}
		__except ( EXCEPTION_EXECUTE_HANDLER )
		{
		}
	}

	void weapon_preview::clear_texture( )
	{
		__try
		{
			auto* prev = static_cast< ID3D11ShaderResourceView* >( m_current_texture.exchange( nullptr, std::memory_order_acq_rel ) );
			if ( prev ) prev->Release( );
		}
		__except ( EXCEPTION_EXECUTE_HANDLER ) {}
	}

	void weapon_preview::reset( )
	{
		clear_texture( );
		m_script_injected = false;
		m_ui_engine = 0;
		m_script_panel = 0;
		m_last_def_index = -1;
		m_last_paint_kit = -1;
	}

	void weapon_preview::on_level_change( )
	{
		clear_texture( );
		m_script_injected = false;
		m_script_panel = 0;
		m_last_def_index = -1;
		m_last_paint_kit = -1;
	}

	void weapon_preview::shutdown( )
	{
		reset( );
		m_initialized = false;
	}

}
