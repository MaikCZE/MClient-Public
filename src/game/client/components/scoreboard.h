/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_SCOREBOARD_H
#define GAME_CLIENT_COMPONENTS_SCOREBOARD_H

#include <engine/console.h>
#include <engine/graphics.h>

#include <game/client/component.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_rect.h>

#include <vector>

class CScoreboard : public CComponent
{
	struct CScoreboardRenderState
	{
		float m_TeamStartX;
		float m_TeamStartY;
		int m_CurrentDDTeamSize;

		CScoreboardRenderState() :
			m_TeamStartX(0), m_TeamStartY(0), m_CurrentDDTeamSize(0) {}
	};

	void RenderTitleScore(CUIRect ScoreLabel, int Team, float TitleFontSize);
	void RenderTitle(CUIRect TitleLabel, int Team, const char *pTitle, float TitleFontSize);
	void RenderTitleBar(CUIRect TitleBar, int Team, const char *pTitle);
	void RenderGoals(CUIRect Goals);
	void RenderSpectators(CUIRect Spectators);
	void RenderScoreboard(CUIRect Scoreboard, int Team, int CountStart, int CountEnd, CScoreboardRenderState &State);
	void RenderRecordingNotification(float x);
	void RenderMcStatusButton(CUIRect Scoreboard); // MClient

	static void ConKeyScoreboard(IConsole::IResult *pResult, void *pUserData);
	static void ConToggleScoreboardCursor(IConsole::IResult *pResult, void *pUserData);

	const char *GetTeamName(int Team) const;

	bool m_Active;

	IGraphics::CTextureHandle m_DeadTeeTexture;

	std::optional<vec2> m_LastMousePos;
	bool m_MouseUnlocked = false;

	void SetUiMousePos(vec2 Pos);
	void LockMouse();

	// MClient: RCON-authed quick moderation actions (kick/mute/ban/rainbow) added to the same
	// player popup - see CScoreboardPopupContext::Render's "MClient" section.
	enum class EMcAdminDialog
	{
		NONE = 0,
		KICK_REASON,
		MUTE_DURATION,
		BAN_DURATION,
		BAN_REASON,
		CHAT_HISTORY, // MClient
	};

	class CScoreboardPopupContext : public SPopupMenuId
	{
	public:
		CScoreboard *m_pScoreboard = nullptr;
		CButtonContainer m_FriendAction;
		CButtonContainer m_MuteAction;
		CButtonContainer m_EmoticonAction;

		CButtonContainer m_SpectateButton;

		int m_ClientId;
		bool m_IsLocal;
		bool m_IsSpectating;

		// MClient
		EMcAdminDialog m_McAdminDialog = EMcAdminDialog::NONE;
		int m_McBanMinutes = 0; // final computed minutes, staged while picking a ban reason
		int m_McBanDurationMode = 0; // 0 = minutes, 1 = days, 2 = permanent
		int m_McBanDurationValue = 10; // 1-60 (minutes mode) or 1-360 (days mode)
		int m_McReasonSelected = -1; // CListBox selection, shared by kick/ban reason steps
		CListBox m_McReasonListBox;
		CButtonContainer m_aMcAdminMainButtons[3]; // Moderation: Kick, Mute, Ban
		CButtonContainer m_aMcFunButtons[4]; // Fun: Rainbow, Bloody, Confetti, Stars
		CButtonContainer m_aMcAdminPresetButtons[5]; // mute duration presets
		CButtonContainer m_aMcDurationModeButtons[3]; // Minutes, Days, Permanent
		CButtonContainer m_McDurationMinusButton;
		CButtonContainer m_McDurationPlusButton;
		CButtonContainer m_McDurationNextButton;
		CButtonContainer m_McAdminBackButton;
		CButtonContainer m_McChatHistoryButton;
		CButtonContainer m_McChatHistoryFlaggedToggle;
		CButtonContainer m_McCopyGcButton; // MClient: copies this player's cached "status" line
		CButtonContainer m_McWhoisButton; // MClient: runs "whois <name>" via rcon, printed to F2
		CButtonContainer m_McWarButton; // TClient: one-click mark/unmark as an "enemy" war entry
		CListBox m_McChatHistoryListBox;
		int m_McChatHistorySelected = -1;
		bool m_McChatHistoryFlaggedOnly = false;

		static CUi::EPopupMenuFunctionResult Render(void *pContext, CUIRect View, bool Active);
	} m_ScoreboardPopupContext;

	class CMapTitlePopupContext : public SPopupMenuId
	{
	public:
		CScoreboard *m_pScoreboard = nullptr;

		float m_FontSize;

		static CUi::EPopupMenuFunctionResult Render(void *pContext, CUIRect View, bool Active);
	} m_MapTitlePopupContext;
	char m_MapTitleButtonId;

	// MClient: button above the scoreboard that runs the server's "status" rcon command (dumps
	// every connected player's id/addr/name/kog_id/client/secure/flags/dnsbl into F2) - only
	// shown to rcon-authed moderators. See McCaptureStatusLine/McStatusLineForClient for how the
	// resulting lines get captured for "Copy GC".
	CButtonContainer m_McStatusButton;

	// MClient: auto-refresh "status" every ~45s while rcon-authed, so the mod-badge/ban-gavel/
	// duplicate-KogID data (all driven by McCaptureStatusLine) stays current without a moderator
	// remembering to press the Status button by hand. 0 = due immediately on the next authed frame.
	int64_t m_McNextAutoStatusTime = 0;

	// MClient: "Copy GC" (see m_McCopyGcButton) only works right after "Status" was pressed, and
	// re-locks itself after one use - so a moderator can't copy a stale cached line (e.g. from a
	// player who left minutes ago and whose client id has since been reused) into a ban reason
	// without realizing it's stale. Requested by Maik to avoid false bans from stale GC data.
	bool m_McStatusUnlocked = false;

	struct SMcStatusLine
	{
		int m_ClientId = -1;
		int64_t m_KogId = 0;
		char m_aName[MAX_NAME_LENGTH] = "";
		char m_aLine[512] = "";
	};
	std::vector<SMcStatusLine> m_vMcStatusLines;

	// MClient: KogIDs already warned about in local chat (see McCheckDuplicateKogId) so re-running
	// "status" repeatedly doesn't re-spam the same account-sharing alert over and over.
	std::vector<int64_t> m_vMcAlertedDupeKogIds;

	// MClient: is the given KogID in the mc_mod_kogids allowlist (config_variables_mclient.h) -
	// lets any client show the moderator badge on a known mod's row even though the server never
	// broadcasts their auth state. Only meaningful once a "status" line for that client id has
	// been captured (see McCaptureStatusLine), since that's the only place the client ever learns
	// a player's KogID.
	bool McIsKnownModKogId(int64_t KogId) const;
	// pCurrentName must be the player's live snapshot name - client ids get recycled as players
	// join/leave, so a cached status line can otherwise still be sitting there from whoever
	// previously held this id, wrongly badging their successor until "status" is run again.
	bool McIsKnownMod(int ClientId, const char *pCurrentName) const;

	// MClient: true if another currently-connected client's cached KogID (from the last "status"
	// reply) matches this one's - same KoG account logged in on two tees at once, i.e. account
	// sharing. Same staleness caveat as McIsKnownMod: pCurrentName must be the live snapshot name.
	bool McDuplicateKogId(int ClientId, const char *pCurrentName) const;
	// MClient: called from McCaptureStatusLine right after caching a line's KogID - checks for a
	// duplicate against every other cached line and, the first time a given KogID is found
	// doubled up, drops a one-time local chat warning (see m_vMcAlertedDupeKogIds).
	void McCheckDuplicateKogId(int ClientId, int64_t KogId, const char *pName);

	class CPlayerElement
	{
	public:
		char m_PlayerButtonId;
		char m_SpectatorSecondLineButtonId;

		CCachedText m_Score;
		CCachedText m_ScoreMillis;
		CCachedText m_Name;
		CCachedText m_ReadyMark;
		CCachedText m_Clan;
		CCachedText m_Ping;
		CCachedText m_McModIcon; // MClient: badge shown left of an authed (rcon-logged-in) player's name
		CCachedText m_FriendIcon; // heart shown left of a friended player's name
		CCachedText m_McBanIcon; // gavel shown left of a ban-watch-listed player's name
		CCachedText m_McDupeIcon; // MClient: warning icon shown left of a player's name if another connected player shares their KogID
		CCachedText m_McOnlineIcon; // MClient: subtle badge shown left of players currently using MClient
	};
	CPlayerElement m_aPlayers[MAX_CLIENTS];

	CCachedText m_TitleScore;
	CCachedText m_TitleScoreMillis;
	CCachedText m_HeadlineScore;
	CCachedText m_HeadlineName;
	CCachedText m_HeadlineClan;
	CCachedText m_HeadlinePing;

	void ResetTexts();

public:
	CScoreboard();
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnInit() override;
	void OnReset() override;
	void OnShutdown() override;
	void OnWindowResize() override;
	void OnRender() override;
	void OnRelease() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;

	bool IsActive() const;

	// MClient: fed from CGameClient::OnRconLine each time the server replies to the "status"
	// rcon command - lets the moderation popup's "Copy GC" button put a player's exact line on
	// the clipboard without the moderator having to scroll/select it in F2 by hand.
	void McCaptureStatusLine(const char *pLine);
	const char *McStatusLineForClient(int ClientId) const;
};

#endif
