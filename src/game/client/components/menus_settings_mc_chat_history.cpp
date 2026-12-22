/* MClient: session-wide chat history / infractions review, requested by Maik + Boahts. */
#include "menus.h"

#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/chat.h>
#include <game/client/gameclient.h>
#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>

#include <algorithm>
#include <cstdio>
#include <vector>

namespace
{
// Confusable/case-insensitive "does this player name match the search text" check, so
// searching "lecial" still finds a player named "Leciał" (stylized/lookalike characters) - same
// idea as ravendstone's site, per Boahts' Discord message.
bool McNameMatchesSearch(const char *pName, const char *pSearch)
{
	if(!pSearch || pSearch[0] == '\0')
		return true;

	char aNameLower[128];
	char aSearchLower[64];
	str_utf8_tolower(pName, aNameLower, sizeof(aNameLower));
	str_utf8_tolower(pSearch, aSearchLower, sizeof(aSearchLower));

	int aNameSkel[160];
	int aSearchSkel[80];
	const int NameLen = str_utf8_to_skeleton(aNameLower, aNameSkel, std::size(aNameSkel));
	const int SearchLen = str_utf8_to_skeleton(aSearchLower, aSearchSkel, std::size(aSearchSkel));
	if(SearchLen == 0)
		return true;
	if(SearchLen > NameLen)
		return false;
	for(int i = 0; i + SearchLen <= NameLen; i++)
	{
		bool Match = true;
		for(int j = 0; j < SearchLen; j++)
		{
			if(aNameSkel[i + j] != aSearchSkel[j])
			{
				Match = false;
				break;
			}
		}
		if(Match)
			return true;
	}
	return false;
}
} // namespace

void CMenus::RenderSettingsMcChatHistory(CUIRect MainView)
{
	const float MarginSmall = 5.0f;
	const float HeadlineFontSize = 20.0f;
	const float LineSize = 20.0f;

	CUIRect LeftColumn, RightColumn, Label, Row;
	MainView.VSplitLeft(230.0f, &LeftColumn, &RightColumn);
	RightColumn.VSplitLeft(MarginSmall * 2.0f, nullptr, &RightColumn);

	// ======================= Left: player list =======================
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Players", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	static char s_aSearchBuf[64] = "";
	static CLineInput s_SearchInput;
	s_SearchInput.SetBuffer(s_aSearchBuf, sizeof(s_aSearchBuf));
	s_SearchInput.SetEmptyText("Search players...");
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	Ui()->DoEditBox(&s_SearchInput, &Row, 12.0f);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	static int s_FlaggedOnly = 0;
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&s_FlaggedOnly, "Only flagged players", &s_FlaggedOnly, &Row, LineSize);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	const std::vector<SMcPlayerChatHistory> &vAllHistory = GameClient()->m_Chat.McAllChatHistory();
	std::vector<int> vShownIndices;
	vShownIndices.reserve(vAllHistory.size());
	for(int i = 0; i < (int)vAllHistory.size(); i++)
	{
		if(s_FlaggedOnly && vAllHistory[i].m_FlaggedCount == 0)
			continue;
		if(!McNameMatchesSearch(vAllHistory[i].m_aName, s_aSearchBuf))
			continue;
		vShownIndices.push_back(i);
	}

	static char s_aSelectedName[64] = "";
	int SelectedRow = -1;
	for(int i = 0; i < (int)vShownIndices.size(); i++)
	{
		if(str_comp(vAllHistory[vShownIndices[i]].m_aName, s_aSelectedName) == 0)
		{
			SelectedRow = i;
			break;
		}
	}

	if(vShownIndices.empty())
	{
		LeftColumn.HSplitTop(LineSize, &Label, &LeftColumn);
		TextRender()->TextColor(0.6f, 0.6f, 0.6f, 1.0f);
		Ui()->DoLabel(&Label, vAllHistory.empty() ? "No chat seen yet this session" : "No players match", 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	else
	{
		static CListBox s_PlayerListBox;
		s_PlayerListBox.DoStart(24.0f, vShownIndices.size(), 1, 3, SelectedRow, &LeftColumn);
		for(int i = 0; i < (int)vShownIndices.size(); i++)
		{
			const SMcPlayerChatHistory &History = vAllHistory[vShownIndices[i]];
			const CListboxItem Item = s_PlayerListBox.DoNextItem(&vAllHistory[vShownIndices[i]], SelectedRow == i);
			if(!Item.m_Visible)
				continue;

			CUIRect NameRect, CountRect;
			Item.m_Rect.VSplitRight(56.0f, &NameRect, &CountRect);
			CUIRect Text;
			NameRect.VMargin(4.0f, &Text);
			Ui()->DoLabel(&Text, History.m_aName, 13.0f, TEXTALIGN_ML);

			if(History.m_FlaggedCount > 0)
			{
				char aCount[16];
				str_format(aCount, sizeof(aCount), "%d", History.m_FlaggedCount);
				CUIRect CountText;
				CountRect.VMargin(4.0f, &CountText);
				TextRender()->TextColor(0.15f, 0.95f, 0.95f, 1.0f);
				Ui()->DoLabel(&CountText, aCount, 12.0f, TEXTALIGN_MR);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
		}
		const int NewSelectedRow = s_PlayerListBox.DoEnd();
		if(NewSelectedRow >= 0 && NewSelectedRow < (int)vShownIndices.size())
			str_copy(s_aSelectedName, vAllHistory[vShownIndices[NewSelectedRow]].m_aName, sizeof(s_aSelectedName));
	}

	// ======================= Right: selected player's messages =======================
	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	if(s_aSelectedName[0] != '\0')
	{
		char aTitle[96];
		str_format(aTitle, sizeof(aTitle), "History: %s", s_aSelectedName);
		Ui()->DoLabel(&Label, aTitle, HeadlineFontSize, TEXTALIGN_ML);
	}
	else
	{
		Ui()->DoLabel(&Label, "Select a player", HeadlineFontSize, TEXTALIGN_ML);
	}
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	if(s_aSelectedName[0] == '\0')
		return;

	const SMcPlayerChatHistory *pSelected = GameClient()->m_Chat.McChatHistoryByName(s_aSelectedName);
	if(!pSelected || pSelected->m_vEntries.empty())
	{
		RightColumn.HSplitTop(LineSize, &Label, &RightColumn);
		TextRender()->TextColor(0.6f, 0.6f, 0.6f, 1.0f);
		Ui()->DoLabel(&Label, "No messages", 13.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		return;
	}

	// MClient: reset the message selection whenever the selected player changes, so a stale
	// index from a previous player's (differently-sized) history doesn't carry over.
	static char s_aContextPlayer[64] = "";
	static int s_SelectedMsgIndex = -1;
	if(str_comp(s_aContextPlayer, s_aSelectedName) != 0)
	{
		str_copy(s_aContextPlayer, s_aSelectedName, sizeof(s_aContextPlayer));
		s_SelectedMsgIndex = -1;
	}

	// Boahts (Discord): "you see the insult and 5-10 messages to each direction for context" -
	// reserve a bottom panel that shows the surrounding all-players chat once a message below is
	// clicked.
	constexpr int MC_CONTEXT_RADIUS = 8;
	CUIRect ContextPanel;
	RightColumn.HSplitBottom(160.0f, &RightColumn, &ContextPanel);
	RightColumn.HSplitBottom(MarginSmall, &RightColumn, nullptr);

	// MClient: translation for the selected message - fetched on selection (see below), not on
	// hover, so scrolling past messages doesn't fire a request for every one of them.
	CUIRect TranslationRow;
	RightColumn.HSplitBottom(18.0f, &RightColumn, &TranslationRow);
	RightColumn.HSplitBottom(MarginSmall, &RightColumn, nullptr);

	static CListBox s_MessageListBox;
	s_MessageListBox.DoStart(20.0f, pSelected->m_vEntries.size(), 1, 3, s_SelectedMsgIndex, &RightColumn);
	for(int i = 0; i < (int)pSelected->m_vEntries.size(); i++)
	{
		const SMcChatHistoryEntry &Entry = pSelected->m_vEntries[i];
		const CListboxItem Item = s_MessageListBox.DoNextItem(&pSelected->m_vEntries[i], i == s_SelectedMsgIndex);
		if(!Item.m_Visible)
			continue;
		CUIRect Text;
		Item.m_Rect.VMargin(4.0f, &Text);
		if(Entry.m_ModerationCategory != EMcModerationCategory::NONE)
			TextRender()->TextColor(0.15f, 0.95f, 0.95f, 1.0f);
		// MClient: DoLabel auto-shrinks the font down to 5px by default when text overflows its
		// rect, which made long messages unreadably tiny. Truncate with an ellipsis instead so
		// the font size stays constant.
		SLabelProperties LongMessageProps;
		LongMessageProps.m_EnableWidthCheck = false;
		LongMessageProps.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Text, Entry.m_aText, 13.0f, TEXTALIGN_ML, LongMessageProps);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	const int NewSelectedMsgIndex = s_MessageListBox.DoEnd();
	if(NewSelectedMsgIndex >= 0)
		s_SelectedMsgIndex = NewSelectedMsgIndex;

	if(s_SelectedMsgIndex >= 0 && s_SelectedMsgIndex < (int)pSelected->m_vEntries.size())
	{
		SMcPlayerChatHistory *pMutableSelected = GameClient()->m_Chat.McChatHistoryByName(s_aSelectedName);
		if(pMutableSelected && s_SelectedMsgIndex < (int)pMutableSelected->m_vEntries.size())
		{
			SMcChatHistoryEntry &SelectedForTranslate = pMutableSelected->m_vEntries[s_SelectedMsgIndex];
			GameClient()->m_Translate.TranslateHistoryEntry(SelectedForTranslate);

			const std::shared_ptr<CTranslateResponse> &pResponse = SelectedForTranslate.m_pTranslateResponse;
			TextRender()->TextColor(0.6f, 0.6f, 0.6f, 1.0f);
			if(!pResponse)
				Ui()->DoLabel(&TranslationRow, "Translating...", 12.0f, TEXTALIGN_ML);
			else if(pResponse->m_Error)
				Ui()->DoLabel(&TranslationRow, "Translation failed", 12.0f, TEXTALIGN_ML);
			else if(pResponse->m_Text[0] != '\0')
			{
				TextRender()->TextColor(TextRender()->DefaultTextColor());
				SLabelProperties TranslationProps;
				TranslationProps.m_EnableWidthCheck = false;
				TranslationProps.m_EllipsisAtEnd = true;
				char aTranslation[MC_CHAT_HISTORY_TEXT_LEN + 16];
				str_format(aTranslation, sizeof(aTranslation), "Translation: %s", pResponse->m_Text);
				Ui()->DoLabel(&TranslationRow, aTranslation, 12.0f, TEXTALIGN_ML, TranslationProps);
			}
			else
				Ui()->DoLabel(&TranslationRow, "Already in your target language", 12.0f, TEXTALIGN_ML);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}
	}

	// ======================= Bottom: context around the selected message =======================
	CUIRect ContextLabel;
	ContextPanel.HSplitTop(LineSize, &ContextLabel, &ContextPanel);
	Ui()->DoLabel(&ContextLabel, "Context", 14.0f, TEXTALIGN_ML);
	ContextPanel.HSplitTop(MarginSmall, nullptr, &ContextPanel);

	if(s_SelectedMsgIndex < 0 || s_SelectedMsgIndex >= (int)pSelected->m_vEntries.size())
	{
		TextRender()->TextColor(0.6f, 0.6f, 0.6f, 1.0f);
		Ui()->DoLabel(&ContextPanel, "Click a message above to see the chat around it", 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		return;
	}

	const SMcChatHistoryEntry &SelectedEntry = pSelected->m_vEntries[s_SelectedMsgIndex];
	if(SelectedEntry.m_GlobalLogIndex < 0)
	{
		TextRender()->TextColor(0.6f, 0.6f, 0.6f, 1.0f);
		Ui()->DoLabel(&ContextPanel, "No context available for this message", 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		return;
	}

	const std::vector<SMcGlobalChatEntry> &vGlobalLog = GameClient()->m_Chat.McGlobalChatLog();
	const int LoIndex = std::max(0, SelectedEntry.m_GlobalLogIndex - MC_CONTEXT_RADIUS);
	const int HiIndex = std::min((int)vGlobalLog.size() - 1, SelectedEntry.m_GlobalLogIndex + MC_CONTEXT_RADIUS);

	// MClient: click any context line to copy "Name: text" to the clipboard (e.g. for pasting
	// into a Discord report) - DoNextItem already treats a plain left-click as "select this
	// item", so WasItemSelected() after DoEnd() is enough to detect the click, no separate
	// button logic needed. Never keeps a persistent selection highlight (see the -1 passed to
	// DoStart below) since this list is a copy action, not a real selection.
	static CListBox s_ContextListBox;
	s_ContextListBox.DoStart(18.0f, HiIndex - LoIndex + 1, 1, 3, -1, &ContextPanel);
	for(int GlobalIndex = LoIndex; GlobalIndex <= HiIndex; GlobalIndex++)
	{
		const SMcGlobalChatEntry &GlobalEntry = vGlobalLog[GlobalIndex];
		const CListboxItem Item = s_ContextListBox.DoNextItem(&vGlobalLog[GlobalIndex]);
		if(!Item.m_Visible)
			continue;
		CUIRect Text;
		Item.m_Rect.VMargin(4.0f, &Text);
		char aLine[320];
		str_format(aLine, sizeof(aLine), "%s: %s", GlobalEntry.m_aName, GlobalEntry.m_aText);
		if(GlobalIndex == SelectedEntry.m_GlobalLogIndex)
			TextRender()->TextColor(0.15f, 0.95f, 0.95f, 1.0f);
		else if(GlobalEntry.m_ModerationCategory != EMcModerationCategory::NONE)
			TextRender()->TextColor(0.9f, 0.6f, 0.15f, 1.0f);
		// MClient: same fix as the message list above - truncate instead of shrinking the font.
		SLabelProperties ContextLineProps;
		ContextLineProps.m_EnableWidthCheck = false;
		ContextLineProps.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Text, aLine, 12.0f, TEXTALIGN_ML, ContextLineProps);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	const int NewContextSelected = s_ContextListBox.DoEnd();
	if(s_ContextListBox.WasItemSelected())
	{
		const int ClickedGlobalIndex = LoIndex + NewContextSelected;
		if(ClickedGlobalIndex >= LoIndex && ClickedGlobalIndex <= HiIndex)
		{
			const SMcGlobalChatEntry &ClickedEntry = vGlobalLog[ClickedGlobalIndex];
			char aCopied[320];
			str_format(aCopied, sizeof(aCopied), "%s: %s", ClickedEntry.m_aName, ClickedEntry.m_aText);
			Input()->SetClipboardText(aCopied);
		}
	}
}
