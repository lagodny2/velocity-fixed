#include <pch/pch.hpp>
#include <core/settings.hpp>
#include <core/systems/systems.hpp>
#include <external/xdraw/xdraw.hpp>
#include <utilities/memory/memory.hpp>
#include <utilities/addresses/addresses.hpp>
#include <protection/game_addresses.hpp>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <random>
#include <vector>
#include "death_particles.hpp"
#include "mc_xp_orb.hpp"

namespace features::misc::death_particles {
	namespace {
		struct particle {
			math::vector3 pos{}, previous{}, velocity{};
			float age{}, life{}, size{};
			float tick_acc{}, tint{ 1.f };
			int tick{}, tick_life{}, icon{};
			bool resting{};
			std::uint8_t r{}, g{}, b{}, alpha{};
			int type{};
		};
		std::mutex mutex;
		std::vector<particle> particles;
		std::mt19937 rng{ 0x6b667821u };
		std::uint64_t last_tick{};
		float random( float low, float high ) { return std::uniform_real_distribution<float>{ low, high }( rng ); }
		bool finite( const math::vector3& v ) { return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ); }
		float dot( const math::vector3& a, const math::vector3& b ) { return a.x*b.x + a.y*b.y + a.z*b.z; }
		constexpr std::uint32_t crit_sprite[8][8]{
			{0xffffff,0,0,0,0,0,0xffffff,0}, {0,0xffffff,0xcecece,0,0xcecece,0xffffff,0,0},
			{0,0xcecece,0xffffff,0xcecece,0xffffff,0xcecece,0,0}, {0,0,0xcecece,0xffffff,0xcecece,0,0,0},
			{0,0xcecece,0xffffff,0xcecece,0xffffff,0xcecece,0,0}, {0,0xffffff,0xcecece,0,0xcecece,0xffffff,0,0},
			{0xffffff,0,0,0,0,0,0xffffff,0}, {0,0,0,0,0,0,0,0} };
	}

	void spawn( std::uintptr_t victim, int type )
	{
		if ( !victim || type < 1 || type > 4 ) return;
		const auto node = memory::safe_read<std::uintptr_t>( victim + SCHEMA( "C_BaseEntity", "m_pGameSceneNode"_hash ) ).value_or( 0 );
		if ( !node ) return;
		const auto origin = memory::safe_read<math::vector3>( node + SCHEMA( "CGameSceneNode", "m_vecAbsOrigin"_hash ) );
		if ( !origin || !finite( *origin ) ) return;
		const auto model = node + SCHEMA( "CSkeletonInstance", "m_modelState"_hash );
		const auto cache = memory::safe_read<std::uintptr_t>( model + 0x80 ).value_or( 0 );
		const auto count = memory::safe_read<int>( model + 0x8c ).value_or( 0 );
		std::vector<math::vector3> points;
		for ( const auto id : { 1, 2, 3, 4, 6, 7, 9, 10, 11, 13, 14, 15, 17, 18, 19, 20, 21, 22 } ) {
			if ( !cache || count <= id || count > 1024 ) break;
			const auto bone = memory::safe_read<systems::bones::data>( cache + id * sizeof( systems::bones::data ) );
			if ( bone && finite( bone->position ) && ( bone->position - *origin ).length_sqr( ) < 40000.f ) points.push_back( bone->position );
		}
		if ( points.empty( ) ) for ( int z = 8; z <= 64; z += 8 ) points.push_back( *origin + math::vector3{ 0.f, 0.f, static_cast<float>( z ) } );
		const auto& cfg = settings::g_misc.m_impacts;
		const auto amount = std::clamp( cfg.death_particle_amount.value, 1, type == 3 ? 100 : 40 );
		const auto size = std::clamp( cfg.death_particle_size.value, .5f, 3.f );
		const auto life = std::clamp( cfg.death_particle_lifetime.value, 1.f, 8.f );
		const auto color = cfg.death_effect_color.value;
		std::lock_guard lock{ mutex };
		if ( type == 3 ) {
			for ( int i = 0; i < std::clamp( amount, 5, 100 ) && particles.size( ) < 4096; ++i ) {
				particle p{}; p.type = type;
				p.pos = *origin + math::vector3{ random(-8.f,8.f), random(-8.f,8.f), 40.f + random(-4.f,6.f) };
				const float angle = random(0.f, 6.2831853f), speed = random(80.f, 260.f);
				p.velocity = { std::cos(angle)*speed, std::sin(angle)*speed, random(180.f,420.f) };
				p.size = random(1.6f,3.2f)*size; p.life = random(.8f,1.2f)*life;
				p.r = color.r; p.g = color.g; p.b = color.b; p.alpha = color.a; particles.push_back(p);
			}
			return;
		}
		if ( type == 4 ) {
			const int mode = std::clamp(cfg.death_particle_mc_mode.value,0,2);
			if ( mode != 2 ) for ( int burst=0; burst<3; ++burst ) for ( int i=0; i<16 && particles.size()<4096; ++i ) {
				const float d=random(-1.f,1.f), e=random(-1.f,1.f), f=random(-1.f,1.f);
				if ( d*d+e*e+f*f > 1.f ) continue;
				particle p{}; p.type=4; p.tick_acc=static_cast<float>(-burst);
				p.pos=*origin+math::vector3{ 8.f*d, 8.f*f, 72.f*(.5f+e/4.f) }; p.previous=p.pos;
				auto base=math::vector3{random(-1.f,1.f),random(-1.f,1.f),random(-1.f,1.f)};
				const float length=std::sqrt(base.length_sqr());
				base=length>1e-4f ? base*((random(0.f,1.f)+random(0.f,1.f)+1.f)*.06f/length) : math::vector3{};
				base.z+=.1f; p.velocity=(base*.1f+math::vector3{d,f,e+.2f}*.4f)*40.f;
				p.tint=random(.6f,.9f); p.size=random(.5f,1.f)*6.f*size;
				p.tick_life=std::max(static_cast<int>(6.f/random(.6f,1.4f)),1); p.life=10.f;
				particles.push_back(p);
			}
			if ( mode != 0 ) for ( int i=0, n=static_cast<int>(random(4.f,11.f)); i<n && particles.size()<4096; ++i ) {
				particle p{}; p.type=5; p.life=std::clamp(cfg.death_particle_xp_lifetime.value,1.f,60.f);
				p.pos=p.previous=*origin+math::vector3{0.f,0.f,1.f};
				p.velocity=math::vector3{random(-.2f,.2f),random(-.2f,.2f),random(0.f,.4f)}*40.f;
				p.size=size;
				const int xp=std::uniform_int_distribution<int>{1,40}(rng);
				p.icon=xp>=37?4:xp>=17?3:xp>=7?2:xp>=3?1:0;
				particles.push_back(p);
			}
			return;
		}
		for ( const auto& point : points ) for ( int i = 0; i < amount && particles.size( ) < 4096; ++i ) {
			particle p{};
			p.type = type;
			p.pos = point + math::vector3{ random( -4.f, 4.f ), random( -4.f, 4.f ), random( -4.f, 4.f ) };
			p.velocity = { random( -9.f, 9.f ), random( -9.f, 9.f ), random( 3.f, type == 1 ? 8.f : 15.f ) };
			p.life = life * random( .7f, 1.f );
			p.size = size * random( type == 1 ? 3.f : 1.f, type == 1 ? 5.f : 2.f );
			const auto shade = static_cast<std::uint8_t>( random( 150.f, 205.f ) );
			p.r = type == 1 ? shade : color.r; p.g = type == 1 ? shade : color.g; p.b = type == 1 ? shade : color.b;
			p.alpha = color.a;
			particles.push_back( p );
		}
	}

	void reset( ) { std::lock_guard lock{ mutex }; particles.clear( ); last_tick = 0; }

	void update( )
	{
		std::lock_guard lock{ mutex };
		const auto now = GetTickCount64( );
		const float dt = last_tick ? std::min( .05f, static_cast<float>( now - last_tick ) / 1000.f ) : 0.f;
		last_tick = now;
		if ( !settings::g_misc.m_impacts.death_effect.value ) { particles.clear( ); return; }
		if ( particles.empty( ) ) return;
		const auto local_pawn=systems::g_local.get( ).pawn;
		const bool trace_ready = local_pawn && addresses::globals::game_trace_manager && PATTERN(patterns::trace_ray) && PATTERN(patterns::trace_filter_init);
		for ( auto& p : particles ) {
			p.age += dt;
			if ( p.type == 3 ) {
				if ( p.resting || !trace_ready ) continue;
				p.velocity.z -= 640.f*dt;
				auto move=p.velocity*dt;
				const int steps=std::clamp(static_cast<int>(std::ceil(std::sqrt(move.length_sqr())/24.f)),1,4);
				for ( int i=0; i<steps; ++i ) {
					const auto hit=systems::g_tracing.trace(p.pos,p.pos+move*(1.f/steps),local_pawn);
					if ( !std::isfinite(hit.fraction) || hit.start_solid ) { p.resting=true; break; }
					if ( hit.fraction>=1.f ) { p.pos=p.pos+move*(1.f/steps); continue; }
					if ( !finite(hit.normal) || !finite(hit.end_pos) ) { p.resting=true; break; }
					p.pos=hit.end_pos+hit.normal*.25f;
					const auto into=dot(p.velocity,hit.normal);
					p.velocity=(p.velocity-hit.normal*into)*.85f-hit.normal*(into*.62f);
					move=p.velocity*(dt*(1.f-hit.fraction));
					if ( hit.normal.z>.7f && p.velocity.length_sqr()<576.f ) { p.resting=true; break; }
				}
				continue;
			}
			if ( p.type == 4 || p.type == 5 ) {
				p.tick_acc += dt*20.f;
				while ( p.tick_acc>=1.f ) {
					p.tick_acc-=1.f; p.previous=p.pos;
					if ( p.type == 4 ) {
						if ( p.tick++ >= p.tick_life ) { p.age=p.life; break; }
						p.velocity.z-=.8f; p.pos=p.pos+p.velocity; p.velocity=p.velocity*.7f;
					} else if ( trace_ready ) {
						p.velocity.z-=1.2f; const auto fall=p.velocity.z;
						const auto hit=systems::g_tracing.trace(p.pos,p.pos+p.velocity,local_pawn);
						if ( std::isfinite(hit.fraction) && finite(hit.end_pos) && !hit.start_solid ) {
							p.pos=hit.fraction>=1.f ? p.pos+p.velocity : hit.end_pos;
							if ( hit.fraction<1.f && finite(hit.normal) ) {
								p.velocity=p.velocity-hit.normal*dot(p.velocity,hit.normal);
								const bool ground=hit.normal.z>.7f && fall<0.f;
								p.velocity=p.velocity*(ground?.588f:.98f);
								if ( ground && fall < -1.2f ) p.velocity.z=-fall*.4f;
							} else p.velocity=p.velocity*.98f;
						}
					}
				}
				continue;
			}
			const auto drag = std::max( 0.f, 1.f - ( p.type == 1 ? 2.5f : .6f ) * dt );
			p.velocity = p.velocity * drag;
			p.velocity.z += ( p.type == 1 ? 6.f : 14.f ) * dt;
			p.pos = p.pos + p.velocity * dt;
		}
		std::erase_if( particles, []( const particle& p ) { return p.age >= p.life; } );
	}

	void render( xdraw::draw_list& draw_list )
	{
		std::lock_guard lock{ mutex };
		for ( const auto& p : particles ) {
			if ( p.age >= p.life || ( p.type == 4 && p.tick_acc < 0.f ) ) continue;
			if ( p.type == 4 || p.type == 5 ) {
				const auto at=p.previous+(p.pos-p.previous)*std::clamp(p.tick_acc,0.f,1.f)+(p.type==5 ? math::vector3{0.f,0.f,7.f} : math::vector3{});
				const auto s=systems::g_view.project(at), e=systems::g_view.project(at+math::vector3{0.f,0.f,p.type==5?6.f*p.size:p.size});
				if (!systems::g_view.projection_valid(s) || !systems::g_view.projection_valid(e) || !std::isfinite(s.x) || !std::isfinite(s.y) || !std::isfinite(e.x) || !std::isfinite(e.y)) continue;
				const auto r=std::clamp(std::hypot(s.x-e.x,s.y-e.y),.5f,128.f);
				const int n=p.type==4?8:16; const auto cell=2.f*r/n;
				const float fade=std::clamp((p.life-p.age)/1.5f,0.f,1.f);
				for (int y=0;y<n;++y) for(int x=0;x<n;++x) {
					const char key=p.type==5?k_mc_xp_orb[p.icon][y][x]:'.';
					const auto rgb=p.type==4?crit_sprite[y][x]:(key=='.'?0u:k_mc_xp_palette[key-'a']);
					if (!rgb) continue;
					const auto shade=p.type==4?p.tint:1.f;
					draw_list.rect_filled(s.x-r+x*cell,s.y-r+y*cell,cell+.25f,cell+.25f,{static_cast<std::uint8_t>(((rgb>>16)&255)*shade),static_cast<std::uint8_t>(((rgb>>8)&255)*shade),static_cast<std::uint8_t>((rgb&255)*shade),static_cast<std::uint8_t>(p.type==5?128*fade:255)});
				}
				continue;
			}
			const auto screen = systems::g_view.project( p.pos );
			const auto edge = systems::g_view.project( p.pos + math::vector3{ 0.f, 0.f, p.size * ( p.type == 1 ? 1.f + .7f * p.age / p.life : 1.f ) } );
			if ( !systems::g_view.projection_valid( screen ) || !systems::g_view.projection_valid( edge ) || !std::isfinite(screen.x) || !std::isfinite(screen.y) || !std::isfinite(edge.x) || !std::isfinite(edge.y) ) continue;
			const auto radius = std::clamp( std::hypot( screen.x - edge.x, screen.y - edge.y ), .5f, 128.f );
			const auto fade = std::min( p.age / .1f, 1.f ) * std::pow( 1.f - p.age / p.life, 1.5f ) * ( p.type == 1 ? .55f : 1.f );
			const auto alpha = static_cast<std::uint8_t>( p.alpha * fade );
			draw_list.circle_filled( screen.x, screen.y, radius, { p.r, p.g, p.b, alpha }, 16 );
		}
	}
}
