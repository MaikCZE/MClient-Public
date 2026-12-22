/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "scoreboard.h"

#include <game/client/mclient_theme.h>

#include <base/dbg.h>
#include <base/time.h>

#include <engine/console.h>
#include <engine/demo.h>
#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/client_data7.h>
#include <generated/protocol.h>

#include <game/client/animstate.h>
#include <game/client/components/chat.h>
#include <game/client/components/countryflags.h>
#include <game/client/components/motd.h>
#include <game/client/components/statboard.h>
#include <game/client/components/tclient/warlist.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>

// Horizontal spacing of the scoreboard contents, both to its edges and between columns
static constexpr float MARGIN = 10.0f;

CScoreboard::CScoreboard()
{
	CScoreboard::OnReset();
}

// MClient: called from CGameClient::OnRconLine for every line the server sends back over rcon -
// pick out only the ones shaped like the "status" command's player dump (contains "id=", "addr="
// and "name='") and cache the full raw line per client id, so "Copy GC" can put the exact text on
// the clipboard later without re-running "status" or scrolling through F2 by hand.
void CScoreboard::McCaptureStatusLine(const char *pLine)
{
	const char *pIdPos = str_find(pLine, "id=");
	if(!pIdPos || !str_find(pLine, "addr=") || !str_find(pLine, "name='"))
		return;

	const int ClientId = str_toint(pIdPos + 3);
	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;

	const char *pKogIdPos = str_find(pLine, "kog_id=");
	const int64_t KogId = pKogIdPos ? str_toint64_base(pKogIdPos + 7) : 0;

	char aName[MAX_NAME_LENGTH] = "";
	const char *pNamePos = str_find(pLine, "name='");
	if(pNamePos)
	{
		pNamePos += 6;
		const char *pNameEnd = str_find(pNamePos, "'");
		if(pNameEnd)
			str_truncate(aName, sizeof(aName), pNamePos, pNameEnd - pNamePos);
	}

	bool Found = false;
	for(auto &Line : m_vMcStatusLines)
	{
		if(Line.m_ClientId == ClientId)
		{
			str_copy(Line.m_aLine, pLine, sizeof(Line.m_aLine));
			Line.m_KogId = KogId;
			str_copy(Line.m_aName, aName, sizeof(Line.m_aName));
			Found = true;
			break;
		}
	}
	if(!Found)
	{
		if((int)m_vMcStatusLines.size() >= MAX_CLIENTS)
			return;
		SMcStatusLine NewLine;
		NewLine.m_ClientId = ClientId;
		NewLine.m_KogId = KogId;
		str_copy(NewLine.m_aName, aName, sizeof(NewLine.m_aName));
		str_copy(NewLine.m_aLine, pLine, sizeof(NewLine.m_aLine));
		m_vMcStatusLines.push_back(NewLine);
	}

	McCheckDuplicateKogId(ClientId, KogId, aName);
}

// MClient: same KogID cached for two different, currently-connected client ids = the same KoG
// account logged in on two tees at once (account sharing). pCurrentName guards against a stale
// cached line from a client id that's since been recycled to a different player.
bool CScoreboard::McDuplicateKogId(int ClientId, const char *pCurrentName) const
{
	int64_t ThisKogId = 0;
	for(const auto &Line : m_vMcStatusLines)
	{
		if(Line.m_ClientId == ClientId && str_comp(Line.m_aName, pCurrentName) == 0)
		{
			ThisKogId = Line.m_KogId;
			break;
		}
	}
	if(ThisKogId == 0)
		return false;

	for(const auto &Line : m_vMcStatusLines)
	{
		if(Line.m_ClientId == ClientId || Line.m_KogId != ThisKogId)
			continue;
		if(!GameClient()->m_aClients[Line.m_ClientId].m_Active || str_comp(Line.m_aName, GameClient()->m_aClients[Line.m_ClientId].m_aName) != 0)
			continue;
		return true;
	}
	return false;
}

void CScoreboard::McCheckDuplicateKogId(int ClientId, int64_t KogId, const char *pName)
{
	if(KogId == 0)
		return;
	if(!GameClient()->m_aClients[ClientId].m_Active || str_comp(GameClient()->m_aClients[ClientId].m_aName, pName) != 0)
		return;

	for(const auto &Line : m_vMcStatusLines)
	{
		if(Line.m_ClientId == ClientId || Line.m_KogId != KogId)
			continue;
		if(!GameClient()->m_aClients[Line.m_ClientId].m_Active || str_comp(Line.m_aName, GameClient()->m_aClients[Line.m_ClientId].m_aName) != 0)
			continue;

		for(int64_t AlreadyAlerted : m_vMcAlertedDupeKogIds)
		{
			if(AlreadyAlerted == KogId)
				return;
		}
		m_vMcAlertedDupeKogIds.push_back(KogId);

		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), "[MClient] Possible account sharing: '%s' and '%s' both use KogID %" PRId64, pName, Line.m_aName, KogId);
		GameClient()->m_Chat.AddLine(-1, TEAM_ALL, aBuf);
		return;
	}
}

const char *CScoreboard::McStatusLineForClient(int ClientId) const
{
	for(const auto &Line : m_vMcStatusLines)
	{
		if(Line.m_ClientId == ClientId)
			return Line.m_aLine;
	}
	return nullptr;
}

bool CScoreboard::McIsKnownModKogId(int64_t KogId) const
{
	if(KogId == 0 || g_Config.m_McModKogIds[0] == '\0')
		return false;
	// Wrap both sides in ';' so a short id (e.g. "1") can't false-positive match inside a longer
	// one (e.g. "123") - the list itself is just semicolon-separated with no surrounding
	// delimiters, so this padding is only for the search.
	char aNeedle[32];
	str_format(aNeedle, sizeof(aNeedle), ";%" PRId64 ";", KogId);
	char aHaystack[1024 + 2];
	str_format(aHaystack, sizeof(aHaystack), ";%s;", g_Config.m_McModKogIds);
	return str_find(aHaystack, aNeedle) != nullptr;
}

bool CScoreboard::McIsKnownMod(int ClientId, const char *pCurrentName) const
{
	for(const auto &Line : m_vMcStatusLines)
	{
		if(Line.m_ClientId == ClientId)
		{
			// Client ids get recycled - if this cached line was captured for a different player
			// than whoever currently holds this id, it's stale and must not badge the newcomer.
			if(str_comp(Line.m_aName, pCurrentName) != 0)
				return false;
			return McIsKnownModKogId(Line.m_KogId);
		}
	}
	return false;
}

void CScoreboard::SetUiMousePos(vec2 Pos)
{
	const vec2 WindowSize = vec2(Graphics()->WindowWidth(), Graphics()->WindowHeight());
	const CUIRect *pScreen = Ui()->Screen();

	const vec2 UpdatedMousePos = Ui()->UpdatedMousePos();
	Pos = Pos / vec2(pScreen->w, pScreen->h) * WindowSize;
	Ui()->OnCursorMove(Pos.x - UpdatedMousePos.x, Pos.y - UpdatedMousePos.y);
}

void CScoreboard::LockMouse()
{
	Ui()->ClosePopupMenus();
	m_MouseUnlocked = false;
	SetUiMousePos(m_LastMousePos.value());
	m_LastMousePos = Ui()->MousePos();
}

void CScoreboard::ConKeyScoreboard(IConsole::IResult *pResult, void *pUserData)
{
	CScoreboard *pSelf = static_cast<CScoreboard *>(pUserData);

	pSelf->GameClient()->m_Spectator.OnRelease();
	pSelf->GameClient()->m_Emoticon.OnRelease();

	pSelf->m_Active = pResult->GetInteger(0) != 0;

	if(!pSelf->IsActive() && pSelf->m_MouseUnlocked)
	{
		pSelf->LockMouse();
	}
}

void CScoreboard::ConToggleScoreboardCursor(IConsole::IResult *pResult, void *pUserData)
{
	CScoreboard *pSelf = static_cast<CScoreboard *>(pUserData);

	if(!pSelf->IsActive() ||
		pSelf->GameClient()->m_Menus.IsActive() ||
		pSelf->GameClient()->m_Chat.IsActive() ||
		pSelf->Client()->State() == IClient::STATE_DEMOPLAYBACK)
	{
		return;
	}

	pSelf->m_MouseUnlocked = !pSelf->m_MouseUnlocked;

	if(!pSelf->m_MouseUnlocked)
	{
		pSelf->Ui()->ClosePopupMenus();
	}

	vec2 OldMousePos = pSelf->Ui()->MousePos();

	if(pSelf->m_LastMousePos == std::nullopt)
	{
		pSelf->SetUiMousePos(pSelf->Ui()->Screen()->Center());
	}
	else
	{
		pSelf->SetUiMousePos(pSelf->m_LastMousePos.value());
	}

	// save pos, so moving the mouse in esc menu doesn't change the position
	pSelf->m_LastMousePos = OldMousePos;
}

void CScoreboard::OnConsoleInit()
{
	Console()->Register("+scoreboard", "", CFGFLAG_CLIENT, ConKeyScoreboard, this, "Show scoreboard");
	Console()->Register("toggle_scoreboard_cursor", "", CFGFLAG_CLIENT, ConToggleScoreboardCursor, this, "Toggle scoreboard cursor");
}

void CScoreboard::OnInit()
{
	m_DeadTeeTexture = Graphics()->LoadTexture("deadtee.png", IStorage::TYPE_ALL);
}

void CScoreboard::OnReset()
{
	m_Active = false;
	m_MouseUnlocked = false;
	m_LastMousePos = std::nullopt;
}

void CScoreboard::ResetTexts()
{
	for(CPlayerElement &Player : m_aPlayers)
	{
		Player.m_Score.Reset(TextRender());
		Player.m_ScoreMillis.Reset(TextRender());
		Player.m_Name.Reset(TextRender());
		Player.m_ReadyMark.Reset(TextRender());
		Player.m_Clan.Reset(TextRender());
		Player.m_Ping.Reset(TextRender());
	}
	m_TitleScore.Reset(TextRender());
	m_TitleScoreMillis.Reset(TextRender());
	m_HeadlineScore.Reset(TextRender());
	m_HeadlineName.Reset(TextRender());
	m_HeadlineClan.Reset(TextRender());
	m_HeadlinePing.Reset(TextRender());
}

void CScoreboard::OnShutdown()
{
	ResetTexts();
}

void CScoreboard::OnWindowResize()
{
	ResetTexts();
}

void CScoreboard::OnRelease()
{
	m_Active = false;

	if(m_MouseUnlocked)
	{
		LockMouse();
	}
}

bool CScoreboard::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!IsActive() || !m_MouseUnlocked)
		return false;

	Ui()->ConvertMouseMove(&x, &y, CursorType);
	Ui()->OnCursorMove(x, y);

	return true;
}

bool CScoreboard::OnInput(const IInput::CEvent &Event)
{
	if(m_MouseUnlocked && Event.m_Key == KEY_ESCAPE && (Event.m_Flags & IInput::FLAG_PRESS))
	{
		LockMouse();
		return true;
	}

	return IsActive() && m_MouseUnlocked;
}

void CScoreboard::RenderTitle(CUIRect TitleLabel, int Team, const char *pTitle, float TitleFontSize)
{
	const bool IsMapTitle = !GameClient()->IsTeamPlay();
	if(IsMapTitle && m_MouseUnlocked && GameClient()->m_aMapDescription[0] != '\0')
	{
		const int ButtonResult = Ui()->DoButtonLogic(&m_MapTitleButtonId, 0, &TitleLabel, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
		if(ButtonResult != 0)
		{
			m_MapTitlePopupContext.m_pScoreboard = this;

			m_MapTitlePopupContext.m_FontSize = 12.0f;
			const float MaxWidth = 300.0f;
			const float Margin = 5.0f;
			const char *pDescription = GameClient()->m_aMapDescription;
			const float TextWidth = std::min(std::ceil(TextRender()->TextWidth(m_MapTitlePopupContext.m_FontSize, pDescription) + 0.5f), MaxWidth);
			float TextHeight = 0.0f;
			STextSizeProperties TextSizeProps{};
			TextSizeProps.m_pHeight = &TextHeight;
			TextRender()->TextWidth(m_MapTitlePopupContext.m_FontSize, pDescription, -1, TextWidth, 0, TextSizeProps);

			Ui()->DoPopupMenu(&m_MapTitlePopupContext, Ui()->MouseX(), Ui()->MouseY(), TextWidth + Margin * 2, TextHeight + Margin * 2, &m_MapTitlePopupContext, CMapTitlePopupContext::Render);
		}
		if(Ui()->HotItem() == &m_MapTitleButtonId)
		{
			TitleLabel.Draw(ColorRGBA(0.7f, 0.7f, 0.7f, 0.3f), IGraphics::CORNER_ALL, 5.0f);
		}
	}

	SLabelProperties Props;
	Props.m_MaxWidth = TitleLabel.w;
	Props.m_EllipsisAtEnd = true;
	Ui()->DoLabel(&TitleLabel, pTitle, TitleFontSize, Team == TEAM_RED ? TEXTALIGN_ML : TEXTALIGN_MR, Props);
}

void CScoreboard::RenderTitleScore(CUIRect ScoreLabel, int Team, float TitleFontSize)
{
	// map best
	char aScore[128] = "";
	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	const bool TimeScore = GameClient()->m_GameInfo.m_TimeScore;
	const bool Race7 = Client()->IsSixup() && pGameInfoObj && pGameInfoObj->m_GameFlags & protocol7::GAMEFLAG_RACE;
	if(GameClient()->m_ReceivedDDNetPlayerFinishTimes || TimeScore || Race7)
	{
		if(GameClient()->m_MapBestTimeSeconds != FinishTime::UNSET)
		{
			Ui()->RenderTime(ScoreLabel,
				TitleFontSize,
				GameClient()->m_MapBestTimeSeconds,
				GameClient()->m_MapBestTimeSeconds == FinishTime::NOT_FINISHED_MILLIS,
				GameClient()->m_MapBestTimeMillis,
				GameClient()->m_ReceivedDDNetPlayerFinishTimesMillis,
				m_TitleScore, m_TitleScoreMillis, TextRender()->DefaultTextColor());
			return;
		}
	}
	else if(GameClient()->IsTeamPlay()) // normal score
	{
		const CNetObj_GameData *pGameDataObj = GameClient()->m_Snap.m_pGameDataObj;
		if(pGameDataObj)
		{
			str_format(aScore, sizeof(aScore), "%d", Team == TEAM_RED ? pGameDataObj->m_TeamscoreRed : pGameDataObj->m_TeamscoreBlue);
		}
	}
	else
	{
		if(GameClient()->m_Snap.m_SpecInfo.m_Active &&
			GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != SPEC_FREEVIEW &&
			GameClient()->m_Snap.m_apPlayerInfos[GameClient()->m_Snap.m_SpecInfo.m_SpectatorId])
		{
			str_format(aScore, sizeof(aScore), "%d", GameClient()->m_Snap.m_apPlayerInfos[GameClient()->m_Snap.m_SpecInfo.m_SpectatorId]->m_Score);
		}
		else if(GameClient()->m_Snap.m_pLocalInfo)
		{
			str_format(aScore, sizeof(aScore), "%d", GameClient()->m_Snap.m_pLocalInfo->m_Score);
		}
	}

	const float ScoreTextWidth = aScore[0] != '\0' ? TextRender()->TextWidth(TitleFontSize, aScore, -1, -1.0f, 0) : 0.0f;
	if(ScoreTextWidth != 0.0f)
	{
		Ui()->DoLabel(&ScoreLabel, aScore, TitleFontSize, Team == TEAM_RED ? TEXTALIGN_MR : TEXTALIGN_ML);
	}
}

void CScoreboard::RenderTitleBar(CUIRect TitleBar, int Team, const char *pTitle)
{
	dbg_assert(Team == TEAM_RED || Team == TEAM_BLUE, "Team invalid");

	const float TitleFontSize = 20.0f;
	const float ScoreTextWidth = TextRender()->TextWidth(TitleFontSize, "00:00:00");
	const float TitleTextWidth = TextRender()->TextWidth(TitleFontSize, pTitle);

	TitleBar.VMargin(MARGIN, &TitleBar);
	CUIRect TitleLabel, ScoreLabel;
	if(Team == TEAM_RED)
	{
		TitleBar.VSplitRight(ScoreTextWidth, &TitleLabel, &ScoreLabel);
		TitleLabel.VSplitRight(5.0f, &TitleLabel, nullptr);
		TitleLabel.VSplitLeft(std::min(TitleTextWidth + 2.0f, TitleLabel.w), &TitleLabel, nullptr);
	}
	else
	{
		TitleBar.VSplitLeft(ScoreTextWidth, &ScoreLabel, &TitleLabel);
		TitleLabel.VSplitLeft(5.0f, nullptr, &TitleLabel);
		TitleLabel.VSplitRight(std::min(TitleTextWidth + 2.0f, TitleLabel.w), nullptr, &TitleLabel);
	}

	RenderTitle(TitleLabel, Team, pTitle, TitleFontSize);
	RenderTitleScore(ScoreLabel, Team, TitleFontSize);
}

void CScoreboard::RenderMcStatusButton(CUIRect Scoreboard)
{
	// MClient: quick way to run the server's "status" rcon command (dumps every connected
	// player's id/addr/name/kog_id/client/secure/flags/dnsbl into F2) without typing it by hand -
	// only relevant to, and only shown to, rcon-authed moderators. Placed just above the
	// scoreboard panel, same interaction gating (m_MouseUnlocked) as the player rows below it.
	if(!m_MouseUnlocked || !Client()->RconAuthed())
		return;

	const float ButtonWidth = 60.0f;
	const float ButtonHeight = 18.0f;
	CUIRect StatusButton = {Scoreboard.x, Scoreboard.y - ButtonHeight - 4.0f, ButtonWidth, ButtonHeight};
	if(Ui()->DoButton_PopupMenu(&m_McStatusButton, Localize("Status"), &StatusButton, 12.0f, TEXTALIGN_MC, 0.0f, false, true))
	{
		Client()->Rcon("status");
		m_McStatusUnlocked = true; // MClient: arms "Copy GC" until it's used once
	}
}

void CScoreboard::RenderGoals(CUIRect Goals)
{
	Goals.Draw(McTheme::HudPanel(0.5f), IGraphics::CORNER_ALL, 7.5f);
	Goals.VMargin(5.0f, &Goals);

	const float FontSize = 10.0f;
	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	char aBuf[64];

	if(pGameInfoObj->m_ScoreLimit)
	{
		str_format(aBuf, sizeof(aBuf), "%s: %d", Localize("Score limit"), pGameInfoObj->m_ScoreLimit);
		Ui()->DoLabel(&Goals, aBuf, FontSize, TEXTALIGN_ML);
	}

	if(pGameInfoObj->m_TimeLimit)
	{
		str_format(aBuf, sizeof(aBuf), Localize("Time limit: %d min"), pGameInfoObj->m_TimeLimit);
		Ui()->DoLabel(&Goals, aBuf, FontSize, TEXTALIGN_MC);
	}

	if(pGameInfoObj->m_RoundNum && pGameInfoObj->m_RoundCurrent)
	{
		str_format(aBuf, sizeof(aBuf), Localize("Round %d/%d"), pGameInfoObj->m_RoundCurrent, pGameInfoObj->m_RoundNum);
		Ui()->DoLabel(&Goals, aBuf, FontSize, TEXTALIGN_MR);
	}
}

void CScoreboard::RenderSpectators(CUIRect Spectators)
{
	Spectators.Draw(McTheme::HudPanel(0.5f), IGraphics::CORNER_ALL, 7.5f);
	constexpr float SpectatorCut = 5.0f;
	Spectators.Margin(SpectatorCut, &Spectators);

	CTextCursor Cursor;
	Cursor.SetPosition(Spectators.TopLeft());
	Cursor.m_FontSize = 11.0f;
	Cursor.m_LineWidth = Spectators.w;
	Cursor.m_MaxLines = round_truncate(Spectators.h / Cursor.m_FontSize);

	int RemainingSpectators = 0;
	for(const CNetObj_PlayerInfo *pInfo : GameClient()->m_Snap.m_apInfoByName)
	{
		if(!pInfo || pInfo->m_Team != TEAM_SPECTATORS)
			continue;
		++RemainingSpectators;
	}

	TextRender()->TextEx(&Cursor, Localize("Spectators"));

	if(RemainingSpectators > 0)
	{
		TextRender()->TextEx(&Cursor, ": ");
	}

	bool CommaNeeded = false;
	for(const CNetObj_PlayerInfo *pInfo : GameClient()->m_Snap.m_apInfoByName)
	{
		if(!pInfo || pInfo->m_Team != TEAM_SPECTATORS)
			continue;

		if(CommaNeeded)
		{
			TextRender()->TextEx(&Cursor, ", ");
		}

		if(Cursor.m_LineCount == Cursor.m_MaxLines && RemainingSpectators >= 2)
		{
			// This is less expensive than checking with a separate invisible
			// text cursor though we waste some space at the end of the line.
			char aRemaining[64];
			str_format(aRemaining, sizeof(aRemaining), Localize("%d others…", "Spectators"), RemainingSpectators);
			TextRender()->TextEx(&Cursor, aRemaining);
			break;
		}

		CUIRect SpectatorRect, SpectatorRectLineBreak;
		float Margin = 1.0f;
		SpectatorRect.x = Cursor.m_X - Margin;
		SpectatorRect.y = Cursor.m_Y;

		if(g_Config.m_ClShowIds)
		{
			char aClientId[16];
			GameClient()->FormatClientId(pInfo->m_ClientId, aClientId, EClientIdFormat::NO_INDENT);
			TextRender()->TextEx(&Cursor, aClientId);
		}

		const CGameClient::CClientData &ClientData = GameClient()->m_aClients[pInfo->m_ClientId];
		{
			const char *pClanName = ClientData.m_aClan;
			if(pClanName[0] != '\0')
			{
				if(GameClient()->m_aLocalIds[g_Config.m_ClDummy] >= 0 && str_comp(pClanName, GameClient()->m_aClients[GameClient()->m_aLocalIds[g_Config.m_ClDummy]].m_aClan) == 0)
				{
					TextRender()->TextColor(color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClSameClanColor)));
				}
				else
				{
					TextRender()->TextColor(ColorRGBA(0.7f, 0.7f, 0.7f));
				}

				TextRender()->TextEx(&Cursor, pClanName);
				TextRender()->TextEx(&Cursor, " ");

				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
		}

		if(GameClient()->m_aClients[pInfo->m_ClientId].m_AuthLevel)
		{
			TextRender()->TextColor(color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClAuthedPlayerColor)));
		}

		TextRender()->TextEx(&Cursor, GameClient()->m_aClients[pInfo->m_ClientId].m_aName);
		TextRender()->TextColor(TextRender()->DefaultTextColor());

		CommaNeeded = true;
		--RemainingSpectators;

		bool LineBreakDetected = false;
		SpectatorRect.h = Cursor.m_FontSize;

		// detect line breaks
		if(Cursor.m_Y != SpectatorRect.y)
		{
			LineBreakDetected = true;
			SpectatorRectLineBreak.x = Spectators.x - SpectatorCut;
			SpectatorRectLineBreak.y = Cursor.m_Y;
			SpectatorRectLineBreak.h = Cursor.m_FontSize;
			SpectatorRectLineBreak.w = Cursor.m_X - Spectators.x + SpectatorCut + 2 * Margin;

			SpectatorRect.w = Spectators.x + Spectators.w + SpectatorCut - SpectatorRect.x;
		}
		else
		{
			SpectatorRect.w = Cursor.m_X - SpectatorRect.x + 2 * Margin;
		}

		if(m_MouseUnlocked)
		{
			int ButtonResult = Ui()->DoButtonLogic(&m_aPlayers[pInfo->m_ClientId].m_PlayerButtonId, 0, &SpectatorRect, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);

			if(LineBreakDetected && ButtonResult == 0)
			{
				ButtonResult = Ui()->DoButtonLogic(&m_aPlayers[pInfo->m_ClientId].m_SpectatorSecondLineButtonId, 0, &SpectatorRectLineBreak, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
			}
			if(ButtonResult != 0)
			{
				m_ScoreboardPopupContext.m_pScoreboard = this;
				m_ScoreboardPopupContext.m_ClientId = pInfo->m_ClientId;
				m_ScoreboardPopupContext.m_IsLocal = GameClient()->m_aLocalIds[0] == pInfo->m_ClientId ||
								     (Client()->DummyConnected() && GameClient()->m_aLocalIds[1] == pInfo->m_ClientId);
				m_ScoreboardPopupContext.m_IsSpectating = true;
				m_ScoreboardPopupContext.m_McAdminDialog = EMcAdminDialog::NONE; // MClient
				m_ScoreboardPopupContext.m_McBanDurationMode = 0;
				m_ScoreboardPopupContext.m_McBanDurationValue = 10;
				m_ScoreboardPopupContext.m_McReasonSelected = -1;
				m_ScoreboardPopupContext.m_McChatHistorySelected = -1;
				m_ScoreboardPopupContext.m_McChatHistoryFlaggedOnly = false;

				// MClient: extra room below the normal actions for Chat History (always, for any
				// other player) and RCON quick-moderation (only when logged into rcon).
				const bool McShowExtra = !m_ScoreboardPopupContext.m_IsLocal;
				const float McWidth = McShowExtra ? 260.0f : 110.0f;
				const float McHeight = (m_ScoreboardPopupContext.m_IsLocal ? 30.0f : 60.0f) + (McShowExtra ? 250.0f : 0.0f); // MClient/TClient: +50 over the base budget for the "Whois" and "War" rows
				Ui()->DoPopupMenu(&m_ScoreboardPopupContext, Ui()->MouseX(), Ui()->MouseY(), McWidth,
					McHeight, &m_ScoreboardPopupContext, CScoreboardPopupContext::Render);
			}

			if(Ui()->HotItem() == &m_aPlayers[pInfo->m_ClientId].m_PlayerButtonId ||
				Ui()->HotItem() == &m_aPlayers[pInfo->m_ClientId].m_SpectatorSecondLineButtonId ||
				(Ui()->IsPopupOpen(&m_ScoreboardPopupContext) && m_ScoreboardPopupContext.m_ClientId == pInfo->m_ClientId))
			{
				if(!LineBreakDetected)
				{
					SpectatorRect.Draw(TextRender()->DefaultTextSelectionColor(), IGraphics::CORNER_ALL, 2.5f);
				}
				else
				{
					SpectatorRect.Draw(TextRender()->DefaultTextSelectionColor(), IGraphics::CORNER_L, 2.5f);
					SpectatorRectLineBreak.Draw(TextRender()->DefaultTextSelectionColor(), IGraphics::CORNER_R, 2.5f);
				}
			}
		}
	}
}

void CScoreboard::RenderScoreboard(CUIRect Scoreboard, int Team, int CountStart, int CountEnd, CScoreboardRenderState &State)
{
	dbg_assert(Team == TEAM_RED || Team == TEAM_BLUE, "Team invalid");

	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	const CNetObj_GameData *pGameDataObj = GameClient()->m_Snap.m_pGameDataObj;
	const bool TimeScore = GameClient()->m_GameInfo.m_TimeScore;
	const bool MillisecondScore = GameClient()->m_ReceivedDDNetPlayerFinishTimes;
	const bool TrueMilliseconds = GameClient()->m_ReceivedDDNetPlayerFinishTimesMillis;
	const int NumPlayers = CountEnd - CountStart;
	const bool LowScoreboardWidth = Scoreboard.w < 350.0f;

	bool Race7 = Client()->IsSixup() && pGameInfoObj && pGameInfoObj->m_GameFlags & protocol7::GAMEFLAG_RACE;

	const bool UseTime = Race7 || TimeScore || MillisecondScore;

	// calculate measurements
	float LineHeight;
	float TeeSizeMod;
	float Spacing;
	float RoundRadius;
	float FontSize;
	if(NumPlayers <= 8)
	{
		LineHeight = 30.0f;
		TeeSizeMod = 0.5f;
		Spacing = 8.0f;
		RoundRadius = 5.0f;
		FontSize = 12.0f;
	}
	else if(NumPlayers <= 12)
	{
		LineHeight = 25.0f;
		TeeSizeMod = 0.45f;
		Spacing = 2.5f;
		RoundRadius = 5.0f;
		FontSize = 12.0f;
	}
	else if(NumPlayers <= 16)
	{
		LineHeight = 20.0f;
		TeeSizeMod = 0.4f;
		Spacing = 0.0f;
		RoundRadius = 2.5f;
		FontSize = 12.0f;
	}
	else if(NumPlayers <= 24)
	{
		LineHeight = 13.5f;
		TeeSizeMod = 0.3f;
		Spacing = 0.0f;
		RoundRadius = 2.5f;
		FontSize = 10.0f;
	}
	else if(NumPlayers <= 32)
	{
		LineHeight = 10.0f;
		TeeSizeMod = 0.2f;
		Spacing = 0.0f;
		RoundRadius = 2.5f;
		FontSize = 8.0f;
	}
	else if(LowScoreboardWidth)
	{
		LineHeight = 7.5f;
		TeeSizeMod = 0.125f;
		Spacing = 0.0f;
		RoundRadius = 1.0f;
		FontSize = 7.0f;
	}
	else
	{
		LineHeight = 5.0f;
		TeeSizeMod = 0.1f;
		Spacing = 0.0f;
		RoundRadius = 1.0f;
		FontSize = 5.0f;
	}

	const float ScoreOffset = Scoreboard.x + MARGIN;
	const float ScoreLength = TextRender()->TextWidth(FontSize, UseTime ? "00:00:00" : "99999");
	const float TeeOffset = ScoreOffset + ScoreLength + MARGIN;
	const float TeeLength = 60.0f * TeeSizeMod;
	const float NameOffset = TeeOffset + TeeLength;
	const float NameLength = (LowScoreboardWidth ? 90.0f : 150.0f) - TeeLength;
	const float CountryLength = (LineHeight - Spacing - TeeSizeMod * 5.0f) * 2.0f;
	const float PingLength = 27.5f;
	const float PingOffset = Scoreboard.x + Scoreboard.w - PingLength - MARGIN;
	const float CountryOffset = PingOffset - CountryLength;
	const float ClanOffset = NameOffset + NameLength + 2.5f;
	const float ClanLength = CountryOffset - ClanOffset - 2.5f;

	// render headlines
	const float HeadlineFontsize = 11.0f;
	CUIRect Headline;
	Scoreboard.HSplitTop(HeadlineFontsize * 2.0f, &Headline, &Scoreboard);
	const float HeadlineY = Headline.y + Headline.h / 2.0f - HeadlineFontsize / 2.0f;
	const ColorRGBA HeadlineColor = TextRender()->DefaultTextColor();
	m_HeadlineScore.Update(TextRender(), UseTime ? Localize("Time") : Localize("Score"), HeadlineFontsize);
	m_HeadlineName.Update(TextRender(), Localize("Name"), HeadlineFontsize);
	m_HeadlineClan.Update(TextRender(), Localize("Clan"), HeadlineFontsize);
	m_HeadlinePing.Update(TextRender(), Localize("Ping"), HeadlineFontsize);
	m_HeadlineScore.Render(TextRender(), vec2(ScoreOffset + ScoreLength - m_HeadlineScore.Width(), HeadlineY), HeadlineColor);
	m_HeadlineName.Render(TextRender(), vec2(NameOffset, HeadlineY), HeadlineColor);
	m_HeadlineClan.Render(TextRender(), vec2(ClanOffset + (ClanLength - m_HeadlineClan.Width()) / 2.0f, HeadlineY), HeadlineColor);
	m_HeadlinePing.Render(TextRender(), vec2(PingOffset + PingLength - m_HeadlinePing.Width(), HeadlineY), HeadlineColor);

	// render player entries
	int CountRendered = 0;
	int PrevDDTeam = -1;
	int &CurrentDDTeamSize = State.m_CurrentDDTeamSize;

	char aBuf[64];
	int MaxTeamSize = Config()->m_SvMaxTeamSize;

	for(int RenderDead = 0; RenderDead < 2; RenderDead++)
	{
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			// make sure that we render the correct team
			const CNetObj_PlayerInfo *pInfo = GameClient()->m_Snap.m_apInfoByDDTeamScore[i];
			if(!pInfo || pInfo->m_Team != Team)
				continue;
			bool IsDead = Client()->m_TranslationContext.m_aClients[pInfo->m_ClientId].m_PlayerFlags7 & protocol7::PLAYERFLAG_DEAD;
			if(!RenderDead && IsDead)
				continue;
			if(RenderDead && !IsDead)
				continue;
			if(CountRendered++ < CountStart)
				continue;

			int DDTeam = GameClient()->m_Teams.Team(pInfo->m_ClientId);
			int NextDDTeam = 0;

			ColorRGBA TextColor = TextRender()->DefaultTextColor();
			TextColor.a = RenderDead ? 0.5f : 1.0f;
			TextRender()->TextColor(TextColor);

			for(int j = i + 1; j < MAX_CLIENTS; j++)
			{
				const CNetObj_PlayerInfo *pInfoNext = GameClient()->m_Snap.m_apInfoByDDTeamScore[j];
				if(!pInfoNext || pInfoNext->m_Team != Team)
					continue;

				NextDDTeam = GameClient()->m_Teams.Team(pInfoNext->m_ClientId);
				break;
			}

			if(PrevDDTeam == -1)
			{
				for(int j = i - 1; j >= 0; j--)
				{
					const CNetObj_PlayerInfo *pInfoPrev = GameClient()->m_Snap.m_apInfoByDDTeamScore[j];
					if(!pInfoPrev || pInfoPrev->m_Team != Team)
						continue;

					PrevDDTeam = GameClient()->m_Teams.Team(pInfoPrev->m_ClientId);
					break;
				}
			}

			CUIRect RowAndSpacing, Row;
			Scoreboard.HSplitTop(LineHeight + Spacing, &RowAndSpacing, &Scoreboard);
			RowAndSpacing.HSplitTop(LineHeight, &Row, nullptr);

			// team background
			if(DDTeam != TEAM_FLOCK)
			{
				const ColorRGBA Color = GameClient()->GetDDTeamColor(DDTeam).WithAlpha(0.5f);
				int TeamRectCorners = 0;
				if(PrevDDTeam != DDTeam)
				{
					TeamRectCorners |= IGraphics::CORNER_T;
					State.m_TeamStartX = Row.x;
					State.m_TeamStartY = Row.y;
				}
				if(NextDDTeam != DDTeam)
					TeamRectCorners |= IGraphics::CORNER_B;
				RowAndSpacing.Draw(Color, TeamRectCorners, RoundRadius);

				CurrentDDTeamSize++;

				if(NextDDTeam != DDTeam)
				{
					const float TeamFontSize = FontSize / 1.5f;

					if(NumPlayers > 8)
					{
						if(DDTeam == GameClient()->m_Teams.TeamSuper())
							str_copy(aBuf, Localize("Super"));
						else if(CurrentDDTeamSize <= 1)
							str_format(aBuf, sizeof(aBuf), "%d", DDTeam);
						else
							str_format(aBuf, sizeof(aBuf), Localize("%d\n(%d/%d)", "Team and size"), DDTeam, CurrentDDTeamSize, MaxTeamSize);
						TextRender()->Text(State.m_TeamStartX, std::max(State.m_TeamStartY + Row.h / 2.0f - TeamFontSize, State.m_TeamStartY + 1.5f /* padding top */), TeamFontSize, aBuf);
					}
					else
					{
						if(DDTeam == GameClient()->m_Teams.TeamSuper())
							str_copy(aBuf, Localize("Super"));
						else if(CurrentDDTeamSize > 1)
							str_format(aBuf, sizeof(aBuf), Localize("Team %d (%d/%d)"), DDTeam, CurrentDDTeamSize, MaxTeamSize);
						else
							str_format(aBuf, sizeof(aBuf), Localize("Team %d"), DDTeam);
						TextRender()->Text(Row.x + Row.w / 2.0f - TextRender()->TextWidth(TeamFontSize, aBuf) / 2.0f + 5.0f, Row.y + Row.h, TeamFontSize, aBuf);
					}

					CurrentDDTeamSize = 0;
				}
			}
			PrevDDTeam = DDTeam;

			// background so it's easy to find the local player or the followed one in spectator mode
			if((!GameClient()->m_Snap.m_SpecInfo.m_Active && pInfo->m_Local) ||
				(GameClient()->m_Snap.m_SpecInfo.m_SpectatorId == SPEC_FREEVIEW && pInfo->m_Local) ||
				(GameClient()->m_Snap.m_SpecInfo.m_Active && pInfo->m_ClientId == GameClient()->m_Snap.m_SpecInfo.m_SpectatorId))
			{
				Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f), IGraphics::CORNER_ALL, RoundRadius);
			}

			const CGameClient::CClientData &ClientData = GameClient()->m_aClients[pInfo->m_ClientId];
			CPlayerElement &Player = m_aPlayers[pInfo->m_ClientId];

			if(m_MouseUnlocked)
			{
				const int ButtonResult = Ui()->DoButtonLogic(&Player.m_PlayerButtonId, 0, &Row, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
				if(ButtonResult != 0)
				{
					m_ScoreboardPopupContext.m_pScoreboard = this;
					m_ScoreboardPopupContext.m_ClientId = pInfo->m_ClientId;
					m_ScoreboardPopupContext.m_IsLocal = GameClient()->m_aLocalIds[0] == pInfo->m_ClientId ||
									     (Client()->DummyConnected() && GameClient()->m_aLocalIds[1] == pInfo->m_ClientId);
					m_ScoreboardPopupContext.m_IsSpectating = false;
					m_ScoreboardPopupContext.m_McAdminDialog = EMcAdminDialog::NONE; // MClient
					m_ScoreboardPopupContext.m_McBanDurationMode = 0;
					m_ScoreboardPopupContext.m_McBanDurationValue = 10;
					m_ScoreboardPopupContext.m_McReasonSelected = -1;
					m_ScoreboardPopupContext.m_McChatHistorySelected = -1;
					m_ScoreboardPopupContext.m_McChatHistoryFlaggedOnly = false;

					// MClient: extra room below the normal actions for Chat History (always, for
					// any other player) and RCON quick-moderation (only when logged into rcon).
					const bool McShowExtra = !m_ScoreboardPopupContext.m_IsLocal;
					const float McWidth = McShowExtra ? 260.0f : 110.0f;
					const float McHeight = (m_ScoreboardPopupContext.m_IsLocal ? 58.5f : 87.5f) + (McShowExtra ? 250.0f : 0.0f); // MClient/TClient: +50 over the base budget for the "Whois" and "War" rows
					Ui()->DoPopupMenu(&m_ScoreboardPopupContext, Ui()->MouseX(), Ui()->MouseY(), McWidth,
						McHeight, &m_ScoreboardPopupContext, CScoreboardPopupContext::Render);
				}

				if(Ui()->HotItem() == &Player.m_PlayerButtonId ||
					(Ui()->IsPopupOpen(&m_ScoreboardPopupContext) && m_ScoreboardPopupContext.m_ClientId == pInfo->m_ClientId))
				{
					Row.Draw(ColorRGBA(0.7f, 0.7f, 0.7f, 0.7f), IGraphics::CORNER_ALL, RoundRadius);
				}
			}

			// score
			CUIRect ScorePosition;
			ScorePosition.x = ScoreOffset;
			ScorePosition.w = ScoreLength;
			ScorePosition.y = Row.y;
			ScorePosition.h = Row.h;

			if(Race7)
			{
				Ui()->RenderTime(ScorePosition, FontSize, pInfo->m_Score / 1000, pInfo->m_Score == protocol7::FinishTime::NOT_FINISHED, pInfo->m_Score % 1000, true,
					Player.m_Score, Player.m_ScoreMillis, TextColor);
			}
			else if(MillisecondScore)
			{
				Ui()->RenderTime(ScorePosition, FontSize, ClientData.m_FinishTimeSeconds, ClientData.m_FinishTimeSeconds == FinishTime::NOT_FINISHED_MILLIS, ClientData.m_FinishTimeMillis, TrueMilliseconds,
					Player.m_Score, Player.m_ScoreMillis, TextColor);
			}
			else if(TimeScore)
			{
				Ui()->RenderTime(ScorePosition, FontSize, pInfo->m_Score, pInfo->m_Score == FinishTime::NOT_FINISHED_TIMESCORE, -1, false,
					Player.m_Score, Player.m_ScoreMillis, TextColor);
			}
			else
			{
				str_format(aBuf, sizeof(aBuf), "%d", std::clamp(pInfo->m_Score, -999, 99999));
				Player.m_Score.Update(TextRender(), aBuf, FontSize);
				Player.m_Score.Render(TextRender(), vec2(ScoreOffset + ScoreLength - Player.m_Score.Width(), ScorePosition.y + (Row.h - FontSize) / 2.0f), TextColor);
			}

			// CTF flag
			if(pGameInfoObj && (pGameInfoObj->m_GameFlags & GAMEFLAG_FLAGS) &&
				pGameDataObj && (pGameDataObj->m_FlagCarrierRed == pInfo->m_ClientId || pGameDataObj->m_FlagCarrierBlue == pInfo->m_ClientId))
			{
				Graphics()->TextureSet(pGameDataObj->m_FlagCarrierBlue == pInfo->m_ClientId ? GameClient()->m_GameSkin.m_SpriteFlagBlue : GameClient()->m_GameSkin.m_SpriteFlagRed);
				Graphics()->QuadsBegin();
				Graphics()->QuadsSetSubset(1.0f, 0.0f, 0.0f, 1.0f);
				IGraphics::CQuadItem QuadItem(TeeOffset, Row.y - 2.5f - Spacing / 2.0f, Row.h / 2.0f, Row.h);
				Graphics()->QuadsDrawTL(&QuadItem, 1);
				Graphics()->QuadsEnd();
			}

			// skin
			if(RenderDead)
			{
				Graphics()->TextureSet(m_DeadTeeTexture);
				Graphics()->QuadsBegin();
				if(GameClient()->IsTeamPlay())
				{
					Graphics()->SetColor(GameClient()->m_Skins7.GetTeamColor(true, 0, GameClient()->m_aClients[pInfo->m_ClientId].m_Team, protocol7::SKINPART_BODY));
				}
				CTeeRenderInfo TeeInfo = GameClient()->m_aClients[pInfo->m_ClientId].m_RenderInfo;
				TeeInfo.m_Size *= TeeSizeMod;
				IGraphics::CQuadItem QuadItem(TeeOffset, Row.y, TeeInfo.m_Size, TeeInfo.m_Size);
				Graphics()->QuadsDrawTL(&QuadItem, 1);
				Graphics()->QuadsEnd();
			}
			else
			{
				CTeeRenderInfo TeeInfo = ClientData.m_RenderInfo;
				TeeInfo.m_Size *= TeeSizeMod;
				vec2 OffsetToMid;
				CRenderTools::GetRenderTeeOffsetToRenderedTee(CAnimState::GetIdle(), &TeeInfo, OffsetToMid);
				const vec2 TeeRenderPos = vec2(TeeOffset + TeeLength / 2, Row.y + Row.h / 2.0f + OffsetToMid.y);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &TeeInfo, EMOTE_NORMAL, vec2(1.0f, 0.0f), TeeRenderPos);

				if(m_MouseUnlocked)
				{
					const CUIRect SkinRect = {TeeOffset, Row.y, TeeLength, Row.h};
					GameClient()->m_Tooltips.DoToolTip(&m_aPlayers[pInfo->m_ClientId].m_PlayerButtonId, &SkinRect, ClientData.m_aSkinName);
				}
			}

			const float TextY = Row.y + (Row.h - FontSize) / 2.0f;

			// name
			{
				if(g_Config.m_ClShowIds)
				{
					char aClientId[16];
					GameClient()->FormatClientId(pInfo->m_ClientId, aClientId, EClientIdFormat::INDENT_AUTO);
					str_copy(aBuf, aClientId);
					str_append(aBuf, ClientData.m_aName);
				}
				else
				{
					str_copy(aBuf, ClientData.m_aName);
				}
				Player.m_Name.Update(TextRender(), aBuf, FontSize, NameLength, TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END);

				ColorRGBA NameColor = TextColor;
				// TClient: war list color (see CWarList) - shown unless this row also gets the
				// moderator badge below, which takes priority since that's this client's main
				// purpose.
				if(g_Config.m_TcWarList && g_Config.m_TcWarListScoreboard && GameClient()->m_WarList.GetAnyWar(pInfo->m_ClientId))
					NameColor = GameClient()->m_WarList.GetPriorityColor(pInfo->m_ClientId);
				float McModIconWidth = 0.0f;
				// MClient: some servers' custom moderator systems (e.g. this KoG server's
				// "Moderator authentication successful" flow) don't set DDNet's own
				// m_AuthLevel snapshot field, so it never shows a badge on your own row even
				// though you're genuinely rcon-authed - fall back to the client's own local
				// knowledge of its rcon status for its own row specifically.
				const bool McIsLocalRow = GameClient()->m_aLocalIds[0] == pInfo->m_ClientId ||
							  (Client()->DummyConnected() && GameClient()->m_aLocalIds[1] == pInfo->m_ClientId);
				// McIsKnownMod: the badge on OTHER players' rows, driven by the mc_mod_kogids
				// allowlist matched against their KogID from the last "status" reply (see
				// McCaptureStatusLine) - the only way another moderator's badge can show up on
				// your client at all, since this server never broadcasts real auth state.
				const bool McShowModIcon = ClientData.m_AuthLevel || (McIsLocalRow && Client()->RconAuthed()) || McIsKnownMod(pInfo->m_ClientId, ClientData.m_aName);
				if(McShowModIcon)
				{
					NameColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClAuthedPlayerColor));

					// MClient: small moderator badge left of the name, for any rcon-authed player
					// (including the local one), same idea as Discord's moderator role icon.
					TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
					TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING);
					Player.m_McModIcon.Update(TextRender(), FontIcon::USER_SHIELD, FontSize * 0.85f);
					TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
					TextRender()->SetRenderFlags(0);
					Player.m_McModIcon.Render(TextRender(), vec2(NameOffset, TextY), NameColor);
					McModIconWidth = Player.m_McModIcon.Width() + FontSize * 0.35f;
				}

				float FriendIconWidth = 0.0f;
				if(ClientData.m_Friend)
				{
					const ColorRGBA FriendColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClMessageFriendColor));
					TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
					TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING);
					Player.m_FriendIcon.Update(TextRender(), FontIcon::HEART, FontSize * 0.75f);
					TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
					TextRender()->SetRenderFlags(0);
					Player.m_FriendIcon.Render(TextRender(), vec2(NameOffset + McModIconWidth, TextY), FriendColor);
					FriendIconWidth = Player.m_FriendIcon.Width() + FontSize * 0.35f;
				}

				float McBanIconWidth = 0.0f;
				float McDupeIconWidth = 0.0f;
				if(McDuplicateKogId(pInfo->m_ClientId, ClientData.m_aName))
				{
					// MClient: same KogID as another connected player - possible account sharing.
					// Orange to stay visually distinct from the mod badge's authed color and the
					// ban icon's red.
					const ColorRGBA DupeColor = ColorRGBA(1.0f, 0.65f, 0.0f, 1.0f);
					TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
					TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING);
					Player.m_McDupeIcon.Update(TextRender(), FontIcon::TRIANGLE_EXCLAMATION, FontSize * 0.75f);
					TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
					TextRender()->SetRenderFlags(0);
					Player.m_McDupeIcon.Render(TextRender(), vec2(NameOffset + McModIconWidth + FriendIconWidth + McBanIconWidth, TextY), DupeColor);
					McDupeIconWidth = Player.m_McDupeIcon.Width() + FontSize * 0.35f;
				}
				float McOnlineIconWidth = 0.0f;
				if(GameClient()->m_McOnlinePresence.IsPlayerOnline(ClientData.m_aName))
				{
					const ColorRGBA McColor = McTheme::ACCENT;
					Player.m_McOnlineIcon.Update(TextRender(), "[M]", FontSize * 0.78f);
					Player.m_McOnlineIcon.Render(TextRender(), vec2(NameOffset + McModIconWidth + FriendIconWidth + McBanIconWidth + McDupeIconWidth, TextY + FontSize * 0.1f), McColor);
					McOnlineIconWidth = Player.m_McOnlineIcon.Width() + FontSize * 0.28f;
				}
				Player.m_Name.Render(TextRender(), vec2(NameOffset + McModIconWidth + FriendIconWidth + McBanIconWidth + McDupeIconWidth + McOnlineIconWidth, TextY), NameColor);

				// ready / watching
				if(Client()->IsSixup() && Client()->m_TranslationContext.m_aClients[pInfo->m_ClientId].m_PlayerFlags7 & protocol7::PLAYERFLAG_READY)
				{
					Player.m_ReadyMark.Update(TextRender(), "✓", FontSize);
					Player.m_ReadyMark.Render(TextRender(), vec2(NameOffset + Player.m_Name.Width(), TextY), ColorRGBA(0.1f, 1.0f, 0.1f, TextColor.a));
				}
			}

			// clan
			{
				ColorRGBA ClanColor = TextColor;
				if(GameClient()->m_aLocalIds[g_Config.m_ClDummy] >= 0 && str_comp(ClientData.m_aClan, GameClient()->m_aClients[GameClient()->m_aLocalIds[g_Config.m_ClDummy]].m_aClan) == 0)
				{
					ClanColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClSameClanColor));
				}
				Player.m_Clan.Update(TextRender(), ClientData.m_aClan, FontSize, ClanLength, TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END);
				Player.m_Clan.Render(TextRender(), vec2(ClanOffset + (ClanLength - std::min(Player.m_Clan.Width(), ClanLength)) / 2.0f, TextY), ClanColor);
			}

			// country flag
			GameClient()->m_CountryFlags.Render(ClientData.m_Country, ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f),
				CountryOffset, Row.y + (Spacing + TeeSizeMod * 5.0f) / 2.0f, CountryLength, Row.h - Spacing - TeeSizeMod * 5.0f);

			// ping
			ColorRGBA PingColor = TextRender()->DefaultTextColor();
			if(g_Config.m_ClEnablePingColor)
			{
				PingColor = color_cast<ColorRGBA>(ColorHSLA((300.0f - std::clamp(pInfo->m_Latency, 0, 300)) / 1000.0f, 1.0f, 0.5f));
			}
			str_format(aBuf, sizeof(aBuf), "%d", std::clamp(pInfo->m_Latency, 0, 999));
			Player.m_Ping.Update(TextRender(), aBuf, FontSize);
			Player.m_Ping.Render(TextRender(), vec2(PingOffset + PingLength - Player.m_Ping.Width(), TextY), PingColor);
			TextRender()->TextColor(TextRender()->DefaultTextColor());

			if(CountRendered == CountEnd)
				break;
		}
		if(CountRendered == CountEnd)
			break;
	}
}

void CScoreboard::RenderRecordingNotification(float x)
{
	char aBuf[512] = "";

	const auto &&AppendRecorderInfo = [&](int Recorder, const char *pName) {
		if(GameClient()->DemoRecorder(Recorder)->IsRecording())
		{
			char aTime[32];
			str_time((int64_t)GameClient()->DemoRecorder(Recorder)->Length() * 100, ETimeFormat::HOURS, aTime, sizeof(aTime));
			str_append(aBuf, pName);
			str_append(aBuf, " ");
			str_append(aBuf, aTime);
			str_append(aBuf, "  ");
		}
	};

	AppendRecorderInfo(RECORDER_MANUAL, Localize("Manual"));
	AppendRecorderInfo(RECORDER_RACE, Localize("Race"));
	AppendRecorderInfo(RECORDER_AUTO, Localize("Auto"));
	AppendRecorderInfo(RECORDER_REPLAYS, Localize("Replay"));

	if(aBuf[0] == '\0')
		return;

	const float FontSize = 10.0f;

	CUIRect Rect = {x, 0.0f, TextRender()->TextWidth(FontSize, aBuf) + 30.0f, 25.0f};
	Rect.Draw(McTheme::HudPanel(0.4f), IGraphics::CORNER_B, 7.5f);
	Rect.VSplitLeft(10.0f, nullptr, &Rect);
	Rect.VSplitRight(5.0f, &Rect, nullptr);

	CUIRect Circle;
	Rect.VSplitLeft(10.0f, &Circle, &Rect);
	Circle.HMargin((Circle.h - Circle.w) / 2.0f, &Circle);
	Circle.Draw(ColorRGBA(1.0f, 0.0f, 0.0f, 1.0f), IGraphics::CORNER_ALL, Circle.h / 2.0f);

	Rect.VSplitLeft(5.0f, nullptr, &Rect);
	Ui()->DoLabel(&Rect, aBuf, FontSize, TEXTALIGN_ML);
}

void CScoreboard::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	// MClient: keep the "status" data (mod badges, ban gavel, duplicate-KogID alert) fresh on its
	if(!IsActive())
	{
		// lock mouse if scoreboard was opened by being dead or game pause
		if(m_MouseUnlocked)
		{
			LockMouse();
		}
		return;
	}

	if(!GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive())
	{
		Ui()->StartCheck();
		Ui()->Update();
	}

	// if the score board is active, then we should clear the motd message as well
	if(GameClient()->m_Motd.IsActive())
		GameClient()->m_Motd.Clear();

	const CUIRect Screen = *Ui()->Screen();
	Ui()->MapScreen();

	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	const bool Teams = GameClient()->IsTeamPlay();
	const auto &aTeamSize = GameClient()->m_Snap.m_aTeamSize;
	const int NumPlayers = Teams ? std::max(aTeamSize[TEAM_RED], aTeamSize[TEAM_BLUE]) : aTeamSize[TEAM_RED];

	const float ScoreboardSmallWidth = 375.0f + 10.0f;
	const float ScoreboardWidth = !Teams && NumPlayers <= 16 ? ScoreboardSmallWidth : 750.0f;
	const float TitleHeight = 30.0f;

	CUIRect Scoreboard = {(Screen.w - ScoreboardWidth) / 2.0f, 75.0f, ScoreboardWidth, 355.0f + TitleHeight};
	const CUIRect ScoreboardOuter = Scoreboard; // MClient: Scoreboard gets HSplitTop'd below, keep the original for RenderMcStatusButton
	CScoreboardRenderState RenderState{};

	if(Teams)
	{
		const char *pRedTeamName = GetTeamName(TEAM_RED);
		const char *pBlueTeamName = GetTeamName(TEAM_BLUE);

		// Game over title
		const CNetObj_GameData *pGameDataObj = GameClient()->m_Snap.m_pGameDataObj;
		if((pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER) && pGameDataObj)
		{
			char aTitle[256];
			if(pGameDataObj->m_TeamscoreRed > pGameDataObj->m_TeamscoreBlue)
			{
				TextRender()->TextColor(ColorRGBA(0.975f, 0.17f, 0.17f, 1.0f));
				if(pRedTeamName == nullptr)
				{
					str_copy(aTitle, Localize("Red team wins!"));
				}
				else
				{
					str_format(aTitle, sizeof(aTitle), Localize("%s wins!"), pRedTeamName);
				}
			}
			else if(pGameDataObj->m_TeamscoreBlue > pGameDataObj->m_TeamscoreRed)
			{
				TextRender()->TextColor(ColorRGBA(0.17f, 0.46f, 0.975f, 1.0f));
				if(pBlueTeamName == nullptr)
				{
					str_copy(aTitle, Localize("Blue team wins!"));
				}
				else
				{
					str_format(aTitle, sizeof(aTitle), Localize("%s wins!"), pBlueTeamName);
				}
			}
			else
			{
				TextRender()->TextColor(ColorRGBA(0.91f, 0.78f, 0.33f, 1.0f));
				str_copy(aTitle, Localize("Draw!"));
			}

			const float TitleFontSize = 36.0f;
			CUIRect GameOverTitle = {Scoreboard.x, Scoreboard.y - TitleFontSize - 6.0f, Scoreboard.w, TitleFontSize};
			Ui()->DoLabel(&GameOverTitle, aTitle, TitleFontSize, TEXTALIGN_MC);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}

		CUIRect RedScoreboard, BlueScoreboard, RedTitle, BlueTitle;
		Scoreboard.VSplitMid(&RedScoreboard, &BlueScoreboard, 7.5f);
		RedScoreboard.HSplitTop(TitleHeight, &RedTitle, &RedScoreboard);
		BlueScoreboard.HSplitTop(TitleHeight, &BlueTitle, &BlueScoreboard);

		RedTitle.Draw(ColorRGBA(0.975f, 0.17f, 0.17f, 0.5f), IGraphics::CORNER_T, 7.5f);
		BlueTitle.Draw(ColorRGBA(0.17f, 0.46f, 0.975f, 0.5f), IGraphics::CORNER_T, 7.5f);
		RedScoreboard.Draw(McTheme::HudPanel(0.5f), IGraphics::CORNER_B, 7.5f);
		BlueScoreboard.Draw(McTheme::HudPanel(0.5f), IGraphics::CORNER_B, 7.5f);

		RenderTitleBar(RedTitle, TEAM_RED, pRedTeamName == nullptr ? Localize("Red team") : pRedTeamName);
		RenderTitleBar(BlueTitle, TEAM_BLUE, pBlueTeamName == nullptr ? Localize("Blue team") : pBlueTeamName);
		RenderScoreboard(RedScoreboard, TEAM_RED, 0, NumPlayers, RenderState);
		RenderScoreboard(BlueScoreboard, TEAM_BLUE, 0, NumPlayers, RenderState);
	}
	else
	{
		Scoreboard.Draw(McTheme::HudPanel(0.5f), IGraphics::CORNER_ALL, 7.5f);

		const char *pTitle;
		if(pGameInfoObj && (pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER))
		{
			pTitle = Localize("Game over");
		}
		else
		{
			pTitle = GameClient()->Map()->BaseName();
		}

		CUIRect Title;
		Scoreboard.HSplitTop(TitleHeight, &Title, &Scoreboard);
		RenderTitleBar(Title, TEAM_GAME, pTitle);

		if(NumPlayers <= 16)
		{
			RenderScoreboard(Scoreboard, TEAM_GAME, 0, NumPlayers, RenderState);
		}
		else if(NumPlayers <= 64)
		{
			int PlayersPerSide;
			if(NumPlayers <= 24)
				PlayersPerSide = 12;
			else if(NumPlayers <= 32)
				PlayersPerSide = 16;
			else if(NumPlayers <= 48)
				PlayersPerSide = 24;
			else
				PlayersPerSide = 32;

			CUIRect LeftScoreboard, RightScoreboard;
			Scoreboard.VSplitMid(&LeftScoreboard, &RightScoreboard);
			RenderScoreboard(LeftScoreboard, TEAM_GAME, 0, PlayersPerSide, RenderState);
			RenderScoreboard(RightScoreboard, TEAM_GAME, PlayersPerSide, 2 * PlayersPerSide, RenderState);
		}
		else
		{
			const int NumColumns = 3;
			const int PlayersPerColumn = std::ceil(128.0f / NumColumns);
			CUIRect RemainingScoreboard = Scoreboard;
			for(int i = 0; i < NumColumns; ++i)
			{
				CUIRect Column;
				RemainingScoreboard.VSplitLeft(Scoreboard.w / NumColumns, &Column, &RemainingScoreboard);
				RenderScoreboard(Column, TEAM_GAME, i * PlayersPerColumn, (i + 1) * PlayersPerColumn, RenderState);
			}
		}
	}

	RenderMcStatusButton(ScoreboardOuter);

	CUIRect Spectators = {(Screen.w - ScoreboardSmallWidth) / 2.0f, Scoreboard.y + Scoreboard.h + 5.0f, ScoreboardSmallWidth, 100.0f};
	if(pGameInfoObj && (pGameInfoObj->m_ScoreLimit || pGameInfoObj->m_TimeLimit || (pGameInfoObj->m_RoundNum && pGameInfoObj->m_RoundCurrent)))
	{
		CUIRect Goals;
		Spectators.HSplitTop(25.0f, &Goals, &Spectators);
		Spectators.HSplitTop(5.0f, nullptr, &Spectators);
		RenderGoals(Goals);
	}
	RenderSpectators(Spectators);

	RenderRecordingNotification((Screen.w / 7) * 4 + 10);

	if(!GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive())
	{
		Ui()->RenderPopupMenus();

		if(m_MouseUnlocked)
			RenderTools()->RenderCursor(Ui()->MousePos(), 24.0f);

		Ui()->FinishCheck();
	}
}

bool CScoreboard::IsActive() const
{
	// if statboard is active don't show scoreboard
	if(GameClient()->m_Statboard.IsActive())
		return false;

	if(m_Active)
		return true;

	const CNetObj_GameInfo *pGameInfoObj = GameClient()->m_Snap.m_pGameInfoObj;
	if(GameClient()->m_Snap.m_pLocalInfo && !GameClient()->m_Snap.m_SpecInfo.m_Active)
	{
		// we are not a spectator, check if we are dead and the game isn't paused
		if(!GameClient()->m_Snap.m_pLocalCharacter && g_Config.m_ClScoreboardOnDeath &&
			!(pGameInfoObj && pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_PAUSED))
			return true;
	}

	// if the game is over
	if(pGameInfoObj && pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER)
		return true;

	return false;
}

const char *CScoreboard::GetTeamName(int Team) const
{
	dbg_assert(Team == TEAM_RED || Team == TEAM_BLUE, "Team invalid");

	int ClanPlayers = 0;
	const char *pClanName = nullptr;
	for(const CNetObj_PlayerInfo *pInfo : GameClient()->m_Snap.m_apInfoByScore)
	{
		if(!pInfo || pInfo->m_Team != Team)
			continue;

		if(!pClanName)
		{
			pClanName = GameClient()->m_aClients[pInfo->m_ClientId].m_aClan;
			ClanPlayers++;
		}
		else
		{
			if(str_comp(GameClient()->m_aClients[pInfo->m_ClientId].m_aClan, pClanName) == 0)
				ClanPlayers++;
			else
				return nullptr;
		}
	}

	if(ClanPlayers > 1 && pClanName[0] != '\0')
		return pClanName;
	else
		return nullptr;
}

CUi::EPopupMenuFunctionResult CScoreboard::CScoreboardPopupContext::Render(void *pContext, CUIRect View, bool Active)
{
	CScoreboardPopupContext *pPopupContext = static_cast<CScoreboardPopupContext *>(pContext);
	CScoreboard *pScoreboard = pPopupContext->m_pScoreboard;
	CUi *pUi = pPopupContext->m_pScoreboard->Ui();

	CGameClient::CClientData &Client = pScoreboard->GameClient()->m_aClients[pPopupContext->m_ClientId];

	if(!Client.m_Active)
		return CUi::POPUP_CLOSE_CURRENT;

	const float Margin = 5.0f;
	View.Margin(Margin, &View);

	CUIRect Label, Container, Action;
	const float ItemSpacing = 2.0f;
	const float FontSize = 12.0f;

	View.HSplitTop(FontSize, &Label, &View);
	pUi->DoLabel(&Label, Client.m_aName, FontSize, TEXTALIGN_ML);

	if(!pPopupContext->m_IsLocal)
	{
		const int ActionsNum = 3;
		const float ActionSize = 25.0f;
		const float ActionSpacing = (View.w - (ActionsNum * ActionSize)) / 2;
		int ActionCorners = IGraphics::CORNER_ALL;

		View.HSplitTop(ItemSpacing * 2, nullptr, &View);
		View.HSplitTop(ActionSize, &Container, &View);

		Container.VSplitLeft(ActionSize, &Action, &Container);

		ColorRGBA FriendActionColor = Client.m_Friend ? ColorRGBA(0.95f, 0.3f, 0.3f, 0.85f * pUi->ButtonColorMul(&pPopupContext->m_FriendAction)) :
								ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f * pUi->ButtonColorMul(&pPopupContext->m_FriendAction));
		const char *pFriendActionIcon = pUi->HotItem() == &pPopupContext->m_FriendAction && Client.m_Friend ? FontIcon::HEART_CRACK : FontIcon::HEART;
		if(pUi->DoButton_FontIcon(&pPopupContext->m_FriendAction, pFriendActionIcon, Client.m_Friend, &Action, BUTTONFLAG_LEFT, ActionCorners, true, FriendActionColor))
		{
			if(Client.m_Friend)
			{
				pScoreboard->GameClient()->Friends()->RemoveFriend(Client.m_aName, Client.m_aClan);
			}
			else
			{
				pScoreboard->GameClient()->Friends()->AddFriend(Client.m_aName, Client.m_aClan);
			}
		}

		pScoreboard->GameClient()->m_Tooltips.DoToolTip(&pPopupContext->m_FriendAction, &Action, Client.m_Friend ? Localize("Remove friend") : Localize("Add friend"));

		Container.VSplitLeft(ActionSpacing, nullptr, &Container);
		Container.VSplitLeft(ActionSize, &Action, &Container);

		if(pUi->DoButton_FontIcon(&pPopupContext->m_MuteAction, FontIcon::BAN, Client.m_ChatIgnore, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			Client.m_ChatIgnore ^= 1;
		}
		pScoreboard->GameClient()->m_Tooltips.DoToolTip(&pPopupContext->m_MuteAction, &Action, Client.m_ChatIgnore ? Localize("Unmute") : Localize("Mute"));

		Container.VSplitLeft(ActionSpacing, nullptr, &Container);
		Container.VSplitLeft(ActionSize, &Action, &Container);

		const char *EmoticonActionIcon = Client.m_EmoticonIgnore ? FontIcon::COMMENT_SLASH : FontIcon::COMMENT;
		if(pUi->DoButton_FontIcon(&pPopupContext->m_EmoticonAction, EmoticonActionIcon, Client.m_EmoticonIgnore, &Action, BUTTONFLAG_LEFT, ActionCorners))
		{
			Client.m_EmoticonIgnore ^= 1;
		}
		pScoreboard->GameClient()->m_Tooltips.DoToolTip(&pPopupContext->m_EmoticonAction, &Action, Client.m_EmoticonIgnore ? Localize("Unmute emoticons") : Localize("Mute emoticons"));
	}

	const float ButtonSize = 17.5f;
	View.HSplitTop(ItemSpacing * 2, nullptr, &View);
	View.HSplitTop(ButtonSize, &Container, &View);

	bool IsSpectating = pScoreboard->GameClient()->m_Snap.m_SpecInfo.m_Active && pScoreboard->GameClient()->m_Snap.m_SpecInfo.m_SpectatorId == pPopupContext->m_ClientId;
	ColorRGBA SpectateButtonColor = ColorRGBA(1.0f, 1.0f, 1.0f, (IsSpectating ? 0.25f : 0.5f) * pUi->ButtonColorMul(&pPopupContext->m_SpectateButton));
	if(!pPopupContext->m_IsSpectating)
	{
		if(pUi->DoButton_PopupMenu(&pPopupContext->m_SpectateButton, Localize("Spectate"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true, SpectateButtonColor))
		{
			if(IsSpectating)
			{
				pScoreboard->GameClient()->m_Spectator.Spectate(SPEC_FREEVIEW);
				pScoreboard->Console()->ExecuteLine("say /spec", IConsole::CLIENT_ID_UNSPECIFIED);
			}
			else
			{
				if(pScoreboard->GameClient()->m_Snap.m_SpecInfo.m_Active)
				{
					pScoreboard->GameClient()->m_Spectator.Spectate(pPopupContext->m_ClientId);
				}
				else
				{
					// escape the name
					char aEscapedCommand[2 * MAX_NAME_LENGTH + 32];
					str_copy(aEscapedCommand, "say /spec \"");
					char *pDst = aEscapedCommand + str_length(aEscapedCommand);
					str_escape(&pDst, Client.m_aName, aEscapedCommand + sizeof(aEscapedCommand));
					str_append(aEscapedCommand, "\"");

					pScoreboard->Console()->ExecuteLine(aEscapedCommand, IConsole::CLIENT_ID_UNSPECIFIED);
				}
			}
		}
	}

	// MClient: Chat History (available to everyone) plus, only while logged into rcon, quick
	// moderation actions - kick/mute/ban with a duration+reason picker and a one-click rainbow
	// toggle - so none of this requires typing commands into F2 by hand.
	if(!pPopupContext->m_IsLocal)
	{
		const bool McRconAuthed = pScoreboard->Client()->RconAuthed();
		struct SMcPreset
		{
			const char *m_pLabel;
			int m_Value;
		};
		static const SMcPreset s_aMuteDurations[] = {{"5m", 300}, {"1h", 3600}, {"1d", 86400}, {"7d", 604800}};
		// Same catalog used for both kick and ban reasons.
		static const char *const s_apReasons[] = {
			"Blocking",
			"Singular Instance of Funvote",
			"Changing Map while Others are Racing",
			"Impersonating a Registered Player and/or KoG Staff",
			"Inappropriate Username or Clan",
			"Blocking or Killing Teams Close to Finish",
			"Minor Chat Related Offenses",
			"Gatekeeping or Repetitive/Targeted Funvoting",
			"Discrimination and Other Major Chat Offenses",
			"Finishing a Map for Another Player",
			"Messages Wishing Bodily Harm or Death to Others",
			"Cheating or Botting",
			"Knowingly Being Dragged/Carried Through a Map by a Botter",
			"Account sharing",
			"Multi-Account",
		};

		View.HSplitTop(ItemSpacing * 2, nullptr, &View);
		View.HSplitTop(1.0f, &Container, &View);
		Container.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.2f), IGraphics::CORNER_NONE, 0.0f);
		View.HSplitTop(ItemSpacing * 2, nullptr, &View);

		// Single-click a reason in the list to immediately confirm it (no separate "ok" step).
		auto McDoReasonList = [&]() -> const char * {
			// DoStart only reads this rect (const CUIRect *), it doesn't consume/shrink View the
			// way HSplitTop does - carve out the list's own area explicitly so the "Back" button
			// placed afterward lands below it instead of overlapping the top rows.
			CUIRect ListArea;
			View.HSplitTop(View.h - (ItemSpacing + ButtonSize), &ListArea, &View);
			pPopupContext->m_McReasonListBox.DoStart(ButtonSize, std::size(s_apReasons), 1, 3, pPopupContext->m_McReasonSelected, &ListArea);
			for(int i = 0; i < (int)std::size(s_apReasons); i++)
			{
				const CListboxItem Item = pPopupContext->m_McReasonListBox.DoNextItem(s_apReasons[i], pPopupContext->m_McReasonSelected == i);
				if(!Item.m_Visible)
					continue;
				CUIRect Text;
				Item.m_Rect.VMargin(4.0f, &Text);
				pUi->DoLabel(&Text, s_apReasons[i], FontSize - 1.0f, TEXTALIGN_ML);
			}
			const int NewSelected = pPopupContext->m_McReasonListBox.DoEnd();
			if(NewSelected != pPopupContext->m_McReasonSelected && NewSelected >= 0)
			{
				pPopupContext->m_McReasonSelected = NewSelected;
				return s_apReasons[NewSelected];
			}
			return nullptr;
		};

		if(pPopupContext->m_McAdminDialog == EMcAdminDialog::NONE)
		{
			// ----- Chat History: always available, not just to rcon-authed moderators -----
			View.HSplitTop(ButtonSize, &Container, &View);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McChatHistoryButton, Localize("Chat History"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true))
			{
				pPopupContext->m_McChatHistorySelected = -1;
				pPopupContext->m_McChatHistoryFlaggedOnly = false;
				pPopupContext->m_McAdminDialog = EMcAdminDialog::CHAT_HISTORY;
			}

			// ----- War: TClient - one click marks/unmarks this player as an "enemy" war entry,
			// available to everyone (not gated behind rcon auth like Moderation below).
			View.HSplitTop(ItemSpacing, nullptr, &View);
			View.HSplitTop(ButtonSize, &Container, &View);
			const bool McIsWarred = pScoreboard->GameClient()->m_WarList.GetNameWar(pPopupContext->m_ClientId);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McWarButton, McIsWarred ? Localize("Remove War") : Localize("War"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true))
			{
				CWarList &WarList = pScoreboard->GameClient()->m_WarList;
				if(McIsWarred)
				{
					for(auto It = WarList.m_vWarEntries.begin(); It != WarList.m_vWarEntries.end(); ++It)
					{
						if(str_comp(It->m_aName, Client.m_aName) == 0)
						{
							WarList.RemoveWarEntry(&(*It));
							break;
						}
					}
				}
				else
				{
					WarList.AddWarEntryInGame(1, Client.m_aName, "", false); // index 1 = built-in "enemy"
				}
			}

			if(McRconAuthed)
			{
				// ----- Moderation: Kick, Mute, Ban -----
				View.HSplitTop(ItemSpacing * 2, nullptr, &View);
				View.HSplitTop(FontSize, &Label, &View);
				pUi->DoLabel(&Label, Localize("Moderation"), FontSize, TEXTALIGN_ML);
				View.HSplitTop(ItemSpacing, nullptr, &View);

				View.HSplitTop(ButtonSize, &Container, &View);
				static const char *const s_apModerationLabels[3] = {"Kick", "Mute", "Ban"};
				const float ModerationWidth = Container.w / 3.0f;
				for(int i = 0; i < 3; i++)
				{
					CUIRect ActionButton;
					Container.VSplitLeft(ModerationWidth, &ActionButton, &Container);
					ActionButton.VMargin(1.0f, &ActionButton);
					if(pUi->DoButton_PopupMenu(&pPopupContext->m_aMcAdminMainButtons[i], Localize(s_apModerationLabels[i]), &ActionButton, FontSize - 1.0f, TEXTALIGN_MC, 0.0f, false, true))
					{
						if(i == 0) // Kick
						{
							pPopupContext->m_McReasonSelected = -1;
							pPopupContext->m_McAdminDialog = EMcAdminDialog::KICK_REASON;
						}
						else if(i == 1) // Mute
							pPopupContext->m_McAdminDialog = EMcAdminDialog::MUTE_DURATION;
						else // Ban
						{
							pPopupContext->m_McBanDurationMode = 0;
							pPopupContext->m_McBanDurationValue = 10;
							pPopupContext->m_McAdminDialog = EMcAdminDialog::BAN_DURATION;
						}
					}
				}

				// ----- Whois: runs "whois <name>" via rcon, printed to F2 like typing it by hand -----
				View.HSplitTop(ItemSpacing, nullptr, &View);
				View.HSplitTop(ButtonSize, &Container, &View);
				if(pUi->DoButton_PopupMenu(&pPopupContext->m_McWhoisButton, Localize("Whois"), &Container, FontSize - 1.0f, TEXTALIGN_MC, 0.0f, false, true))
				{
					char aEscapedName[2 * MAX_NAME_LENGTH + 4];
					char *pDst = aEscapedName;
					str_escape(&pDst, Client.m_aName, aEscapedName + sizeof(aEscapedName));
					char aCmd[128];
					str_format(aCmd, sizeof(aCmd), "whois \"%s\"", aEscapedName);
					pScoreboard->Client()->Rcon(aCmd);
				}

				// ----- Copy GC: copies this player's cached "status" line to the clipboard -----
				// Locked until "Status" (above the scoreboard) is pressed, and re-locks itself
				// right after copying - stops a moderator from grabbing a stale cached line (see
				// m_McStatusUnlocked) without an explicit, fresh "Status" first.
				View.HSplitTop(ItemSpacing, nullptr, &View);
				View.HSplitTop(ButtonSize, &Container, &View);
				const bool McCopyGcUnlocked = pScoreboard->m_McStatusUnlocked;
				if(pUi->DoButton_PopupMenu(&pPopupContext->m_McCopyGcButton, McCopyGcUnlocked ? Localize("Copy GC") : Localize("Copy GC (locked)"), &Container, FontSize - 1.0f, TEXTALIGN_MC, 0.0f, false, McCopyGcUnlocked))
				{
					const char *pStatusLine = pScoreboard->McStatusLineForClient(pPopupContext->m_ClientId);
					if(pStatusLine)
					{
						pScoreboard->Input()->SetClipboardText(pStatusLine);
						pScoreboard->m_McStatusUnlocked = false;
					}
				}
				if(!McCopyGcUnlocked)
					pScoreboard->GameClient()->m_Tooltips.DoToolTip(&pPopupContext->m_McCopyGcButton, &Container, Localize("Press Status above the scoreboard first, so this copies fresh data"));

				// ----- Fun: Rainbow, Bloody, Confetti, Stars -----
				View.HSplitTop(ItemSpacing * 2, nullptr, &View);
				View.HSplitTop(FontSize, &Label, &View);
				pUi->DoLabel(&Label, Localize("Fun"), FontSize, TEXTALIGN_ML);
				View.HSplitTop(ItemSpacing, nullptr, &View);

				static const char *const s_apFunLabels[4] = {"Rainbow", "Bloody", "Confetti", "Stars"};
				static const char *const s_apFunFlags[4] = {"VISUAL_RAINBOW", "VISUAL_BLOODY", "VISUAL_CONFETTI", "VISUAL_STARS"};
				for(int Row = 0; Row < 2; Row++)
				{
					View.HSplitTop(ButtonSize, &Container, &View);
					CUIRect Left, Right;
					Container.VSplitMid(&Left, &Right, ItemSpacing);
					CUIRect *apCells[2] = {&Left, &Right};
					for(int Col = 0; Col < 2; Col++)
					{
						const int i = Row * 2 + Col;
						if(pUi->DoButton_PopupMenu(&pPopupContext->m_aMcFunButtons[i], Localize(s_apFunLabels[i]), apCells[Col], FontSize - 1.0f, TEXTALIGN_MC, 0.0f, false, true))
						{
							char aCmd[64];
							str_format(aCmd, sizeof(aCmd), "kog_flags_toggle \"%s\" %d", s_apFunFlags[i], pPopupContext->m_ClientId);
							pScoreboard->Client()->Rcon(aCmd);
						}
					}
					if(Row == 0)
						View.HSplitTop(ItemSpacing, nullptr, &View);
				}
			}
		}
		else if(pPopupContext->m_McAdminDialog == EMcAdminDialog::MUTE_DURATION)
		{
			View.HSplitTop(FontSize, &Label, &View);
			pUi->DoLabel(&Label, Localize("Mute duration"), FontSize, TEXTALIGN_ML);
			View.HSplitTop(ItemSpacing, nullptr, &View);

			View.HSplitTop(ButtonSize, &Container, &View);
			const float PresetWidth = Container.w / std::size(s_aMuteDurations);
			for(int i = 0; i < (int)std::size(s_aMuteDurations); i++)
			{
				CUIRect PresetButton;
				Container.VSplitLeft(PresetWidth, &PresetButton, &Container);
				PresetButton.VMargin(1.0f, &PresetButton);
				if(pUi->DoButton_PopupMenu(&pPopupContext->m_aMcAdminPresetButtons[i], s_aMuteDurations[i].m_pLabel, &PresetButton, FontSize - 1.0f, TEXTALIGN_MC, 0.0f, false, true))
				{
					char aCmd[64];
					str_format(aCmd, sizeof(aCmd), "muteid %d %d", pPopupContext->m_ClientId, s_aMuteDurations[i].m_Value);
					pScoreboard->Client()->Rcon(aCmd);
					pPopupContext->m_McAdminDialog = EMcAdminDialog::NONE;
					return CUi::POPUP_CLOSE_CURRENT;
				}
			}

			View.HSplitTop(ItemSpacing, nullptr, &View);
			View.HSplitTop(ButtonSize, &Container, &View);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McAdminBackButton, Localize("Back"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true))
				pPopupContext->m_McAdminDialog = EMcAdminDialog::NONE;
		}
		else if(pPopupContext->m_McAdminDialog == EMcAdminDialog::BAN_DURATION)
		{
			View.HSplitTop(FontSize, &Label, &View);
			pUi->DoLabel(&Label, Localize("Ban duration"), FontSize, TEXTALIGN_ML);
			View.HSplitTop(ItemSpacing, nullptr, &View);

			View.HSplitTop(ButtonSize, &Container, &View);
			static const char *const s_apModeLabels[3] = {"Minutes", "Days", "Permanent"};
			const float ModeWidth = Container.w / 3.0f;
			for(int i = 0; i < 3; i++)
			{
				CUIRect ModeButton;
				Container.VSplitLeft(ModeWidth, &ModeButton, &Container);
				ModeButton.VMargin(1.0f, &ModeButton);
				if(pUi->DoButton_PopupMenu(&pPopupContext->m_aMcDurationModeButtons[i], Localize(s_apModeLabels[i]), &ModeButton, FontSize - 2.0f, TEXTALIGN_MC, 0.0f, false, true, pPopupContext->m_McBanDurationMode == i ? std::optional<ColorRGBA>(ColorRGBA(0.35f, 0.65f, 1.0f, 0.4f)) : std::nullopt))
				{
					pPopupContext->m_McBanDurationMode = i;
					pPopupContext->m_McBanDurationValue = i == 1 ? 1 : 10;
				}
			}

			if(pPopupContext->m_McBanDurationMode != 2)
			{
				View.HSplitTop(ItemSpacing, nullptr, &View);
				View.HSplitTop(ButtonSize, &Container, &View);
				const bool IsDays = pPopupContext->m_McBanDurationMode == 1;
				const int ValueMax = IsDays ? 360 : 60;

				// Dragging the scrollbar across a 1-360 range in this narrow popup skips several
				// units per pixel, making it impossible to land on an exact value - flank it with
				// +/- buttons for precise single-step adjustment.
				CUIRect MinusButton, PlusButton, ScrollbarArea;
				Container.VSplitLeft(ButtonSize, &MinusButton, &Container);
				Container.VSplitRight(ButtonSize, &ScrollbarArea, &PlusButton);
				MinusButton.VMargin(1.0f, &MinusButton);
				PlusButton.VMargin(1.0f, &PlusButton);

				if(pUi->DoButton_PopupMenu(&pPopupContext->m_McDurationMinusButton, "-", &MinusButton, FontSize, TEXTALIGN_MC, 0.0f, false, true))
					pPopupContext->m_McBanDurationValue = std::clamp(pPopupContext->m_McBanDurationValue - 1, 1, ValueMax);
				pUi->DoScrollbarOption(&pPopupContext->m_McBanDurationValue, &pPopupContext->m_McBanDurationValue, &ScrollbarArea,
					IsDays ? Localize("Days") : Localize("Minutes"), 1, ValueMax);
				if(pUi->DoButton_PopupMenu(&pPopupContext->m_McDurationPlusButton, "+", &PlusButton, FontSize, TEXTALIGN_MC, 0.0f, false, true))
					pPopupContext->m_McBanDurationValue = std::clamp(pPopupContext->m_McBanDurationValue + 1, 1, ValueMax);
			}

			View.HSplitTop(ItemSpacing, nullptr, &View);
			View.HSplitTop(ButtonSize, &Container, &View);
			CUIRect NextButton, BackButton;
			Container.VSplitMid(&BackButton, &NextButton, ItemSpacing);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McAdminBackButton, Localize("Back"), &BackButton, FontSize, TEXTALIGN_MC, 0.0f, false, true))
				pPopupContext->m_McAdminDialog = EMcAdminDialog::NONE;
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McDurationNextButton, Localize("Next"), &NextButton, FontSize, TEXTALIGN_MC, 0.0f, false, true))
			{
				pPopupContext->m_McBanMinutes = pPopupContext->m_McBanDurationMode == 2 ? 0 : pPopupContext->m_McBanDurationMode == 1 ? pPopupContext->m_McBanDurationValue * 1440 : pPopupContext->m_McBanDurationValue;
				pPopupContext->m_McReasonSelected = -1;
				pPopupContext->m_McAdminDialog = EMcAdminDialog::BAN_REASON;
			}
		}
		else if(pPopupContext->m_McAdminDialog == EMcAdminDialog::KICK_REASON || pPopupContext->m_McAdminDialog == EMcAdminDialog::BAN_REASON)
		{
			View.HSplitTop(FontSize, &Label, &View);
			pUi->DoLabel(&Label, pPopupContext->m_McAdminDialog == EMcAdminDialog::KICK_REASON ? Localize("Kick reason") : Localize("Ban reason"), FontSize, TEXTALIGN_ML);
			View.HSplitTop(ItemSpacing, nullptr, &View);

			const char *pChosenReason = McDoReasonList();
			if(pChosenReason)
			{
				char aCmd[192];
				char aEscapedReason[160];
				char *pDst = aEscapedReason;
				str_escape(&pDst, pChosenReason, aEscapedReason + sizeof(aEscapedReason));
				if(pPopupContext->m_McAdminDialog == EMcAdminDialog::KICK_REASON)
					str_format(aCmd, sizeof(aCmd), "kick %d \"%s\"", pPopupContext->m_ClientId, aEscapedReason);
				else
					str_format(aCmd, sizeof(aCmd), "ban %d %d \"%s\"", pPopupContext->m_ClientId, pPopupContext->m_McBanMinutes, aEscapedReason);
				pScoreboard->Client()->Rcon(aCmd);
				pPopupContext->m_McAdminDialog = EMcAdminDialog::NONE;
				return CUi::POPUP_CLOSE_CURRENT;
			}

			View.HSplitTop(ItemSpacing, nullptr, &View);
			View.HSplitTop(ButtonSize, &Container, &View);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McAdminBackButton, Localize("Back"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true))
				pPopupContext->m_McAdminDialog = pPopupContext->m_McAdminDialog == EMcAdminDialog::KICK_REASON ? EMcAdminDialog::NONE : EMcAdminDialog::BAN_DURATION;
		}
		else if(pPopupContext->m_McAdminDialog == EMcAdminDialog::CHAT_HISTORY)
		{
			// MClient: everything this player has said this session (across any server, not
			// just the current one - see CChat::McChatHistoryByName), with a toggle to narrow
			// it down to just the messages the moderation filter flagged.
			static const std::vector<SMcChatHistoryEntry> s_vEmptyHistory;
			const CGameClient::CClientData &HistoryClient = pScoreboard->GameClient()->m_aClients[pPopupContext->m_ClientId];
			const SMcPlayerChatHistory *pPlayerHistory = pScoreboard->GameClient()->m_Chat.McChatHistoryByName(HistoryClient.m_aName);
			const std::vector<SMcChatHistoryEntry> &vHistory = pPlayerHistory ? pPlayerHistory->m_vEntries : s_vEmptyHistory;

			View.HSplitTop(FontSize, &Label, &View);
			pUi->DoLabel(&Label, Localize("Chat History"), FontSize, TEXTALIGN_ML);
			View.HSplitTop(ItemSpacing, nullptr, &View);

			View.HSplitTop(ButtonSize, &Container, &View);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McChatHistoryFlaggedToggle,
				   pPopupContext->m_McChatHistoryFlaggedOnly ? Localize("Showing: flagged only") : Localize("Showing: all messages"),
				   &Container, FontSize - 1.0f, TEXTALIGN_MC, 0.0f, false, true))
			{
				pPopupContext->m_McChatHistoryFlaggedOnly = !pPopupContext->m_McChatHistoryFlaggedOnly;
				pPopupContext->m_McChatHistorySelected = -1;
			}
			View.HSplitTop(ItemSpacing, nullptr, &View);

			// Build the filtered index list this frame - cheap even at the 500-entry cap.
			std::vector<int> vShownIndices;
			vShownIndices.reserve(vHistory.size());
			for(int i = 0; i < (int)vHistory.size(); i++)
			{
				if(!pPopupContext->m_McChatHistoryFlaggedOnly || vHistory[i].m_ModerationCategory != EMcModerationCategory::NONE)
					vShownIndices.push_back(i);
			}

			CUIRect ListArea;
			View.HSplitTop(View.h - (ItemSpacing + ButtonSize), &ListArea, &View);
			if(vShownIndices.empty())
			{
				pUi->DoLabel(&ListArea, pPopupContext->m_McChatHistoryFlaggedOnly ? Localize("No flagged messages") : Localize("No messages yet"), FontSize - 1.0f, TEXTALIGN_MC);
			}
			else
			{
				pPopupContext->m_McChatHistoryListBox.DoStart(ButtonSize, vShownIndices.size(), 1, 3, pPopupContext->m_McChatHistorySelected, &ListArea);
				for(int Row = 0; Row < (int)vShownIndices.size(); Row++)
				{
					const SMcChatHistoryEntry &Entry = vHistory[vShownIndices[Row]];
					const CListboxItem Item = pPopupContext->m_McChatHistoryListBox.DoNextItem(&vHistory[vShownIndices[Row]], pPopupContext->m_McChatHistorySelected == Row);
					if(!Item.m_Visible)
						continue;
					CUIRect Text;
					Item.m_Rect.VMargin(4.0f, &Text);
					if(Entry.m_ModerationCategory != EMcModerationCategory::NONE)
						pScoreboard->TextRender()->TextColor(0.15f, 0.95f, 0.95f, 1.0f);
					pUi->DoLabel(&Text, Entry.m_aText, FontSize - 2.0f, TEXTALIGN_ML);
					pScoreboard->TextRender()->TextColor(pScoreboard->TextRender()->DefaultTextColor());
				}
				pPopupContext->m_McChatHistorySelected = pPopupContext->m_McChatHistoryListBox.DoEnd();
			}

			View.HSplitTop(ItemSpacing, nullptr, &View);
			View.HSplitTop(ButtonSize, &Container, &View);
			if(pUi->DoButton_PopupMenu(&pPopupContext->m_McAdminBackButton, Localize("Back"), &Container, FontSize, TEXTALIGN_MC, 0.0f, false, true))
				pPopupContext->m_McAdminDialog = EMcAdminDialog::NONE;
		}
	}

	return CUi::POPUP_KEEP_OPEN;
}

CUi::EPopupMenuFunctionResult CScoreboard::CMapTitlePopupContext::Render(void *pContext, CUIRect View, bool Active)
{
	CMapTitlePopupContext *pPopupContext = static_cast<CMapTitlePopupContext *>(pContext);
	CScoreboard *pScoreboard = pPopupContext->m_pScoreboard;

	pScoreboard->TextRender()->Text(View.x, View.y, pPopupContext->m_FontSize, pScoreboard->GameClient()->m_aMapDescription, View.w);

	return CUi::POPUP_KEEP_OPEN;
}
