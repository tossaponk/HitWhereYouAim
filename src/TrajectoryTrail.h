#pragma once

#include "TrueHUDAPI.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

constexpr uint32_t trajectoryTrailDefaultColor = 0xFF400DFF;

class TrajectoryTrail
{
	static constexpr uint32_t ToColorByte( float a_value )
	{
		return (uint32_t)( std::clamp( a_value, 0.0f, 1.0f ) * 255.0f + 0.5f );
	}

public:
	using TrailID = uint32_t;

	static inline TrailID lastProjectilePathID = 0;
	static inline TrailID predictorTrailID = 0;

	enum class LifetimeMode
	{
		kExpireWholeTrail,
		kExpirePerSegment,
		kPersistent
	};

	struct TimedPoint
	{
		RE::NiPoint3 position;
		uint32_t timestamp;
	};

	struct Style
	{
		uint32_t color = trajectoryTrailDefaultColor;
		float trailWidth = 3.0f;
		float minimumPointDistance = 5.0f;
		float widthReferenceDistance = 1000.0f;
		float minimumTrailWidth = 0.5f;
		float maximumTrailWidth = 6.0f;
		size_t maximumPointCount = 1024;
		bool scaleWidthByDistance = true;
		bool fadeAlphaByAge = true;
		LifetimeMode lifetimeMode = LifetimeMode::kExpireWholeTrail;
		uint32_t trailLifetimeMS = 1000;
	};

	struct Trail
	{
		TrailID id = 0;
		RE::ObjectRefHandle projectileHandle;
		std::vector<RE::NiPoint3> staticPoints;
		std::vector<TimedPoint> timedPoints;
		Style style;
		bool followProjectile = false;
		bool completed = false;
		uint32_t wholeTrailExpireTime = UINT_MAX;
	};

	static bool Install()
	{
		trueHUD = (TRUEHUD_API::IVTrueHUD3*)TRUEHUD_API::RequestPluginAPI( TRUEHUD_API::InterfaceVersion::V3 );
		return trueHUD != nullptr;
	}

	static void SetEnabled( bool a_enabled )
	{
		enabled = a_enabled;
		if( !enabled )
			Clear();
	}

	static void Clear()
	{
		std::scoped_lock lock( trailMutex );
		trails.clear();
	}

	static TrailID BeginArrow( RE::Projectile* a_projectile, const Style& a_style, uint32_t a_expireTime = UINT_MAX )
	{
		if( !a_projectile )
			return 0;

		std::scoped_lock lock( trailMutex );

		Trail trail;
		trail.id = GetNextTrailID();
		trail.style = a_style;
		trail.wholeTrailExpireTime = a_expireTime;
		trail.followProjectile = true;
		trail.projectileHandle = a_projectile->GetHandle();

		auto projectile3D = a_projectile->Get3D();
		AppendPosition( trail, projectile3D ? projectile3D->world.translate : a_projectile->GetPosition() );

		trails.push_back( std::move( trail ) );
		return trails.back().id;
	}

	static TrailID BeginStaticTrail( const RE::NiPoint3& a_origin, const Style& a_style, uint32_t a_expireTime = UINT_MAX )
	{
		std::scoped_lock lock( trailMutex );

		Trail trail;
		trail.id = GetNextTrailID();
		trail.style = a_style;
		trail.style.lifetimeMode = LifetimeMode::kExpireWholeTrail;
		trail.wholeTrailExpireTime = a_expireTime;
		trail.staticPoints.push_back( a_origin );

		trails.push_back( std::move( trail ) );
		return trails.back().id;
	}

	static TrailID BeginRay( const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, const Style& a_style, uint32_t a_expireTime = UINT_MAX )
	{
		RE::NiPoint3 delta = a_end - a_start;
		float length = delta.Length();
		if( length <= 0.001f || a_style.maximumPointCount < 2 )
			return 0;

		float pointDistance = std::max( a_style.minimumPointDistance, 1.0f );
		size_t segmentCount = (size_t)std::ceil( length / pointDistance );
		segmentCount = std::clamp<size_t>( segmentCount, 1, a_style.maximumPointCount - 1 );

		std::scoped_lock lock( trailMutex );

		Trail trail;
		trail.id = GetNextTrailID();
		trail.style = a_style;
		trail.completed = true;
		trail.wholeTrailExpireTime = a_expireTime;

		if( trail.style.lifetimeMode == LifetimeMode::kExpirePerSegment )
		{
			uint32_t timestamp = GetCurrentGameRuntimeMS();
			trail.timedPoints.reserve( segmentCount + 1 );

			for( size_t i = 0; i <= segmentCount; i++ )
			{
				float t = i / (float)segmentCount;
				trail.timedPoints.push_back( { a_start + delta * t, timestamp } );
			}
		}
		else
		{
			trail.staticPoints.reserve( segmentCount + 1 );

			for( size_t i = 0; i <= segmentCount; i++ )
			{
				float t = i / (float)segmentCount;
				trail.staticPoints.push_back( a_start + delta * t );
			}
		}

		trails.push_back( std::move( trail ) );
		return trails.back().id;
	}

	static void BeginLastPathTrail( RE::Projectile* a_projectile )
	{
		static TrajectoryTrail::Style lastPathStyle;
		lastPathStyle.lifetimeMode = TrajectoryTrail::LifetimeMode::kPersistent;
		lastPathStyle.trailLifetimeMS = UINT_MAX;
		lastPathStyle.fadeAlphaByAge = false;

		Stop( lastProjectilePathID );
		lastProjectilePathID = BeginArrow( a_projectile, lastPathStyle );
	}

	static void AppendTrailPosition( TrailID a_id, const RE::NiPoint3& a_position )
	{
		std::scoped_lock lock( trailMutex );
		if( auto trail = FindTrail( a_id ) )
			AppendPosition( *trail, a_position );
	}

	static void SetTrailStyle( TrailID a_id, const Style& a_style )
	{
		std::scoped_lock lock( trailMutex );
		if( auto trail = FindTrail( a_id ) )
			trail->style = a_style;
	}

	static void SetTrailColor( TrailID a_id, uint32_t a_color )
	{
		std::scoped_lock lock( trailMutex );
		if( auto trail = FindTrail( a_id ) )
		{
			trail->style.color = a_color;
		}
	}

	static void SetTrailColor( TrailID a_id, float a_red, float a_green, float a_blue, float a_alpha )
	{
		std::scoped_lock lock( trailMutex );
		if( auto trail = FindTrail( a_id ) )
		{
			uint32_t red = ToColorByte( a_red );
			uint32_t green = ToColorByte( a_green );
			uint32_t blue = ToColorByte( a_blue );
			uint32_t alpha = ToColorByte( a_alpha );

			trail->style.color = red << 24 | green << 16 | blue << 8 | alpha;
		}
	}

	static void Complete( TrailID a_id )
	{
		std::scoped_lock lock( trailMutex );
		if( auto trail = FindTrail( a_id ) )
		{
			trail->followProjectile = false;
			trail->completed = true;
			trail->projectileHandle.reset();
		}
	}

	static void Stop( TrailID a_id )
	{
		std::scoped_lock lock( trailMutex );
		auto it = std::remove_if( trails.begin(), trails.end(), [a_id]( const Trail& a_trail ) { return a_trail.id == a_id; } );
		trails.erase( it, trails.end() );
	}

	static void Update()
	{
		if( !enabled || !trueHUD )
			return;

		auto camera = RE::Main::WorldRootCamera();
		if( !camera )
			return;

		uint32_t currentTime = GetCurrentGameRuntimeMS();
		std::scoped_lock lock( trailMutex );

		for( auto it = trails.begin(); it != trails.end(); )
		{
			switch( it->style.lifetimeMode )
			{
			case LifetimeMode::kExpireWholeTrail:
				if( currentTime >= it->wholeTrailExpireTime )
				{
					it = trails.erase( it );
					continue;
				}
				break;

			case LifetimeMode::kExpirePerSegment:
				if( it->style.trailLifetimeMS == 0 )
					it->timedPoints.clear();
				else
				{
					auto firstValidPoint = std::find_if( it->timedPoints.begin(), it->timedPoints.end(), [currentTime, &it]( const TimedPoint& a_point )
						{
							return currentTime - a_point.timestamp < it->style.trailLifetimeMS;
						} );
					it->timedPoints.erase( it->timedPoints.begin(), firstValidPoint );
				}

				if( it->completed && it->timedPoints.empty() )
				{
					it = trails.erase( it );
					continue;
				}
				break;

			case LifetimeMode::kPersistent:
				break;
			}

			if( it->followProjectile )
				UpdateProjectileTrail( *it );

			DrawTrail( *it, camera, currentTime );
			++it;
		}
	}

private:
	static TrailID GetNextTrailID()
	{
		TrailID id = nextTrailID++;
		if( id == 0 )
			id = nextTrailID++;
		return id;
	}

	static Trail* FindTrail( TrailID a_id )
	{
		for( auto& trail : trails )
			if( trail.id == a_id )
				return &trail;
		return nullptr;
	}

	static void AppendPosition( Trail& a_trail, const RE::NiPoint3& a_position )
	{
		if( a_trail.style.maximumPointCount == 0 )
			return;

		float minimumPointDistanceSquared = a_trail.style.minimumPointDistance * a_trail.style.minimumPointDistance;
		if( a_trail.style.lifetimeMode == LifetimeMode::kExpirePerSegment )
		{
			if( !a_trail.timedPoints.empty() )
			{
				auto delta = a_position - a_trail.timedPoints.back().position;
				if( delta.SqrLength() < minimumPointDistanceSquared )
					return;
			}

			a_trail.timedPoints.push_back( { a_position, GetCurrentGameRuntimeMS() } );
			if( a_trail.timedPoints.size() > a_trail.style.maximumPointCount )
				a_trail.timedPoints.erase( a_trail.timedPoints.begin() );
		}
		else
		{
			if( !a_trail.staticPoints.empty() )
			{
				auto delta = a_position - a_trail.staticPoints.back();
				if( delta.SqrLength() < minimumPointDistanceSquared )
					return;
			}

			a_trail.staticPoints.push_back( a_position );
			if( a_trail.staticPoints.size() > a_trail.style.maximumPointCount )
				a_trail.staticPoints.erase( a_trail.staticPoints.begin() );
		}
	}

	static bool HasHitSomething( const RE::Projectile* a_projectile )
	{
		if( !a_projectile )
			return false;

		auto& runtimeData = a_projectile->GetProjectileRuntimeData();
		return !runtimeData.impacts.empty() ||
			runtimeData.flags.any( RE::Projectile::Flags::kProcessedImpacts ) ||
			runtimeData.flags.any( RE::Projectile::Flags::kDestroyed );
	}

	static void UpdateProjectileTrail( Trail& a_trail )
	{
		auto ref = a_trail.projectileHandle.get();
		if( !ref )
		{
			a_trail.followProjectile = false;
			a_trail.completed = true;
			return;
		}

		auto projectile = ref->As<RE::Projectile>();
		if( !projectile )
		{
			a_trail.followProjectile = false;
			a_trail.completed = true;
			a_trail.projectileHandle.reset();
			return;
		}

		if( HasHitSomething( projectile ) )
		{
			a_trail.followProjectile = false;
			a_trail.completed = a_trail.style.lifetimeMode == LifetimeMode::kPersistent ? false : true;
			a_trail.projectileHandle.reset();
			return;
		}

		auto projectile3D = projectile->Get3D();
		AppendPosition( a_trail, projectile3D ? projectile3D->world.translate : projectile->GetPosition() );
	}

	static void DrawTrail( const Trail& a_trail, RE::NiCamera* a_camera, uint32_t a_currentTime )
	{
		const RE::NiPoint3& cameraPosition = a_camera->world.translate;
		if( a_trail.style.lifetimeMode == LifetimeMode::kExpirePerSegment )
		{
			for( size_t i = 1; i < a_trail.timedPoints.size(); i++ )
			{
				uint32_t age = a_currentTime - a_trail.timedPoints[i - 1].timestamp;
				DrawSegment( a_trail, a_trail.timedPoints[i - 1].position, a_trail.timedPoints[i].position, a_camera, cameraPosition, GetSegmentColor( a_trail, age ) );
			}
		}
		else
		{
			for( size_t i = 1; i < a_trail.staticPoints.size(); i++ )
				DrawSegment( a_trail, a_trail.staticPoints[i - 1], a_trail.staticPoints[i], a_camera, cameraPosition, a_trail.style.color );
		}
	}

	static void DrawSegment( const Trail& a_trail, RE::NiPoint3 a_start, RE::NiPoint3 a_end, RE::NiCamera* a_camera, const RE::NiPoint3& a_cameraPosition, uint32_t a_color )
	{
		if( !ClipSegmentToNearPlane( a_camera, a_start, a_end ) )
			return;

		trueHUD->DrawLine( a_start, a_end, 0.0f, a_color, GetSegmentWidth( a_trail, a_start, a_end, a_cameraPosition ) );
	}

	static uint32_t GetSegmentColor( const Trail& a_trail, uint32_t a_age )
	{
		if( !a_trail.style.fadeAlphaByAge || a_trail.style.trailLifetimeMS == 0 )
			return a_trail.style.color;

		float remainingLifetime = 1.0f - std::clamp( a_age / (float)a_trail.style.trailLifetimeMS, 0.0f, 1.0f );
		uint32_t alpha = (uint32_t)( ( a_trail.style.color & 0xFF ) * remainingLifetime );
		return ( a_trail.style.color & 0xFFFFFF00 ) | alpha;
	}

	static bool GetCameraNearPlane( RE::NiCamera* a_camera, RE::NiPoint3& out_planePosition, RE::NiPoint3& out_planeNormal )
	{
		auto renderer = RE::BSGraphics::Renderer::GetSingleton();
		if( !a_camera || !renderer )
			return false;

		auto size = renderer->GetScreenSize();
		RE::NiPoint3 rayOrigin;
		if( !a_camera->WindowPointToRay( (int32_t)( size.width / 2 ), (int32_t)( size.height / 2 ), rayOrigin, out_planeNormal, (float)size.width, (float)size.height ) )
			return false;

		if( out_planeNormal.Unitize() <= 0.0001f )
			return false;

		float nearDistance = std::max( a_camera->GetRuntimeData2().viewFrustum.fNear, a_camera->GetRuntimeData2().minNearPlaneDist );
		out_planePosition = rayOrigin + out_planeNormal * nearDistance;
		return true;
	}

	static bool ClipSegmentToNearPlane( RE::NiCamera* a_camera, RE::NiPoint3& a_start, RE::NiPoint3& a_end )
	{
		RE::NiPoint3 planePosition;
		RE::NiPoint3 planeNormal;
		if( !GetCameraNearPlane( a_camera, planePosition, planeNormal ) )
			return false;

		float startDistance = ( a_start - planePosition ).Dot( planeNormal );
		float endDistance = ( a_end - planePosition ).Dot( planeNormal );
		if( startDistance < 0.0f && endDistance < 0.0f )
			return false;

		if( startDistance < 0.0f || endDistance < 0.0f )
		{
			float denominator = startDistance - endDistance;
			if( denominator == 0.0f )
				return false;

			RE::NiPoint3 intersection = a_start + ( a_end - a_start ) * ( startDistance / denominator );
			if( startDistance < 0.0f )
				a_start = intersection;
			else
				a_end = intersection;
		}

		return true;
	}

	static float GetSegmentWidth( const Trail& a_trail, const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, const RE::NiPoint3& a_cameraPosition )
	{
		if( !a_trail.style.scaleWidthByDistance )
			return a_trail.style.trailWidth;

		RE::NiPoint3 midpoint = ( a_start + a_end ) * 0.5f;
		float distance = ( midpoint - a_cameraPosition ).Length();
		if( distance <= 0.001f )
			return a_trail.style.maximumTrailWidth;

		float width = a_trail.style.trailWidth * a_trail.style.widthReferenceDistance / distance;
		return std::clamp( width, a_trail.style.minimumTrailWidth, a_trail.style.maximumTrailWidth );
	}

	static inline TRUEHUD_API::IVTrueHUD3* trueHUD = nullptr;
	static inline std::vector<Trail> trails;
	static inline std::mutex trailMutex;
	static inline TrailID nextTrailID = 1;
	static inline bool enabled = true;
};
