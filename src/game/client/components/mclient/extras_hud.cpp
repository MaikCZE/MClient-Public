#include "extras_hud.h"

#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/demo.h>
#include <engine/graphics.h>
#include <engine/map.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>
#include <game/teamscore.h>

#include <algorithm>
#include <cmath>
#include <ctime>

static constexpr int MAX_FREEZE_SPOTS = 5;
static constexpr int SAVE_WINDOW_SECONDS = 3;
static constexpr float HAMMER_HELP_RANGE = 96.0f;
static constexpr int64_t STREAK_WINDOW_SECONDS = 18;
static constexpr float FREEZE_SPOT_LIFETIME = 180.0f;
static constexpr float AFK_THRESHOLD_SECONDS = 30.0f;
static constexpr float BURST_DURATION = 1.1f;

CMcExtrasHud::CMcExtrasHud()
{
	m_SessionStartTime = time_get();
	ResetMapTracking();
}

void CMcExtrasHud::ResetMapTracking()
{
	m_vFreezeSpots.clear();
	m_vToasts.clear();
	m_MaxTeamMilestone = 0;
	m_LocalWasFrozen = false;
	m_LocalLastHelperId = -1;
	m_LocalLastHelpTick = -1;
	m_InClutch = false;
	m_ClutchFrozenCount = 0;
	m_AliveStartTick = -1;
	m_BurstStartTime = 0;
	const int64_t Now = time_get();
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		m_aWasFrozen[i] = false;
		m_aLastHelpTick[i] = -1;
		m_aLastHelperAttackTick[i] = -1;
		m_aLastKeyAttackTick[i] = -1;
		m_aLastPos[i] = vec2(0.0f, 0.0f);
		m_aLastMoveTime[i] = Now;
	}
	m_LastLocalAttackTick = -1;
	m_SaveStreak = 0;
	m_LastSaveTime = 0;
}

void CMcExtrasHud::OnStateChange(int NewState, int OldState)
{
	if(OldState == IClient::STATE_ONLINE && NewState != IClient::STATE_ONLINE)
	{
		ResetMapTracking();
		m_TrackedMap.clear();
		m_TrackedTeam = -1;
	}
}

void CMcExtrasHud::OnShutdown()
{
	if(m_MutedByFocus)
	{
		g_Config.m_SndVolume = m_SavedVolume;
		m_MutedByFocus = false;
	}
}

void CMcExtrasHud::PushToast(const char *pText, const ColorRGBA &Accent, float Duration)
{
	if(!g_Config.m_McToastBanner || !pText || !pText[0])
		return;
	SToast T;
	T.m_Text = pText;
	T.m_Accent = Accent;
	T.m_StartTime = time_get();
	T.m_Duration = Duration;
	m_vToasts.push_back(std::move(T));
	if(m_vToasts.size() > 4)
		m_vToasts.erase(m_vToasts.begin());
}

void CMcExtrasHud::TryAddDemoMarker()
{
	if(!g_Config.m_McDemoMarkers)
		return;
	if(Client()->DemoRecorder(RECORDER_MANUAL)->IsRecording())
		Console()->ExecuteLine("add_demomarker", IConsole::CLIENT_ID_UNSPECIFIED);
}

void CMcExtrasHud::UpdateAutoTheme()
{
	if(!g_Config.m_McAutoTheme)
	{
		m_LastAutoHour = -1;
		return;
	}
	const std::time_t Now = std::time(nullptr);
	std::tm TmLocal;
#if defined(CONF_FAMILY_WINDOWS)
	localtime_s(&TmLocal, &Now);
#else
	localtime_r(&Now, &TmLocal);
#endif
	if(TmLocal.tm_hour == m_LastAutoHour)
		return;
	m_LastAutoHour = TmLocal.tm_hour;

	const int H = TmLocal.tm_hour;
	int TargetWp = 1;
	int TargetTheme = 1;
	if(H >= 6 && H < 16) // Daytime -> Digital Rain / Emerald
	{
		TargetWp = 4;
		TargetTheme = 2;
	}
	else if(H >= 16 && H < 20) // Evening -> Vice Sunset / Violet
	{
		TargetWp = 1;
		TargetTheme = 1;
	}
	else if(H >= 20 && H < 23) // Night -> Neon City / Pure OLED
	{
		TargetWp = 2;
		TargetTheme = 5;
	}
	else // Late night -> Deep Space / Amber Carbon
	{
		TargetWp = 3;
		TargetTheme = 4;
	}
	static const char *const s_apWpFiles[4] = {"vice_sunset.png", "neon_city.png", "deep_space.png", "digital_rain.png"};
	g_Config.m_McMenuWallpaper = TargetWp;
	str_copy(g_Config.m_McMenuWallpaperFile, s_apWpFiles[TargetWp - 1], sizeof(g_Config.m_McMenuWallpaperFile));
	g_Config.m_McUiTheme = TargetTheme;
	McTheme::ApplyPreset(TargetTheme);
}

void CMcExtrasHud::UpdateUnfocusedMute()
{
	if(!g_Config.m_McMuteUnfocused)
	{
		if(m_MutedByFocus)
		{
			g_Config.m_SndVolume = m_SavedVolume;
			m_MutedByFocus = false;
		}
		return;
	}
	const bool Active = static_cast<IEngineGraphics *>(Graphics())->WindowActive() != 0;
	if(!Active && !m_MutedByFocus)
	{
		m_SavedVolume = g_Config.m_SndVolume;
		g_Config.m_SndVolume = 0;
		m_MutedByFocus = true;
	}
	else if(Active && m_MutedByFocus)
	{
		g_Config.m_SndVolume = m_SavedVolume;
		m_MutedByFocus = false;
	}
}

void CMcExtrasHud::OnMessage(int MsgType, void *pRawMsg)
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	if(MsgType == NETMSGTYPE_SV_DDRACETIME || MsgType == NETMSGTYPE_SV_DDRACETIMELEGACY)
	{
		const CNetMsg_Sv_DDRaceTime *pMsg = static_cast<const CNetMsg_Sv_DDRaceTime *>(pRawMsg);
		if(pMsg->m_Finish != 0)
		{
			m_SessionFinishes++;
			const int Local = GameClient()->m_Snap.m_LocalClientId;
			if(g_Config.m_McFinishBurst && Local >= 0 && Local < MAX_CLIENTS && GameClient()->m_Snap.m_aCharacters[Local].m_Active)
			{
				m_BurstStartTime = time_get();
				m_BurstPos = GameClient()->m_aClients[Local].m_RenderPos;
			}
			TryAddDemoMarker();
		}
	}
}

void CMcExtrasHud::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	if(!GameClient()->Map())
		return;

	const char *pMap = GameClient()->Map()->BaseName();
	if(!pMap || pMap[0] == '\0')
		return;

	if(m_TrackedMap != pMap)
	{
		ResetMapTracking();
		m_TrackedMap = pMap;
		if(std::find(m_vSessionMaps.begin(), m_vSessionMaps.end(), m_TrackedMap) == m_vSessionMaps.end())
			m_vSessionMaps.push_back(m_TrackedMap);
	}

	const int Local = GameClient()->m_Snap.m_LocalClientId;
	if(Local < 0 || Local >= MAX_CLIENTS)
		return;

	const int MyTeam = GameClient()->m_Teams.Team(Local);
	if(MyTeam != m_TrackedTeam)
	{
		m_MaxTeamMilestone = 0;
		m_InClutch = false;
		m_ClutchFrozenCount = 0;
		m_TrackedTeam = MyTeam;
	}

	const auto &aChars = GameClient()->m_Snap.m_aCharacters;
	const auto &aClients = GameClient()->m_aClients;
	const int Tick = Client()->GameTick(g_Config.m_ClDummy);
	const int64_t Now = time_get();
	const int SaveWindowTicks = SAVE_WINDOW_SECONDS * Client()->GameTickSpeed();

	// AFK position tracking (#10)
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!aChars[i].m_Active)
		{
			m_aLastMoveTime[i] = Now;
			continue;
		}
		const vec2 Pos((float)aChars[i].m_Cur.m_X, (float)aChars[i].m_Cur.m_Y);
		if(distance(Pos, m_aLastPos[i]) > 2.0f)
		{
			m_aLastPos[i] = Pos;
			m_aLastMoveTime[i] = Now;
		}
	}

	// Track local player freeze spots, alive streak, and who helped local player
	if(aChars[Local].m_Active && !GameClient()->m_Snap.m_SpecInfo.m_Active)
	{
		const bool LocalFrozen = aClients[Local].m_FreezeEnd != 0;
		if(LocalFrozen && !m_LocalWasFrozen)
		{
			m_SessionFreezes++;
			const vec2 Pos((float)aChars[Local].m_Cur.m_X, (float)aChars[Local].m_Cur.m_Y);
			m_vFreezeSpots.push_back({Pos, Now});
			if((int)m_vFreezeSpots.size() > MAX_FREEZE_SPOTS)
				m_vFreezeSpots.erase(m_vFreezeSpots.begin());
			m_LocalLastHelperId = -1;
			m_LocalLastHelpTick = -1;
		}

		// #3 Saved by <name>! toast
		if(m_LocalWasFrozen && !LocalFrozen && m_LocalLastHelperId >= 0 && m_LocalLastHelperId < MAX_CLIENTS &&
			m_LocalLastHelpTick >= 0 && Tick - m_LocalLastHelpTick <= SaveWindowTicks)
		{
			m_SessionSavedBy++;
			if(g_Config.m_McSavedByToast)
			{
				char aBuf[96];
				str_format(aBuf, sizeof(aBuf), "Saved by %s!", aClients[m_LocalLastHelperId].m_aName);
				PushToast(aBuf, ColorRGBA(0.32f, 0.78f, 1.0f, 1.0f), 2.5f);
			}
			m_LocalLastHelperId = -1;
			m_LocalLastHelpTick = -1;
		}

		// Alive streak tracking for session card & clean run aura
		const bool RaceRunning = GameClient()->LastRaceTick() >= 0;
		if(RaceRunning && !LocalFrozen)
		{
			if(m_AliveStartTick < 0)
				m_AliveStartTick = Tick;
			const double Sec = (double)(Tick - m_AliveStartTick) / (double)Client()->GameTickSpeed();
			if(Sec > m_SessionLongestAlive)
				m_SessionLongestAlive = Sec;
		}
		else
		{
			m_AliveStartTick = -1;
		}

		// Detect teammates helping local player while frozen
		if(LocalFrozen)
		{
			for(int H = 0; H < MAX_CLIENTS; H++)
			{
				if(H == Local || !aChars[H].m_Active || aClients[H].m_FreezeEnd != 0)
					continue;
				const CNetObj_Character &He = aChars[H].m_Cur;
				if(He.m_HookedPlayer == Local)
				{
					m_LocalLastHelperId = H;
					m_LocalLastHelpTick = Tick;
				}
				if(He.m_AttackTick != m_aLastHelperAttackTick[H] && m_aLastHelperAttackTick[H] != -1 && He.m_Weapon == WEAPON_HAMMER)
				{
					const vec2 HPos((float)He.m_X, (float)He.m_Y);
					const vec2 LPos((float)aChars[Local].m_Cur.m_X, (float)aChars[Local].m_Cur.m_Y);
					if(distance(HPos, LPos) <= HAMMER_HELP_RANGE)
					{
						m_LocalLastHelperId = H;
						m_LocalLastHelpTick = Tick;
					}
				}
				m_aLastHelperAttackTick[H] = He.m_AttackTick;
			}
		}
		else
		{
			// Local player helping frozen teammates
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
		m_LocalWasFrozen = LocalFrozen;
	}
	else
	{
		m_LocalWasFrozen = false;
		m_AliveStartTick = -1;
	}

	// #2 Clutch mode detection (last unfrozen player in a team of 2+)
	if(MyTeam > 0 && MyTeam < TEAM_SUPER && aChars[Local].m_Active && !GameClient()->m_Snap.m_SpecInfo.m_Active && aClients[Local].m_FreezeEnd == 0)
	{
		int TeamTotal = 0;
		int TeamFrozen = 0;
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			if(!aChars[i].m_Active || GameClient()->m_Teams.Team(i) != MyTeam)
				continue;
			TeamTotal++;
			if(aClients[i].m_FreezeEnd != 0)
				TeamFrozen++;
		}
		m_InClutch = (TeamTotal >= 2 && TeamFrozen == TeamTotal - 1);
		m_ClutchFrozenCount = TeamFrozen;
	}
	else
	{
		m_InClutch = false;
		m_ClutchFrozenCount = 0;
	}

	// Detect teammate saves made by local player (+ streak, clutch toast, demo marker)
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!aChars[i].m_Active)
		{
			m_aWasFrozen[i] = false;
			m_aLastHelpTick[i] = -1;
			continue;
		}
		const bool Frozen = aClients[i].m_FreezeEnd != 0;
		if(m_aWasFrozen[i] && !Frozen && i != Local && m_aLastHelpTick[i] >= 0 && Tick - m_aLastHelpTick[i] <= SaveWindowTicks)
		{
			m_SessionSaves++;
			if(m_LastSaveTime > 0 && (double)(Now - m_LastSaveTime) / (double)time_freq() <= STREAK_WINDOW_SECONDS)
				m_SaveStreak++;
			else
				m_SaveStreak = 1;
			if(m_SaveStreak > m_SessionBestStreak)
				m_SessionBestStreak = m_SaveStreak;
			m_LastSaveTime = Now;

			char aBuf[96];
			if(m_InClutch)
				str_format(aBuf, sizeof(aBuf), "CLUTCH SAVE!  %s", aClients[i].m_aName);
			else if(m_SaveStreak >= 2)
				str_format(aBuf, sizeof(aBuf), "Saved %s!  (%dx streak)", aClients[i].m_aName, m_SaveStreak);
			else
				str_format(aBuf, sizeof(aBuf), "Saved %s!", aClients[i].m_aName);
			PushToast(aBuf, m_InClutch ? ColorRGBA(1.0f, 0.78f, 0.22f, 1.0f) : ColorRGBA(0.24f, 0.88f, 0.52f, 1.0f), 2.5f);
			TryAddDemoMarker();
			m_aLastHelpTick[i] = -1;
		}
		m_aWasFrozen[i] = Frozen;
	}

	// #1 Progress milestone toasts + Split Delta vs Personal Best
	if(MyTeam > 0 && MyTeam < TEAM_SUPER && GameClient()->m_Hud.EnsureFinishPredictionPathData())
	{
		const float StartDist = GameClient()->m_Hud.GetFinishPredictionStartDistance();
		if(StartDist > 0.0f && aChars[Local].m_Active)
		{
			const vec2 Pos((float)aChars[Local].m_Cur.m_X, (float)aChars[Local].m_Cur.m_Y);
			const float CurDist = GameClient()->m_Hud.GetFinishPredictionDistanceAtPos(Pos);
			if(CurDist >= 0.0f)
			{
				const int Pct = (int)std::round(std::clamp(1.0f - CurDist / StartDist, 0.0f, 1.0f) * 100.0f);
				if(Pct < 5)
					m_MaxTeamMilestone = 0; // reset on respawn at start

				static const int s_aMilestones[] = {25, 50, 75, 90};
				SBestSplits &Best = m_BestSplits[m_TrackedMap];
				for(int idx = 0; idx < 4; idx++)
				{
					const int M = s_aMilestones[idx];
					if(Pct >= M && m_MaxTeamMilestone < M)
					{
						m_MaxTeamMilestone = M;
						const int RaceTick = GameClient()->LastRaceTick();
						char aBuf[96];
						ColorRGBA Accent = McTheme::ACCENT;
						if(g_Config.m_McSplitDelta && RaceTick >= 0)
						{
							const double Elapsed = (double)(Tick - RaceTick) / (double)Client()->GameTickSpeed();
							if(Best.m_aTime[idx] > 0.0)
							{
								const double Delta = Elapsed - Best.m_aTime[idx];
								if(Delta <= 0.0)
								{
									str_format(aBuf, sizeof(aBuf), "Progress %d%%  (%.1fs PB!)", M, Delta);
									Accent = ColorRGBA(0.24f, 0.88f, 0.52f, 1.0f);
									Best.m_aTime[idx] = Elapsed;
								}
								else
								{
									str_format(aBuf, sizeof(aBuf), "Progress %d%%  (+%.1fs)", M, Delta);
									Accent = ColorRGBA(0.95f, 0.34f, 0.44f, 1.0f);
								}
							}
							else
							{
								Best.m_aTime[idx] = Elapsed;
								str_format(aBuf, sizeof(aBuf), "Progress %d%%  (%.1fs)", M, Elapsed);
							}
						}
						else
						{
							str_format(aBuf, sizeof(aBuf), "Map Progress: %d%% reached!", M);
						}
						PushToast(aBuf, Accent, 2.8f);
						if(M >= 50)
							TryAddDemoMarker();
					}
				}
			}
		}
	}
}

void CMcExtrasHud::RenderFreezeMarkers()
{
	if(!g_Config.m_McFreezeMarkers || m_vFreezeSpots.empty())
		return;

	const int64_t Now = time_get();
	const double Freq = (double)time_freq();

	m_vFreezeSpots.erase(
		std::remove_if(m_vFreezeSpots.begin(), m_vFreezeSpots.end(), [&](const SFreezeSpot &S) {
			return (double)(Now - S.m_Time) / Freq > FREEZE_SPOT_LIFETIME;
		}),
		m_vFreezeSpots.end());

	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));

	Graphics()->TextureClear();
	for(size_t i = 0; i < m_vFreezeSpots.size(); i++)
	{
		const SFreezeSpot &Spot = m_vFreezeSpots[i];
		const float Age = (float)((double)(Now - Spot.m_Time) / Freq);
		const float Fade = std::clamp(1.0f - Age / FREEZE_SPOT_LIFETIME, 0.0f, 1.0f);
		const float Pulse = 0.85f + 0.15f * std::sin((float)Client()->LocalTime() * 3.0f + (float)i);
		const float Alpha = Fade * 0.42f * Pulse;

		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.32f, 0.72f, 1.0f, Alpha * 0.35f);
		Graphics()->DrawCircle(Spot.m_Pos.x, Spot.m_Pos.y, 14.0f, 20);
		Graphics()->QuadsEnd();

		Graphics()->LinesBegin();
		Graphics()->SetColor(0.45f, 0.84f, 1.0f, Alpha);
		IGraphics::CLineItem aCross[2] = {
			IGraphics::CLineItem(Spot.m_Pos.x - 6.0f, Spot.m_Pos.y - 6.0f, Spot.m_Pos.x + 6.0f, Spot.m_Pos.y + 6.0f),
			IGraphics::CLineItem(Spot.m_Pos.x + 6.0f, Spot.m_Pos.y - 6.0f, Spot.m_Pos.x - 6.0f, Spot.m_Pos.y + 6.0f),
		};
		Graphics()->LinesDraw(aCross, 2);
		Graphics()->LinesEnd();
	}
}

void CMcExtrasHud::RenderCleanAura()
{
	if(!g_Config.m_McCleanAura || m_AliveStartTick < 0)
		return;
	const int Local = GameClient()->m_Snap.m_LocalClientId;
	if(Local < 0 || Local >= MAX_CLIENTS || !GameClient()->m_Snap.m_aCharacters[Local].m_Active)
		return;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		return;

	const double Sec = (double)(Client()->GameTick(g_Config.m_ClDummy) - m_AliveStartTick) / (double)Client()->GameTickSpeed();
	if(Sec < 30.0)
		return;

	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));

	const vec2 Pos = GameClient()->m_aClients[Local].m_RenderPos;
	const float Pulse = 0.88f + 0.12f * std::sin((float)Client()->LocalTime() * 4.0f);
	ColorRGBA RingCol = McTheme::ACCENT;
	float Alpha = 0.22f * Pulse;
	if(Sec >= 120.0)
	{
		RingCol = ColorRGBA(1.0f, 0.82f, 0.22f, 1.0f); // Gold
		Alpha = 0.34f * Pulse;
	}
	else if(Sec >= 60.0)
	{
		RingCol = ColorRGBA(0.24f, 0.90f, 0.56f, 1.0f); // Emerald
		Alpha = 0.28f * Pulse;
	}

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(RingCol.r, RingCol.g, RingCol.b, Alpha * 0.45f);
	Graphics()->DrawCircle(Pos.x, Pos.y, 26.0f * Pulse, 28);
	Graphics()->QuadsEnd();
}

void CMcExtrasHud::RenderFinishBurst()
{
	if(!g_Config.m_McFinishBurst || m_BurstStartTime == 0)
		return;
	const float Elapsed = (float)((double)(time_get() - m_BurstStartTime) / (double)time_freq());
	if(Elapsed >= BURST_DURATION)
	{
		m_BurstStartTime = 0;
		return;
	}
	const float k = Elapsed / BURST_DURATION;
	const float Alpha = (1.0f - k) * 0.85f;
	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(McTheme::ACCENT.r, McTheme::ACCENT.g, McTheme::ACCENT.b, Alpha * 0.35f);
	Graphics()->DrawCircle(m_BurstPos.x, m_BurstPos.y, 20.0f + k * 90.0f, 32);
	for(int i = 0; i < 12; i++)
	{
		const float Ang = (float)i * (pi * 2.0f / 12.0f) + k * 0.8f;
		const vec2 Spark = m_BurstPos + vec2(std::cos(Ang), std::sin(Ang)) * (18.0f + k * 85.0f);
		Graphics()->SetColor(1.0f, 0.88f, 0.36f, Alpha);
		Graphics()->DrawCircle(Spark.x, Spark.y, 4.0f * (1.0f - k * 0.5f), 8);
	}
	Graphics()->QuadsEnd();
}

void CMcExtrasHud::RenderTeamCompass()
{
	if(!g_Config.m_McTeamCompass || g_Config.m_McFocusMode)
		return;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		return;
	const int Local = GameClient()->m_Snap.m_LocalClientId;
	if(Local < 0 || Local >= MAX_CLIENTS || !GameClient()->m_Snap.m_aCharacters[Local].m_Active)
		return;
	const int MyTeam = GameClient()->m_Teams.Team(Local);
	if(MyTeam <= 0 || MyTeam >= TEAM_SUPER)
		return;

	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));

	const vec2 MyPos = GameClient()->m_aClients[Local].m_RenderPos;
	const float RingR = 46.0f;
	const float Pulse = 0.7f + 0.3f * std::sin((float)Client()->LocalTime() * 6.0f);

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(i == Local || !GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		if(GameClient()->m_Teams.Team(i) != MyTeam)
			continue;
		const vec2 Delta = GameClient()->m_aClients[i].m_RenderPos - MyPos;
		if(length(Delta) < 28.0f)
			continue;
		const vec2 Dot = MyPos + normalize(Delta) * RingR;
		const bool Frozen = GameClient()->m_aClients[i].m_FreezeEnd != 0;
		if(Frozen)
			Graphics()->SetColor(0.28f, 0.78f, 1.0f, 0.92f * Pulse);
		else
			Graphics()->SetColor(0.26f, 0.90f, 0.52f, 0.72f);
		Graphics()->DrawCircle(Dot.x, Dot.y, Frozen ? 4.2f : 3.2f, 10);
	}
	Graphics()->QuadsEnd();
}

void CMcExtrasHud::RenderAfkBadges()
{
	if(!g_Config.m_McAfkBadge || g_Config.m_McFocusMode)
		return;

	const int64_t Now = time_get();
	const double Freq = (double)time_freq();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	const CScreenRect WorldRect = Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(WorldRect);

	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		const float IdleSec = (float)((double)(Now - m_aLastMoveTime[i]) / Freq);
		if(IdleSec < AFK_THRESHOLD_SECONDS)
			continue;
		const vec2 Pos = GameClient()->m_aClients[i].m_RenderPos;
		if(!WorldRect.Inside(Pos))
			continue;

		const int Min = (int)(IdleSec / 60.0f);
		const int Sec = (int)IdleSec % 60;
		char aBuf[32];
		if(Min > 0)
			str_format(aBuf, sizeof(aBuf), "AFK %dm %02ds", Min, Sec);
		else
			str_format(aBuf, sizeof(aBuf), "AFK %ds", Sec);

		const float Fs = 11.0f;
		const float Tw = TextRender()->TextWidth(Fs, aBuf);
		Graphics()->DrawRect(Pos.x - Tw * 0.5f - 4.0f, Pos.y + 18.0f, Tw + 8.0f, Fs + 4.0f, ColorRGBA(0.06f, 0.06f, 0.09f, 0.72f), IGraphics::CORNER_ALL, 3.0f);
		TextRender()->TextColor(ColorRGBA(0.96f, 0.76f, 0.30f, 0.92f));
		TextRender()->Text(Pos.x - Tw * 0.5f, Pos.y + 19.5f, Fs, aBuf, -1.0f);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasHud::RenderRescueArrows()
{
	if(!g_Config.m_McRescueArrow || g_Config.m_McFocusMode)
		return;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		return;

	const int Local = GameClient()->m_Snap.m_LocalClientId;
	if(Local < 0 || Local >= MAX_CLIENTS)
		return;
	const int MyTeam = GameClient()->m_Teams.Team(Local);
	if(MyTeam <= 0 || MyTeam >= TEAM_SUPER)
		return;

	const vec2 CamCenter = GameClient()->m_Camera.m_Center;
	const CScreenRect WorldRect = Graphics()->MapScreenToWorld(CamCenter.x, CamCenter.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenW, ScreenH)));
	const vec2 ScreenCenter(ScreenW * 0.5f, ScreenH * 0.5f);

	const float Pulse = 0.75f + 0.25f * std::sin((float)Client()->LocalTime() * 6.0f);
	const ColorRGBA ArrowColor(0.28f, 0.78f, 1.0f, 0.92f * Pulse);

	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(i == Local || !GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		if(GameClient()->m_Teams.Team(i) != MyTeam)
			continue;
		if(GameClient()->m_aClients[i].m_FreezeEnd == 0)
			continue;

		const vec2 TargetPos = GameClient()->m_aClients[i].m_RenderPos;
		if(WorldRect.Inside(TargetPos))
			continue;

		const vec2 Delta = TargetPos - CamCenter;
		const float DistTiles = length(Delta) / 32.0f;
		const vec2 Dir = normalize(Delta);

		const float HalfW = ScreenW * 0.5f - 22.0f;
		const float HalfH = ScreenH * 0.5f - 22.0f;
		const float ScaleX = std::fabs(Dir.x) > 0.001f ? HalfW / std::fabs(Dir.x) : 99999.0f;
		const float ScaleY = std::fabs(Dir.y) > 0.001f ? HalfH / std::fabs(Dir.y) : 99999.0f;
		const vec2 EdgePos = ScreenCenter + Dir * std::min(ScaleX, ScaleY);

		const vec2 Perp(-Dir.y, Dir.x);
		const vec2 Tip = EdgePos + Dir * 6.0f;
		const vec2 Left = EdgePos - Dir * 4.5f + Perp * 4.5f;
		const vec2 Right = EdgePos - Dir * 4.5f - Perp * 4.5f;

		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(ArrowColor);
		IGraphics::CFreeformItem Tri(Tip.x, Tip.y, Tip.x, Tip.y, Left.x, Left.y, Right.x, Right.y);
		Graphics()->QuadsDrawFreeform(&Tri, 1);
		Graphics()->QuadsEnd();

		char aDist[16];
		str_format(aDist, sizeof(aDist), "%dt", (int)std::round(DistTiles));
		const float FontSize = 5.4f;
		const float Tw = TextRender()->TextWidth(FontSize, aDist);
		const vec2 LabelPos = EdgePos - Dir * 11.0f;
		TextRender()->TextColor(ArrowColor);
		TextRender()->Text(LabelPos.x - Tw * 0.5f, LabelPos.y - FontSize * 0.5f, FontSize, aDist, -1.0f);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasHud::RenderClutchOverlay()
{
	if(!g_Config.m_McClutchMode || !m_InClutch || g_Config.m_McFocusMode)
		return;

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenW, ScreenH)));

	const float Pulse = 0.55f + 0.45f * std::sin((float)Client()->LocalTime() * 5.0f);
	const ColorRGBA EdgeCol = McTheme::ACCENT.WithAlpha(0.28f * Pulse);
	const float Thick = 2.6f;

	Graphics()->DrawRect(0.0f, 0.0f, ScreenW, Thick, EdgeCol, IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(0.0f, ScreenH - Thick, ScreenW, Thick, EdgeCol, IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(0.0f, 0.0f, Thick, ScreenH, EdgeCol, IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(ScreenW - Thick, 0.0f, Thick, ScreenH, EdgeCol, IGraphics::CORNER_NONE, 0.0f);

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "CLUTCH  \xC2\xB7  %d frozen", m_ClutchFrozenCount);
	const float Fs = 7.0f;
	const float Tw = TextRender()->TextWidth(Fs, aBuf);
	const float BoxW = Tw + 16.0f;
	const float BoxH = 13.0f;
	const float BoxX = (ScreenW - BoxW) * 0.5f;
	const float BoxY = 10.0f;

	Graphics()->DrawRect(BoxX, BoxY, BoxW, BoxH, McTheme::HudPanel(0.86f), IGraphics::CORNER_ALL, 4.0f);
	TextRender()->TextColor(ColorRGBA(1.0f, 0.80f, 0.24f, 0.96f));
	TextRender()->Text(BoxX + 8.0f, BoxY + (BoxH - Fs) * 0.42f, Fs, aBuf, -1.0f);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasHud::RenderToasts()
{
	if(!g_Config.m_McToastBanner || g_Config.m_McFocusMode || m_vToasts.empty())
		return;

	const int64_t Now = time_get();
	const double Freq = (double)time_freq();

	m_vToasts.erase(
		std::remove_if(m_vToasts.begin(), m_vToasts.end(), [&](const SToast &T) {
			return (float)((double)(Now - T.m_StartTime) / Freq) >= T.m_Duration;
		}),
		m_vToasts.end());
	if(m_vToasts.empty())
		return;

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenW, ScreenH)));

	const float FontSize = 7.2f;
	float BaseY = m_InClutch ? 28.0f : 24.0f;

	for(const SToast &T : m_vToasts)
	{
		const float Elapsed = (float)((double)(Now - T.m_StartTime) / Freq);
		float Alpha = 1.0f;
		float SlideY = 0.0f;
		if(Elapsed < 0.22f)
		{
			const float k = Elapsed / 0.22f;
			Alpha = k;
			SlideY = (1.0f - k) * -8.0f;
		}
		else if(Elapsed > T.m_Duration - 0.35f)
		{
			Alpha = std::clamp((T.m_Duration - Elapsed) / 0.35f, 0.0f, 1.0f);
		}

		const float Tw = TextRender()->TextWidth(FontSize, T.m_Text.c_str());
		const float BoxW = Tw + 18.0f;
		const float BoxH = 14.0f;
		const float BoxX = (ScreenW - BoxW) * 0.5f;
		const float BoxY = BaseY + SlideY;

		Graphics()->DrawRect(BoxX, BoxY, BoxW, BoxH, McTheme::HudPanel(0.88f * Alpha), IGraphics::CORNER_ALL, 4.5f);
		Graphics()->DrawRect(BoxX, BoxY + 2.5f, 2.2f, BoxH - 5.0f, T.m_Accent.WithAlpha(Alpha), IGraphics::CORNER_ALL, 1.0f);
		TextRender()->TextColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.96f * Alpha));
		TextRender()->Text(BoxX + 10.0f, BoxY + (BoxH - FontSize) * 0.42f, FontSize, T.m_Text.c_str(), -1.0f);

		BaseY += BoxH + 4.0f;
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasHud::RenderKeystrokes()
{
	if(!g_Config.m_McKeystrokes || g_Config.m_McFocusMode)
		return;

	const int Local = GameClient()->m_Snap.m_LocalClientId;
	const bool Spectating = GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId >= 0 && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId < MAX_CLIENTS;
	if(Spectating && !g_Config.m_McKeystrokesSpec)
		return;

	bool Left = false, Right = false, Jump = false, Fire = false, Hook = false;
	if(!Spectating && Local >= 0 && Local < MAX_CLIENTS)
	{
		const CNetObj_PlayerInput &In = GameClient()->m_Controls.m_aInputData[g_Config.m_ClDummy];
		Left = In.m_Direction < 0;
		Right = In.m_Direction > 0;
		Jump = In.m_Jump != 0;
		Fire = (In.m_Fire & 1) != 0;
		Hook = In.m_Hook != 0;
	}
	else if(Spectating)
	{
		const int SpecId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;
		if(!GameClient()->m_Snap.m_aCharacters[SpecId].m_Active)
			return;
		const CNetObj_Character &Ch = GameClient()->m_Snap.m_aCharacters[SpecId].m_Cur;
		Left = Ch.m_Direction < 0;
		Right = Ch.m_Direction > 0;
		Jump = (Ch.m_Jumped & 1) != 0;
		Hook = Ch.m_HookState > 0;
		const int Tick = Client()->GameTick(g_Config.m_ClDummy);
		if(Ch.m_AttackTick != m_aLastKeyAttackTick[SpecId] && m_aLastKeyAttackTick[SpecId] != -1)
			m_aLastKeyAttackTick[SpecId] = Ch.m_AttackTick;
		else if(m_aLastKeyAttackTick[SpecId] == -1)
			m_aLastKeyAttackTick[SpecId] = Ch.m_AttackTick;
		Fire = (Tick - Ch.m_AttackTick) >= 0 && (Tick - Ch.m_AttackTick) < 8;
	}
	else
	{
		return;
	}

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenW, ScreenH)));

	const float Scale = std::clamp((float)g_Config.m_McKeystrokesScale / 100.0f, 0.6f, 1.8f);
	const float Alpha = std::clamp((float)g_Config.m_McKeystrokesAlpha / 100.0f, 0.2f, 1.0f);
	const float KeyW = 14.0f * Scale;
	const float KeyH = 14.0f * Scale;
	const float Gap = 2.5f * Scale;
	const float TotalW = KeyW * 3.0f + Gap * 2.0f;
	const float TotalH = KeyH + (g_Config.m_McKeystrokesMouse ? (Gap + 12.0f * Scale) : 0.0f);

	const float X = std::clamp((float)g_Config.m_McKeystrokesX / 100.0f * ScreenW, 0.0f, std::max(0.0f, ScreenW - TotalW));
	const float Y = std::clamp((float)g_Config.m_McKeystrokesY / 100.0f * ScreenH, 0.0f, std::max(0.0f, ScreenH - TotalH));

	auto DrawKey = [&](float Kx, float Ky, float Kw, float Kh, const char *pLabel, bool Pressed) {
		const ColorRGBA Bg = Pressed ? McTheme::ACCENT.WithAlpha(std::min(1.0f, Alpha + 0.12f)) : McTheme::HudPanel(Alpha);
		Graphics()->DrawRect(Kx, Ky, Kw, Kh, Bg, IGraphics::CORNER_ALL, 3.0f * Scale);
		const float Fs = (Kh < 13.0f * Scale ? 5.2f : 6.0f) * Scale;
		const float Tw = TextRender()->TextWidth(Fs, pLabel);
		TextRender()->TextColor(Pressed ? ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f) : McTheme::TEXT);
		TextRender()->Text(Kx + (Kw - Tw) * 0.5f, Ky + (Kh - Fs) * 0.42f, Fs, pLabel, -1.0f);
	};

	DrawKey(X, Y, KeyW, KeyH, "A", Left);
	DrawKey(X + KeyW + Gap, Y, KeyW, KeyH, "JMP", Jump);
	DrawKey(X + (KeyW + Gap) * 2.0f, Y, KeyW, KeyH, "D", Right);

	if(g_Config.m_McKeystrokesMouse)
	{
		const float Mw = (TotalW - Gap) * 0.5f;
		const float Mh = 12.0f * Scale;
		const float My = Y + KeyH + Gap;
		DrawKey(X, My, Mw, Mh, "FIRE", Fire);
		DrawKey(X + Mw + Gap, My, Mw, Mh, "HOOK", Hook);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasHud::RenderSessionCard()
{
	if(!g_Config.m_McSessionCard)
		return;

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenW, ScreenH)));

	const float BoxW = 140.0f;
	const float BoxH = 88.0f;
	const float BoxX = (ScreenW - BoxW) * 0.5f;
	const float BoxY = (ScreenH - BoxH) * 0.5f;

	Graphics()->DrawRect(BoxX, BoxY, BoxW, BoxH, McTheme::HudPanel(0.92f), IGraphics::CORNER_ALL, 6.0f);
	Graphics()->DrawRect(BoxX, BoxY, BoxW, 2.0f, McTheme::ACCENT, IGraphics::CORNER_T, 6.0f);

	const float HeadFs = 8.4f;
	TextRender()->TextColor(McTheme::TEXT);
	TextRender()->Text(BoxX + 10.0f, BoxY + 7.0f, HeadFs, "Session Summary", -1.0f);

	const double PlaySec = (double)(time_get() - m_SessionStartTime) / (double)time_freq();
	const int Min = (int)(PlaySec / 60.0);
	const int Sec = (int)PlaySec % 60;

	char aRows[6][64];
	str_format(aRows[0], sizeof(aRows[0]), "Time: %dm %02ds", Min, Sec);
	str_format(aRows[1], sizeof(aRows[1]), "Maps played: %d", (int)m_vSessionMaps.size());
	str_format(aRows[2], sizeof(aRows[2]), "Saves given: %d  (best %dx)", m_SessionSaves, m_SessionBestStreak);
	str_format(aRows[3], sizeof(aRows[3]), "Saved by team: %d", m_SessionSavedBy);
	str_format(aRows[4], sizeof(aRows[4]), "Freeze touches: %d", m_SessionFreezes);
	str_format(aRows[5], sizeof(aRows[5]), "Longest alive: %ds  |  Finishes: %d", (int)m_SessionLongestAlive, m_SessionFinishes);

	const float Fs = 6.2f;
	float Y = BoxY + 23.0f;
	TextRender()->TextColor(McTheme::TEXT_MUTED);
	for(const char *pRow : aRows)
	{
		TextRender()->Text(BoxX + 10.0f, Y, Fs, pRow, -1.0f);
		Y += 10.0f;
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasHud::OnRender()
{
	UpdateAutoTheme();
	UpdateUnfocusedMute();

	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(GameClient()->m_Menus.IsActive() || GameClient()->m_Scoreboard.IsActive())
		return;

	RenderFreezeMarkers();
	RenderCleanAura();
	RenderFinishBurst();
	RenderTeamCompass();
	RenderAfkBadges();
	RenderRescueArrows();
	RenderClutchOverlay();
	RenderToasts();
	RenderKeystrokes();
	RenderSessionCard();
}
