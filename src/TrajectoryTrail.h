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
public:
	using TrailID = uint32_t;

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
	};

	struct Trail
	{
		TrailID id = 0;
		RE::ObjectRefHandle projectileHandle;
		std::vector<RE::NiPoint3> worldTrailPoints;
		Style style;
		bool active = false;
		bool followProjectile = false;
		uint32_t expireTime = UINT_MAX;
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
		trail.id = nextTrailID++;
		trail.style = a_style;
		trail.expireTime = a_expireTime;
		trail.followProjectile = true;
		trail.active = true;
		trail.projectileHandle = a_projectile->GetHandle();

		auto projectile3D = a_projectile->Get3D();
		trail.worldTrailPoints.push_back( projectile3D ? projectile3D->world.translate : a_projectile->GetPosition() );

		trails.push_back( std::move( trail ) );
		return trails.back().id;
	}

	static TrailID BeginStaticTrail( const RE::NiPoint3& a_origin, const Style& a_style, uint32_t a_expireTime = UINT_MAX )
	{
		std::scoped_lock lock( trailMutex );

		Trail trail;
		trail.id = nextTrailID++;
		trail.style = a_style;
		trail.expireTime = a_expireTime;
		trail.worldTrailPoints.push_back( a_origin );

		trails.push_back( std::move( trail ) );
		return trails.back().id;
	}

	static void AppendTrailPosition( TrailID a_id, const RE::NiPoint3& a_position )
	{
		std::scoped_lock lock( trailMutex );
		if( auto trail = FindTrail( a_id ) )
			AppendPosition( *trail, a_position );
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

		std::scoped_lock lock( trailMutex );

		for( auto it = trails.begin(); it != trails.end(); )
		{
			if( GetCurrentGameRuntimeMS() >= it->expireTime )
			{
				it = trails.erase( it );
				continue;
			}

			if( it->followProjectile )
				UpdateProjectileTrail( *it );

			if( it->worldTrailPoints.size() >= 2 )
			{
				const RE::NiPoint3& cameraPosition = camera->world.translate;

				for( size_t i = 1; i < it->worldTrailPoints.size(); i++ )
				{
					RE::NiPoint3 start = it->worldTrailPoints[i - 1];
					RE::NiPoint3 end = it->worldTrailPoints[i];

					if( !ClipSegmentToNearPlane( camera, start, end ) )
						continue;

					trueHUD->DrawLine(
						start,
						end,
						0.0f,
						it->style.color,
						GetSegmentWidth( *it, start, end, cameraPosition ) );
				}
			}

			++it;
		}
	}

private:
	static Trail* FindTrail( TrailID a_id )
	{
		for( auto& trail : trails )
			if( trail.id == a_id )
				return &trail;
		return nullptr;
	}

	static void AppendPosition( Trail& a_trail, const RE::NiPoint3& a_position )
	{
		if( !a_trail.worldTrailPoints.empty() )
		{
			auto delta = a_position - a_trail.worldTrailPoints.back();
			if( delta.SqrLength() < a_trail.style.minimumPointDistance * a_trail.style.minimumPointDistance )
				return;
		}

		a_trail.worldTrailPoints.push_back( a_position );

		if( a_trail.worldTrailPoints.size() > a_trail.style.maximumPointCount )
			a_trail.worldTrailPoints.erase( a_trail.worldTrailPoints.begin() );
	}

	static void UpdateProjectileTrail( Trail& a_trail )
	{
		auto ref = a_trail.projectileHandle.get();
		if( !ref )
			return;

		auto projectile = ref->As<RE::Projectile>();
		if( !projectile )
			return;

		auto projectile3D = projectile->Get3D();
		AppendPosition( a_trail, projectile3D ? projectile3D->world.translate : projectile->GetPosition() );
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

		out_planeNormal.Unitize();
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
