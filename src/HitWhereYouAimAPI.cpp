#include "Settings.h"
#include "HitWhereYouAimAPI.h"
#include "ActorState.h"
#include "Ballistics.h"
#include "Native.h"

namespace HWYA_API
{
	template <class T>
	struct CallbackRegistration
	{
		CallbackHandle handle = 0;
		SKSE::PluginHandle plugin = UINT_MAX;
		T callback = nullptr;
		void* userData = nullptr;
	};

	static uint32_t GetCurrentFrame() noexcept
	{
		auto state = RE::BSGraphics::State::GetSingleton();
		return state ? state->GetFrameCount() : 0;
	}

	class HitWhereYouAimAPI final : public IVHitWhereYouAim2
	{
	public:
		[[nodiscard]] Feature GetEnabledFeatures() const noexcept override
		{
			if( !Settings::bEnabled )
				return Feature::kNone;

			Feature features = Feature::kEnabled;
			if( Settings::bEnabledPitchCorrection )
			{
				features |= Feature::kPitchCorrection;
				if( Settings::iPitchCorrectionMode == 0 )
				{
					features |= Feature::kAutomaticPitchCorrection;
					if( Settings::bEnabledTargetLeading )
						features |= Feature::kTargetLeading;
				}
				else
				{
					features |= Feature::kFixedPitchCorrection;
				}
			}

			if( Settings::bTargetDepthPrediction )
				features |= Feature::kTargetDepthPrediction;

			return features;
		}

		[[nodiscard]] bool GetAimLocation( AimLocation& out_location ) const noexcept override
		{
			RefreshCachedState();

			std::scoped_lock lock( stateMutex );
			if( !aimLocationValid )
				return false;

			out_location = aimLocation;
			return true;
		}

		[[nodiscard]] bool GetPredictedTarget( PredictedTarget& out_target ) const noexcept override
		{
			RefreshCachedState();

			std::scoped_lock lock( stateMutex );
			if( !predictedTargetValid )
				return false;

			out_target = predictedTarget;
			return true;
		}

		[[nodiscard]] CallbackHandle RegisterPreAimCallback(
			SKSE::PluginHandle a_plugin,
			PreAimCallback a_callback,
			void* a_userData = nullptr ) noexcept override
		{
			return RegisterCallback( a_plugin, a_callback, a_userData, preAimCallbacks );
		}

		bool UnregisterPreAimCallback( CallbackHandle a_handle ) noexcept override
		{
			return UnregisterCallback( a_handle, preAimCallbacks );
		}

		[[nodiscard]] CallbackHandle RegisterPreLaunchCallback(
			SKSE::PluginHandle a_plugin,
			PreLaunchCallback a_callback,
			void* a_userData = nullptr ) noexcept override
		{
			return RegisterCallback( a_plugin, a_callback, a_userData, preLaunchCallbacks );
		}

		bool UnregisterPreLaunchCallback( CallbackHandle a_handle ) noexcept override
		{
			return UnregisterCallback( a_handle, preLaunchCallbacks );
		}

		void SetAimLocation( const RE::NiPoint3& a_location ) noexcept
		{
			std::scoped_lock lock( stateMutex );
			aimLocation.location = a_location;
			aimLocation.frame = GetCurrentFrame();
			aimLocationValid = true;
		}

		void ClearAimLocation() noexcept
		{
			std::scoped_lock lock( stateMutex );
			aimLocation = {};
			aimLocationValid = false;
		}

		void SetPredictedTarget( RE::Actor* a_target ) noexcept
		{
			std::scoped_lock lock( stateMutex );
			predictedTarget.target = a_target ? a_target->GetHandle() : RE::ActorHandle();
			predictedTarget.frame = GetCurrentFrame();
			predictedTargetValid = a_target != nullptr;
		}

		void ClearPredictedTarget() noexcept
		{
			std::scoped_lock lock( stateMutex );
			predictedTarget = {};
			predictedTargetValid = false;
		}

		void ClearCachedState() noexcept
		{
			std::scoped_lock lock( stateMutex );
			aimLocation = {};
			predictedTarget = {};
			aimLocationValid = false;
			predictedTargetValid = false;
		}

		void RunPreAimCallbacks( LaunchParameters& a_parameters ) noexcept
		{
			a_parameters.frame = GetCurrentFrame();
			RunCallbacks( a_parameters, preAimCallbacks, "pre-aim" );
		}

		void RunPreLaunchCallbacks( LaunchParameters& a_parameters ) noexcept
		{
			a_parameters.frame = GetCurrentFrame();
			RunCallbacks( a_parameters, preLaunchCallbacks, "pre-launch" );
		}

	private:
		template <class T>
		CallbackHandle RegisterCallback( SKSE::PluginHandle a_plugin, T a_callback, void* a_userData, std::vector<CallbackRegistration<T>>& a_callbacks ) noexcept
		{
			if( !a_callback )
				return 0;

			CallbackRegistration<T> registration;
			registration.handle = GetNextCallbackHandle();
			registration.plugin = a_plugin;
			registration.callback = a_callback;
			registration.userData = a_userData;

			std::scoped_lock lock( callbackMutex );
			a_callbacks.push_back( registration );
			return registration.handle;
		}

		template <class T>
		bool UnregisterCallback( CallbackHandle a_handle, std::vector<CallbackRegistration<T>>& a_callbacks ) noexcept
		{
			if( a_handle == 0 )
				return false;

			std::scoped_lock lock( callbackMutex );
			auto it = std::find_if( a_callbacks.begin(), a_callbacks.end(), [a_handle]( const CallbackRegistration<T>& a_registration )
				{
					return a_registration.handle == a_handle;
				} );
			if( it == a_callbacks.end() )
				return false;

			a_callbacks.erase( it );
			return true;
		}

		template <class T>
		void RunCallbacks( LaunchParameters& a_parameters, const std::vector<CallbackRegistration<T>>& a_callbacks, const char* a_name ) noexcept
		{
			std::vector<CallbackRegistration<T>> callbackSnapshot;
			{
				std::scoped_lock lock( callbackMutex );
				callbackSnapshot = a_callbacks;
			}

			for( const auto& registration : callbackSnapshot )
			{
				if( !registration.callback )
					continue;

				try
				{
					registration.callback( a_parameters, registration.userData );
				}
				catch( ... )
				{
					REX::ERROR( "HWYA API {} callback {} from plugin {} threw an exception", a_name, registration.handle, registration.plugin );
				}
			}
		}

		void RefreshCachedState() const noexcept
		{
			uint32_t currentFrame = GetCurrentFrame();
			{
				std::scoped_lock lock( stateMutex );
				if( aimLocation.frame == currentFrame && predictedTarget.frame == currentFrame )
					return;
			}

			auto player = RE::PlayerCharacter::GetSingleton();
			if( !player )
				return;

			RangedAttackType rangedType;
			RE::TESObjectWEAP* weapon;
			RE::MagicItem* spell;
			RE::MagicSystem::CastingSource source;
			RE::BGSProjectile* projectileBase;
			if( !GetRangedAttackData( player, &rangedType, &weapon, &spell, &projectileBase, &source ) || !projectileBase )
				return;

			auto aimPosition = Ballistics::GetPlayerAimPosition();
			RE::NiPoint3 origin = player->GetPosition();
			RE::NiNode* launchNode = player->GetFireNode();
			if( spell )
			{
				auto magicCaster = player->GetMagicCaster( source );
				if( magicCaster )
					launchNode = magicCaster->GetMagicNode();
			}

			origin = launchNode ? launchNode->world.translate : aimPosition;
			float projectileSpeed = projectileBase->data.speed;
			float projectileGravity = projectileBase->data.gravity * Native::GetWorldGravity();
			bool isInstant =
				( spell && spell->GetDelivery() == RE::MagicSystem::Delivery::kTargetActor ) ||
				projectileBase->IsBeam() ||
				projectileBase->IsFlamethrower();

			if( isInstant )
			{
				projectileSpeed = instantProjectileSpeed;
				projectileGravity = 0.0f;
			}

			RE::NiPoint3 location;
			auto resolvedTargets = Ballistics::ResolveCrosshairAim(
				origin,
				nullptr,
				projectileSpeed,
				Settings::IsAutomaticPitchEnabled() ? projectileGravity : 0.0f,
				nullptr,
				&location,
				nullptr,
				nullptr );

			auto predictedActor = resolvedTargets.second ? resolvedTargets.second->As<RE::Actor>() : nullptr;

			std::scoped_lock lock( stateMutex );
			if( aimLocation.frame != currentFrame )
			{
				aimLocation.location = location;
				aimLocation.frame = currentFrame;
				aimLocationValid = true;
			}
			if( predictedTarget.frame != currentFrame )
			{
				predictedTarget.target = predictedActor ? predictedActor->GetHandle() : RE::ActorHandle();
				predictedTarget.frame = currentFrame;
				predictedTargetValid = predictedActor != nullptr;
			}
		}

		CallbackHandle GetNextCallbackHandle() noexcept
		{
			CallbackHandle handle = nextCallbackHandle.fetch_add( 1, std::memory_order_relaxed );
			if( handle == 0 )
				handle = nextCallbackHandle.fetch_add( 1, std::memory_order_relaxed );
			return handle;
		}

		mutable std::mutex stateMutex;
		mutable AimLocation aimLocation;
		mutable PredictedTarget predictedTarget;
		mutable bool aimLocationValid = false;
		mutable bool predictedTargetValid = false;

		std::mutex callbackMutex;
		std::vector<CallbackRegistration<PreAimCallback>> preAimCallbacks;
		std::vector<CallbackRegistration<PreLaunchCallback>> preLaunchCallbacks;
		std::atomic<CallbackHandle> nextCallbackHandle = 1;
	};

	static HitWhereYouAimAPI api;

	void SetAimLocation( const RE::NiPoint3& a_location ) noexcept
	{
		api.SetAimLocation( a_location );
	}

	void ClearAimLocation() noexcept
	{
		api.ClearAimLocation();
	}

	void SetPredictedTarget( RE::Actor* a_target ) noexcept
	{
		api.SetPredictedTarget( a_target );
	}

	void ClearPredictedTarget() noexcept
	{
		api.ClearPredictedTarget();
	}

	void ClearCachedState() noexcept
	{
		api.ClearCachedState();
	}

	void RunPreAimCallbacks( LaunchParameters& a_parameters ) noexcept
	{
		api.RunPreAimCallbacks( a_parameters );
	}

	void RunPreLaunchCallbacks( LaunchParameters& a_parameters ) noexcept
	{
		api.RunPreLaunchCallbacks( a_parameters );
	}
}

extern "C" _declspec(dllexport) void* RequestPluginAPI( HWYA_API::InterfaceVersion a_version ) noexcept
{
	switch( a_version )
	{
	case HWYA_API::InterfaceVersion::kV1:
		return static_cast<HWYA_API::IVHitWhereYouAim1*>( &HWYA_API::api );
	case HWYA_API::InterfaceVersion::kV2:
		return static_cast<HWYA_API::IVHitWhereYouAim2*>( &HWYA_API::api );
	default:
		return nullptr;
	}
}
