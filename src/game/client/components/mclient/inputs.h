#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_INPUTS_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_INPUTS_H

#include <base/vmath.h>

// mc_inputs prediction modes (fast / best / saiko / delta / f / cloud / drift / flow / pulse), see engine/shared/config.h for the MC_INPUTS_* values.
namespace McInputs
{
	// Fractional prediction ticks the currently active mode wants to look ahead of the regular prediction tick.
	float EffectiveOffsetTicks(int PingMs = 0);

	int PredictionTicks(float OffsetTicks);
	int PredictionTicksOthers(float OffsetTicks);

	void ApplyOffset(float OffsetTicks, int &Tick, float &Intra);

	float BestInterpolationAmount(float Fraction, float DeltaLength, bool Enable);
	vec2 BestInterpolate(vec2 PrevPos, vec2 CurPos, float Fraction, bool Enable);
	float BestInterpolate(float PrevPos, float CurPos, float Fraction, bool Enable);
	bool UseSmartInterpolation();

	bool FastOthers();
	bool BestOthers();
	bool SaikoOthers();
	bool DeltaOthers();
	bool FOthers();
	bool CloudOthers();
	bool DriftOthers();
	bool FlowOthers();
	bool PulseOthers();
	bool AnyOthers();
	bool ImmediateOthers();
} // namespace McInputs

#endif
