#include "inputs.h"

#include <base/math.h>
#include <engine/shared/config.h>

#include <algorithm>
#include <cmath>

namespace
{
	// Fast: legacy ms-based prediction (20ms per tick).
	float FastModeOffsetTicks()
	{
		if(g_Config.m_McInputs != MC_INPUTS_FAST || g_Config.m_McFastInputAmount <= 0)
			return 0.0f;
		return g_Config.m_McFastInputAmount / 20.0f;
	}

	// Best: tick-based prediction (0.01 ticks) with smoothing and latency compensation.
	float BestModeOffsetTicks()
	{
		if(g_Config.m_McInputs != MC_INPUTS_BEST || g_Config.m_McBestInputAmount <= 0)
			return 0.0f;

		float Offset = g_Config.m_McBestInputAmount / 100.0f;

		if(g_Config.m_McBestInputSmoothing > 0)
			Offset *= 1.0f - (g_Config.m_McBestInputSmoothing / 200.0f);

		if(g_Config.m_McBestInputLatencyComp > 0)
			Offset *= 1.0f + (g_Config.m_McBestInputLatencyComp / 100.0f);

		return Offset;
	}

	// Saiko: tick-based prediction (0.01 ticks).
	float SaikoModeOffsetTicks()
	{
		if(g_Config.m_McInputs != MC_INPUTS_SAIKO || g_Config.m_McSaikoInputAmount <= 0)
			return 0.0f;
		return g_Config.m_McSaikoInputAmount / 100.0f;
	}

	// Delta: tick-based prediction (0.01 ticks).
	float DeltaModeOffsetTicks()
	{
		if(g_Config.m_McInputs != MC_INPUTS_DELTA || g_Config.m_McDeltaInputAmount <= 0)
			return 0.0f;
		return g_Config.m_McDeltaInputAmount / 100.0f;
	}

	// F: original fclient fast-input prediction (0.001 ticks), see CGameClient::GetFastInputPos for the velocity-extrapolation logic.
	float FModeOffsetTicks()
	{
		if(g_Config.m_McInputs != MC_INPUTS_F || g_Config.m_McFInputAmount <= 0)
			return 0.0f;
		return g_Config.m_McFInputAmount / 1000.0f;
	}

	// Drift (MClient): auto ping-adaptive lookahead (half-RTT in ticks + manual bias, clamped to cap).
	float DriftModeOffsetTicks(int PingMs)
	{
		if(g_Config.m_McInputs != MC_INPUTS_DRIFT)
			return 0.0f;
		const float AutoTicks = std::max(0, PingMs) / 40.0f; // 40ms RTT = 1.0 tick half-RTT
		const float BiasTicks = g_Config.m_McDriftInputBias / 100.0f;
		const float CapTicks = g_Config.m_McDriftInputCap / 100.0f;
		return std::clamp(AutoTicks + BiasTicks, 0.0f, CapTicks);
	}

	// Flow (MClient): velocity-smart hybrid (0.01 ticks + low-speed smoothing blend).
	float FlowModeOffsetTicks()
	{
		if(g_Config.m_McInputs != MC_INPUTS_FLOW || g_Config.m_McFlowInputAmount <= 0)
			return 0.0f;
		return g_Config.m_McFlowInputAmount / 100.0f;
	}

	// Pulse (MClient): combined 0.001-tick precision + live ping scaling + smart interpolation.
	float PulseModeOffsetTicks(int PingMs)
	{
		if(g_Config.m_McInputs != MC_INPUTS_PULSE)
			return 0.0f;
		const float BaseTicks = g_Config.m_McPulseInputAmount / 1000.0f;
		const float PingTicks = (std::max(0, PingMs) / 20.0f) * (g_Config.m_McPulseInputPingScale / 100.0f);
		return std::clamp(BaseTicks + PingTicks, 0.0f, 5.0f);
	}
} // namespace

float McInputs::EffectiveOffsetTicks(int PingMs)
{
	switch(g_Config.m_McInputs)
	{
	case MC_INPUTS_FAST: return FastModeOffsetTicks();
	case MC_INPUTS_BEST: return BestModeOffsetTicks();
	case MC_INPUTS_SAIKO: return SaikoModeOffsetTicks();
	case MC_INPUTS_DELTA: return DeltaModeOffsetTicks();
	case MC_INPUTS_F: return FModeOffsetTicks();
	case MC_INPUTS_DRIFT: return DriftModeOffsetTicks(PingMs);
	case MC_INPUTS_FLOW: return FlowModeOffsetTicks();
	case MC_INPUTS_PULSE: return PulseModeOffsetTicks(PingMs);
	default: return 0.0f;
	}
}

int McInputs::PredictionTicks(float OffsetTicks)
{
	if(OffsetTicks <= 0.0f)
		return 0;
	if(g_Config.m_McInputs == MC_INPUTS_SAIKO)
		return (int)std::ceil(OffsetTicks + 1.0f);
	return (int)std::ceil(OffsetTicks);
}

int McInputs::PredictionTicksOthers(float OffsetTicks)
{
	if(OffsetTicks <= 0.0f)
		return 0;
	if(g_Config.m_McInputs == MC_INPUTS_SAIKO)
		return (int)std::ceil(OffsetTicks);
	return PredictionTicks(OffsetTicks);
}

void McInputs::ApplyOffset(float OffsetTicks, int &Tick, float &Intra)
{
	if(OffsetTicks <= 0.0f)
		return;

	const int WholeTicks = (int)OffsetTicks;
	const float OffsetIntra = OffsetTicks - WholeTicks;

	const float CombinedIntra = Intra + OffsetIntra;
	const int CarryOverTicks = (int)CombinedIntra;

	Tick += WholeTicks + CarryOverTicks;
	Intra = CombinedIntra - CarryOverTicks;
}

float McInputs::BestInterpolationAmount(float Fraction, float DeltaLength, bool Enable)
{
	if(!Enable)
		return Fraction;

	const float T = std::clamp(Fraction, 0.0f, 1.0f);
	const float T2 = T * T;
	const float CubicT = 3.0f * T2 - 2.0f * T2 * T;
	if(g_Config.m_McInputs == MC_INPUTS_FLOW)
	{
		// Crisp linear at fast movement / hook swings, gentle cubic smoothing near slow/idle speeds.
		const float SmoothStrength = std::clamp(g_Config.m_McFlowInputSmooth / 100.0f, 0.0f, 1.0f);
		const float SlowWeight = 1.0f - std::clamp(DeltaLength / 14.0f, 0.0f, 1.0f);
		return mix(T, CubicT, SlowWeight * SmoothStrength);
	}
	if(g_Config.m_McInputs == MC_INPUTS_PULSE)
	{
		// Ultra-responsive linear for normal play, subtle anti-jitter cubic only on tiny sub-pixel deltas.
		const float SlowWeight = 1.0f - std::clamp(DeltaLength / 8.0f, 0.0f, 1.0f);
		return mix(T, CubicT, SlowWeight * 0.45f);
	}
	switch(std::clamp(g_Config.m_McBestInputInterpolation, 1, 3))
	{
	case 2:
		return CubicT;
	case 3:
		return mix(T, CubicT, std::clamp(DeltaLength / 1000.0f, 0.0f, 1.0f));
	default:
		return T;
	}
}

vec2 McInputs::BestInterpolate(vec2 PrevPos, vec2 CurPos, float Fraction, bool Enable)
{
	return mix(PrevPos, CurPos, BestInterpolationAmount(Fraction, length(CurPos - PrevPos), Enable));
}

float McInputs::BestInterpolate(float PrevPos, float CurPos, float Fraction, bool Enable)
{
	return mix(PrevPos, CurPos, BestInterpolationAmount(Fraction, absolute(CurPos - PrevPos), Enable));
}

bool McInputs::FastOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_FAST && g_Config.m_McFastInputOthers != 0;
}

bool McInputs::BestOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_BEST && g_Config.m_McBestInputOthers != 0;
}

bool McInputs::SaikoOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_SAIKO && g_Config.m_McSaikoInputOthers != 0;
}

bool McInputs::DeltaOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_DELTA && g_Config.m_McDeltaInputOthers != 0;
}

bool McInputs::FOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_F && g_Config.m_McFInputOthers != 0;
}

bool McInputs::UseSmartInterpolation()
{
	return g_Config.m_McInputs == MC_INPUTS_BEST || g_Config.m_McInputs == MC_INPUTS_FLOW || g_Config.m_McInputs == MC_INPUTS_PULSE;
}

bool McInputs::CloudOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_CLOUD && g_Config.m_McCloudInputOthers != 0;
}

bool McInputs::DriftOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_DRIFT && g_Config.m_McDriftInputOthers != 0;
}

bool McInputs::FlowOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_FLOW && g_Config.m_McFlowInputOthers != 0;
}

bool McInputs::PulseOthers()
{
	return g_Config.m_McInputs == MC_INPUTS_PULSE && g_Config.m_McPulseInputOthers != 0;
}

bool McInputs::AnyOthers()
{
	return FastOthers() || BestOthers() || SaikoOthers() || DeltaOthers() || FOthers() || CloudOthers() || DriftOthers() || FlowOthers() || PulseOthers();
}

bool McInputs::ImmediateOthers()
{
	return BestOthers() || SaikoOthers() || DeltaOthers() || PulseOthers();
}
