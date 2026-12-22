/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_CHAT_H
#define GAME_CLIENT_COMPONENTS_CHAT_H

#include <base/str.h>

#include <engine/console.h>
#include <engine/shared/config.h>
#include <engine/shared/protocol.h>

#include <game/client/components/mclient/chat_moderation.h>
#include <engine/shared/ringbuffer.h>

#include <generated/protocol7.h>

#include <game/client/component.h>
#include <game/client/lineinput.h>
#include <game/client/render.h>

#include <vector>

constexpr auto SAVES_FILE = "ddnet-saves.txt";

// MClient: result of an in-flight or completed chat-line translation, shared between CChat
// and CTranslate so a translation job can find its way back to the right line even if the
// line's ring-buffer slot gets recycled in the meantime (see the pointer-identity check).
class CTranslateResponse
{
public:
	bool m_Error = false;
	char m_Text[1024] = "";
	char m_Language[16] = "";
};

// MClient: one message in a player's live chat-history buffer (this client session only, not
// persisted server-side history - see CChat::McChatHistory).
constexpr int MC_CHAT_HISTORY_TEXT_LEN = 256;
struct SMcChatHistoryEntry
{
	int64_t m_Time = 0;
	char m_aText[MC_CHAT_HISTORY_TEXT_LEN] = "";
	EMcModerationCategory m_ModerationCategory = EMcModerationCategory::NONE;
	// MClient: index into CChat::m_vMcGlobalChatLog this entry corresponds to, or -1 if the
	// global log was already full when this message arrived. Lets the "Chat History" settings
	// tab pull the N surrounding messages (from any player) for context around a flagged line -
	// Boahts asked for "5-10 messages to each direction".
	int m_GlobalLogIndex = -1;
	// MClient: set (by CTranslate::TranslateHistoryEntry) the first time this entry is selected
	// in the Chat History tab - null means "never requested", not "no translation available".
	std::shared_ptr<CTranslateResponse> m_pTranslateResponse = nullptr;
};

// MClient: session-wide chat history for one player name - see CChat::m_vMcChatHistory for why
// this is keyed by name rather than the transient per-connection client_id.
struct SMcPlayerChatHistory
{
	char m_aName[64] = "";
	std::vector<SMcChatHistoryEntry> m_vEntries;
	int m_FlaggedCount = 0;
};

// MClient: one line in the session-wide, all-players chronological log (see
// CChat::m_vMcGlobalChatLog) - used only to reconstruct "what was said around this flagged
// message", not shown as its own list.
struct SMcGlobalChatEntry
{
	char m_aName[64] = "";
	char m_aText[MC_CHAT_HISTORY_TEXT_LEN] = "";
	EMcModerationCategory m_ModerationCategory = EMcModerationCategory::NONE;
};

class CChat : public CComponent
{
	friend class CTranslate; // MClient

	static constexpr float CHAT_HEIGHT_FULL = 200.0f;
	static constexpr float CHAT_HEIGHT_MIN = 50.0f;
	static constexpr float CHAT_FONTSIZE_WIDTH_RATIO = 2.5f;

	enum
	{
		MAX_LINES = 64,
		MAX_LINE_LENGTH = 256
	};

	CLineInputBuffered<MAX_LINE_LENGTH> m_Input;
	class CLine
	{
	public:
		CLine();
		void Reset(CChat &This);

		bool m_Initialized;
		int64_t m_Time;
		float m_aYOffset[2];
		int m_ClientId;
		int m_TeamNumber;
		bool m_Team;
		bool m_Whisper;
		int m_NameColor;
		char m_aName[64];
		char m_aText[MAX_LINE_LENGTH];
		bool m_Friend;
		bool m_Highlighted;
		std::optional<ColorRGBA> m_CustomColor;

		STextContainerIndex m_TextContainerIndex;
		int m_QuadContainerIndex;

		std::shared_ptr<CManagedTeeRenderInfo> m_pManagedTeeRenderInfo;

		float m_TextYOffset;

		int m_TimesRepeated;

		std::shared_ptr<CTranslateResponse> m_pTranslateResponse; // MClient
		EMcModerationCategory m_ModerationCategory = EMcModerationCategory::NONE; // MClient
	};

	bool m_PrevScoreBoardShowed;
	bool m_PrevShowChat;

	CLine m_aLines[MAX_LINES];
	int m_CurrentLine;
	// MClient: ring-buffer slot (index into m_aLines) of the line currently under the cursor,
	// or -1. While hovered, a translated line shows its original text instead of the translation.
	int m_HoveredTranslateLine = -1;

	// MClient: session-wide chat history keyed by player NAME rather than the transient
	// per-connection client_id - survives disconnecting, reconnecting, or switching to a
	// different server entirely (cleared only by closing the client), so "see everything this
	// player said" and the settings-tab infractions list both keep working after you've left
	// wherever the message was actually sent. Independent of m_aLines' small 64-line ring
	// buffer, so this isn't limited to the last 64 total messages either. See
	// SMcPlayerChatHistory above (file scope, not nested here, so other files can name it).
	static constexpr int MC_CHAT_HISTORY_CAP = 500; // messages kept per player
	static constexpr int MC_CHAT_HISTORY_MAX_PLAYERS = 1000; // distinct names tracked this session
	std::vector<SMcPlayerChatHistory> m_vMcChatHistory;
	SMcPlayerChatHistory *McFindOrAddChatHistory(const char *pName);

	// MClient: session-wide, chronological, ALL-players chat log (independent of the per-player
	// buckets above) - exists purely so a flagged message can show real surrounding context
	// ("5-10 messages to each direction") instead of just that one player's own lines. Capped
	// and never trimmed, same tradeoff as m_vMcChatHistory.
	static constexpr int MC_GLOBAL_CHAT_LOG_CAP = 5000;
	std::vector<SMcGlobalChatEntry> m_vMcGlobalChatLog;

	enum
	{
		// client IDs for special messages
		CLIENT_MSG = -2,
		SERVER_MSG = -1,
	};

	enum
	{
		MODE_NONE = 0,
		MODE_ALL,
		MODE_TEAM,
	};

	enum
	{
		CHAT_SERVER = 0,
		CHAT_HIGHLIGHT,
		CHAT_CLIENT,
		CHAT_NUM,
	};

	int m_Mode;
	bool m_Show;
	bool m_CompletionUsed;
	int m_CompletionChosen;
	char m_aCompletionBuffer[MAX_LINE_LENGTH];
	int m_PlaceholderOffset;
	int m_PlaceholderLength;
	static char ms_aDisplayText[MAX_LINE_LENGTH];
	class CRateablePlayer
	{
	public:
		int m_ClientId;
		int m_Score;
	};
	CRateablePlayer m_aPlayerCompletionList[MAX_CLIENTS];
	int m_PlayerCompletionListLength;

	struct CCommand
	{
		char m_aName[IConsole::TEMPCMD_NAME_LENGTH];
		char m_aParams[IConsole::TEMPCMD_PARAMS_LENGTH];
		char m_aHelpText[IConsole::TEMPCMD_HELP_LENGTH];

		CCommand() = default;
		CCommand(const char *pName, const char *pParams, const char *pHelpText)
		{
			str_copy(m_aName, pName);
			str_copy(m_aParams, pParams);
			str_copy(m_aHelpText, pHelpText);
		}

		bool operator<(const CCommand &Other) const { return str_comp(m_aName, Other.m_aName) < 0; }
		bool operator<=(const CCommand &Other) const { return str_comp(m_aName, Other.m_aName) <= 0; }
		bool operator==(const CCommand &Other) const { return str_comp(m_aName, Other.m_aName) == 0; }
	};

	std::vector<CCommand> m_vServerCommands;
	bool m_ServerCommandsNeedSorting;

	struct CHistoryEntry
	{
		int m_Team;
		char m_aText[1];
	};
	CHistoryEntry *m_pHistoryEntry;
	CStaticRingBuffer<CHistoryEntry, 64 * 1024, CRingBufferBase::FLAG_RECYCLE> m_History;
	int m_PendingChatCounter;
	int64_t m_LastChatSend;
	int64_t m_NextAutoSpecAttempt = 0; // MClient: mc_auto_spec retry cooldown
	int64_t m_aLastSoundPlayed[CHAT_NUM];
	bool m_IsInputCensored;
	char m_aCurrentInputText[MAX_LINE_LENGTH];
	bool m_EditingNewLine;

	bool m_ServerSupportsCommandInfo;

	static void ConSay(IConsole::IResult *pResult, void *pUserData);
	static void ConSayTeam(IConsole::IResult *pResult, void *pUserData);
	static void ConChat(IConsole::IResult *pResult, void *pUserData);
	static void ConShowChat(IConsole::IResult *pResult, void *pUserData);
	static void ConEcho(IConsole::IResult *pResult, void *pUserData);
	static void ConClearChat(IConsole::IResult *pResult, void *pUserData);

	static void ConchainChatOld(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);
	static void ConchainChatFontSize(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);
	static void ConchainChatWidth(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);

	bool LineShouldHighlight(const char *pLine, const char *pName);
	void StoreSave(const char *pText);

public:
	CChat();
	int Sizeof() const override { return sizeof(*this); }

	static constexpr float MESSAGE_TEE_PADDING_RIGHT = 0.5f;

	bool IsActive() const { return m_Mode != MODE_NONE; }
	// MClient: every player name tracked this session (see m_vMcChatHistory) - for the "Chat
	// History" settings tab's player list.
	const std::vector<SMcPlayerChatHistory> &McAllChatHistory() const { return m_vMcChatHistory; }
	// MClient: one player's message history for this session, or nullptr if that name hasn't
	// said anything yet.
	const SMcPlayerChatHistory *McChatHistoryByName(const char *pName) const;
	SMcPlayerChatHistory *McChatHistoryByName(const char *pName);
	// MClient: the full session-wide, all-players chronological log - for pulling context
	// around a flagged SMcChatHistoryEntry via its m_GlobalLogIndex.
	const std::vector<SMcGlobalChatEntry> &McGlobalChatLog() const { return m_vMcGlobalChatLog; }
	void AddLine(int ClientId, int Team, const char *pLine);
	void EnableMode(int Team);
	void DisableMode();
	void RegisterCommand(const char *pName, const char *pParams, const char *pHelpText);
	void UnregisterCommand(const char *pName);
	void Echo(const char *pString);

	void OnWindowResize() override;
	void OnConsoleInit() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnRender() override;
	void OnPrepareLines(float y);
	void Reset();
	void OnRelease() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	bool OnInput(const IInput::CEvent &Event) override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override; // MClient
	void OnInit() override;

	void RebuildChat();
	void ClearLines();

	void EnsureCoherentFontSize() const;
	void EnsureCoherentWidth() const;

	float FontSize() const { return g_Config.m_ClChatFontSize / 10.0f; }
	float MessagePaddingX() const { return FontSize() * (5 / 6.f); }
	float MessagePaddingY() const { return FontSize() * (1 / 6.f); }
	float MessageTeeSize() const { return FontSize() * (7 / 6.f); }
	float MessageRounding() const { return FontSize() * (1 / 2.f); }

	// ----- send functions -----

	// Sends a chat message to the server.
	//
	// @param Team MODE_ALL=0 MODE_TEAM=1
	// @param pLine the chat message
	void SendChat(int Team, const char *pLine);

	// Sends a chat message to the server.
	//
	// It uses a queue with a maximum of 3 entries
	// that ensures there is a minimum delay of one second
	// between sent messages.
	//
	// It uses team or public chat depending on m_Mode.
	void SendChatQueued(const char *pLine);

	// MClient: sends a message that's already been through translation (or was left as-is
	// because translation failed/was skipped) - bypasses TryTranslateOutgoingChat so it can't
	// loop back into another translation.
	void SendTranslatedChatQueued(int Team, const char *pLine);
};
#endif
