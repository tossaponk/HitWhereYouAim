#include "Utils.h"
#include "Settings.h"

void Settings::Load()
{
	CSimpleIniA iniDefault;
	iniDefault.SetUnicode();

	if( iniDefault.LoadFile( L"Data/MCM/Config/HitWhereYouAim/settings.ini" ) != SI_OK )
		REX::FAIL( "Data/MCM/Config/HitWhereYouAim/settings.ini is missing!" );

	auto settings = GetSingleton();
	settings->RegisterBinding( { &bEnabled,					Settings::BindingType::kBoolean,	"Main", "bEnabled",						true } );
	settings->RegisterBinding( { &bEnableTPSAimValidation,	Settings::BindingType::kBoolean,	"Main", "bEnableTPSAimValidation",		true } );
	settings->RegisterBinding( { &bEnableFPSAimValidation,	Settings::BindingType::kBoolean,	"Main", "bEnableFPSAimValidation",		true } );
	settings->RegisterBinding( { &bEnabledPitchCorrection,	Settings::BindingType::kBoolean,	"Main", "bEnabledPitchCorrection",		true } );
	settings->RegisterBinding( { &iPitchCorrectionMode,		Settings::BindingType::kInteger,	"Main", "iPitchCorrectionMode",			1 } );
	settings->RegisterBinding( { &fPitchOffsetDegree,		Settings::BindingType::kFloat,		"Main", "fPitchOffsetDegree",			0.7f } );
	settings->RegisterBinding( { &bTargetDepthPrediction,	Settings::BindingType::kBoolean,	"Main", "bTargetDepthPrediction",		true } );
	settings->RegisterBinding( { &bIgnoreBehindOrigin,		Settings::BindingType::kBoolean,	"Main", "bIgnoreBehindOrigin",			true } );
	settings->RegisterBinding( { &fPredictionWindowWidth,	Settings::BindingType::kFloat,		"Main", "fPredictionWindowWidth",		0.5f } );
	settings->RegisterBinding( { &fPredictionWindowHeight,	Settings::BindingType::kFloat,		"Main", "fPredictionWindowHeight",		0.5f } );
	settings->RegisterBinding( { &bEnabledTargetLeading,	Settings::BindingType::kBoolean,	"Main", "bEnabledTargetLeading",		true } );
	settings->RegisterBinding( { &fMaxLeadingAngle,			Settings::BindingType::kFloat,		"Main", "fMaxLeadingAngle",				45.0f } );
	settings->RegisterBinding( { &bInheritVelocity,			Settings::BindingType::kBoolean,	"Main", "bInheritVelocity",				false } );
	settings->RegisterBinding( { &bAlwaysCorrectAimPitch,	Settings::BindingType::kBoolean,	"Main", "bAlwaysCorrectAimPitch",		false } );
	settings->RegisterBinding( { &bDisableAimHeading,		Settings::BindingType::kBoolean,	"Main", "bDisableAimHeading",			false } );

	settings->RegisterBinding( { &fMaximumTargetDistance,	Settings::BindingType::kFloat,		"Calibration", "fMaximumTargetDistance",	150.0f } );
	settings->RegisterBinding( { &fArcheryPitchCalibration,	Settings::BindingType::kFloat,		"Calibration", "fArcheryPitchCalibration",	0.05f } );
	settings->RegisterBinding( { &fCrosshairPosX,			Settings::BindingType::kFloat,		"Calibration", "fCrosshairPosX",			0.0f } );
	settings->RegisterBinding( { &fCrosshairPosY,			Settings::BindingType::kFloat,		"Calibration", "fCrosshairPosY",			0.0f } );
	settings->RegisterBinding( { &fRayPenetrationDepth,		Settings::BindingType::kFloat,		"Calibration", "fRayPenetrationDepth",		0.2f } );

	settings->RegisterBinding( { &fPitchBias,				Settings::BindingType::kFloat,		"AngleCorrection", "fPitchBias",				0.0f } );
	settings->RegisterBinding( { &fBiasFadingStart,			Settings::BindingType::kFloat,		"AngleCorrection", "fBiasFadingStart",			45.0f } );
	settings->RegisterBinding( { &fMaxPitchAdjustmentSpeed,	Settings::BindingType::kFloat,		"AngleCorrection", "fMaxPitchAdjustmentSpeed",	360.0f } );
	settings->RegisterBinding( { &fMountedYawTolerance,		Settings::BindingType::kFloat,		"AngleCorrection", "fMountedYawTolerance",		15.0f } );
	settings->RegisterBinding( { &fStandingAimHeight,		Settings::BindingType::kFloat,		"AngleCorrection", "fStandingAimHeight",		1.6f } );
	settings->RegisterBinding( { &fSneakingAimHeight,		Settings::BindingType::kFloat,		"AngleCorrection", "fSneakingAimHeight",		1.2f } );

	settings->RegisterBinding( { &bEnableProjectileTrail,	Settings::BindingType::kBoolean,	"TrajectoryTrail", "bEnableProjectileTrail",	false } );
	settings->RegisterBinding( { &iProjectileTrailColor,	Settings::BindingType::kInteger,	"TrajectoryTrail", "iProjectileTrailColor",		(int32_t)0x40A0FFFF } );
	settings->RegisterBinding( { &fProjectileTrailAlpha,	Settings::BindingType::kFloat,		"TrajectoryTrail", "fProjectileTrailAlpha",		1.0f } );
	settings->RegisterBinding( { &fProjectileTrailWidth,	Settings::BindingType::kFloat,		"TrajectoryTrail", "fProjectileTrailWidth",		1.0f } );
	settings->RegisterBinding( { &fProjectileTrailLifetime,	Settings::BindingType::kFloat,		"TrajectoryTrail", "fProjectileTrailLifetime",	1.0f } );
	settings->RegisterBinding( { &bProjectileTrailFade,		Settings::BindingType::kBoolean,	"TrajectoryTrail", "bProjectileTrailFade",		true } );

	settings->RegisterBinding( { &bShowPredictorTrail,		Settings::BindingType::kBoolean,	"TrajectoryTrail", "bShowPredictorTrail",		true } );
	settings->RegisterBinding( { &iPredictorColorBlocked,	Settings::BindingType::kInteger,	"TrajectoryTrail", "iPredictorColorBlocked",	(int32_t)0xFF400DFF } );
	settings->RegisterBinding( { &fPredictorAlphaBlocked,	Settings::BindingType::kFloat,		"TrajectoryTrail", "fPredictorAlphaBlocked",	1.0f } );
	settings->RegisterBinding( { &iPredictorColorClear,		Settings::BindingType::kInteger,	"TrajectoryTrail", "iPredictorColorClear",		(int32_t)0xFF400DFF } );
	settings->RegisterBinding( { &fPredictorAlphaClear,		Settings::BindingType::kFloat,		"TrajectoryTrail", "fPredictorAlphaClear",		1.0f } );
	settings->RegisterBinding( { &fPredictorTrailWidth,		Settings::BindingType::kFloat,		"TrajectoryTrail", "fPredictorTrailWidth",		1.0f } );

	settings->RegisterBinding( { &bEnableLogging,			Settings::BindingType::kBoolean,	"Debug", "bEnableLogging",				false } );
	settings->RegisterBinding( { &bShowTargetPredictionInfo,Settings::BindingType::kBoolean,	"Debug", "bShowTargetPredictionInfo",	false } );
	settings->RegisterBinding( { &bShowCrosshairRayImpact,	Settings::BindingType::kBoolean,	"Debug", "bShowCrosshairRayImpact",		false } );
	settings->RegisterBinding( { &bShowLastProjectilePath,	Settings::BindingType::kBoolean,	"Debug", "bShowLastProjectilePath",		false } );
	settings->RegisterBinding( { &bEnabledTargetPrediction,	Settings::BindingType::kBoolean,	"Debug", "bEnabledTargetPrediction",	false } );
	
	settings->Load( iniDefault );

	CSimpleIniA iniUser;
	iniUser.SetUnicode();
	if( iniUser.LoadFile( L"Data/MCM/Settings/HitWhereYouAim.ini" ) == SI_OK )
	{
		settings->Load( iniUser );
	}
}
