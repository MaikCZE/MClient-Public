#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_MAP_STATS_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_MAP_STATS_H

#include <engine/console.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <cstdint>
#include <string>
#include <vector>

// MClient: personal per-map stats (time played/spectated, deaths, teammates saved, visits).
// Saved to mclient_mapstats.cfg next to the client executable, so every MClient install keeps
// its own stats - nothing is uploaded or shared with anyone.
struct SMcMapStats
{
	std::string m_Map;
	double m_PlayedSeconds = 0.0;
	double m_SpecSeconds = 0.0;
	int m_Kills = 0; // respawns: kill tiles, /kill, team killed
	int m_Deaths = 0; // times you got frozen
	double m_LongestAliveSeconds = 0.0; // longest time unfrozen with the race timer running
	int m_Saves = 0;
	int m_Visits = 0;
	int64_t m_FirstSeen = 0;
	int64_t m_LastSeen = 0;
};

class CMcMapStats : public CComponent
{
	std::vector<SMcMapStats> m_vStats;
	int m_CurrentIndex = -1; // index into m_vStats of the map we're currently on, -1 if none
	bool m_Dirty = false;
	int64_t m_LastFrameTime = 0;
	int64_t m_LastSaveTime = 0;

	// Save detection: a teammate counts as "saved" when they go from frozen to unfrozen within
	// a few seconds of you hooking or hammering them while they were frozen.
	bool m_aWasFrozen[MAX_CLIENTS] = {};
	int m_aLastHelpTick[MAX_CLIENTS];
	int m_LastLocalAttackTick = -1;
	bool m_LocalWasFrozen = false;
	int m_AliveStartTick = -1; // tick your current alive streak started, -1 if not in one
	double m_CurrentAliveSeconds = 0.0;

	void Load();
	void Save();
	void BeginSession(const char *pMap);
	void EndSession();
	void ResetSaveTracking();
	SMcMapStats *Current();

	static void ConMapStats(IConsole::IResult *pResult, void *pUserData);

public:
	CMcMapStats();
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnRender() override;
	void OnNewSnapshot() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnStateChange(int NewState, int OldState) override;
	void OnShutdown() override;

	const std::vector<SMcMapStats> &AllStats() const { return m_vStats; }
	const SMcMapStats *CurrentStats() const { return m_CurrentIndex >= 0 ? &m_vStats[m_CurrentIndex] : nullptr; }
	double CurrentAliveSeconds() const { return m_AliveStartTick >= 0 ? m_CurrentAliveSeconds : 0.0; }

	static void FormatDuration(double Seconds, char *pBuf, int BufSize);
};

#endif
