	void prediction::capture_prestate( std::uintptr_t local_pawn, std::uintptr_t movement_services )
	{
		this->m_prestate.flags = memory::read<std::uint32_t>( local_pawn + SCHEMA( "C_BaseEntity", "m_fFlags"_hash ) );
		this->m_prestate.velocity = memory::read<math::vector3>( local_pawn + SCHEMA( "C_BaseEntity", "m_vecAbsVelocity"_hash ) );

		const auto vel_networked = local_pawn + SCHEMA( "C_BaseEntity", "m_vecVelocity"_hash );
		const math::vector3 tv{
			memory::read<float>( vel_networked + 0x10 ),
			memory::read<float>( vel_networked + 0x18 ),
			memory::read<float>( vel_networked + 0x20 )
		};

		const auto is_finite_v = []( const math::vector3& v ) {
			return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
		};

		if ( is_finite_v( tv ) && ( tv - this->m_prestate.velocity ).length( ) < 120.0f )
			this->m_prestate.networked_velocity = tv;
		else
			this->m_prestate.networked_velocity = this->m_prestate.velocity;

		this->m_prestate.stamina = memory::read<float>( movement_services + SCHEMA( "CCSPlayer_MovementServices", "m_flStamina"_hash ) );
		this->m_prestate.surface_friction = memory::read<float>( movement_services + SCHEMA( "CPlayer_MovementServices_Humanoid", "m_flSurfaceFriction"_hash ) );

		this->m_prestate.last_movement_impulses.x = memory::read<float>( movement_services + SCHEMA( "CPlayer_MovementServices", "m_flCmdForwardMove"_hash ) );
		this->m_prestate.last_movement_impulses.y = memory::read<float>( movement_services + SCHEMA( "CPlayer_MovementServices", "m_flCmdLeftMove"_hash ) );
		this->m_prestate.last_movement_impulses.z = memory::read<float>( movement_services + SCHEMA( "CPlayer_MovementServices", "m_flCmdUpMove"_hash ) );

		const auto game_scene_node = memory::read<std::uintptr_t>( local_pawn + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) );
		if ( game_scene_node )
		{
			this->m_prestate.origin = memory::read<math::vector3>( game_scene_node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) );

			const auto origin_networked = game_scene_node + SCHEMA( "CGameSceneNode", "m_vecOrigin"_hash );
			math::vector3 to{
				memory::read<float>( origin_networked + 0x18 ),
				memory::read<float>( origin_networked + 0x20 ),
				memory::read<float>( origin_networked + 0x28 )
			};
			const auto uncell = []( float tick, float drawn ) { return tick + 1024.0f * std::round( ( drawn - tick ) / 1024.0f ); };
			to = { uncell( to.x, this->m_prestate.origin.x ), uncell( to.y, this->m_prestate.origin.y ), uncell( to.z, this->m_prestate.origin.z ) };

			if ( is_finite_v( to ) && ( to - this->m_prestate.origin ).length( ) < 24.0f )
				this->m_prestate.networked_origin = to;
			else
				this->m_prestate.networked_origin = this->m_prestate.origin;
		}
	}
