	bool input::subtick_replace( proto::repeated_ptr_field<proto::subtick_move_step>* moves, const subtick_step_spec* specs, std::size_t count ) const
	{
		if ( !moves || ( count != 0 && !specs ) || count > 512 )
		{
			return false;
		}

		const int n = moves->m_current_size;
		if ( n < 0 || n > 512 )
		{
			return false;
		}

		bool identity = count == static_cast< std::size_t >( n );
		for ( std::size_t i = 0; identity && i < count; ++i )
		{
			identity = specs[ i ].source == static_cast< int >( i );
		}
		if ( identity )
		{
			return true;
		}

		std::vector<char> used( static_cast< std::size_t >( n ), 0 );
		std::size_t fresh_needed = 0;
		for ( std::size_t i = 0; i < count; ++i )
		{
			const int s = specs[ i ].source;
			if ( s < 0 )
			{
				++fresh_needed;
			}
			else if ( s >= n || used[ static_cast< std::size_t >( s ) ] )
			{
				return false;
			}
			else
			{
				used[ static_cast< std::size_t >( s ) ] = 1;
			}
		}

		std::vector<proto::subtick_move_step*> fresh;
		fresh.reserve( fresh_needed );
		for ( std::size_t i = 0; i < fresh_needed; ++i )
		{
			auto* e = this->acquire_subtick_step( moves );
			if ( !e )
			{
				moves->m_current_size = n;
				return false;
			}
			fresh.push_back( e );
		}

		if ( !moves->m_rep )
		{
			moves->m_current_size = n;
			return false;
		}

		auto** elems = reinterpret_cast<void**>( &moves->m_rep->elements[ 0 ] );
		const int total = n + static_cast< int >( fresh_needed );
		if ( moves->m_current_size != total )
		{
			moves->m_current_size = n;
			return false;
		}

		std::vector<void*> all( elems, elems + total );
		std::vector<void*> active;
		active.reserve( count );
		std::vector<char> in_active( static_cast< std::size_t >( total ), 0 );
		std::size_t next_fresh = 0;

		for ( std::size_t i = 0; i < count; ++i )
		{
			const int s = specs[ i ].source;
			const int index = s >= 0 ? s : n + static_cast< int >( next_fresh++ );
			in_active[ static_cast< std::size_t >( index ) ] = 1;
			active.push_back( all[ static_cast< std::size_t >( index ) ] );
		}

		std::size_t w = 0;
		for ( void* p : active )
		{
			elems[ w++ ] = p;
		}
		for ( int i = 0; i < total; ++i )
		{
			if ( !in_active[ static_cast< std::size_t >( i ) ] )
			{
				elems[ w++ ] = all[ static_cast< std::size_t >( i ) ];
			}
		}

		moves->m_current_size = static_cast< int >( count );

		next_fresh = 0;
		for ( std::size_t i = 0; i < count; ++i )
		{
			if ( specs[ i ].source >= 0 )
			{
				continue;
			}
			auto* step = fresh[ next_fresh++ ];
			if ( !step )
			{
				continue;
			}
			*step = {};
			step->set_button( specs[ i ].button );
			step->set_pressed( specs[ i ].pressed );
			step->set_when( std::clamp( specs[ i ].when, 0.0f, 0.9999f ) );
		}

		return true;
	}

	bool input::subtick_add_button( proto::repeated_ptr_field<proto::subtick_move_step>* moves, std::uint64_t button, bool pressed, float when ) const
	{
		if ( !moves )
		{
			return false;
		}
		auto* step = this->acquire_subtick_step( moves );
		if ( !step )
		{
			return false;
		}
		*step = {};
		step->set_button( button );
		step->set_pressed( pressed );
		step->set_when( std::clamp( when, 0.0f, 1.0625f ) );
		return true;
	}

	bool input::subtick_add_analog( proto::repeated_ptr_field<proto::subtick_move_step>* moves, float when, float d_forward, float d_left ) const
	{
		if ( !moves )
		{
			return false;
		}
		auto* step = this->acquire_subtick_step( moves );
		if ( !step )
		{
			return false;
		}
		*step = {};
		step->set_when( std::clamp( when, 0.0f, 0.9999f ) );
		if ( d_forward != 0.0f )
		{
			step->set_analog_forward_delta( d_forward );
		}
		if ( d_left != 0.0f )
		{
			step->set_analog_left_delta( d_left );
		}
		return true;
	}
