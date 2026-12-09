#pragma once

namespace HWYA_API
{
	inline constexpr auto DLL_NAME = L"HitWhereYouAim.dll";
	inline constexpr auto EXPORT_NAME = "RequestPluginAPI";

	enum class InterfaceVersion : uint8_t
	{
		kV1 = 0,
		kV2 = 1
	};

	enum class Feature : uint32_t
	{
		kNone = 0,
		kEnabled = 1U << 0,
		kPitchCorrection = 1U << 1,
		kAutomaticPitchCorrection = 1U << 2,
		kFixedPitchCorrection = 1U << 3,
		kTargetDepthPrediction = 1U << 4,
		kTargetLeading = 1U << 5
	};

	[[nodiscard]] constexpr Feature operator|( Feature a_lhs, Feature a_rhs ) noexcept
	{
		return static_cast<Feature>(
			static_cast<uint32_t>( a_lhs ) |
			static_cast<uint32_t>( a_rhs ) );
	}

	constexpr Feature& operator|=( Feature& a_lhs, Feature a_rhs ) noexcept
	{
		return a_lhs = a_lhs | a_rhs;
	}

	[[nodiscard]] constexpr Feature operator&( Feature a_lhs, Feature a_rhs ) noexcept
	{
		return static_cast<Feature>(
			static_cast<uint32_t>( a_lhs ) &
			static_cast<uint32_t>( a_rhs ) );
	}

	[[nodiscard]] constexpr bool HasFeature( Feature a_flags, Feature a_feature ) noexcept
	{
		return ( a_flags & a_feature ) != Feature::kNone;
	}

	struct AimLocation
	{
		RE::NiPoint3 location;
		uint32_t frame = 0;
	};

	struct PredictedTarget
	{
		RE::ActorHandle target;
		uint32_t frame = 0;
	};

	enum class LaunchField : uint32_t
	{
		kNone = 0,
		kOrigin = 1U << 0,
		kAimLocation = 1U << 1,
		kAngleX = 1U << 2,
		kAngleZ = 1U << 3,
		kSpeed = 1U << 4,
		kPower = 1U << 5
	};

	[[nodiscard]] constexpr LaunchField operator|( LaunchField a_lhs, LaunchField a_rhs ) noexcept
	{
		return static_cast<LaunchField>(
			static_cast<uint32_t>( a_lhs ) |
			static_cast<uint32_t>( a_rhs ) );
	}

	constexpr LaunchField& operator|=( LaunchField& a_lhs, LaunchField a_rhs ) noexcept
	{
		return a_lhs = a_lhs | a_rhs;
	}

	[[nodiscard]] constexpr LaunchField operator&( LaunchField a_lhs, LaunchField a_rhs ) noexcept
	{
		return static_cast<LaunchField>(
			static_cast<uint32_t>( a_lhs ) &
			static_cast<uint32_t>( a_rhs ) );
	}

	[[nodiscard]] constexpr bool HasLaunchField( LaunchField a_fields, LaunchField a_field ) noexcept
	{
		return ( a_fields & a_field ) != LaunchField::kNone;
	}

	struct LaunchParameters
	{
		uint32_t structVersion = 1;
		uint32_t structSize = sizeof( LaunchParameters );

		RE::Projectile* projectile = nullptr;
		RE::TESObjectREFR* shooter = nullptr;
		RE::BGSProjectile* projectileBase = nullptr;
		RE::TESObjectWEAP* weapon = nullptr;
		RE::TESAmmo* ammo = nullptr;
		RE::MagicItem* spell = nullptr;

		RE::NiPoint3 origin;
		RE::NiPoint3 aimLocation;

		float angleX = 0.0f;
		float angleZ = 0.0f;
		float speed = 0.0f;
		float gravity = 0.0f;
		float power = 0.0f;

		RE::ActorHandle predictedTarget;
		uint32_t frame = 0;
		LaunchField modifiedFields = LaunchField::kNone;
	};

	using CallbackHandle = uint64_t;
	using PreAimCallback = void( * )( LaunchParameters& a_parameters, void* a_userData );
	using PreLaunchCallback = void( * )( LaunchParameters& a_parameters, void* a_userData );

	class IVHitWhereYouAim1
	{
	public:
		[[nodiscard]] virtual Feature GetEnabledFeatures() const noexcept = 0;

	protected:
		~IVHitWhereYouAim1() = default;
	};

	class IVHitWhereYouAim2 : public IVHitWhereYouAim1
	{
	public:
		[[nodiscard]] virtual bool GetAimLocation( AimLocation& out_location ) const noexcept = 0;
		[[nodiscard]] virtual bool GetPredictedTarget( PredictedTarget& out_target ) const noexcept = 0;

		[[nodiscard]] virtual CallbackHandle RegisterPreAimCallback(
			SKSE::PluginHandle a_plugin,
			PreAimCallback a_callback,
			void* a_userData = nullptr ) noexcept = 0;

		virtual bool UnregisterPreAimCallback( CallbackHandle a_handle ) noexcept = 0;

		[[nodiscard]] virtual CallbackHandle RegisterPreLaunchCallback(
			SKSE::PluginHandle a_plugin,
			PreLaunchCallback a_callback,
			void* a_userData = nullptr ) noexcept = 0;

		virtual bool UnregisterPreLaunchCallback( CallbackHandle a_handle ) noexcept = 0;

	protected:
		~IVHitWhereYouAim2() = default;
	};

	using RequestPluginAPI_t = void*( * )( InterfaceVersion );

	[[nodiscard]] inline void* RequestPluginAPI( InterfaceVersion a_version ) noexcept
	{
		const auto module = REX::W32::GetModuleHandleW( DLL_NAME );
		if( !module )
			return nullptr;

		const auto request = reinterpret_cast<RequestPluginAPI_t>( REX::W32::GetProcAddress( module, EXPORT_NAME ) );

		return request ? request( a_version ) : nullptr;
	}

	[[nodiscard]] inline IVHitWhereYouAim1* GetAPI1() noexcept
	{
		return static_cast<IVHitWhereYouAim1*>( RequestPluginAPI( InterfaceVersion::kV1 ) );
	}

	[[nodiscard]] inline IVHitWhereYouAim2* GetAPI2() noexcept
	{
		return static_cast<IVHitWhereYouAim2*>( RequestPluginAPI( InterfaceVersion::kV2 ) );
	}
}
