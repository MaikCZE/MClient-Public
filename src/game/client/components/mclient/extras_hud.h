#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_EXTRAS_HUD_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_EXTRAS_HUD_H

#include <base/color.h>

#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// MClient unique QoL & visual features:
// - Last 5 freeze spot markers (world space)
// - Save streak & milestone toast banners (+ #1 split delta vs PB, #3 Saved by <name>!)
// - Off-screen frozen teammate rescue arrows
// - #2 Clutch mode banner & screen-edge pulse when last alive in team
// - #4 Auto time-of-day UI theme & wallpaper
// - #5 Team compass ring around your tee
// - #6 Live session summary card
// - #7 Clean run aura (30s/60s/120s unfrozen)
// - #8 Auto demo highlight markers on saves & milestones
// - #10 AFK timer badges (30s+ idle)
// - #11 Finish celebration burst
// - #12 Auto-mute when alt-tabbed
class CMcExtrasHud : public CComponent
{
	struct SFreezeSpot
	{
		vec2 m_Pos;
		int64_t m_Time;
	};

	struct SToast
	{
		std::string m_Text;
		ColorRGBA m_Accent;
		int64_t m_StartTime;
		float m_Duration;
	};

	struct SBestSplits
	{
		double m_aTime[4] = {-1.0, -1.0, -1.0, -1.0}; // 25, 50, 75, 90%
	};

	std::vector<SFreezeSpot> m_vFreezeSpots;
	std::vector<SToast> m_vToasts;
	std::unordered_map<std::string, SBestSplits> m_BestSplits;
	std::string m_TrackedMap;
	int m_TrackedTeam = -1;
	int m_MaxTeamMilestone = 0;

	// Save & freeze tracking
	bool m_LocalWasFrozen = false;
	bool m_aWasFrozen[MAX_CLIENTS] = {};
	int m_aLastHelpTick[MAX_CLIENTS];
	int m_LastLocalAttackTick = -1;
	int m_LocalLastHelperId = -1;
	int m_LocalLastHelpTick = -1;
	int m_aLastHelperAttackTick[MAX_CLIENTS];
	int m_SaveStreak = 0;
	int64_t m_LastSaveTime = 0;

	// Clutch mode state
	bool m_InClutch = false;
	int m_ClutchFrozenCount = 0;

	// Session summary (#6)
	int64_t m_SessionStartTime = 0;
	int m_SessionSaves = 0;
	int m_SessionSavedBy = 0;
	int m_SessionFreezes = 0;
	int m_SessionBestStreak = 0;
	double m_SessionLongestAlive = 0.0;
	int m_SessionFinishes = 0;
	std::vector<std::string> m_vSessionMaps;
	int m_AliveStartTick = -1;

	// AFK tracking (#10)
	vec2 m_aLastPos[MAX_CLIENTS];
	int64_t m_aLastMoveTime[MAX_CLIENTS];

	// Finish burst (#11)
	int64_t m_BurstStartTime = 0;
	vec2 m_BurstPos = vec2(0.0f, 0.0f);

	// Auto-mute when unfocused (#12)
	bool m_MutedByFocus = false;
	int m_SavedVolume = 100;

	// Auto time-of-day check (#4)
	int m_LastAutoHour = -1;

	// Keystrokes overlay (#4)
	int m_aLastKeyAttackTick[MAX_CLIENTS];

	void ResetMapTracking();
	void PushToast(const char *pText, const ColorRGBA &Accent, float Duration = 2.6f);
	void TryAddDemoMarker();
	void UpdateAutoTheme();
	void UpdateUnfocusedMute();
	void RenderFreezeMarkers();
	void RenderCleanAura();
	void RenderFinishBurst();
	void RenderTeamCompass();
	void RenderAfkBadges();
	void RenderRescueArrows();
	void RenderClutchOverlay();
	void RenderToasts();
	void RenderKeystrokes();
	void RenderSessionCard();

public:
	CMcExtrasHud();
	int Sizeof() const override { return sizeof(*this); }
	void OnStateChange(int NewState, int OldState) override;
	void OnShutdown() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnNewSnapshot() override;
	void OnRender() override;
};

#endif
