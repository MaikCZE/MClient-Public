#include "team_stats.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/graphics.h>
#include <engine/map.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>
#include <game/client/ui.h>
#include <game/teamscore.h>

#include <algorithm>
#include <cmath>
#include <vector>

static constexpr int SAVE_WINDOW_SECONDS = 3;
static constexpr float HAMMER_HELP_RANGE = 96.0f;

CMcTeamStatsHud::CMcTeamStatsHud()
{
	ResetAll();
}

void CMcTeamStatsHud::ResetPlayer(int ClientId)
{
	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;
	m_aStats[ClientId] = SPlayerStats{};
}

void CMcTeamStatsHud::ResetAll()
{
	for(int i = 0; i < MAX_CLIENTS; i++)
		ResetPlayer(i);
	m_TrackedTeam = -1;
	m_TrackedMap.clear();
}

void CMcTeamStatsHud::OnStateChange(int NewState, int OldState)
{
	if(OldState == IClient::STATE_ONLINE && NewState != IClient::STATE_ONLINE)
		ResetAll();
}

void CMcTeamStatsHud::OnMessage(int MsgType, void *pRawMsg)
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	if(MsgType == NETMSGTYPE_SV_KILLMSG)
	{
		const CNetMsg_Sv_KillMsg *pMsg = static_cast<const CNetMsg_Sv_KillMsg *>(pRawMsg);
		if(pMsg->m_Victim >= 0 && pMsg->m_Victim < MAX_CLIENTS && pMsg->m_Weapon != WEAPON_GAME)
			m_aStats[pMsg->m_Victim].m_Deaths++;
	}
	else if(MsgType == NETMSGTYPE_SV_KILLMSGTEAM)
	{
		const CNetMsg_Sv_KillMsgTeam *pMsg = static_cast<const CNetMsg_Sv_KillMsgTeam *>(pRawMsg);
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			if(GameClient()->m_aClients[i].m_Active && GameClient()->m_Teams.Team(i) == pMsg->m_Team)
				m_aStats[i].m_Deaths++;
		}
	}
}

void CMcTeamStatsHud::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!GameClient()->Map())
		return;

	const char *pMap = GameClient()->Map()->BaseName();
	if(!pMap || pMap[0] == '\0')
		return;

	if(m_TrackedMap != pMap)
	{
		ResetAll();
		m_TrackedMap = pMap;
	}

	const int Local = GameClient()->m_Snap.m_LocalClientId;
	int FocusId = Local;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId >= 0 && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId < MAX_CLIENTS)
		FocusId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;

	const int FocusTeam = (FocusId >= 0 && FocusId < MAX_CLIENTS) ? GameClient()->m_Teams.Team(FocusId) : 0;
	if(FocusTeam != m_TrackedTeam)
	{
		// Keep stats fresh whenever you switch teams.
		for(int i = 0; i < MAX_CLIENTS; i++)
			ResetPlayer(i);
		m_TrackedTeam = FocusTeam;
	}

	if(FocusTeam <= 0 || FocusTeam >= TEAM_SUPER)
		return;

	const auto &aChars = GameClient()->m_Snap.m_aCharacters;
	const auto &aClients = GameClient()->m_aClients;
	const int Tick = Client()->GameTick(g_Config.m_ClDummy);
	const int SaveWindowTicks = SAVE_WINDOW_SECONDS * Client()->GameTickSpeed();

	const bool HasPathData = GameClient()->m_Hud.EnsureFinishPredictionPathData();
	const float StartDist = HasPathData ? GameClient()->m_Hud.GetFinishPredictionStartDistance() : -1.0f;

	// Track name/team changes to clear stale stats for reused client slots.
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!aClients[i].m_Active || GameClient()->m_Teams.Team(i) != FocusTeam)
		{
			if(m_aStats[i].m_Active)
				ResetPlayer(i);
			continue;
		}

		if(!m_aStats[i].m_Active || m_aStats[i].m_Name != aClients[i].m_aName || m_aStats[i].m_Team != FocusTeam)
		{
			ResetPlayer(i);
			m_aStats[i].m_Active = true;
			m_aStats[i].m_Team = FocusTeam;
			m_aStats[i].m_Name = aClients[i].m_aName;
		}
	}

	// 1. Detect hook/hammer help events from every unfrozen teammate.
	for(int Helper = 0; Helper < MAX_CLIENTS; Helper++)
	{
		if(!m_aStats[Helper].m_Active || !aChars[Helper].m_Active || aClients[Helper].m_FreezeEnd != 0)
			continue;

		const CNetObj_Character &He = aChars[Helper].m_Cur;
		const int Hooked = He.m_HookedPlayer;
		if(Hooked >= 0 && Hooked < MAX_CLIENTS && Hooked != Helper && m_aStats[Hooked].m_Active && aChars[Hooked].m_Active && aClients[Hooked].m_FreezeEnd != 0)
		{
			m_aStats[Hooked].m_LastHelperId = Helper;
			m_aStats[Hooked].m_LastHelpTick = Tick;
		}

		if(He.m_AttackTick != m_aStats[Helper].m_LastAttackTick && m_aStats[Helper].m_LastAttackTick != -1 && He.m_Weapon == WEAPON_HAMMER)
		{
			const vec2 HelperPos((float)He.m_X, (float)He.m_Y);
			for(int Other = 0; Other < MAX_CLIENTS; Other++)
			{
				if(Other == Helper || !m_aStats[Other].m_Active || !aChars[Other].m_Active || aClients[Other].m_FreezeEnd == 0)
					continue;
				const vec2 OtherPos((float)aChars[Other].m_Cur.m_X, (float)aChars[Other].m_Cur.m_Y);
				if(distance(HelperPos, OtherPos) <= HAMMER_HELP_RANGE)
				{
					m_aStats[Other].m_LastHelperId = Helper;
					m_aStats[Other].m_LastHelpTick = Tick;
				}
			}
		}
		m_aStats[Helper].m_LastAttackTick = He.m_AttackTick;
	}

	// 2. Count freezes, saves/saved, and update live map progression %.
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!m_aStats[i].m_Active)
			continue;

		if(!aChars[i].m_Active)
		{
			m_aStats[i].m_WasFrozen = false;
			m_aStats[i].m_LastHelperId = -1;
			m_aStats[i].m_LastHelpTick = -1;
			continue;
		}

		const bool Frozen = aClients[i].m_FreezeEnd != 0;
		if(Frozen && !m_aStats[i].m_WasFrozen)
			m_aStats[i].m_Freezes++;

		if(m_aStats[i].m_WasFrozen && !Frozen)
		{
			const int HelperId = m_aStats[i].m_LastHelperId;
			if(HelperId >= 0 && HelperId < MAX_CLIENTS && HelperId != i && m_aStats[HelperId].m_Active &&
				m_aStats[i].m_LastHelpTick >= 0 && Tick - m_aStats[i].m_LastHelpTick <= SaveWindowTicks)
			{
				m_aStats[HelperId].m_Saves++;
				m_aStats[i].m_Saved++;
			}
			m_aStats[i].m_LastHelperId = -1;
			m_aStats[i].m_LastHelpTick = -1;
		}
		m_aStats[i].m_WasFrozen = Frozen;

		if(StartDist > 0.0f)
		{
			const vec2 Pos((float)aChars[i].m_Cur.m_X, (float)aChars[i].m_Cur.m_Y);
			const float CurDist = GameClient()->m_Hud.GetFinishPredictionDistanceAtPos(Pos);
			if(CurDist >= 0.0f)
			{
				const float Pct = std::clamp(1.0f - (CurDist / StartDist), 0.0f, 1.0f);
				m_aStats[i].m_Progress = Pct;
			}
		}
	}
}

ColorRGBA CMcTeamStatsHud::ProgressColor(float Progress) const
{
	// Smooth amber-yellow -> bright lime green gradient like the reference HUD.
	const float t = std::clamp(Progress, 0.0f, 1.0f);
	if(t < 0.5f)
	{
		const float k = t * 2.0f;
		return ColorRGBA(1.0f, 0.72f + 0.22f * k, 0.16f + 0.10f * k, 1.0f);
	}
	const float k = (t - 0.5f) * 2.0f;
	return ColorRGBA(1.0f - 0.45f * k, 0.94f - 0.04f * k, 0.26f + 0.05f * k, 1.0f);
}

void CMcTeamStatsHud::DrawSnowflake(float Cx, float Cy, float Radius, const ColorRGBA &Color)
{
	Graphics()->TextureClear();
	Graphics()->LinesBegin();
	Graphics()->SetColor(Color);
	IGraphics::CLineItem aLines[3];
	for(int i = 0; i < 3; i++)
	{
		const float Angle = (float)i * (pi / 3.0f) + (pi / 6.0f);
		const float Dx = std::cos(Angle) * Radius;
		const float Dy = std::sin(Angle) * Radius;
		aLines[i] = IGraphics::CLineItem(Cx - Dx, Cy - Dy, Cx + Dx, Cy + Dy);
	}
	Graphics()->LinesDraw(aLines, 3);
	Graphics()->LinesEnd();
}

void CMcTeamStatsHud::DrawSkull(float Cx, float Cy, float Size, const ColorRGBA &Color)
{
	const float R = Size * 0.46f;
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Color);
	Graphics()->DrawCircle(Cx, Cy - Size * 0.08f, R, 12);
	Graphics()->QuadsEnd();
	Graphics()->DrawRect(Cx - R * 0.62f, Cy + R * 0.35f, R * 1.24f, R * 0.55f, Color, IGraphics::CORNER_B, 1.0f);

	const ColorRGBA EyeColor(0.08f, 0.06f, 0.10f, 0.95f);
	const float EyeR = R * 0.27f;
	Graphics()->QuadsBegin();
	Graphics()->SetColor(EyeColor);
	Graphics()->DrawCircle(Cx - R * 0.38f, Cy - Size * 0.06f, EyeR, 8);
	Graphics()->DrawCircle(Cx + R * 0.38f, Cy - Size * 0.06f, EyeR, 8);
	Graphics()->QuadsEnd();
}

void CMcTeamStatsHud::OnRender()
{
	if(!g_Config.m_McTeamStats || g_Config.m_McFocusMode)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(GameClient()->m_Scoreboard.IsActive())
		return;
	if(GameClient()->m_Menus.IsActive())
		return;

	const int Local = GameClient()->m_Snap.m_LocalClientId;
	int FocusId = Local;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId >= 0 && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId < MAX_CLIENTS)
		FocusId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;

	if(FocusId < 0 || FocusId >= MAX_CLIENTS)
		return;

	const int Team = GameClient()->m_Teams.Team(FocusId);
	if(Team <= 0 || Team >= TEAM_SUPER)
		return;

	std::vector<int> vMembers;
	vMembers.reserve(16);
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(m_aStats[i].m_Active && GameClient()->m_aClients[i].m_Active && GameClient()->m_Teams.Team(i) == Team)
			vMembers.push_back(i);
	}

	// Only show when in a team with at least 1 other player.
	if(vMembers.size() < 2)
		return;

	// Cap visible rows so huge teams don't cover the screen.
	const int MaxVisibleRows = 10;
	const int RowCount = std::min((int)vMembers.size(), MaxVisibleRows);

	// Keep the local/focused player first, then order teammates by client id.
	std::stable_sort(vMembers.begin(), vMembers.end(), [FocusId](int A, int B) {
		if(A == FocusId)
			return true;
		if(B == FocusId)
			return false;
		return A < B;
	});

	float MaxProgress = 0.0f;
	int BestSaves = 0;
	int MvpId = -1;
	for(int Id : vMembers)
	{
		MaxProgress = std::max(MaxProgress, m_aStats[Id].m_Progress);
		if(m_aStats[Id].m_Saves > BestSaves)
		{
			BestSaves = m_aStats[Id].m_Saves;
			MvpId = Id;
		}
	}

	const float ScreenHeight = 300.0f;
	const float ScreenWidth = ScreenHeight * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenWidth, ScreenHeight)));

	const float Scale = std::clamp((float)g_Config.m_McTeamStatsScale / 100.0f, 0.6f, 1.8f);
	const float PadX = 6.0f * Scale;
	const float PadY = 4.5f * Scale;
	const float HeaderH = 11.0f * Scale;
	const float RowH = 12.5f * Scale;
	const float FooterH = 9.0f * Scale;
	const float NameColW = 58.0f * Scale;
	const float StatColW = 14.5f * Scale;
	const float BoxW = PadX * 2.0f + NameColW + StatColW * 5.0f;
	const float BoxH = PadY * 2.0f + HeaderH + RowH * RowCount + FooterH;

	const float X = std::clamp((float)g_Config.m_McTeamStatsX / 100.0f * ScreenWidth, 0.0f, std::max(0.0f, ScreenWidth - BoxW));
	const float Y = std::clamp((float)g_Config.m_McTeamStatsY / 100.0f * ScreenHeight, 0.0f, std::max(0.0f, ScreenHeight - BoxH));

	// Dark translucent card background matching active UI theme.
	Graphics()->DrawRect(X, Y, BoxW, BoxH, McTheme::HudPanel(0.84f), IGraphics::CORNER_ALL, 4.0f * Scale);
	Graphics()->DrawRect(X, Y, BoxW, 1.0f * Scale, ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f), IGraphics::CORNER_T, 4.0f * Scale);

	const float FontSize = 6.4f * Scale;
	const float IconSize = 5.6f * Scale;
	const float ColStartX = X + PadX + NameColW;

	// Column colors matching the reference screenshot.
	const ColorRGBA FreezeColor(0.32f, 0.67f, 1.0f, 1.0f);
	const ColorRGBA SaveColor(0.32f, 0.88f, 0.50f, 1.0f);
	const ColorRGBA StarColor(1.0f, 0.78f, 0.22f, 1.0f);
	const ColorRGBA DeathColor(0.95f, 0.34f, 0.44f, 1.0f);

	// Header row.
	const float HeaderMidY = Y + PadY + HeaderH * 0.45f;
	TextRender()->TextColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.92f));
	TextRender()->Text(X + PadX, HeaderMidY - FontSize * 0.55f, FontSize, "Player", -1.0f);

	// Column 0: Snowflake (Freezes)
	DrawSnowflake(ColStartX + StatColW * 0.5f, HeaderMidY, IconSize * 0.52f, FreezeColor);

	// Column 1: Hammer (Saves)
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	TextRender()->TextColor(SaveColor);
	const float GavelW = TextRender()->TextWidth(FontSize * 0.92f, FontIcon::GAVEL);
	TextRender()->Text(ColStartX + StatColW * 1.5f - GavelW * 0.5f, HeaderMidY - FontSize * 0.48f, FontSize * 0.92f, FontIcon::GAVEL, -1.0f);

	// Column 2: Star (Saved by teammate)
	TextRender()->TextColor(StarColor);
	const float StarW = TextRender()->TextWidth(FontSize * 0.92f, FontIcon::STAR);
	TextRender()->Text(ColStartX + StatColW * 2.5f - StarW * 0.5f, HeaderMidY - FontSize * 0.48f, FontSize * 0.92f, FontIcon::STAR, -1.0f);
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);

	// Column 3: % (Map progression)
	TextRender()->TextColor(ColorRGBA(0.95f, 0.95f, 0.98f, 0.95f));
	const float PctHeaderW = TextRender()->TextWidth(FontSize, "%");
	TextRender()->Text(ColStartX + StatColW * 3.5f - PctHeaderW * 0.5f, HeaderMidY - FontSize * 0.52f, FontSize, "%", -1.0f);

	// Column 4: Skull (Deaths)
	DrawSkull(ColStartX + StatColW * 4.5f, HeaderMidY, IconSize, DeathColor);

	// Player rows.
	auto DrawCellValue = [&](int ColIndex, float RowY, int Value, const ColorRGBA &Color, bool Highlight) {
		const float CellX = ColStartX + StatColW * ColIndex;
		if(Highlight)
			Graphics()->DrawRect(CellX + 1.0f * Scale, RowY + 0.8f * Scale, StatColW - 2.0f * Scale, RowH - 2.4f * Scale, ColorRGBA(Color.r, Color.g, Color.b, 0.16f), IGraphics::CORNER_ALL, 2.0f * Scale);
		char aNum[16];
		str_format(aNum, sizeof(aNum), "%d", Value);
		const float Tw = TextRender()->TextWidth(FontSize, aNum);
		TextRender()->TextColor(Color);
		TextRender()->Text(CellX + (StatColW - Tw) * 0.5f, RowY + 1.6f * Scale, FontSize, aNum, -1.0f);
	};

	for(int r = 0; r < RowCount; r++)
	{
		const int Id = vMembers[r];
		const SPlayerStats &St = m_aStats[Id];
		const auto &ClientInfo = GameClient()->m_aClients[Id];
		const float RowY = Y + PadY + HeaderH + RowH * r;

		// Local/focused player left accent bar.
		if(Id == FocusId)
			Graphics()->DrawRect(X + PadX - 2.5f * Scale, RowY + 1.2f * Scale, 1.4f * Scale, RowH - 2.8f * Scale, McTheme::ACCENT, IGraphics::CORNER_ALL, 0.6f * Scale);

		float NameX = X + PadX;
		if(ClientInfo.m_Friend)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->TextColor(FreezeColor);
			TextRender()->Text(NameX, RowY + 2.0f * Scale, FontSize * 0.78f, FontIcon::HEART, -1.0f);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			NameX += 6.2f * Scale;
		}
		if(g_Config.m_McTeamMvp && Id == MvpId && BestSaves > 0)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->TextColor(StarColor);
			TextRender()->Text(NameX, RowY + 2.0f * Scale, FontSize * 0.76f, FontIcon::STAR, -1.0f);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			NameX += 6.2f * Scale;
		}

		const float MaxNameW = (ColStartX - NameX) - 2.0f * Scale;
		CTextCursor Cursor;
		Cursor.SetPosition(vec2(NameX, RowY + 1.5f * Scale));
		Cursor.m_FontSize = FontSize;
		Cursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
		Cursor.m_LineWidth = MaxNameW;
		TextRender()->TextColor(Id == FocusId ? ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f) : ColorRGBA(0.92f, 0.92f, 0.95f, 0.95f));
		TextRender()->TextEx(&Cursor, ClientInfo.m_aName);

		// Individual progression underline bar under player name.
		const float BarW = NameColW - 4.0f * Scale;
		const float BarH = 1.6f * Scale;
		const float BarY = RowY + RowH - 2.8f * Scale;
		const ColorRGBA PctColor = ProgressColor(St.m_Progress);
		Graphics()->DrawRect(X + PadX, BarY, BarW, BarH, ColorRGBA(1.0f, 1.0f, 1.0f, 0.10f), IGraphics::CORNER_ALL, 0.8f * Scale);
		if(St.m_Progress > 0.005f)
			Graphics()->DrawRect(X + PadX, BarY, BarW * St.m_Progress, BarH, PctColor, IGraphics::CORNER_ALL, 0.8f * Scale);

		const int PctInt = (int)std::round(St.m_Progress * 100.0f);
		DrawCellValue(0, RowY, St.m_Freezes, FreezeColor, St.m_Freezes > 0);
		DrawCellValue(1, RowY, St.m_Saves, SaveColor, St.m_Saves > 0);
		DrawCellValue(2, RowY, St.m_Saved, StarColor, St.m_Saved > 0);
		DrawCellValue(3, RowY, PctInt, PctColor, PctInt > 0);
		DrawCellValue(4, RowY, St.m_Deaths, DeathColor, St.m_Deaths > 0);
	}

	// Footer: team max progression purple bar + percentage text.
	const float FooterY = Y + PadY + HeaderH + RowH * RowCount + 2.5f * Scale;
	const float FooterTextW = 19.0f * Scale;
	const float FooterBarW = BoxW - PadX * 2.0f - FooterTextW - 3.0f * Scale;
	const float FooterBarH = 2.6f * Scale;
	const float FooterBarY = FooterY + 1.8f * Scale;
	Graphics()->DrawRect(X + PadX, FooterBarY, FooterBarW, FooterBarH, ColorRGBA(1.0f, 1.0f, 1.0f, 0.12f), IGraphics::CORNER_ALL, 1.2f * Scale);
	if(MaxProgress > 0.005f)
		Graphics()->DrawRect(X + PadX, FooterBarY, FooterBarW * MaxProgress, FooterBarH, McTheme::ACCENT, IGraphics::CORNER_ALL, 1.2f * Scale);

	char aTeamPct[16];
	str_format(aTeamPct, sizeof(aTeamPct), "%d%%", (int)std::round(MaxProgress * 100.0f));
	const float TeamPctW = TextRender()->TextWidth(FontSize, aTeamPct);
	TextRender()->TextColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
	TextRender()->Text(X + BoxW - PadX - TeamPctW, FooterY - 0.5f * Scale, FontSize, aTeamPct, -1.0f);

	TextRender()->TextColor(TextRender()->DefaultTextColor());
}
