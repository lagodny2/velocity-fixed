	void menu::draw_esp_preview( float x, float y, float w, float h, int subtab ) const
	{
		auto& dl = xui::draw::current( );
		const auto& esp = settings::g_esp;
		const auto& p = esp.m_player;

		const auto is_enemy = ( subtab == 0 );
		const auto is_team = ( subtab == 1 );

		static int s_last_esp_sync_subtab = -1;
		if ( s_last_esp_sync_subtab != subtab )
		{
			s_last_esp_sync_subtab = subtab;
			const int sync_side = ( subtab == 0 ) ? 1 : 0;
			detail::sync_agent_preview_gear( sync_side );
		}

		const auto& ov = is_enemy ? p.m_overlay[ 0 ] : is_team ? p.m_overlay[ 1 ] : p.m_overlay[ 0 ];
		const auto& chams = is_enemy ? p.m_chams.enemy : is_team ? p.m_chams.team : p.m_chams.local;
		const auto& glow = is_enemy ? p.m_glow.enemy : is_team ? p.m_glow.team : p.m_glow.local;
		auto* preview_esp_font = rendering::g_fonts.get_esp_font( static_cast<int>( p.font.value ) );
		dl.push_clip( x, y, w, h );

		static float split_ratio = 0.5f;
		static bool split_dragging = false;
		auto& input = xui::ctx( ).input;
		const float old_split_x = x + w * split_ratio;
		if ( input.mouse_clicked && !xui::ctx( ).overlay_blocking( ) &&
			input.mouse_x >= old_split_x - 8.0f && input.mouse_x <= old_split_x + 8.0f &&
			input.mouse_y >= y && input.mouse_y <= y + h ) split_dragging = true;
		if ( !input.mouse_down ) split_dragging = false;
		if ( split_dragging && w > 0.0f ) split_ratio = std::clamp( ( input.mouse_x - x ) / w, 0.0f, 1.0f );
		const float split_x = x + w * split_ratio;

		const auto render_size = std::min( w * 1.85f, h * 0.98f );
		const auto render_x = x + ( w - render_size ) * 0.5f;
		const auto render_y = y + ( h - render_size ) * 0.5f - 2.0f;

		auto* preview_tex = systems::g_model_preview.get_texture( );
		if ( !preview_tex )
		{

			const auto spin_cx = std::floorf( x + w * 0.5f );
			const auto spin_cy = std::floorf( y + h * 0.5f );
			const auto time = static_cast< float >( GetTickCount64( ) % 3600000 ) * 0.001f;
			const auto base_angle = time * 4.5f;

			constexpr int segments = 28;
			constexpr float arc_span = 4.8f;
			constexpr float radius = 15.0f;
			constexpr float thickness = 2.5f;

			for ( int i = 0; i < segments; ++i )
			{
				const float t0 = static_cast< float >( i ) / static_cast< float >( segments );
				const float t1 = static_cast< float >( i + 1 ) / static_cast< float >( segments );

				const float a0 = base_angle + t0 * arc_span;
				const float a1 = base_angle + t1 * arc_span;

				const float p0_x = spin_cx + std::cos( a0 ) * radius;
				const float p0_y = spin_cy + std::sin( a0 ) * radius;
				const float p1_x = spin_cx + std::cos( a1 ) * radius;
				const float p1_y = spin_cy + std::sin( a1 ) * radius;

				const auto alpha = static_cast< std::uint8_t >( 245.0f * ( t1 * t1 ) );
				if ( alpha > 4 )
				{
					dl.line( p0_x, p0_y, p1_x, p1_y, xdraw::color{ 255, 255, 255, alpha }, thickness );
				}
			}

			dl.pop_clip( );
			return;
		}

		const auto projected = preview_projection::get( );
		const auto now = GetTickCount64( );
		const bool projection_fresh = projected.time_ms && now >= projected.time_ms && now - projected.time_ms < 500;
		const auto project_bone = [&]( std::size_t id, math::vector2& point )
		{
			if ( !projection_fresh || id >= projected.bones.size( ) || !projected.bones[id].valid ) return false;
			point = { render_x + projected.bones[id].u * render_size, render_y + projected.bones[id].v * render_size };
			return true;
		};
		float bx{}, by{}, bw{}, bh{};
		bool has_3d_bounds = false;
		bool valid_3d_projection = false;
		const auto hidden_tex = preview_projection::occluded_texture.load( std::memory_order_acquire );
		if ( hidden_tex && projection_fresh && projected.hidden_aligned )
		{
			dl.push_clip( x, y, split_x - x, h );
			dl.image( render_x + projected.hidden_offset_u * render_size, render_y + projected.hidden_offset_v * render_size,
				render_size * projected.hidden_scale, render_size * projected.hidden_scale, hidden_tex );
			dl.pop_clip( );
			dl.push_clip( split_x, y, x + w - split_x, h );
			dl.image( render_x, render_y, render_size, render_size, preview_tex );
			dl.pop_clip( );
		}
		else dl.image( render_x, render_y, render_size, render_size, preview_tex );

		if ( projection_fresh )
		{
			constexpr std::array ids{
				cstypes::bone_ids::pelvis, cstypes::bone_ids::spine_1, cstypes::bone_ids::spine_2,
				cstypes::bone_ids::spine_3, cstypes::bone_ids::spine_4, cstypes::bone_ids::neck, cstypes::bone_ids::head,
				cstypes::bone_ids::left_clavicle, cstypes::bone_ids::left_shoulder, cstypes::bone_ids::left_elbow, cstypes::bone_ids::left_hand,
				cstypes::bone_ids::right_clavicle, cstypes::bone_ids::right_shoulder, cstypes::bone_ids::right_elbow, cstypes::bone_ids::right_hand,
				cstypes::bone_ids::left_hip, cstypes::bone_ids::left_knee, cstypes::bone_ids::left_foot,
				cstypes::bone_ids::right_hip, cstypes::bone_ids::right_knee, cstypes::bone_ids::right_foot };
			float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
			int count = 0;
			for ( auto id : ids )
			{
				math::vector2 p{};
				if ( !project_bone( id, p ) ) continue;
				min_x = std::min( min_x, p.x ); max_x = std::max( max_x, p.x );
				min_y = std::min( min_y, p.y ); max_y = std::max( max_y, p.y );
				++count;
			}
			valid_3d_projection = count >= 6 && max_y - min_y >= render_size * 0.40f &&
				max_y - min_y <= render_size * 1.15f && max_x - min_x <= render_size * 0.90f &&
				( min_x + max_x ) * 0.5f >= render_x + render_size * 0.20f &&
				( min_x + max_x ) * 0.5f <= render_x + render_size * 0.80f;
			if ( valid_3d_projection )
			{
				const float pad_x = render_size * 0.04f;
				bx = std::floorf( min_x - pad_x );
				by = std::floorf( min_y - render_size * 0.04f );
				bw = std::floorf( max_x - min_x + pad_x * 2.0f );
				bh = std::floorf( max_y - min_y + render_size * 0.09f );
				has_3d_bounds = true;
			}
		}

		if ( !has_3d_bounds )
		{

			const float model_top = render_y + render_size * 0.08f;
			const float model_bottom = render_y + render_size * 0.94f;
			const float model_h = model_bottom - model_top;
			const float model_w = std::floorf( model_h * 0.56f );
			const float model_cx = render_x + render_size * 0.50f;

			bx = std::floorf( model_cx - model_w * 0.5f );
			by = std::floorf( model_top );
			bw = model_w;
			bh = std::floorf( model_h );
			has_3d_bounds = true;
		}

		if ( glow.enabled.value )
		{
			const auto g_col = glow.color.value;
			auto projected_glow = false;

			if ( valid_3d_projection )
			{
				constexpr auto none{ ~0u };
				constexpr std::array glow_chains
				{
					std::array{ cstypes::bone_ids::head, cstypes::bone_ids::neck, cstypes::bone_ids::spine_4, cstypes::bone_ids::spine_3, cstypes::bone_ids::spine_2, cstypes::bone_ids::spine_1, cstypes::bone_ids::pelvis },
					std::array{ cstypes::bone_ids::left_hand, cstypes::bone_ids::left_elbow, cstypes::bone_ids::left_shoulder, cstypes::bone_ids::left_clavicle, cstypes::bone_ids::spine_4, none, none },
					std::array{ cstypes::bone_ids::right_hand, cstypes::bone_ids::right_elbow, cstypes::bone_ids::right_shoulder, cstypes::bone_ids::right_clavicle, cstypes::bone_ids::spine_4, none, none },
					std::array{ cstypes::bone_ids::left_foot, cstypes::bone_ids::left_knee, cstypes::bone_ids::left_hip, cstypes::bone_ids::pelvis, none, none, none },
					std::array{ cstypes::bone_ids::right_foot, cstypes::bone_ids::right_knee, cstypes::bone_ids::right_hip, cstypes::bone_ids::pelvis, none, none, none },
				};

				int glow_pts = 0;
				for ( const auto& chain : glow_chains )
				{
					for ( std::size_t i = 0; i + 1 < chain.size( ); ++i )
					{
						const auto a = chain[ i ];
						const auto b = chain[ i + 1 ];
						if ( a == none || b == none || a >= 32 || b >= 32 )
							break;

						math::vector2 p1{}, p2{};
						if ( !project_bone( a, p1 ) || !project_bone( b, p2 ) ) continue;
						const auto radius = ( a == cstypes::bone_ids::head ) ? 10.0f : 7.0f;

						constexpr int steps = 6;
						for ( int s = 0; s <= steps; ++s )
						{
							const float t = static_cast< float >( s ) / steps;
							xdraw::get_glow( ).circle_filled(
								std::lerp( p1.x, p2.x, t ),
								std::lerp( p1.y, p2.y, t ),
								radius,
								g_col.alpha( static_cast< std::uint8_t >( std::min( 90.0f, g_col.a * 0.45f ) ) ) );
						}
						++glow_pts;
					}
				}

				projected_glow = ( glow_pts > 5 );
			}

			if ( !projected_glow )
			{
				for ( int gi = 4; gi >= 1; --gi )
				{
					const auto g_alpha = static_cast< std::uint8_t >( ( g_col.a / 4.0f ) * ( 1.0f / gi ) );
					dl.rect_filled( bx - gi * 2.0f, by - gi * 2.0f, bw + gi * 4.0f, bh + gi * 4.0f, g_col.alpha( g_alpha ), xdraw::corner_radius{ 8.0f } );
				}
			}
		}

		if ( ov.enabled.value )
		{

			if ( ov.m_skeleton.enabled.value && valid_3d_projection )
			{
				const auto th = std::clamp( ov.m_skeleton.thickness.value, 1.0f, 3.0f );
				constexpr auto none{ ~0u };
				constexpr std::array chains
				{
					std::array{ cstypes::bone_ids::head, cstypes::bone_ids::neck, cstypes::bone_ids::spine_4, cstypes::bone_ids::spine_3, cstypes::bone_ids::spine_2, cstypes::bone_ids::spine_1, cstypes::bone_ids::pelvis },
					std::array{ cstypes::bone_ids::left_hand, cstypes::bone_ids::left_elbow, cstypes::bone_ids::left_shoulder, cstypes::bone_ids::left_clavicle, cstypes::bone_ids::spine_4, none, none },
					std::array{ cstypes::bone_ids::right_hand, cstypes::bone_ids::right_elbow, cstypes::bone_ids::right_shoulder, cstypes::bone_ids::right_clavicle, cstypes::bone_ids::spine_4, none, none },
					std::array{ cstypes::bone_ids::left_foot, cstypes::bone_ids::left_knee, cstypes::bone_ids::left_hip, cstypes::bone_ids::pelvis, none, none, none },
					std::array{ cstypes::bone_ids::right_foot, cstypes::bone_ids::right_knee, cstypes::bone_ids::right_hip, cstypes::bone_ids::pelvis, none, none, none },
				};
				for ( int side = 0; side < 2; ++side )
				{
					const auto skel_col = side == 0 ? ov.m_skeleton.occluded_color.value : ov.m_skeleton.visible_color.value;
					dl.push_clip( side == 0 ? x : split_x, y, side == 0 ? split_x - x : x + w - split_x, h );
					for ( const auto& chain : chains )
					for ( std::size_t i = 0; i + 1 < chain.size( ); ++i )
					{
						const auto a = chain[i], b = chain[i + 1];
						if ( a == none || b == none ) break;
						math::vector2 p1{}, p2{};
						if ( project_bone( a, p1 ) && project_bone( b, p2 ) ) dl.line( p1.x, p1.y, p2.x, p2.y, skel_col, th );
					}
					dl.pop_clip( );
				}
			}

		if ( ov.m_box.enabled.value )
		{
			for ( int side = 0; side < 2; ++side )
			{
			const auto b_col = side == 0 ? ov.m_box.occluded_color.value : ov.m_box.visible_color.value;
			dl.push_clip( side == 0 ? x : split_x, y, side == 0 ? split_x - x : x + w - split_x, h );
			if ( ov.m_box.fill.value )
				dl.rect_filled( bx + 1, by + 1, bw - 2, bh - 2, b_col.alpha( 25 ) );

			if ( ov.m_box.style == settings::esp::player::overlay::box::style_type::full )
			{
				if ( ov.m_box.outline.value )
				{
					dl.rect( bx - 1, by - 1, bw + 2, bh + 2, xdraw::color( 0, 0, 0, 180 ), 1.0f );
					dl.rect( bx + 1, by + 1, bw - 2, bh - 2, xdraw::color( 0, 0, 0, 180 ), 1.0f );
				}
				dl.rect( bx, by, bw, bh, b_col, 1.0f );
			}
			else
			{
				const auto cl = std::min( ov.m_box.corner_length.value, 16.0f );
				auto draw_corner = [ & ]( float cx1, float cy1, float cx2, float cy2, float clen )
				{
					dl.line( cx1, cy1, cx1 + ( cx2 > cx1 ? clen : -clen ), cy1, b_col, 1.0f );
					dl.line( cx1, cy1, cx1, cy1 + ( cy2 > cx1 ? clen : -clen ), b_col, 1.0f );
				};
				draw_corner( bx, by, bx + bw, by + bh, cl );
				draw_corner( bx + bw, by, bx, by + bh, cl );
				draw_corner( bx, by + bh, bx + bw, by, cl );
				draw_corner( bx + bw, by + bh, bx, by, cl );
			}
			dl.pop_clip( );
			}
		}

		if ( ov.m_health_bar.enabled.value )
		{
			const auto hp_col = ov.m_health_bar.full_color.value;
			const auto hp_low = ov.m_health_bar.low_color.value;
			const auto hp_bg = ov.m_health_bar.background_color.value;
			const auto hp_off = ov.m_health_bar.offset.value;
			const auto hp_pos = ov.m_health_bar.position.value;

			const float hp_pct = 0.60f;
			const auto bar_thickness = 3.0f;

			if ( hp_pos == settings::esp::player::overlay::health_bar::position_type::left )
			{
				const auto bar_x = std::floorf( bx - 5.0f - bar_thickness - hp_off );
				const auto bar_y = by;
				const auto bar_w = bar_thickness;
				const auto bar_h = bh;
				const auto fill_h = std::floorf( bar_h * hp_pct );

				dl.rect_filled( bar_x, bar_y, bar_w, bar_h, hp_bg );
				const auto fill_y = bar_y + bar_h - fill_h;
				if ( ov.m_health_bar.gradient.value )
				{
					dl.rect_filled_gradient( bar_x, fill_y, bar_w, fill_h, hp_col, hp_col, hp_low, hp_low );
				}
				else
				{
					dl.rect_filled( bar_x, fill_y, bar_w, fill_h, hp_col );
				}

				if ( ov.m_health_bar.outline_setting.value )
					dl.rect( bar_x - 1, bar_y - 1, bar_w + 2, bar_h + 2, ov.m_health_bar.outline_color.value, 1.0f );

				if ( ov.m_health_bar.show_value.value )
				{
					xdraw::push_font( preview_esp_font );
					dl.text( bar_x - 13.0f, fill_y - 3.0f, "60", ov.m_health_bar.text_color.value, xdraw::text_style::outlined );
					xdraw::pop_font( );
				}
			}
			else if ( hp_pos == settings::esp::player::overlay::health_bar::position_type::top )
			{
				const auto bar_x = bx;
				const auto bar_y = std::floorf( by - 3.0f - bar_thickness - hp_off );
				const auto bar_w = bw;
				const auto bar_h = bar_thickness;
				const auto fill_w = std::floorf( bar_w * hp_pct );

				dl.rect_filled( bar_x, bar_y, bar_w, bar_h, hp_bg );
				dl.rect_filled( bar_x, bar_y, fill_w, bar_h, hp_col );
				if ( ov.m_health_bar.outline_setting.value )
					dl.rect( bar_x - 1, bar_y - 1, bar_w + 2, bar_h + 2, ov.m_health_bar.outline_color.value, 1.0f );

				if ( ov.m_health_bar.show_value.value )
				{
					xdraw::push_font( preview_esp_font );
					dl.text( bar_x + fill_w - 6.0f, bar_y - 9.0f, "60", ov.m_health_bar.text_color.value, xdraw::text_style::outlined );
					xdraw::pop_font( );
				}
			}
			else
			{
				const auto bar_x = bx;
				const auto bar_y = std::floorf( by + bh + 2.0f + hp_off );
				const auto bar_w = bw;
				const auto bar_h = bar_thickness;
				const auto fill_w = std::floorf( bar_w * hp_pct );

				dl.rect_filled( bar_x, bar_y, bar_w, bar_h, hp_bg );
				dl.rect_filled( bar_x, bar_y, fill_w, bar_h, hp_col );
				if ( ov.m_health_bar.outline_setting.value )
					dl.rect( bar_x - 1, bar_y - 1, bar_w + 2, bar_h + 2, ov.m_health_bar.outline_color.value, 1.0f );
			}
		}

		if ( ov.m_ammo_bar.enabled.value )
		{
			const auto ammo_col = ov.m_ammo_bar.full_color.value;
			const auto ammo_bg = ov.m_ammo_bar.background_color.value;
			const auto ammo_y = by + bh + 3.0f;
			const auto ammo_h = 3.0f;

			dl.rect_filled( bx, ammo_y, bw, ammo_h, ammo_bg );
			dl.rect_filled( bx, ammo_y, bw, ammo_h, ammo_col );
			if ( ov.m_ammo_bar.outline_setting.value )
				dl.rect( bx - 1, ammo_y - 1, bw + 2, ammo_h + 2, ov.m_ammo_bar.outline_color.value, 1.0f );
		}

		if ( ov.m_name.enabled.value )
		{
			auto* font_ptr = preview_esp_font;
			if ( !font_ptr || !font_ptr->atlas_srv )
			{
				font_ptr = preview_esp_font;
			}
			if ( !font_ptr || !font_ptr->atlas_srv )
			{
				font_ptr = preview_esp_font;
			}
			xdraw::push_font( font_ptr );

			const auto name_str = "velocity";
			auto [ nw, nh ] = xdraw::measure_text( name_str );
			if ( nw <= 0.0f || nh <= 0.0f )
			{
				font_ptr = preview_esp_font;
				xdraw::pop_font( );
				xdraw::push_font( font_ptr );
				auto fallback_m = xdraw::measure_text( name_str );
				nw = fallback_m.first;
				nh = fallback_m.second;
			}

			const auto avatar_size = std::clamp( nh * 1.5f, 18.0f, 24.0f );
			const auto avatar_gap = 4.0f;
			const auto chip_w = nw + avatar_size + avatar_gap + 10.0f;
			const auto chip_h = std::max( nh, avatar_size );
			const auto chip_x = std::floorf( bx + bw * 0.5f - chip_w * 0.5f );
			const auto name_x = chip_x + avatar_size + avatar_gap + 7.0f;
			const auto name_y = by - nh - 4.0f;
			const auto chip_y = name_y;
			if ( const auto steam_id = steam::user::get_steam_id( ); steam_id )
			{
				if ( auto* avatar = rendering::get_player_avatar( steam_id ) )
					dl.image( chip_x + 4.0f, chip_y + ( chip_h - avatar_size ) * 0.5f, avatar_size, avatar_size, avatar, xdraw::corner_radius{ avatar_size * 0.4f } );
			}

			dl.text( name_x + 1.0f, name_y + 1.0f, name_str, xdraw::color{ 0, 0, 0, 190 } );

			if ( ov.m_name.gradient.value )
			{
				const auto len = std::strlen( name_str );
				auto cur_x = name_x;
				for ( std::size_t i = 0; i < len; ++i )
				{
					const char ch_str[ 2 ]{ name_str[ i ], '\0' };
					const float t = len > 1 ? static_cast< float >( i ) / static_cast< float >( len - 1 ) : 0.0f;
					const auto ch_col = xdraw::color{
						static_cast< std::uint8_t >( std::lerp( static_cast< float >( ov.m_name.color.value.r ), static_cast< float >( ov.m_name.gradient_color.value.r ), t ) ),
						static_cast< std::uint8_t >( std::lerp( static_cast< float >( ov.m_name.color.value.g ), static_cast< float >( ov.m_name.gradient_color.value.g ), t ) ),
						static_cast< std::uint8_t >( std::lerp( static_cast< float >( ov.m_name.color.value.b ), static_cast< float >( ov.m_name.gradient_color.value.b ), t ) ),
						static_cast< std::uint8_t >( std::lerp( static_cast< float >( ov.m_name.color.value.a ), static_cast< float >( ov.m_name.gradient_color.value.a ), t ) )
					};
					dl.text( cur_x, name_y, ch_str, ch_col );
					const auto [ch_w, ch_h] = xdraw::measure_text( ch_str );
					cur_x += ( ch_w > 0.0f ? ch_w : 7.0f );
				}
			}
			else
			{
				dl.text( name_x, name_y, name_str, ov.m_name.color.value );
			}

			xdraw::pop_font( );
		}

		if ( ov.m_weapon.enabled.value )
		{
			const auto ico = systems::g_icons.get( "knife", 0.52f );
			if ( ico && ico->texture )
			{
				const auto iw = static_cast< float >( ico->width );
				const auto ih = static_cast< float >( ico->height );
				const auto ix = std::floorf( bx + ( bw * 0.5f ) - ( iw * 0.5f ) );
				const auto iy = std::floorf( by + bh + ( ov.m_ammo_bar.enabled.value ? 7.0f : 4.0f ) );
				dl.image( ix + 1.0f, iy + 1.5f, iw, ih, ico->texture.Get( ), xdraw::color{ 0, 0, 0, 170 } );
				dl.image( ix, iy, iw, ih, ico->texture.Get( ) );
			}
			else
			{
				xdraw::push_font( preview_esp_font );
				const auto wep_str = "knife";
				const auto [ ww, wh ] = xdraw::measure_text( wep_str );
				const auto wep_y = by + bh + ( ov.m_ammo_bar.enabled.value ? 8.0f : 4.0f );
				dl.text( std::floorf( bx + bw * 0.5f - ww * 0.5f ), wep_y, wep_str, ov.m_weapon.text_color.value, xdraw::text_style::outlined );
				xdraw::pop_font( );
			}
		}

		if ( ov.m_info_flags.enabled.value )
		{
			xdraw::push_font( preview_esp_font );
			const auto fx = std::floorf( bx + bw + 5.0f );
			auto fy = std::floorf( by + 4.0f );
			auto draw_flag_item = [ & ]( const char* ftext, xdraw::color fcol )
			{
				const auto [ fw, fh ] = xdraw::measure_text( ftext );
				dl.text( fx, fy, ftext, fcol, xdraw::text_style::outlined );
				fy += fh + 1.0f;
			};

			draw_flag_item( "HK", xdraw::color( 255, 255, 255 ) );
			draw_flag_item( "KIT", xdraw::color( 154, 163, 255 ) );
			draw_flag_item( "ZOOM", xdraw::color( 255, 255, 255 ) );
			draw_flag_item( "DEF", xdraw::color( 154, 163, 255 ) );
			draw_flag_item( "FLASH", xdraw::color( 255, 232, 115 ) );

			xdraw::pop_font( );
		}
		}

		dl.line( split_x, y + 8.0f, split_x, y + h - 8.0f, tokens::col_accent.alpha( 220 ), 2.0f );
		dl.pop_clip( );
	}
