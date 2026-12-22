#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_TEAM_STATS_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_TEAM_STATS_H

#include <base/color.h>

#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <string>

// MClient: live team stats HUD card shown only when in a DDRace team with 1+ teammates.
// Tracks freezes, saves given, times saved by a teammate, deaths (respawns), and live map
// progression % (reusing CHud's FinishPrediction distance field).
class CMcTeamStatsHud : public CComponent
{
	struct SPlayerStats
	{
		int m_Freezes = 0; // unfrozen -> frozen transitions
		int m_Saves = 0; // times this player unfroze a frozen teammate
		int m_Saved = 0; // times this player was unfrozen by a teammate
		int m_Deaths = 0; // respawns (killmsg, excluding WEAPON_GAME)
		float m_Progress = 0.0f; // 0..1 map progression
		bool m_WasFrozen = false;
		int m_LastAttackTick = -1;
		int m_LastHelperId = -1;
		int m_LastHelpTick = -1;
		int m_Team = 0;
		bool m_Active = false;
		std::string m_Name;
	};

	SPlayerStats m_aStats[MAX_CLIENTS];
	int m_TrackedTeam = -1;
	std::string m_TrackedMap;

	void ResetAll();
	void ResetPlayer(int ClientId);
	void DrawSnowflake(float Cx, float Cy, float Radius, const ColorRGBA &Color);
	void DrawSkull(float Cx, float Cy, float Size, const ColorRGBA &Color);
	ColorRGBA ProgressColor(float Progress) const;

public:
	CMcTeamStatsHud();
	int Sizeof() const override { return sizeof(*this); }
	void OnNewSnapshot() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnStateChange(int NewState, int OldState) override;
	void OnRender() override;
};

#endif
