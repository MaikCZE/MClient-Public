#include "pro_hud.h"

#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/discord.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>
#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <ctime>

static constexpr int QUICK_CHAT_COUNT = 6;
static const char *const s_apQuickChatTexts[QUICK_CHAT_COUNT] = {
	"Save me!",
	"Wait",
	"Nice save!",
	"Go!",
	"Thx!",
	"Oops!"};

void CMcProHud::ConQuickChat(IConsole::IResult *pResult, void *pUserData)
{
	CMcProHud *pSelf = static_cast<CMcProHud *>(pUserData);
	if(!g_Config.m_McQuickChatWheel)
		return;
	const bool Pressed = pResult->GetInteger(0) != 0;
	if(Pressed)
	{
		pSelf->m_QuickChatActive = true;
		pSelf->m_QuickChatMouse = vec2(0.0f, 0.0f);
		pSelf->m_QuickChatSelected = -1;
	}
	else if(pSelf->m_QuickChatActive)
	{
		if(pSelf->m_QuickChatSelected >= 0 && pSelf->m_QuickChatSelected < QUICK_CHAT_COUNT)
			pSelf->GameClient()->m_Chat.SendChat(1, s_apQuickChatTexts[pSelf->m_QuickChatSelected]);
		pSelf->m_QuickChatActive = false;
		pSelf->m_QuickChatSelected = -1;
	}
}

void CMcProHud::OnConsoleInit()
{
	Console()->Register("+mc_quickchat", "", CFGFLAG_CLIENT, ConQuickChat, this, "Open Quick-Chat team callout radial wheel");
}

void CMcProHud::OnMessage(int MsgType, void *pRawMsg)
{
	// #8 Auto-screenshot on map finish / personal best
	if(!g_Config.m_McAutoSsFinish || Client()->State() != IClient::STATE_ONLINE)
		return;

	bool ShouldSnap = false;
	if(MsgType == NETMSGTYPE_SV_CHAT)
	{
		const CNetMsg_Sv_Chat *pMsg = static_cast<const CNetMsg_Sv_Chat *>(pRawMsg);
		if(pMsg->m_ClientId == -1 && pMsg->m_pMessage)
		{
			const char *pLocal = g_Config.m_PlayerName;
			if(pLocal && pLocal[0] && str_find(pMsg->m_pMessage, pLocal))
			{
				const bool IsFinish = str_find_nocase(pMsg->m_pMessage, "finished in:") != nullptr;
				const bool IsPb = str_find_nocase(pMsg->m_pMessage, "new personal record") != nullptr || str_find_nocase(pMsg->m_pMessage, "personal record") != nullptr;
				if(IsPb || (IsFinish && !g_Config.m_McAutoSsPbOnly))
					ShouldSnap = true;
			}
		}
	}

	if(ShouldSnap)
	{
		const int64_t Now = time_get();
		if(Now - m_LastAutoSsTime > time_freq() * 5)
		{
			m_LastAutoSsTime = Now;
			char aFilename[160];
			const std::time_t T = std::time(nullptr);
			std::tm Tm{};
#if defined(CONF_FAMILY_WINDOWS)
			localtime_s(&Tm, &T);
#else
			localtime_r(&T, &Tm);
#endif
			str_format(aFilename, sizeof(aFilename), "screenshots/pb/%s_%04d%02d%02d_%02d%02d%02d.png", Client()->ServerInfo().m_aMap, Tm.tm_year + 1900, Tm.tm_mon + 1, Tm.tm_mday, Tm.tm_hour, Tm.tm_min, Tm.tm_sec);
			Graphics()->TakeScreenshot(aFilename);
		}
	}
}

void CMcProHud::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	// #3 Practice rings on hammer/hook (follows local player, or spectated player when spectating)
	if(!g_Config.m_McPracticeRings)
		return;

	int TargetId = GameClient()->m_Snap.m_LocalClientId;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId >= 0)
		TargetId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;
	if(TargetId < 0 || TargetId >= MAX_CLIENTS)
		return;
	if(!GameClient()->m_Snap.m_aCharacters[TargetId].m_Active)
		return;

	const auto &Cur = GameClient()->m_Snap.m_aCharacters[TargetId].m_Cur;
	const vec2 Pos(static_cast<float>(Cur.m_X), static_cast<float>(Cur.m_Y));
	const int64_t Now = time_get();

	if(Cur.m_AttackTick != m_LastLocalAttackTick && m_LastLocalAttackTick >= 0)
	{
		if(Cur.m_Weapon == WEAPON_HAMMER)
		{
			m_vRings.push_back({Pos, Now, true});
			if(m_vRings.size() > 16)
				m_vRings.erase(m_vRings.begin());
		}
	}
	m_LastLocalAttackTick = Cur.m_AttackTick;

	if(Cur.m_HookState == HOOK_GRABBED && m_PrevHookState != HOOK_GRABBED)
	{
		m_vRings.push_back({vec2(static_cast<float>(Cur.m_HookX), static_cast<float>(Cur.m_HookY)), Now, false});
		if(m_vRings.size() > 16)
			m_vRings.erase(m_vRings.begin());
	}
	m_PrevHookState = Cur.m_HookState;
}

void CMcProHud::RebuildMinimapCache()
{
	const char *pMap = Client()->ServerInfo().m_aMap;
	if(!pMap || !pMap[0] || !Collision())
		return;
	if(m_CachedMap == pMap && m_MapTilesW > 0 && m_GridW > 0)
		return;

	m_CachedMap = pMap;
	m_MapTilesW = Collision()->GetWidth();
	m_MapTilesH = Collision()->GetHeight();
	m_aMinimapGrid.fill(0);
	m_GridW = 0;
	m_GridH = 0;
	if(m_MapTilesW <= 0 || m_MapTilesH <= 0)
		return;

	// Fit grid inside MM_W x MM_H while preserving true map aspect ratio
	const float Aspect = static_cast<float>(m_MapTilesW) / static_cast<float>(m_MapTilesH);
	if(Aspect >= static_cast<float>(MM_W) / static_cast<float>(MM_H))
	{
		m_GridW = MM_W;
		m_GridH = std::max(1, std::min(MM_H, static_cast<int>(std::round(MM_W / Aspect))));
	}
	else
	{
		m_GridH = MM_H;
		m_GridW = std::max(1, std::min(MM_W, static_cast<int>(std::round(MM_H * Aspect))));
	}

	// Single-tile center sampling (no OR-smearing freeze across whole blocks!)
	for(int gy = 0; gy < m_GridH; gy++)
	{
		const int ty = std::clamp((gy * m_MapTilesH) / m_GridH, 0, m_MapTilesH - 1);
		for(int gx = 0; gx < m_GridW; gx++)
		{
			const int tx = std::clamp((gx * m_MapTilesW) / m_GridW, 0, m_MapTilesW - 1);
			const int Idx = ty * m_MapTilesW + tx;
			const int Front = Collision()->GetFrontTileIndex(Idx);
			const int Main = Collision()->GetTileIndex(Idx);
			uint8_t Kind = 0;
			if(Front == TILE_FINISH || Main == TILE_FINISH)
				Kind = 3;
			else if(Front == TILE_START || Main == TILE_START)
				Kind = 4;
			else if(Main == TILE_SOLID || Main == TILE_NOHOOK)
				Kind = 1;
			else if(Front == TILE_FREEZE || Main == TILE_FREEZE || Front == TILE_DFREEZE || Main == TILE_DFREEZE || Front == TILE_LFREEZE || Main == TILE_LFREEZE)
				Kind = 2;
			m_aMinimapGrid[gy * m_GridW + gx] = Kind;
		}
	}
}

void CMcProHud::UpdateDiscordRpc()
{
	if(!g_Config.m_McDiscordRpc)
		return;
	const int64_t Now = time_get();
	if(Now < m_NextDiscordUpdate)
		return;
	m_NextDiscordUpdate = Now + time_freq() * 5;

	IDiscord *pDiscord = Kernel()->RequestInterface<IDiscord>();
	if(!pDiscord)
		return;

	char aDetails[128];
	char aState[128];
	if(Client()->State() == IClient::STATE_ONLINE)
	{
		const int LocalId = GameClient()->m_Snap.m_LocalClientId;
		const int Team = (LocalId >= 0 && LocalId < MAX_CLIENTS) ? GameClient()->m_Teams.Team(LocalId) : 0;
		if(Team > 0)
			str_format(aDetails, sizeof(aDetails), "%s (Team %d)", Client()->ServerInfo().m_aMap, Team);
		else
			str_format(aDetails, sizeof(aDetails), "%s", Client()->ServerInfo().m_aMap);
	}
	else
	{
		str_copy(aDetails, "In menu · MClient");
	}

	std::string Song;
	if(g_Config.m_McDiscordRpcSong)
		Song = GameClient()->m_McNowPlaying.GetCurrentSongText();
	if(!Song.empty())
		str_format(aState, sizeof(aState), "♪ %s", Song.c_str());
	else
		str_format(aState, sizeof(aState), "MClient (%d online)", std::max(1, GameClient()->m_McOnlinePresence.OnlineCount()));

	pDiscord->SetCustomText(aDetails, aState);
}

void CMcProHud::UpdateJoinToasts()
{
	if(!g_Config.m_McJoinToasts || !g_Config.m_McOnlinePresence)
		return;

	const auto &Current = GameClient()->m_McOnlinePresence.OnlineNames();
	if(!m_OnlineSeeded)
	{
		if(!Current.empty())
		{
			m_KnownOnline = Current;
			m_OnlineSeeded = true;
		}
		return;
	}

	const int64_t Now = time_get();
	for(const std::string &LowerName : Current)
	{
		if(m_KnownOnline.find(LowerName) == m_KnownOnline.end())
		{
			if(g_Config.m_PlayerName[0] && str_comp_nocase(LowerName.c_str(), g_Config.m_PlayerName) == 0)
				continue;
			m_vJoinToasts.push_back({LowerName + " is now online on MClient!", Now});
			if(m_vJoinToasts.size() > 3)
				m_vJoinToasts.erase(m_vJoinToasts.begin());
		}
	}
	m_KnownOnline = Current;
}

void CMcProHud::UpdatePingSamples()
{
	if(!g_Config.m_McPingGraph || Client()->State() != IClient::STATE_ONLINE)
		return;
	const int64_t Now = time_get();
	if(Now < m_NextPingSampleTime)
		return;
	m_NextPingSampleTime = Now + time_freq() / 4; // 4 Hz sparkline

	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	int Ping = 0;
	if(LocalId >= 0 && LocalId < MAX_CLIENTS && GameClient()->m_Snap.m_apPlayerInfos[LocalId])
		Ping = std::max(0, GameClient()->m_Snap.m_apPlayerInfos[LocalId]->m_Latency);

	m_aPingSamples[m_PingCursor] = Ping;
	m_PingCursor = (m_PingCursor + 1) % PING_HISTORY;
	m_PingCount = std::min(PING_HISTORY, m_PingCount + 1);
}

bool CMcProHud::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_QuickChatActive)
		return false;
	m_QuickChatMouse += vec2(x, y);
	const float Len = length(m_QuickChatMouse);
	if(Len > 24.0f)
	{
		const float Angle = std::atan2(m_QuickChatMouse.y, m_QuickChatMouse.x);
		float Norm = Angle + 3.14159265f;
		const float Sector = (2.0f * 3.14159265f) / QUICK_CHAT_COUNT;
		m_QuickChatSelected = static_cast<int>(Norm / Sector) % QUICK_CHAT_COUNT;
		if(Len > 120.0f)
			m_QuickChatMouse = normalize(m_QuickChatMouse) * 120.0f;
	}
	else
	{
		m_QuickChatSelected = -1;
	}
	return true;
}

bool CMcProHud::OnInput(const IInput::CEvent &Event)
{
	if(m_QuickChatActive && (Event.m_Flags & IInput::FLAG_PRESS) && Event.m_Key == KEY_ESCAPE)
	{
		m_QuickChatActive = false;
		m_QuickChatSelected = -1;
		return true;
	}
	return false;
}

void CMcProHud::RenderPracticeRings()
{
	if(!g_Config.m_McPracticeRings || m_vRings.empty() || (Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK))
		return;
	const int64_t Now = time_get();
	const double Freq = static_cast<double>(time_freq());

	m_vRings.erase(std::remove_if(m_vRings.begin(), m_vRings.end(), [&](const SPracticeRing &R) {
		return (Now - R.m_StartTime) / Freq > 0.85;
	}), m_vRings.end());
	if(m_vRings.empty())
		return;

	const CScreenRect WorldScreen = Graphics()->MapScreenToWorld(
		GameClient()->m_Camera.m_Center.x, GameClient()->m_Camera.m_Center.y,
		100.0f, 100.0f, 100.0f, 0.0f, 0.0f,
		Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(WorldScreen);

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(const SPracticeRing &R : m_vRings)
	{
		const float Age = static_cast<float>((Now - R.m_StartTime) / Freq);
		const float T = std::clamp(Age / 0.85f, 0.0f, 1.0f);
		const float Radius = 16.0f + T * (R.m_IsHammer ? 62.0f : 40.0f);
		const float Alpha = (1.0f - T) * 0.85f;
		const ColorRGBA Col = (R.m_IsHammer ? McTheme::ACCENT : ColorRGBA(0.22f, 0.78f, 1.0f, 1.0f)).WithAlpha(Alpha);
		Graphics()->SetColor(Col);
		const int Segs = 28;
		const float Thickness = 3.5f;
		for(int i = 0; i < Segs; i++)
		{
			const float A0 = i * (2.0f * 3.14159265f / Segs);
			const float A1 = (i + 1) * (2.0f * 3.14159265f / Segs);
			const float RIn = Radius - Thickness * 0.5f;
			const float ROut = Radius + Thickness * 0.5f;
			IGraphics::CFreeformItem Quad(
				R.m_Pos.x + std::cos(A0) * RIn, R.m_Pos.y + std::sin(A0) * RIn,
				R.m_Pos.x + std::cos(A0) * ROut, R.m_Pos.y + std::sin(A0) * ROut,
				R.m_Pos.x + std::cos(A1) * RIn, R.m_Pos.y + std::sin(A1) * RIn,
				R.m_Pos.x + std::cos(A1) * ROut, R.m_Pos.y + std::sin(A1) * ROut);
			Graphics()->QuadsDrawFreeform(&Quad, 1);
		}
	}
	Graphics()->QuadsEnd();
}

void CMcProHud::RenderMinimap()
{
	if(!g_Config.m_McMinimap || Client()->State() != IClient::STATE_ONLINE)
		return;
	RebuildMinimapCache();
	if(m_MapTilesW <= 0 || m_MapTilesH <= 0 || m_GridW <= 0 || m_GridH <= 0)
		return;

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, ScreenW, ScreenH));

	const float Scale = std::clamp(g_Config.m_McMinimapSize, 60, 180) / 100.0f;
	const float Alpha = std::clamp(g_Config.m_McMinimapAlpha, 25, 100) / 100.0f;
	const float MaxW = 106.0f * Scale;
	const float MaxH = 74.0f * Scale;
	const float Aspect = static_cast<float>(m_GridW) / static_cast<float>(m_GridH);
	float W = MaxW;
	float H = W / Aspect;
	if(H > MaxH)
	{
		H = MaxH;
		W = H * Aspect;
	}

	const float X = 4.0f + (ScreenW - W - 8.0f) * (std::clamp(g_Config.m_McMinimapX, 0, 100) / 100.0f);
	const float Y = 4.0f + (ScreenH - H - 8.0f) * (std::clamp(g_Config.m_McMinimapY, 0, 100) / 100.0f);

	// Crisp dark backdrop + subtle theme border
	Graphics()->DrawRect(X - 1.5f, Y - 1.5f, W + 3.0f, H + 3.0f, ColorRGBA(0.04f, 0.03f, 0.07f, 0.90f * Alpha), IGraphics::CORNER_ALL, 3.0f * Scale);

	// Draw all tiles in a single batched Quads pass (fast & zero seam lines)
	const float CellW = W / m_GridW;
	const float CellH = H / m_GridH;
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(int gy = 0; gy < m_GridH; gy++)
	{
		const float py = Y + gy * CellH;
		for(int gx = 0; gx < m_GridW; gx++)
		{
			const uint8_t K = m_aMinimapGrid[gy * m_GridW + gx];
			if(K == 0)
				continue;
			if(K == 1) // solid wall
				Graphics()->SetColor(0.68f, 0.66f, 0.76f, 0.85f * Alpha);
			else if(K == 2) // freeze (subtle dark cyan-blue so tunnels stay super readable)
				Graphics()->SetColor(0.14f, 0.36f, 0.56f, 0.55f * Alpha);
			else if(K == 3) // finish
				Graphics()->SetColor(0.29f, 0.90f, 0.52f, 0.98f * Alpha);
			else // start
				Graphics()->SetColor(0.98f, 0.78f, 0.22f, 0.95f * Alpha);
			IGraphics::CQuadItem Quad(X + gx * CellW, py, CellW, CellH);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}
	Graphics()->QuadsEnd();

	const float WorldW = m_MapTilesW * 32.0f;
	const float WorldH = m_MapTilesH * 32.0f;
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	const int LocalTeam = (LocalId >= 0 && LocalId < MAX_CLIENTS) ? GameClient()->m_Teams.Team(LocalId) : 0;

	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		const auto &SnapChar = GameClient()->m_Snap.m_aCharacters[i];
		if(!SnapChar.m_Active)
			continue;
		const auto &Cl = GameClient()->m_aClients[i];
		if(!Cl.m_Active)
			continue;

		const vec2 Pos = (i == LocalId) ? Cl.m_Predicted.m_Pos : vec2(static_cast<float>(SnapChar.m_Cur.m_X), static_cast<float>(SnapChar.m_Cur.m_Y));
		if(Pos.x <= 1.0f && Pos.y <= 1.0f)
			continue; // skip uninitialized (0,0) coordinates

		const bool SameTeam = (LocalTeam > 0 && GameClient()->m_Teams.Team(i) == LocalTeam);
		const float px = X + std::clamp(Pos.x / WorldW, 0.0f, 1.0f) * W;
		const float py = Y + std::clamp(Pos.y / WorldH, 0.0f, 1.0f) * H;
		ColorRGBA Dot;
		if(i == LocalId)
			Dot = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
		else if(SameTeam)
			Dot = Cl.m_Predicted.m_FreezeEnd > 0 ? ColorRGBA(0.25f, 0.90f, 1.0f, Alpha) : ColorRGBA(0.29f, 0.90f, 0.52f, Alpha);
		else
			Dot = Cl.m_Predicted.m_FreezeEnd > 0 ? ColorRGBA(0.25f, 0.85f, 1.0f, Alpha * 0.85f) : McTheme::ACCENT.WithAlpha(Alpha * 0.85f);
		const float S = (i == LocalId ? 3.2f : (SameTeam ? 2.6f : 2.1f)) * Scale;
		Graphics()->DrawRect(px - S * 0.5f, py - S * 0.5f, S, S, Dot, IGraphics::CORNER_ALL, S * 0.5f);
	}
}

void CMcProHud::RenderPingGraph()
{
	if(!g_Config.m_McPingGraph || m_PingCount == 0 || Client()->State() != IClient::STATE_ONLINE)
		return;

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, ScreenW, ScreenH));

	const float Scale = std::clamp(g_Config.m_McPingGraphScale, 60, 180) / 100.0f;
	const float W = 92.0f * Scale;
	const float H = 32.0f * Scale;
	const float X = 4.0f + (ScreenW - W - 8.0f) * (std::clamp(g_Config.m_McPingGraphX, 0, 100) / 100.0f);
	const float Y = 4.0f + (ScreenH - H - 8.0f) * (std::clamp(g_Config.m_McPingGraphY, 0, 100) / 100.0f);

	Graphics()->DrawRect(X, Y, W, H, ColorRGBA(0.05f, 0.04f, 0.09f, 0.82f), IGraphics::CORNER_ALL, 4.0f * Scale);

	int Latest = m_aPingSamples[(m_PingCursor - 1 + PING_HISTORY) % PING_HISTORY];
	int MaxP = 80;
	for(int i = 0; i < m_PingCount; i++)
		MaxP = std::max(MaxP, m_aPingSamples[(m_PingCursor - m_PingCount + i + PING_HISTORY) % PING_HISTORY]);

	const float BarW = (W - 8.0f * Scale) / PING_HISTORY;
	const float GraphH = H - 13.0f * Scale;
	for(int i = 0; i < m_PingCount; i++)
	{
		const int Val = m_aPingSamples[(m_PingCursor - m_PingCount + i + PING_HISTORY) % PING_HISTORY];
		const float Frac = std::clamp(static_cast<float>(Val) / MaxP, 0.08f, 1.0f);
		const float Bh = GraphH * Frac;
		ColorRGBA C = Val < 60 ? ColorRGBA(0.29f, 0.87f, 0.50f, 0.9f) : (Val < 120 ? ColorRGBA(0.98f, 0.75f, 0.14f, 0.9f) : ColorRGBA(0.96f, 0.25f, 0.37f, 0.9f));
		Graphics()->DrawRect(X + 4.0f * Scale + i * BarW, Y + H - 3.0f * Scale - Bh, std::max(0.8f, BarW - 0.3f), Bh, C, IGraphics::CORNER_NONE, 0.0f);
	}

	char aBuf[32];
	str_format(aBuf, sizeof(aBuf), "PING %dms", Latest);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.9f);
	TextRender()->Text(X + 4.0f * Scale, Y + 2.5f * Scale, 5.8f * Scale, aBuf, -1);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcProHud::RenderJoinToasts()
{
	if(!g_Config.m_McJoinToasts || m_vJoinToasts.empty())
		return;
	const int64_t Now = time_get();
	const double Freq = static_cast<double>(time_freq());
	m_vJoinToasts.erase(std::remove_if(m_vJoinToasts.begin(), m_vJoinToasts.end(), [&](const SJoinToast &T) {
		return (Now - T.m_StartTime) / Freq > 4.0;
	}), m_vJoinToasts.end());

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, ScreenW, ScreenH));

	float Y = 12.0f;
	for(const SJoinToast &T : m_vJoinToasts)
	{
		const float Age = static_cast<float>((Now - T.m_StartTime) / Freq);
		const float Alpha = Age > 3.2f ? std::max(0.0f, (4.0f - Age) / 0.8f) : std::min(1.0f, Age / 0.25f);
		const float FontSize = 7.2f;
		const float Tw = TextRender()->TextWidth(FontSize, T.m_Text.c_str(), -1);
		const float W = Tw + 18.0f;
		const float X = ScreenW - W - 8.0f;
		Graphics()->DrawRect(X, Y, W, 16.0f, ColorRGBA(0.06f, 0.04f, 0.11f, 0.88f * Alpha), IGraphics::CORNER_ALL, 4.0f);
		Graphics()->DrawRect(X, Y + 2.0f, 2.2f, 12.0f, McTheme::ACCENT.WithAlpha(Alpha), IGraphics::CORNER_ALL, 1.0f);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.95f * Alpha);
		TextRender()->Text(X + 8.0f, Y + 3.8f, FontSize, T.m_Text.c_str(), -1);
		Y += 20.0f;
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcProHud::RenderQuickChatWheel()
{
	if(!m_QuickChatActive)
		return;
	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, ScreenW, ScreenH));

	const float Cx = ScreenW * 0.5f;
	const float Cy = ScreenH * 0.5f;
	const float Radius = 58.0f;
	const float Sector = (2.0f * 3.14159265f) / QUICK_CHAT_COUNT;

	Graphics()->DrawRect(Cx - 82.0f, Cy - 82.0f, 164.0f, 164.0f, ColorRGBA(0.05f, 0.04f, 0.09f, 0.72f), IGraphics::CORNER_ALL, 82.0f);

	for(int i = 0; i < QUICK_CHAT_COUNT; i++)
	{
		const float Angle = -3.14159265f + (i + 0.5f) * Sector;
		const float Px = Cx + std::cos(Angle) * Radius;
		const float Py = Cy + std::sin(Angle) * Radius;
		const bool Selected = (i == m_QuickChatSelected);
		const float Tw = TextRender()->TextWidth(7.5f, s_apQuickChatTexts[i], -1);
		const float Bw = Tw + 12.0f;
		Graphics()->DrawRect(Px - Bw * 0.5f, Py - 8.5f, Bw, 17.0f, Selected ? McTheme::ACCENT.WithAlpha(0.95f) : ColorRGBA(0.14f, 0.11f, 0.22f, 0.88f), IGraphics::CORNER_ALL, 5.0f);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, Selected ? 1.0f : 0.85f);
		TextRender()->Text(Px - Tw * 0.5f, Py - 4.6f, 7.5f, s_apQuickChatTexts[i], -1);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcProHud::OnRender()
{
	UpdateDiscordRpc();
	UpdateJoinToasts();
	UpdatePingSamples();

	if(g_Config.m_McFocusMode)
		return;

	RenderPracticeRings();
	RenderMinimap();
	RenderPingGraph();
	RenderJoinToasts();
	RenderQuickChatWheel();
}
