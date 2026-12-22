#include "map_stats.h"

#include <base/io.h>
#include <base/log.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/map.h>
#include <engine/shared/config.h>
#include <engine/shared/linereader.h>
#include <engine/storage.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>

#include <algorithm>
#include <cstdlib>

static constexpr const char *MAPSTATS_FILENAME = "mclient_mapstats.cfg";
static constexpr int SAVE_WINDOW_SECONDS = 3; // unfreeze must happen within this long after your hook/hammer
static constexpr float HAMMER_HELP_RANGE = 96.0f;
static constexpr int64_t AUTOSAVE_INTERVAL_SECONDS = 60;

CMcMapStats::CMcMapStats()
{
	ResetSaveTracking();
}

void CMcMapStats::ResetSaveTracking()
{
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		m_aWasFrozen[i] = false;
		m_aLastHelpTick[i] = -1;
	}
	m_LastLocalAttackTick = -1;
	m_LocalWasFrozen = false;
	m_AliveStartTick = -1;
	m_CurrentAliveSeconds = 0.0;
}

void CMcMapStats::FormatDuration(double Seconds, char *pBuf, int BufSize)
{
	const int64_t Total = (int64_t)Seconds;
	const int64_t Hours = Total / 3600;
	const int64_t Minutes = (Total % 3600) / 60;
	if(Hours > 0)
		str_format(pBuf, BufSize, "%dh %02dm", (int)Hours, (int)Minutes);
	else if(Minutes > 0)
		str_format(pBuf, BufSize, "%dm %02ds", (int)Minutes, (int)(Total % 60));
	else
		str_format(pBuf, BufSize, "%ds", (int)Total);
}

void CMcMapStats::ConMapStats(IConsole::IResult *pResult, void *pUserData)
{
	CMcMapStats *pSelf = static_cast<CMcMapStats *>(pUserData);
	const SMcMapStats *pCur = pSelf->CurrentStats();
	if(!pCur)
	{
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "mapstats", "Not on a map right now");
		return;
	}
	char aPlayed[32], aSpec[32], aAlive[32], aBuf[320];
	FormatDuration(pCur->m_PlayedSeconds, aPlayed, sizeof(aPlayed));
	FormatDuration(pCur->m_SpecSeconds, aSpec, sizeof(aSpec));
	FormatDuration(pCur->m_LongestAliveSeconds, aAlive, sizeof(aAlive));
	str_format(aBuf, sizeof(aBuf), "%s: played %s, spectated %s, %d kills, %d deaths (frozen), %d saves, longest alive %s, %d visits",
		pCur->m_Map.c_str(), aPlayed, aSpec, pCur->m_Kills, pCur->m_Deaths, pCur->m_Saves, aAlive, pCur->m_Visits);
	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "mapstats", aBuf);
}

void CMcMapStats::OnConsoleInit()
{
	Console()->Register("mc_mapstats", "", CFGFLAG_CLIENT, ConMapStats, this, "Print your MClient stats for the current map");
	Load();
}

void CMcMapStats::Load()
{
	m_vStats.clear();
	m_CurrentIndex = -1;

	char aPath[IO_MAX_PATH_LENGTH];
	Storage()->GetBinaryPathAbsolute(MAPSTATS_FILENAME, aPath, sizeof(aPath));

	CLineReader LineReader;
	if(!LineReader.OpenFile(Storage()->OpenFile(aPath, IOFLAG_READ, IStorage::TYPE_ABSOLUTE)))
		return;

	// Line format (tab separated):
	// map  played_seconds  spec_seconds  kills  saves  visits  first_seen  last_seen  deaths  longest_alive_seconds
	// Older files are missing the last columns, which then read as 0.
	// Files from before deaths was added have no last column; their old "deaths" column was
	// respawns, which is now called kills, so it reads into m_Kills unchanged.
	while(const char *pLine = LineReader.Get())
	{
		if(pLine[0] == '\0' || pLine[0] == '#')
			continue;
		const char *pTab = str_find(pLine, "\t");
		if(!pTab || pTab == pLine)
			continue;

		SMcMapStats Stats;
		Stats.m_Map.assign(pLine, pTab - pLine);
		char *pEnd = nullptr;
		const char *p = pTab + 1;
		Stats.m_PlayedSeconds = std::strtod(p, &pEnd);
		p = pEnd;
		Stats.m_SpecSeconds = std::strtod(p, &pEnd);
		p = pEnd;
		Stats.m_Kills = (int)std::strtol(p, &pEnd, 10);
		p = pEnd;
		Stats.m_Saves = (int)std::strtol(p, &pEnd, 10);
		p = pEnd;
		Stats.m_Visits = (int)std::strtol(p, &pEnd, 10);
		p = pEnd;
		Stats.m_FirstSeen = std::strtoll(p, &pEnd, 10);
		p = pEnd;
		Stats.m_LastSeen = std::strtoll(p, &pEnd, 10);
		p = pEnd;
		Stats.m_Deaths = (int)std::strtol(p, &pEnd, 10);
		p = pEnd;
		Stats.m_LongestAliveSeconds = std::strtod(p, &pEnd);
		m_vStats.push_back(std::move(Stats));
	}
}

void CMcMapStats::Save()
{
	char aPath[IO_MAX_PATH_LENGTH];
	Storage()->GetBinaryPathAbsolute(MAPSTATS_FILENAME, aPath, sizeof(aPath));

	IOHANDLE File = Storage()->OpenFile(aPath, IOFLAG_WRITE, IStorage::TYPE_ABSOLUTE);
	if(!File)
	{
		log_error("mapstats", "Failed to save '%s'", aPath);
		return;
	}

	const char *pHeader = "# MClient personal map stats - kept next to the client executable, never uploaded.\n"
			      "# map\tplayed_seconds\tspec_seconds\tkills\tsaves\tvisits\tfirst_seen\tlast_seen\tdeaths\tlongest_alive_seconds\n";
	io_write(File, pHeader, str_length(pHeader));
	char aLine[512];
	for(const SMcMapStats &Stats : m_vStats)
	{
		str_format(aLine, sizeof(aLine), "%s\t%.0f\t%.0f\t%d\t%d\t%d\t%lld\t%lld\t%d\t%.2f",
			Stats.m_Map.c_str(), Stats.m_PlayedSeconds, Stats.m_SpecSeconds, Stats.m_Kills, Stats.m_Saves,
			Stats.m_Visits, (long long)Stats.m_FirstSeen, (long long)Stats.m_LastSeen, Stats.m_Deaths, Stats.m_LongestAliveSeconds);
		io_write(File, aLine, str_length(aLine));
		io_write_newline(File);
	}
	io_close(File);
	m_Dirty = false;
	m_LastSaveTime = time_get();
}

SMcMapStats *CMcMapStats::Current()
{
	return m_CurrentIndex >= 0 ? &m_vStats[m_CurrentIndex] : nullptr;
}

void CMcMapStats::BeginSession(const char *pMap)
{
	m_CurrentIndex = -1;
	for(int i = 0; i < (int)m_vStats.size(); i++)
	{
		if(m_vStats[i].m_Map == pMap)
		{
			m_CurrentIndex = i;
			break;
		}
	}
	const int64_t Now = time_timestamp();
	if(m_CurrentIndex < 0)
	{
		SMcMapStats Stats;
		Stats.m_Map = pMap;
		Stats.m_FirstSeen = Now;
		m_vStats.push_back(std::move(Stats));
		m_CurrentIndex = (int)m_vStats.size() - 1;
	}
	m_vStats[m_CurrentIndex].m_Visits++;
	m_vStats[m_CurrentIndex].m_LastSeen = Now;
	m_Dirty = true;
	ResetSaveTracking();
}

void CMcMapStats::EndSession()
{
	if(m_CurrentIndex >= 0)
		m_vStats[m_CurrentIndex].m_LastSeen = time_timestamp();
	if(m_CurrentIndex >= 0 || m_Dirty)
		Save();
	m_CurrentIndex = -1;
	ResetSaveTracking();
}

void CMcMapStats::OnStateChange(int NewState, int OldState)
{
	if(OldState == IClient::STATE_ONLINE && NewState != IClient::STATE_ONLINE)
		EndSession();
}

void CMcMapStats::OnShutdown()
{
	EndSession();
}

void CMcMapStats::OnRender()
{
	const int64_t Now = time_get();
	const int64_t LastFrame = m_LastFrameTime;
	m_LastFrameTime = Now;

	if(Client()->State() != IClient::STATE_ONLINE || !GameClient()->Map())
		return;

	const char *pMap = GameClient()->Map()->BaseName();
	if(!pMap || pMap[0] == '\0')
		return;

	SMcMapStats *pCur = Current();
	if(!pCur || pCur->m_Map != pMap)
	{
		if(pCur)
			EndSession();
		BeginSession(pMap);
		pCur = Current();
	}

	// Ignore long gaps (alt-tab, loading hitches) so they don't inflate the time.
	const double Dt = LastFrame > 0 ? (double)(Now - LastFrame) / (double)time_freq() : 0.0;
	if(Dt > 0.0 && Dt < 1.0)
	{
		if(GameClient()->m_Snap.m_SpecInfo.m_Active)
			pCur->m_SpecSeconds += Dt;
		else
			pCur->m_PlayedSeconds += Dt;
		m_Dirty = true;
	}

	if(m_Dirty && (m_LastSaveTime == 0 || Now - m_LastSaveTime > AUTOSAVE_INTERVAL_SECONDS * time_freq()))
		Save();
}

void CMcMapStats::OnMessage(int MsgType, void *pRawMsg)
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	SMcMapStats *pCur = Current();
	const int Local = GameClient()->m_aLocalIds[0];
	if(!pCur || Local < 0 || Local >= MAX_CLIENTS)
		return;

	if(MsgType == NETMSGTYPE_SV_KILLMSG)
	{
		const CNetMsg_Sv_KillMsg *pMsg = static_cast<const CNetMsg_Sv_KillMsg *>(pRawMsg);
		// WEAPON_GAME is used for team switches / joining spectators, not real deaths.
		if(pMsg->m_Victim == Local && pMsg->m_Weapon != WEAPON_GAME)
		{
			pCur->m_Kills++;
			m_Dirty = true;
		}
	}
	else if(MsgType == NETMSGTYPE_SV_KILLMSGTEAM)
	{
		const CNetMsg_Sv_KillMsgTeam *pMsg = static_cast<const CNetMsg_Sv_KillMsgTeam *>(pRawMsg);
		if(GameClient()->m_Teams.Team(Local) == pMsg->m_Team && !GameClient()->m_Snap.m_SpecInfo.m_Active)
		{
			pCur->m_Kills++;
			m_Dirty = true;
		}
	}
}

void CMcMapStats::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	SMcMapStats *pCur = Current();
	const int Local = GameClient()->m_aLocalIds[0];
	if(!pCur || Local < 0 || Local >= MAX_CLIENTS)
		return;

	const auto &aChars = GameClient()->m_Snap.m_aCharacters;
	const auto &aClients = GameClient()->m_aClients;
	const int Tick = Client()->GameTick(0);

	// 0. Deaths: count each time your own tee goes from unfrozen to frozen while playing.
	//    Longest alive: time spent unfrozen while your race timer is running. The timer only
	//    starts after you cross the start line, so idling at spawn never counts, and a
	//    respawn resets it until you cross the start again.
	if(aChars[Local].m_Active && !GameClient()->m_Snap.m_SpecInfo.m_Active)
	{
		const bool LocalFrozen = aClients[Local].m_FreezeEnd != 0;
		if(LocalFrozen && !m_LocalWasFrozen)
		{
			pCur->m_Deaths++;
			m_Dirty = true;
		}
		m_LocalWasFrozen = LocalFrozen;

		const bool RaceRunning = GameClient()->LastRaceTick() >= 0;
		if(RaceRunning && !LocalFrozen)
		{
			if(m_AliveStartTick < 0)
				m_AliveStartTick = Tick;
			m_CurrentAliveSeconds = (double)(Tick - m_AliveStartTick) / (double)Client()->GameTickSpeed();
			if(m_CurrentAliveSeconds > pCur->m_LongestAliveSeconds)
			{
				pCur->m_LongestAliveSeconds = m_CurrentAliveSeconds;
				m_Dirty = true;
			}
		}
		else
		{
			m_AliveStartTick = -1;
			m_CurrentAliveSeconds = 0.0;
		}
	}
	else
	{
		m_LocalWasFrozen = false;
		m_AliveStartTick = -1;
		m_CurrentAliveSeconds = 0.0;
	}

	// 1. Remember when you hooked or hammered someone who was frozen.
	if(aChars[Local].m_Active && aClients[Local].m_FreezeEnd == 0)
	{
		const CNetObj_Character &Me = aChars[Local].m_Cur;
		const int Hooked = Me.m_HookedPlayer;
		if(Hooked >= 0 && Hooked < MAX_CLIENTS && Hooked != Local && aChars[Hooked].m_Active && aClients[Hooked].m_FreezeEnd != 0)
			m_aLastHelpTick[Hooked] = Tick;

		if(Me.m_AttackTick != m_LastLocalAttackTick && m_LastLocalAttackTick != -1 && Me.m_Weapon == WEAPON_HAMMER)
		{
			const vec2 MyPos((float)Me.m_X, (float)Me.m_Y);
			for(int i = 0; i < MAX_CLIENTS; i++)
			{
				if(i == Local || !aChars[i].m_Active || aClients[i].m_FreezeEnd == 0)
					continue;
				const vec2 OtherPos((float)aChars[i].m_Cur.m_X, (float)aChars[i].m_Cur.m_Y);
				if(distance(MyPos, OtherPos) <= HAMMER_HELP_RANGE)
					m_aLastHelpTick[i] = Tick;
			}
		}
		m_LastLocalAttackTick = Me.m_AttackTick;
	}

	// 2. A helped player who unfreezes shortly afterwards counts as one save.
	const int SaveWindowTicks = SAVE_WINDOW_SECONDS * Client()->GameTickSpeed();
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!aChars[i].m_Active)
		{
			m_aWasFrozen[i] = false;
			m_aLastHelpTick[i] = -1;
			continue;
		}
		const bool Frozen = aClients[i].m_FreezeEnd != 0;
		if(m_aWasFrozen[i] && !Frozen)
		{
			if(i != Local && m_aLastHelpTick[i] >= 0 && Tick - m_aLastHelpTick[i] <= SaveWindowTicks)
			{
				pCur->m_Saves++;
				m_Dirty = true;
			}
			m_aLastHelpTick[i] = -1;
		}
		m_aWasFrozen[i] = Frozen;
	}
}
