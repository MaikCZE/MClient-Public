#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_TRANSLATE_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_TRANSLATE_H

#include <game/client/component.h>
#include <game/client/components/chat.h>

#include <memory>
#include <optional>
#include <vector>

class CTranslate;

// Matches CChat's private MAX_LINE_LENGTH (kept separate to avoid depending on CChat's
// private members).
constexpr int MC_TRANSLATE_LINE_LENGTH = 256;

class ITranslateBackend
{
public:
	virtual ~ITranslateBackend() = default;
	virtual const char *EncodeSource(const char *pSource) const;
	virtual const char *EncodeTarget(const char *pTarget) const;
	virtual bool CompareTargets(const char *pA, const char *pB) const;
	virtual const char *Name() const = 0;
	virtual std::optional<bool> Update(CTranslateResponse &Out) = 0;
};

// MClient: translates chat messages via an external HTTP translation service, ported from
// BestClient's translate feature (config vars renamed to the Mc prefix, HTTP requests adapted
// to vanilla DDNet's IHttp/HttpGet/HttpPostJson API). The in-chat translate popup/button UI is
// intentionally not ported; auto-translate is controlled via the MClient settings tab and the
// translate/translate_id/toggle_translate console commands.
class CTranslate : public CComponent
{
	class CTranslateJob
	{
	public:
		enum class EType
		{
			CHAT_LINE = 0,
			OUTGOING_CHAT,
			HISTORY_ENTRY,
		};

		EType m_Type = EType::CHAT_LINE;
		std::unique_ptr<ITranslateBackend> m_pBackend = nullptr;
		CChat::CLine *m_pLine = nullptr;
		std::shared_ptr<CTranslateResponse> m_pTranslateResponse = nullptr;
		int m_Team = 0;
		char m_aOriginalText[MC_TRANSLATE_LINE_LENGTH] = "";
		char m_aTextToTranslate[MC_TRANSLATE_LINE_LENGTH] = "";
		bool m_RespectIgnoredIncomingLanguages = false;
		// One retry on a failed request before giving up - the free backends fail
		// intermittently, more often on longer text.
		int m_RetriesLeft = 1;
	};
	std::vector<CTranslateJob> m_vJobs;

	static void ConTranslate(IConsole::IResult *pResult, void *pUserData);
	static void ConTranslateId(IConsole::IResult *pResult, void *pUserData);
	static void ConToggleTranslate(IConsole::IResult *pResult, void *pUserData);
	std::unique_ptr<ITranslateBackend> CreateBackend(const char *pText, const char *pSourceLanguage, const char *pTargetLanguage) const;
	const char *IncomingSourceLanguage() const;
	const char *IncomingTargetLanguage() const;
	const char *OutgoingSourceLanguage() const;
	const char *OutgoingTargetLanguage() const;
	bool IsIgnoredIncomingLanguage(const char *pLanguage) const;
	bool ShouldTranslateOutgoingChat(const char *pText) const;
	bool HasPendingJobs() const;
	void TranslateLine(CChat::CLine &Line, bool RespectIgnoredIncomingLanguages);

public:
	int Sizeof() const override { return sizeof(*this); }

	void OnConsoleInit() override;
	void OnRender() override;

	void Translate(int Id);
	void Translate(const char *pName);
	void Translate(CChat::CLine &Line);
	bool TryTranslateOutgoingChat(int Team, const char *pText);
	// MClient: on-demand translation for the Chat History settings tab - fetched once per entry
	// (cached on Entry.m_pTranslateResponse), triggered when a message is selected rather than
	// on hover, to avoid firing a request for every row the mouse passes over.
	void TranslateHistoryEntry(SMcChatHistoryEntry &Entry);

	void AutoTranslate(CChat::CLine &Line);
};

#endif
