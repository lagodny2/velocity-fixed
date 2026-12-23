#pragma once
#include <cmath>

namespace input_policy {

template <typename List>
bool sort_steps( List& list )
{
	const int count = list.size( );
	if ( count < 0 || count > 256 || ( count && ( !list.m_rep ||
		count > list.m_rep->allocated_size || count > list.m_total_size ) ) ) return false;
	for ( int i = 0; i < count; ++i )
	{
		const auto* step = list.mutable_at( i );
		if ( !step || !std::isfinite( step->when( ) ) || step->when( ) < 0.0f || step->when( ) >= 1.0f ) return false;
	}
	for ( int i = 1; i < count; ++i )
	{
		const auto entry = list.m_rep->elements[i];
		const float time = list.mutable_at(i)->when();
		int pos = i;
		while ( pos && list.mutable_at(pos - 1)->when() > time )
		{
			list.m_rep->elements[pos] = list.m_rep->elements[pos - 1];
			--pos;
		}
		list.m_rep->elements[pos] = entry;
	}
	return true;
}

template <typename Step>
bool changes_movement( const Step& step )
{
	if ( !( step.m_has_bits.test( 0x8 ) || step.m_has_bits.test( 0x10 ) ) ) return false;
	const bool rotates = step.m_has_bits.test( 0x20 ) || step.m_has_bits.test( 0x40 );
	return !rotates || step.analog_forward_delta( ) != 0.0f || step.analog_left_delta( ) != 0.0f;
}

// Used only for a newly appended t=0 event; preserve all preceding event order.
template <typename List>
void prepend_last( List& list )
{
	if ( !list.m_rep || list.size( ) < 2 ) return;
	const auto entry = list.m_rep->elements[ list.size( ) - 1 ];
	for ( auto i = list.size( ) - 1; i > 0; --i )
		list.m_rep->elements[ i ] = list.m_rep->elements[ i - 1 ];
	list.m_rep->elements[ 0 ] = entry;
}

}
