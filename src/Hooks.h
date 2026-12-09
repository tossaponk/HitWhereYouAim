#pragma once

#include "Utils.h"
#include "Settings.h"
#include "Crosshair.h"
#include "Raycast.h"
#include "TrueHUDArrowTrail.h"
#include "TrajectoryTrail.h"
#include "CandidateBoundsDebug.h"
#include "PredictorTelemetry.h"
#include "REX/FModule.h"

extern thread_local bool g_nativeTeardownRequested;
namespace Hooks
{
	struct PlayerProjectileCalculateLaunchAngleHook
	{
		static void CalculatePlayerProjectileLaunchAngle( RE::PlayerCharacter* a_player, RE::Projectile* a_projectile, RE::NiAVObject* a_launchNode,
			float* out_yaw, float* out_pitch, RE::NiPoint3* a_origin, float a_unk7, float a_unk8 );

		static void thunk( RE::PlayerCharacter* a_player, RE::Projectile* a_projectile, RE::NiAVObject* a_launchNode,
			float* out_yaw, float* out_pitch, RE::NiPoint3* a_origin, float a_unk7, float a_unk8 )
		{
			func( a_player, a_projectile, a_launchNode, out_yaw, out_pitch, a_origin, a_unk7, a_unk8 ); // SkyrimSE.exe+0x764F10

			CalculatePlayerProjectileLaunchAngle( a_player, a_projectile, a_launchNode, out_yaw, out_pitch, a_origin, a_unk7, a_unk8 );
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static void Install()
		{
			auto addr = util::GetInjectionAddress( RELOCATION_ID(43009,44200), 
				"F3 0F 11 ?? 24 38 F3 0F 11 ?? 24 30 48 89 ?? 24 28 48 89 ?? 24 20 4C 8B C5 48 8B D7 48 8B 0D ?? ?? ?? ?? E8", 0x23, "E8" );

			if( !addr )
				REX::FAIL( "Cannot find target instruction for PlayerProjectileCalculateLaunchAngleHook" );

			stl::write_thunk_call<PlayerProjectileCalculateLaunchAngleHook>( addr );
		}
	};

	struct ConcentrationSpellAngleHook
	{
		using func_t = float( RE::Projectile*, float );
		static inline float playerYaw = FLT_MAX;
		static inline float playerPitch = FLT_MAX;
		static float SetAimPitch( RE::Projectile* a_projectile, float a_angle, func_t* func );
		static float SetAimYaw( RE::Projectile* a_projectile, float a_angle, func_t* func );

		static float SetAimPitchFlame( RE::Projectile* a_projectile, float a_angle ) { return SetAimPitch( a_projectile, a_angle, (func_t*)funcPitchFlame ); }
		static float SetAimYawFlame( RE::Projectile* a_projectile, float a_angle ) { return SetAimYaw( a_projectile, a_angle, (func_t*)funcYawFlame ); }
		static float SetAimPitchBeam( RE::Projectile* a_projectile, float a_angle ) { return SetAimPitch( a_projectile, a_angle, (func_t*)funcPitchBeam ); }
		static float SetAimYawBeam( RE::Projectile* a_projectile, float a_angle ) { return SetAimYaw( a_projectile, a_angle, (func_t*)funcYawBeam ); }
		static inline uintptr_t funcPitchFlame;
		static inline uintptr_t funcYawFlame;
		static inline uintptr_t funcPitchBeam;
		static inline uintptr_t funcYawBeam;
		static void Install()
		{
			auto addr = util::GetInjectionAddress( RELOCATION_ID(42727,43894), 
				"48 8B CD E8 ?? ?? ?? ?? 0F 28 C8 48 8B CE E8 ?? ?? ?? ?? 48 8B CD E8 ?? ?? ?? ?? 0F 28 C8 48 8B CE E8 ?? ?? ?? ??" );

			if( !addr )
				REX::FAIL( "Cannot find target instruction for ConcentrationSpellAngleHook(Flame)" );

			auto& trampoline = SKSE::GetTrampoline();
			funcYawFlame = trampoline.write_call<5>( addr + 0xE, SetAimYawFlame );
			funcPitchFlame = trampoline.write_call<5>( addr + 0x21, SetAimPitchFlame );

			addr = util::GetInjectionAddress( RELOCATION_ID(42586,43749), 
				"49 8B CE E8 ?? ?? ?? ?? 0F 28 C8 48 8B CE E8 ?? ?? ?? ?? 49 8B CE E8 ?? ?? ?? ?? 0F 28 C8 48 8B CE E8 ?? ?? ?? ??" );

			if( !addr )
				REX::FAIL( "Cannot find target instruction for ConcentrationSpellAngleHook(Beam)" );

			funcYawBeam = trampoline.write_call<5>( addr + 0xE, SetAimYawBeam );
			funcPitchBeam = trampoline.write_call<5>( addr + 0x21, SetAimPitchBeam );
		}
	};

	struct SpellTargetFinderHook
	{
		static inline thread_local bool		useTargetActor = false;
		static RE::MagicTarget* thunk( RE::ActorMagicCaster* a_caster, bool a_useTargetActor, float a_range, RE::NiPoint3* out_position, RE::TESObjectCELL** out_cell, RE::bhkPickData* a_pickData )
		{
			useTargetActor = a_useTargetActor;

			auto result = func( a_caster, a_useTargetActor, a_range, out_position, out_cell, a_pickData );

			return result;

		}
		static inline REL::Relocation<decltype(thunk)> func;
		static void Install()
		{
			// SE 33632
			//auto addrActor = REL::Relocation( REL::ID( 34410 ), 0x732 ).address();
			//auto addrLocation	= REL::Relocation( REL::ID( 34410 ), 0x30F ).address();

			// First shared target-finder call: Target Location
			// 1.6.1170 SkyrimSE.exe+5BC46F
			auto addrLocation = util::GetInjectionAddress( RELOCATION_ID( 33632, 34410 ),
				"48 89 ?? 24 ?? 48 8D 44 24 ?? 48 89 ?? 24 ?? 4C 8D 4C 24 ?? 48 8B ?? E8 ?? ?? ?? ??",
				0x17, "E8" );

			// Second shared target-finder call: Target Actor (test rax,rax at the end)
			// 1.6.1170 SkyrimSE.exe+5BC892
			auto addrActor = util::GetInjectionAddress( RELOCATION_ID( 33632, 34410 ),
				"48 89 ?? 24 ?? 48 8D 44 24 ?? 48 89 ?? 24 ?? 4C 8D 4C 24 ?? 48 8B ?? E8 ?? ?? ?? ?? 48 85 C0",
				0x17, "E8" );

			if( !addrLocation )
				REX::FAIL( "Cannot find target instruction for SpellTargetFinderHook(Target Location)" );

			if( !addrActor )
				REX::FAIL( "Cannot find target instruction for SpellTargetFinderHook(Target Actor)" );

			if( addrLocation >= addrActor )
				REX::FAIL( "Unexpected Target Location and Target Actor call order" );

			stl::write_thunk_call<SpellTargetFinderHook>( addrActor );
			auto funcActor = func.address();

			stl::write_thunk_call<SpellTargetFinderHook>( addrLocation );
			if( funcActor != func.address() )
			{
				REX::FAIL( "Target Actor and Target Location calls have different destinations" );
			}
		}
	};

	struct SpellRaycastTargetHook
	{
		// This is shared by both Target Actor and Target Location delivery type.
		// The exact delivery type is captured from the outer call
		
		static void thunk( RE::TESObjectCELL* a_cell, RE::bhkPickData* a_pickData )
		{
			RE::Actor* rayTarget = nullptr;
			if( Settings::bEnabled )
			{
				RE::hkVector4 castOrigin = a_pickData->rayInput.from;

				// Resolve hand-path interception and select the final target
				rayTarget = Raycast::ResolveRayTarget( a_pickData, castOrigin, SpellTargetFinderHook::useTargetActor );
			}

			/*TrueHUDArrowTrail::BeginRay(
				HavokToWorld<RE::NiPoint3>( a_pickData->rayInput.from ),
				HavokToWorld<RE::NiPoint3>( a_pickData->rayInput.from + a_pickData->ray) );*/

			// Perform native Havok pick
			func( a_cell, a_pickData );

			if( Settings::IsCrosshairImpactDebugEnabled() )
			{
				RE::hkVector4 hitLocation = a_pickData->rayInput.from + (a_pickData->rayInput.to - a_pickData->rayInput.from) * a_pickData->rayOutput.hitFraction;
				hitLocation = hitLocation * ( 1.0f / havokScaling );
				Raycast::SetLastImpactLocation( (RE::NiPoint3&)hitLocation.quad.m128_f32, 5000 );
			}
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static void Install()
		{
			// SE 33677
			// 1.6.1170 SkyrimSE.exe+5C08BB
			//auto addr = REL::Relocation( REL::ID( 34457 ), 0x44B ).address();
			auto addr = util::GetInjectionAddress( RELOCATION_ID( 33677, 34457 ),
				"48 8B 05 ?? ?? ?? ?? 49 8B ?? 48 8B ?? 60 E8 ?? ?? ?? ?? F3 0F 10 05 ?? ?? ?? ??", 0x0E, "E8" );

			if( !addr )
				REX::FAIL( "Cannot find target instruction for SpellRaycastTargetHook" );

			stl::write_thunk_call<SpellRaycastTargetHook>( addr );
		}
	};

	struct MagicCasterGetCrosshairActorHook
	{
		static void thunk( RE::ObjectRefHandle* a_handle, RE::NiPointer<RE::TESObjectREFR>* a_out )
		{
			// Intentionally nop this function to force raycasting
			if( Settings::bEnabled )
				return;

			func( a_handle, a_out );
		}
		static inline REL::Relocation<decltype( thunk )> func;
		static void Install()
		{
			// 1.6.1170 SkyrimSE.exe+5C0524
			//auto addr = REL::Relocation( REL::ID( 34457 ), 0xB4 ).address();
			auto addr = util::GetInjectionAddress( RELOCATION_ID( 33677, 34457 ), "48 8D 54 24 ?? 48 8D ?? ?? ?? ?? ?? E8 ?? ?? ?? ??", 0x0C, "E8" );

			if( !addr )
				REX::FAIL( "Cannot find target instruction for MagicCasterGetCrosshairActorHook" );

			stl::write_thunk_call<MagicCasterGetCrosshairActorHook>( addr );
		}
	};

	struct PlayerSetAimPitchHook
	{
		static float PlayerGetAimPitch( RE::AIProcess* a_process, const float a_pitch );

		static void thunk( RE::AIProcess* a_process, float a_pitch )
		{
			a_pitch = PlayerGetAimPitch( a_process, a_pitch );

			return func( a_process, a_pitch );
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			// SE: 36602 0x5EDD50+0x148
			if( Runtime::version == SKSE::RUNTIME_SSE_1_5_97 )
			{
				auto addr = REL::Relocation( REL::ID( 36602 ), 0x148 ).address();
				stl::write_thunk_call<PlayerSetAimPitchHook>( addr );
			}
			else
			{
				auto addr = util::GetInjectionAddress( 37356, 
					"F3 0F 10 4F 48 41 0F 57 C9 48 8B 8F F8 00 00 00 E8 ?? ?? ?? ??", 0x10, "E8" );

				if( !addr )
				{
					REX::FAIL( "Cannot find target instruction for PlayerSetAimPitchHook" );
				}

				stl::write_thunk_call<PlayerSetAimPitchHook>( addr );
			}
		}
	};

	struct ProjectileInitHook
	{
		static void OverrideProjectileInit( RE::Projectile* a_this, RE::NiPoint3& a_angle );

		static void thunk( RE::Projectile* a_this )
		{
			// Copy old unmodified angle
			RE::NiPoint3 angle = a_this->data.angle;

			// Run original (TDM overrides the data here)
			func( a_this );

			OverrideProjectileInit( a_this, angle );
		}

		static inline REL::Relocation<decltype(thunk)> func;
		static void Install()
		{
			if( Runtime::version == SKSE::RUNTIME_SSE_1_5_97 )
			{
				auto addr = REL::Relocation( REL::ID( 43030 ), 0x3B8 ).address();
				stl::write_thunk_call<ProjectileInitHook>( addr );
			}
			else
			{
				auto addr = util::GetInjectionAddress( 44222,
					"48 8B 01 FF 50 08 48 8B CF E8 ?? ?? ?? ?? 48 8B D7", 0x9, "E8" );

				if( !addr )
				{
					REX::FAIL( "Cannot find target instruction for ProjectileInitHook" );
				}

				stl::write_thunk_call<ProjectileInitHook>( addr );
			}
		}
	};

	struct PlayerUpdateHook
	{
		static float CalculateAimPitch( RE::AIProcess* a_process, const float a_pitch, bool& a_valid );
		static void UpdateAimPitch( RE::PlayerCharacter* a_player );

		static void thunk( RE::PlayerCharacter* a_this, float a_delta )
		{
			func( a_this, a_delta );
			UpdateAimPitch( a_this );
			TrueHUDArrowTrail::Update();
			TrajectoryTrail::Update();
			CandidateBoundsDebug::Update();
			Raycast::Update();
			Crosshair::Update();

#ifdef HWYA_PROFILER_ACTIVE
			static float profilerTimer = 0.0f;
			profilerTimer += a_delta;

			if( profilerTimer >= 5.0f )
			{
				profilerTimer = 0.0f;
				Profiler::Report();
			}
#endif // HWYA_PROFILER_ACTIVE
		}

		static inline REL::Relocation<decltype( thunk )> func;
		static inline size_t size = 0xAD;
		static void Install()
		{
			stl::write_vfunc<RE::PlayerCharacter,PlayerUpdateHook>();

			REX::DEBUG( "PlayerCharacter::Update hook installed" );
		}
	};

	struct PredictorGetKillOnCollisionHook
	{
		static bool thunk( RE::Projectile* a_this )
		{
			// Avoid native teardown on the cached predictors.
			auto& runtime = a_this->GetProjectileRuntimeData();
			if( runtime.flags.any( RE::Projectile::Flags::kNoDamageOutsideCombat ) && runtime.weaponDamage == predictorDamage )
			{
				if( !g_nativeTeardownRequested )
				{
					g_nativeTeardownRequested = true;
					ProjectilePrediction::PredictorTelemetry::GetSingleton()->RecordPredictionWithNativeTeardown();
				}

				ProjectilePrediction::PredictorTelemetry::GetSingleton()->RecordNativeTeardownAttempt();

				return false;
			}

			if( a_this->formType.any( RE::FormType::ProjectileArrow ) )
				return _funcArrow( a_this );

			if( a_this->formType.any( RE::FormType::ProjectileMissile ) )
				return _funcMissile( a_this );

			return _funcBase( a_this );
		}
		static inline REL::Relocation<decltype( thunk )> _funcBase;
		static inline REL::Relocation<decltype( thunk )> _funcArrow;
		static inline REL::Relocation<decltype( thunk )> _funcMissile;
		static inline size_t size = 0xB8;
		static void Install()
		{
			_funcBase = REL::Relocation( RE::Projectile::VTABLE[0] ).write_vfunc(size, thunk);
			_funcArrow = REL::Relocation( RE::ArrowProjectile::VTABLE[0] ).write_vfunc(size, thunk);
			_funcMissile = REL::Relocation( RE::MissileProjectile::VTABLE[0] ).write_vfunc(size, thunk);

			if( !_funcBase.address() || !_funcArrow.address() || !_funcMissile.address() )
				REX::FAIL( "Predictor::GetKillOnCollisionHook hook installation failed" );
			else
				REX::DEBUG( "Predictor::GetKillOnCollisionHook hook installed" );
		}
	};

	struct PredictorCheckSaveGameHook
	{
		static bool thunk( RE::Projectile* a_this, RE::BGSSaveFormBuffer* a_buffer )
		{
			// Avoid native teardown on the cached predictors.
			auto& runtime = a_this->GetProjectileRuntimeData();
			if( runtime.flags.any( RE::Projectile::Flags::kNoDamageOutsideCombat ) && runtime.weaponDamage == predictorDamage )
			{
				return false;
			}

			if( a_this->formType.any( RE::FormType::ProjectileArrow ) )
				return _funcArrow( a_this, a_buffer );

			if( a_this->formType.any( RE::FormType::ProjectileMissile ) )
				return _funcMissile( a_this, a_buffer );

			return _funcBase( a_this, a_buffer );
		}
		static inline REL::Relocation<decltype( thunk )> _funcBase;
		static inline REL::Relocation<decltype( thunk )> _funcArrow;
		static inline REL::Relocation<decltype( thunk )> _funcMissile;
		static inline size_t size = 0x0D;
		static void Install()
		{
			_funcBase = REL::Relocation( RE::Projectile::VTABLE[0] ).write_vfunc(size, thunk);
			_funcArrow = REL::Relocation( RE::ArrowProjectile::VTABLE[0] ).write_vfunc(size, thunk);
			_funcMissile = REL::Relocation( RE::MissileProjectile::VTABLE[0] ).write_vfunc(size, thunk);

			if( !_funcBase.address() || !_funcArrow.address() || !_funcMissile.address() )
				REX::FAIL( "Predictor::PredictorCheckSaveGameHook hook installation failed" );
			else
				REX::DEBUG( "Predictor::PredictorCheckSaveGameHook hook installed" );
		}
	};

	struct PredictorPerkApplySpellHook
	{
		static void thunk( RE::Actor* a_target, RE::MagicItem* a_spell )
		{
			if( ProjectilePrediction::IsSimulatingPredictor() )
				return;

			func( a_target, a_spell );
		}

		static inline REL::Relocation<decltype(thunk)> func;
		static void Install()
		{
			auto addr = util::GetInjectionAddress( RELOCATION_ID( 42547, 43710 ),
				"48 8B 54 24 ?? 48 85 D2 74 ?? 4C 8B ?? ?? ?? ?? ?? 4D 8B C6 ?? ?? ?? E8 ?? ?? ?? ??", 0x17, "E8" );

			if( !addr )
			{
				REX::FAIL( "Cannot find target instruction for PredictorPerkApplySpellHook" );
			}

			stl::write_thunk_call<PredictorPerkApplySpellHook>( addr );
		}
	};

	// Prevent predictor from dispatching on-hit event
	struct PredictorOnHitHook
	{
		static void thunk( RE::BSTEventSource<RE::TESHitEvent>* a_source, const RE::TESHitEvent* a_event )
		{
			if( ProjectilePrediction::IsSimulatingPredictor() )
				return;

			func( a_source, a_event );
		}

		static inline REL::Relocation<decltype(thunk)> func;
		static void Install()
		{
			auto addr = util::GetInjectionAddress( RELOCATION_ID( 43016, 44207 ),
				"48 89 4C 24 ?? 89 74 24 ?? 89 5C 24 ?? 80 64 24 ?? F0 48 8D 88 ?? ?? ?? ?? 48 8D 54 24 ?? E8 ?? ?? ?? ??",
				0x1E, "E8" );

			if( !addr )
			{
				REX::FAIL( "Cannot find target instruction for PredictorOnHitHook" );
			}

			stl::write_thunk_call<PredictorOnHitHook>( addr );
		}
	};

	// Precision and OAR improperly dereference destroyed game-owned objects during CRT shutdown.
	// This is harmless to users, but suppress the noisy exceptions in Debug builds.
	struct ExternalExitFix
	{
		static bool Install()
		{
#ifdef _DEBUG
			bool precisionInstalled = InstallHook(
				"Precision.dll",
				"48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B F9 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 44 0F B6 47 18",
				PrecisionThunk, &precisionFunc );

			bool oarInstalled = InstallHook(
				"OpenAnimationReplacer.dll",
				"48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 30 48 8B D9 48 81 C1 68 05 00 00 E8 ?? ?? ?? ?? 48 8B 83 58 05 00 00",
				OARThunk, &oarFunc );

			return precisionInstalled && oarInstalled;
#else
			return true;
#endif
		}

		static void BeginQuit()
		{
#ifdef _DEBUG
			isQuitting = true;
#endif
		}

	private:
#ifdef _DEBUG
		using Destructor_t = void( void* );

		static void PrecisionThunk( void* a_this )
		{
			if( !isQuitting )
				precisionFunc( a_this );
		}

		static void OARThunk( void* a_this )
		{
			if( !isQuitting )
				oarFunc( a_this );
		}

		static bool InstallHook( std::string_view a_moduleName, std::string_view a_pattern, Destructor_t* a_thunk, Destructor_t** a_func )
		{
			auto module = REX::FModule::GetLoadedModule( a_moduleName );
			if( !module.GetBaseAddress() )
				return true;

			auto text = module.GetSection( ".text" );
			if( !text.GetAddress() || !text.GetSize() )
			{
				REX::WARN( "{} executable section was not found", a_moduleName );
				return false;
			}

			auto address = util::FindPatternInFunction( text.GetAddress(), a_pattern, text.GetSize(), false );
			if( !address )
			{
				REX::WARN( "{} exit-fix pattern was not found", a_moduleName );
				return false;
			}

			auto result = MH_CreateHook( (void*)address, a_thunk, (void**)a_func );
			if( result == MH_OK && ( result = MH_EnableHook( (void*)address ) ) != MH_OK )
			{
				MH_RemoveHook( (void*)address );
				*a_func = nullptr;
			}

			if( result != MH_OK )
			{
				REX::WARN( "Failed to install {} exit-fix hook[ Result:{} ]", a_moduleName, (int)result );
				return false;
			}

			REX::INFO( "{} exit fix installed[ Offset:0x{:X} ]", a_moduleName, address - module.GetBaseAddress() );
			return true;
		}

		static inline Destructor_t* precisionFunc;
		static inline Destructor_t* oarFunc;
		static inline std::atomic_bool isQuitting = false;
#endif
	};

	struct QuitGameHook
	{
		using ConsoleQuit_t = bool();
		using MenuQuit_t = void();
		using WindowProc_t = LRESULT( HWND, UINT, WPARAM, LPARAM );

		static void CleanUp()
		{
			if( cleaned.exchange( true ) )
				return;

			ProjectilePrediction::CleanUpPredictorCache();

			// Fix crash on exit for external mods try cleaning up after the game teardown.
			ExternalExitFix::BeginQuit();
		}

		static bool ConsoleQuit()
		{
			CleanUp();
			return consoleQuit();
		}

		static void MenuQuit()
		{
			CleanUp();
			menuQuit();
		}

		static LRESULT WindowProc( HWND a_window, UINT a_message, WPARAM a_wParam, LPARAM a_lParam )
		{
			if( a_message == WM_DESTROY )
				CleanUp();

			return windowProc( a_window, a_message, a_wParam, a_lParam );
		}

		static bool Install()
		{
			static REL::Relocation<ConsoleQuit_t> consoleTarget{ RELOCATION_ID( 22421, 22896 ) };
			static REL::Relocation<MenuQuit_t> menuTarget{ RELOCATION_ID( 52369, 53265 ) };
			static REL::Relocation<WindowProc_t> windowTarget{ RELOCATION_ID( 35635, 36649 ) };

			auto create = []( auto& a_target, auto a_thunk, auto& a_original )
				{
					return
						MH_CreateHook( (void*)a_target.address(), (void*)a_thunk, (void**)&a_original ) == MH_OK &&
						MH_EnableHook( (void*)a_target.address() ) == MH_OK;
				};

			return
				create( consoleTarget, ConsoleQuit, consoleQuit ) &&
				create( menuTarget, MenuQuit, menuQuit ) &&
				create( windowTarget, WindowProc, windowProc );
		}

		static inline ConsoleQuit_t* consoleQuit;
		static inline MenuQuit_t* menuQuit;
		static inline WindowProc_t* windowProc;
		static inline std::atomic_bool cleaned = false;
	};

	bool Install();

	namespace Test
	{
		// For debugging only
		struct OnHitEventSink : public RE::BSTEventSink<RE::TESHitEvent>
		{
			// Inherited via BSTEventSink
			virtual RE::BSEventNotifyControl ProcessEvent( [[maybe_unused]] const RE::TESHitEvent* a_event, [[maybe_unused]] RE::BSTEventSource<RE::TESHitEvent>* a_eventSource ) override
			{
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		inline void InstallOnHitEventSink()
		{
			static OnHitEventSink onHitSink;
			RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink( &onHitSink );
		}

		struct VATSRangedEvaluationHook
		{
			static void thunk( RE::Actor* a_this, RE::ActorMagicCaster* a_magicCaster, bool a_forceEvaluation, RE::TESObjectREFR* a_explicitTarget, bool a_isLeftHand )
			{
				func( a_this, a_magicCaster, a_forceEvaluation, a_explicitTarget, a_isLeftHand );
			}
			static inline REL::Relocation<decltype(thunk)> func;
			static void Install()
			{
				//auto addr = REL::Relocation<uintptr_t>( RELOCATION_ID(40574,40574), 0x15B ).address(); //0x79B7DF
				auto addr = util::GetInjectionAddress( RELOCATION_ID(39495,40574), 
					"85 C0 C6 44 24 20 00 4C 8B CB 48 8B CF 41 0F 95 C0 33 D2 E8 ?? ?? ?? ?? 48", 0x13, "E8" );

				if( !addr )
					REX::FAIL( "Cannot find target instruction for VATSRangedEvaluationHook" );

				stl::write_thunk_call<VATSRangedEvaluationHook>( addr );
			}
		};

		struct SetGraphVarFloatHook
		{
			static bool thunk( RE::TESForm* a_this, RE::BSFixedString& a_name, float a_value )
			{
				auto ref = a_this->As<RE::TESObjectREFR>();
				if( ref )
				{
					REX::INFO( "SetGraphVariableFloat {} = {}"sv, a_name.c_str(), a_value);
				}
				
				return func( a_this, a_name, a_value );
			}
			static inline REL::Relocation<decltype(thunk)> func;

			static void Install()
			{
				auto addr = (void*)REL::Relocation<uintptr_t>( REL::ID(32887) ).address();
				MH_CreateHook( addr, thunk,	(void**)&func );
				MH_EnableHook( addr );
			}
		};

		struct SetGraphVarNiPoint3Hook
		{
			static bool thunk( RE::TESForm* a_this, RE::BSFixedString& a_name, RE::NiPoint3& a_value )
			{

				REX::INFO( "SetGraphVariableNiPoint3: {} = ({},{},{})", a_name.c_str(), a_value.x, a_value.y, a_value.z);
				return func( a_this, a_name, a_value );
			}
			static inline REL::Relocation<decltype(thunk)> func;

			static void Install()
			{
				auto addr = (void*)REL::Relocation<uintptr_t>( REL::ID(32888) ).address();
				MH_CreateHook( addr, thunk,	(void**)&func );
				MH_EnableHook( addr );
			}
		};

		struct HitDataCopyHook
		{
			// Hijacked HitData copy function -- Unused. Only work for real hits. VATS not included.
			static RE::HitData* thunk( RE::HitData* a_dst, const RE::HitData* a_src )
			{
				return func( a_dst, a_src );
			}
			static inline REL::Relocation<decltype(thunk)> func;

			/* 1.6.1170
			SkyrimSE.exe+655432 - 48 8B D5              - mov rdx,rbp
			SkyrimSE.exe+655435 - 48 8B C8              - mov rcx,rax
			SkyrimSE.exe+655438 - E8 A3571800           - call SkyrimSE.exe+7DABE0
			*/
			static void Install()
			{
				auto addr = util::FindPatternInFunction( 
					REL::Relocation<uintptr_t>( REL::ID(36905) ).address(), 
					"48 8B D5 48 8B C8 E8" );

				if( !addr )
				{
					REX::FAIL( "Cannot find target instruction for HitDataCopyHook" );
				}

				addr += 6;
				if( *(uint8_t*)addr != 0xE8 )
				{
					REX::FAIL( "Opcode at injection site not matched. Aborting..." );
				}

				stl::write_thunk_call<HitDataCopyHook>( addr );
			}
		};
	}

	namespace Unused
	{
		// DANGER: Do not enabled
		// Resetting desiredTarget cause the kInstant MagicCaster to target the caster instead of the target.
		// This cause the player to be hit with own poison when attacking the NPC with it.
		// Target Actor delivery spells will skip raycasting if desiredTarget is not empty.
		// But this is always empty during tests with auto-aim disabled. Probably set by the auto-aim function.
		// This is also used by VATS concentration magic killmove. It's set to the victim of the spell in 1.7.x onward.
		struct ActorMagicCasterDesiredTargetHook
		{
			static bool thunk( RE::ActorMagicCaster* a_caster, float a_effectivenessMult, uint32_t* a_targetCount, RE::TESBoundObject* a_source, bool a_loadCast, bool a_adjustOnlyHostileEffectiveness )
			{
				if( Settings::bEnabled && a_caster->GetCasterAsActor() == RE::PlayerCharacter::GetSingleton() )
					a_caster->desiredTarget.reset();

				return func( a_caster, a_effectivenessMult, a_targetCount, a_source, a_loadCast, a_adjustOnlyHostileEffectiveness );
			}
			static inline REL::Relocation<decltype( thunk )> func;
			static void Install()
			{
				// SE 33629
				// 1.6.1170 SkyrimSE.exe+5BBE24
				//auto addr = REL::Relocation( REL::ID( 34407 ), 0xE4 ).address();
				auto addr = util::GetInjectionAddress( RELOCATION_ID( 33629, 34407 ),
					"4C 8D 44 24 ?? C6 44 24 ?? 00 4D 8B ?? 48 8B ?? C6 44 24 ?? 00 C7 44 24 ?? 00 00 00 00 E8 ?? ?? ?? ?? 84 C0",
					0x1D, "E8" );

				if( !addr )
					REX::FAIL( "Cannot find target instruction for ActorMagicCasterDesiredTargetHook" );

				stl::write_thunk_call<ActorMagicCasterDesiredTargetHook>( addr );
			}
		};

		// Temporarily reset the look target handle to force raycasting on Target Actor and Target Destination delivery type
		struct MagicCasterFindTargetHook
		{
			static RE::MagicTarget* thunk( RE::ActorMagicCaster* a_caster, bool a_targetActor, float a_range, RE::NiPoint3* out_position, RE::TESObjectCELL* out_cell, RE::bhkPickData* a_pickData )
			{
				auto crosshairPickData = RE::CrosshairPickData::GetSingleton();
				auto crosshairTarget = crosshairPickData->target;
				crosshairPickData->target.reset();

				auto result = func( a_caster, a_targetActor, a_range, out_position, out_cell, a_pickData );

				crosshairPickData->target = crosshairTarget;

				return result;
			}
			static inline REL::Relocation<decltype( thunk )> func;
			static void Install()
			{
				// 1.6.1170 SkyrimSE.exe+5BC892 
				auto addr = REL::Relocation( REL::ID( 34410 ), 0x732 ).address();
				stl::write_thunk_call<MagicCasterFindTargetHook>( addr );
			}
		};

		// 1.6.1170 44100	8273456	0x7E3E30 Projectile ctor -- Unused
		struct ProjectileConstructorHook
		{
			static RE::Projectile* thunk( RE::Projectile* a_this, RE::Projectile::LaunchData* a_launchData )
			{
				//a_launchData->angleX = -1.57;
				return func( a_this, a_launchData );
			}
			static inline REL::Relocation<decltype(thunk)> func;

			static void Install()
			{
				auto addr = (void*)REL::Relocation<uintptr_t>( REL::ID(44100) ).address();
				MH_CreateHook( addr, thunk,	(void**)&func );
				MH_EnableHook( addr );
			}
		};

		struct BeamProjectileUpdateHook
		{
			static void thunk( RE::Projectile* a_projectile, float a_delta )
			{
				return func( a_projectile, a_delta );
			}
			static inline REL::Relocation<decltype(thunk)> func;
			static const size_t size = 0xAB;
			static void Install()
			{
				stl::write_vfunc<RE::BeamProjectile, 0, BeamProjectileUpdateHook>();
			}
		};

		// 38009 SkyrimSE.exe+0x6A1370+0x682
		struct GetLookingAtHook
		{
			static RE::NiPoint3* thunk( const RE::Actor* a_player, RE::NiPoint3* out_result )
			{
				RE::NiPoint3* result = func( a_player, out_result );
				return result;
			}
			static inline REL::Relocation<decltype(thunk)> func;

			static void Install()
			{
				auto addr = util::GetInjectionAddress( 38009, 
					"49 8B 06 48 8D 55 DF 49 8B CE FF 90 ?? ?? ?? ?? F3 0F 10 00", 0xA, "FF 90" );

				if( !addr )
				{
					REX::FAIL( "Cannot find target instruction for GetLookingAtHook" );
				}

				stl::write_thunk_call_virtual<RE::PlayerCharacter,GetLookingAtHook>( addr, 0, 0x5B );
			}
		};
	}
}
