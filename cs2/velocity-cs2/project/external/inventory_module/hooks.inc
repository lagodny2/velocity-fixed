	ID3D11ShaderResourceView* __fastcall cheat::get_resource_view( void* texture_manager, void** texture, char a3, char a4, const char* a5 )
	{
		auto* srv = m_get_resource_view.call< ID3D11ShaderResourceView* >( texture_manager, texture, a3, a4, a5 );
		if ( !srv || !texture || a4 != 0 )
		{
			return srv;
		}

		// The main-menu preview can be created before our menu is opened.
		// Capture its composition layer during that warm-up as well.
		if ( !rendering::g_menu.is_open( ) && systems::g_model_preview.has_texture( ) )
		{
			return srv;
		}

		__try
		{



			const auto current = static_cast< ID3D11ShaderResourceView* >( systems::g_model_preview.texture( ) );
			// After a level change the old handle can be reused by an unrelated
			// texture. Re-identify it by name when the cached view was cleared.
			if ( current && texture == s_preview_texture_handle )
			{
				if ( current != srv )
				{
					if (systems::g_model_preview.texture() != srv) { srv->AddRef(); systems::g_model_preview.set_preview_texture(srv); }
				}
				return srv;
			}

			if ( texture == s_agent_preview_handle )
			{
				if (systems::g_agent_preview.texture() != srv) { srv->AddRef(); systems::g_agent_preview.set_preview_texture(srv); }
				return srv;
			}

			if ( texture == s_weapon_preview_handle )
			{
				if (systems::g_weapon_preview.get_texture() != srv) { srv->AddRef(); systems::g_weapon_preview.set_preview_texture(srv); }
				return srv;
			}

			const auto name_field = memory::safe_read<const char**>(reinterpret_cast<std::uintptr_t>(texture) + sizeof(void*)).value_or(nullptr);
			if ( !name_field || !memory::is_valid_address( reinterpret_cast<std::uintptr_t>( name_field ) ) )
			{
				return srv;
			}

			const auto texture_name_ptr = memory::safe_read<const char*>(reinterpret_cast<std::uintptr_t>(name_field)).value_or(nullptr);
            const auto name_copy = texture_name_ptr ? memory::safe_read<std::array<char, 128>>(reinterpret_cast<std::uintptr_t>(texture_name_ptr)) : std::nullopt;
            if (!name_copy) return srv;
            char texture_name[128]{};
            std::memcpy(texture_name, name_copy->data(), sizeof(texture_name) - 1);
			if ( !texture_name[0] )
			{
				return srv;
			}

			static constexpr const char k_occluded_texture_name[ ] = "velocity_occluded_preview";
			if ( std::strstr( texture_name, k_occluded_texture_name ) != nullptr &&
				preview_projection::occluded_texture.load( std::memory_order_acquire ) != srv )
			{
				preview_projection::set_occluded_texture( srv );
			}

			static constexpr const char k_preview_texture_name[ ] = "example_model_preview";
			if ( std::strstr( texture_name, k_preview_texture_name ) != nullptr )
			{
				s_preview_texture_handle = texture;
				if (systems::g_model_preview.texture() != srv) { srv->AddRef(); systems::g_model_preview.set_preview_texture(srv); }
			}

			static constexpr const char k_agent_preview_name[ ] = "skin_agent_preview";
			if ( std::strstr( texture_name, k_agent_preview_name ) != nullptr )
			{
				s_agent_preview_handle = texture;
				if (systems::g_agent_preview.texture() != srv) { srv->AddRef(); systems::g_agent_preview.set_preview_texture(srv); }
			}

			static constexpr const char k_weapon_preview_name[ ] = "skin_weapon_preview";
			if ( std::strstr( texture_name, k_weapon_preview_name ) != nullptr )
			{
				s_weapon_preview_handle = texture;
				if (systems::g_weapon_preview.get_texture() != srv) { srv->AddRef(); systems::g_weapon_preview.set_preview_texture(srv); }
			}
		}
		__except ( EXCEPTION_EXECUTE_HANDLER )
		{
		}

		return srv;
	}

	void* __fastcall cheat::so_cache_subscribed( void* player_inventory, const void* owner, std::int64_t unk )
	{
		auto* result = m_so_cache_subscribed.call<void*>( player_inventory, owner, unk );

		features::changer::inventory_changer::get( ).on_so_cache_subscribed(
			player_inventory,
			reinterpret_cast<const features::changer::gcsdk::soid_t*>( owner ) );

		return result;
	}

	void __fastcall cheat::equip_item_in_loadout( void* manager, int team, int slot, std::uint64_t item_id )
	{
		__try
		{
			features::changer::inventory_changer::get( ).on_equip_item_in_loadout( team, slot, item_id );

			m_equip_item_in_loadout.call<void>( manager, team, slot, item_id );
		}
		__except ( EXCEPTION_EXECUTE_HANDLER )
		{
		}
	}
