// TClient: War List settings tab. Feature-equivalent port of
// https://github.com/TaterClient/TClient's RenderSettingsTClientWarList, laid out with this
// codebase's own UI conventions (3 columns instead of upstream's 4, using this fork's actual
// available helpers) rather than a literal line-for-line copy of code that depended on several
// TClient-only helper functions this fork doesn't have.
#include "menus.h"

#include <base/str.h>

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/tclient/warlist.h>
#include <game/client/gameclient.h>
#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <algorithm>
#include <vector>

void CMenus::PopupConfirmRemoveWarType()
{
	if(m_pTcRemoveWarType)
		GameClient()->m_WarList.RemoveWarType(m_pTcRemoveWarType->m_aWarName);
	m_pTcRemoveWarType = nullptr;
}

void CMenus::RenderSettingsTClientWarList(CUIRect MainView)
{
	const float MarginSmall = 5.0f;
	const float HeadlineFontSize = 18.0f;
	const float HeadlineHeight = HeadlineFontSize + MarginSmall;
	const float LineSize = 20.0f;
	const float StandardFontSize = 13.0f;

	CUIRect Column1, Column2, Column3, Label, Row, Button, ButtonL, ButtonR;
	MainView.VSplitLeft(280.0f, &Column1, &MainView);
	MainView.VSplitLeft(MarginSmall * 2.0f, nullptr, &MainView);
	MainView.VSplitLeft(240.0f, &Column2, &MainView);
	MainView.VSplitLeft(MarginSmall * 2.0f, nullptr, &MainView);
	Column3 = MainView;

	static char s_aEntryName[MAX_NAME_LENGTH] = "";
	static char s_aEntryClan[MAX_CLAN_LENGTH] = "";
	static char s_aEntryReason[MAX_WARLIST_REASON_LENGTH] = "";
	static bool s_IsName = true;
	static bool s_IsClan = false;
	static CWarEntry *s_pSelectedEntry = nullptr;
	static CWarType *s_pSelectedType = GameClient()->m_WarList.m_WarTypes[0];

	// ======================= Column 1: War Entries =======================
	Column1.HSplitTop(HeadlineHeight, &Label, &Column1);
	Ui()->DoLabel(&Label, Localize("War Entries"), HeadlineFontSize, TEXTALIGN_ML);
	Column1.HSplitTop(MarginSmall, nullptr, &Column1);

	static char s_aEntriesFilter[64] = "";
	static CLineInput s_EntriesFilterInput;
	s_EntriesFilterInput.SetBuffer(s_aEntriesFilter, sizeof(s_aEntriesFilter));
	s_EntriesFilterInput.SetEmptyText(Localize("Search entries..."));
	Column1.HSplitTop(LineSize, &Row, &Column1);
	Ui()->DoEditBox(&s_EntriesFilterInput, &Row, 12.0f);
	Column1.HSplitTop(MarginSmall, nullptr, &Column1);

	// Bottom part of Column1 is the add/edit entry form - carve it out before the list so the
	// list gets the remaining space rather than everything.
	CUIRect EntryForm;
	Column1.HSplitBottom(190.0f, &Column1, &EntryForm);
	Column1.HSplitBottom(MarginSmall, &Column1, nullptr);

	std::vector<CWarEntry *> vpFilteredEntries;
	for(CWarEntry &Entry : GameClient()->m_WarList.m_vWarEntries)
	{
		if(str_find_nocase(Entry.m_aName, s_aEntriesFilter) || str_find_nocase(Entry.m_aClan, s_aEntriesFilter) || str_find_nocase(Entry.m_pWarType->m_aWarName, s_aEntriesFilter))
			vpFilteredEntries.push_back(&Entry);
	}

	int SelectedOldEntry = -1;
	for(size_t i = 0; i < vpFilteredEntries.size(); i++)
	{
		if(vpFilteredEntries[i] == s_pSelectedEntry)
		{
			SelectedOldEntry = (int)i;
			break;
		}
	}

	static CListBox s_EntriesListBox;
	s_EntriesListBox.DoStart(28.0f, vpFilteredEntries.size(), 1, 3, SelectedOldEntry, &Column1);
	for(size_t i = 0; i < vpFilteredEntries.size(); i++)
	{
		CWarEntry *pEntry = vpFilteredEntries[i];
		const CListboxItem Item = s_EntriesListBox.DoNextItem(pEntry, SelectedOldEntry >= 0 && (size_t)SelectedOldEntry == i);
		if(!Item.m_Visible)
			continue;

		CUIRect EntryRect, DeleteButton, TypeLabel;
		Item.m_Rect.VSplitRight(22.0f, &EntryRect, &DeleteButton);
		DeleteButton.Margin(2.0f, &DeleteButton);
		static CButtonContainer s_aDeleteButtons[512];
		if(Ui()->DoButton_FontIcon(&s_aDeleteButtons[i % 512], FontIcon::TRASH, 0, &DeleteButton, BUTTONFLAG_LEFT))
		{
			GameClient()->m_WarList.RemoveWarEntry(pEntry);
			if(s_pSelectedEntry == pEntry)
				s_pSelectedEntry = nullptr;
			continue;
		}

		EntryRect.VMargin(4.0f, &EntryRect);
		EntryRect.HSplitMid(&EntryRect, &TypeLabel, MarginSmall);
		const char *pDisplayName = pEntry->m_aClan[0] != '\0' ? pEntry->m_aClan : pEntry->m_aName;
		Ui()->DoLabel(&EntryRect, pDisplayName, StandardFontSize, TEXTALIGN_ML);
		TextRender()->TextColor(pEntry->m_pWarType->m_Color);
		Ui()->DoLabel(&TypeLabel, pEntry->m_pWarType->m_aWarName, StandardFontSize, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	const int NewSelectedEntry = s_EntriesListBox.DoEnd();
	if(NewSelectedEntry != SelectedOldEntry && NewSelectedEntry >= 0 && NewSelectedEntry < (int)vpFilteredEntries.size())
	{
		s_pSelectedEntry = vpFilteredEntries[NewSelectedEntry];
		str_copy(s_aEntryName, s_pSelectedEntry->m_aName);
		str_copy(s_aEntryClan, s_pSelectedEntry->m_aClan);
		str_copy(s_aEntryReason, s_pSelectedEntry->m_aReason);
		s_IsClan = s_pSelectedEntry->m_aClan[0] != '\0';
		s_IsName = !s_IsClan;
		s_pSelectedType = s_pSelectedEntry->m_pWarType;
	}

	// ---- Add/Edit Entry form ----
	EntryForm.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &EntryForm);
	Ui()->DoLabel(&Label, Localize("Add / Edit Entry"), HeadlineFontSize - 2.0f, TEXTALIGN_ML);
	EntryForm.HSplitTop(MarginSmall, nullptr, &EntryForm);

	EntryForm.HSplitTop(LineSize, &Row, &EntryForm);
	Row.VSplitMid(&ButtonL, &ButtonR, MarginSmall);
	static unsigned char s_NameRadio, s_ClanRadio;
	if(DoButton_CheckBox_Common(&s_NameRadio, Localize("Name"), s_IsName ? "X" : "", &ButtonL, BUTTONFLAG_LEFT))
	{
		s_IsName = true;
		s_IsClan = false;
	}
	if(DoButton_CheckBox_Common(&s_ClanRadio, Localize("Clan"), s_IsClan ? "X" : "", &ButtonR, BUTTONFLAG_LEFT))
	{
		s_IsName = false;
		s_IsClan = true;
	}
	EntryForm.HSplitTop(MarginSmall, nullptr, &EntryForm);

	static CLineInput s_NameInput, s_ClanInput, s_ReasonInput;
	s_NameInput.SetBuffer(s_aEntryName, sizeof(s_aEntryName));
	s_NameInput.SetEmptyText(Localize("Name"));
	s_ClanInput.SetBuffer(s_aEntryClan, sizeof(s_aEntryClan));
	s_ClanInput.SetEmptyText(Localize("Clan"));
	EntryForm.HSplitTop(LineSize, &Row, &EntryForm);
	Ui()->DoEditBox(s_IsName ? &s_NameInput : &s_ClanInput, &Row, 12.0f);
	EntryForm.HSplitTop(MarginSmall, nullptr, &EntryForm);

	s_ReasonInput.SetBuffer(s_aEntryReason, sizeof(s_aEntryReason));
	s_ReasonInput.SetEmptyText(Localize("Reason"));
	EntryForm.HSplitTop(LineSize, &Row, &EntryForm);
	Ui()->DoEditBox(&s_ReasonInput, &Row, 12.0f);
	EntryForm.HSplitTop(MarginSmall, nullptr, &EntryForm);

	EntryForm.HSplitTop(HeadlineFontSize + MarginSmall, &Row, &EntryForm);
	TextRender()->TextColor(s_pSelectedType->m_Color);
	Ui()->DoLabel(&Row, s_pSelectedType->m_aWarName, HeadlineFontSize - 2.0f, TEXTALIGN_MC);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
	EntryForm.HSplitTop(MarginSmall, nullptr, &EntryForm);

	EntryForm.HSplitTop(LineSize, &Row, &EntryForm);
	Row.VSplitMid(&ButtonL, &ButtonR, MarginSmall);
	static CButtonContainer s_AddEntryButton, s_OverrideEntryButton;
	if(Ui()->DoButton_PopupMenu(&s_AddEntryButton, Localize("Add"), &ButtonL, 12.0f, TEXTALIGN_MC, 0.0f, false, true))
	{
		if(s_aEntryName[0] != '\0' || s_aEntryClan[0] != '\0')
			GameClient()->m_WarList.AddWarEntry(s_IsName ? s_aEntryName : "", s_IsClan ? s_aEntryClan : "", s_aEntryReason, s_pSelectedType->m_aWarName);
	}
	if(Ui()->DoButton_PopupMenu(&s_OverrideEntryButton, Localize("Override selected"), &ButtonR, 12.0f, TEXTALIGN_MC, 0.0f, false, s_pSelectedEntry != nullptr))
	{
		if(s_pSelectedEntry)
		{
			str_copy(s_pSelectedEntry->m_aName, s_IsName ? s_aEntryName : "");
			str_copy(s_pSelectedEntry->m_aClan, s_IsClan ? s_aEntryClan : "");
			str_copy(s_pSelectedEntry->m_aReason, s_aEntryReason);
			s_pSelectedEntry->m_pWarType = s_pSelectedType;
		}
	}

	// ======================= Column 2: War Types + Settings =======================
	Column2.HSplitTop(HeadlineHeight, &Label, &Column2);
	Ui()->DoLabel(&Label, Localize("War Groups"), HeadlineFontSize, TEXTALIGN_ML);
	Column2.HSplitTop(MarginSmall, nullptr, &Column2);

	CUIRect TypeList;
	Column2.HSplitTop(140.0f, &TypeList, &Column2);
	Column2.HSplitTop(MarginSmall, nullptr, &Column2);

	int SelectedOldType = -1;
	for(int i = 0; i < (int)GameClient()->m_WarList.m_WarTypes.size(); i++)
	{
		if(GameClient()->m_WarList.m_WarTypes[i] == s_pSelectedType)
		{
			SelectedOldType = i;
			break;
		}
	}

	m_pTcRemoveWarType = nullptr;
	static CListBox s_TypeListBox;
	s_TypeListBox.DoStart(24.0f, GameClient()->m_WarList.m_WarTypes.size(), 1, 3, SelectedOldType, &TypeList);
	for(int i = 0; i < (int)GameClient()->m_WarList.m_WarTypes.size(); i++)
	{
		CWarType *pType = GameClient()->m_WarList.m_WarTypes[i];
		const CListboxItem Item = s_TypeListBox.DoNextItem(pType, SelectedOldType == i);
		if(!Item.m_Visible)
			continue;

		CUIRect TypeRect = Item.m_Rect;
		if(pType->m_Removable)
		{
			CUIRect DeleteButton;
			TypeRect.VSplitRight(20.0f, &TypeRect, &DeleteButton);
			DeleteButton.Margin(2.0f, &DeleteButton);
			static CButtonContainer s_aTypeDeleteButtons[128];
			if(Ui()->DoButton_FontIcon(&s_aTypeDeleteButtons[i % 128], FontIcon::TRASH, 0, &DeleteButton, BUTTONFLAG_LEFT))
				m_pTcRemoveWarType = pType;
		}
		TypeRect.VMargin(4.0f, &TypeRect);
		TextRender()->TextColor(pType->m_Color);
		Ui()->DoLabel(&TypeRect, pType->m_aWarName, StandardFontSize, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	const int NewSelectedType = s_TypeListBox.DoEnd();
	if(NewSelectedType != SelectedOldType && NewSelectedType >= 0)
		s_pSelectedType = GameClient()->m_WarList.m_WarTypes[NewSelectedType];

	if(m_pTcRemoveWarType != nullptr)
	{
		char aMessage[256];
		str_format(aMessage, sizeof(aMessage), Localize("Remove '%s' from your war groups? Its entries fall back to 'none'."), m_pTcRemoveWarType->m_aWarName);
		PopupConfirm(Localize("Remove War Group"), aMessage, Localize("Yes"), Localize("No"), &CMenus::PopupConfirmRemoveWarType);
	}

	static char s_aTypeName[MAX_WARLIST_TYPE_LENGTH] = "";
	static unsigned int s_TypeColorValue = 0;
	static CWarType *s_pColorPickerForType = nullptr;
	if(s_pColorPickerForType != s_pSelectedType)
	{
		str_copy(s_aTypeName, s_pSelectedType->m_aWarName);
		s_TypeColorValue = color_cast<ColorHSLA>(s_pSelectedType->m_Color).Pack(false);
		s_pColorPickerForType = s_pSelectedType;
	}

	static CLineInput s_TypeNameInput;
	s_TypeNameInput.SetBuffer(s_aTypeName, sizeof(s_aTypeName));
	s_TypeNameInput.SetEmptyText(Localize("Group name"));
	Column2.HSplitTop(LineSize, &Row, &Column2);
	Ui()->DoEditBox(&s_TypeNameInput, &Row, 12.0f);
	Column2.HSplitTop(MarginSmall, nullptr, &Column2);

	static CButtonContainer s_GroupColorPicker;
	ColorHSLA PickedColor = DoLine_ColorPicker(&s_GroupColorPicker, 20.0f, 12.0f, 4.0f, &Column2, Localize("Color"), &s_TypeColorValue, ColorRGBA(1.0f, 1.0f, 1.0f), true);
	ColorRGBA GroupColor = color_cast<ColorRGBA>(PickedColor);

	Column2.HSplitTop(LineSize, &Row, &Column2);
	Row.VSplitMid(&ButtonL, &ButtonR, MarginSmall);
	static CButtonContainer s_AddGroupButton, s_OverrideGroupButton;
	const bool GroupNameTaken = str_comp(GameClient()->m_WarList.FindWarType(s_aTypeName)->m_aWarName, "none") != 0 || str_comp(s_aTypeName, "none") == 0;
	if(Ui()->DoButton_PopupMenu(&s_AddGroupButton, Localize("Add group"), &ButtonL, 12.0f, TEXTALIGN_MC, 0.0f, false, !GroupNameTaken))
		GameClient()->m_WarList.AddWarType(s_aTypeName, GroupColor);
	if(Ui()->DoButton_PopupMenu(&s_OverrideGroupButton, Localize("Override"), &ButtonR, 12.0f, TEXTALIGN_MC, 0.0f, false, NewSelectedType > 0))
	{
		if(s_aTypeName[0] != '\0')
		{
			str_copy(s_pSelectedType->m_aWarName, s_aTypeName);
			s_pSelectedType->m_Color = GroupColor;
		}
	}

	Column2.HSplitTop(MarginSmall * 2.0f, nullptr, &Column2);
	Column2.HSplitTop(HeadlineHeight, &Label, &Column2);
	Ui()->DoLabel(&Label, Localize("Settings"), HeadlineFontSize, TEXTALIGN_ML);
	Column2.HSplitTop(MarginSmall, nullptr, &Column2);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcWarList, Localize("Enable war list"), &g_Config.m_TcWarList, &Column2, LineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcWarListChat, Localize("Colors in chat"), &g_Config.m_TcWarListChat, &Column2, LineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcWarListScoreboard, Localize("Colors in scoreboard"), &g_Config.m_TcWarListScoreboard, &Column2, LineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcWarListSpectate, Localize("Colors in spectator list"), &g_Config.m_TcWarListSpectate, &Column2, LineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcWarListShowClan, Localize("Show clan tag when clan is warred"), &g_Config.m_TcWarListShowClan, &Column2, LineSize);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcWarListAllowDuplicates, Localize("Allow duplicate entries"), &g_Config.m_TcWarListAllowDuplicates, &Column2, LineSize);

	// ======================= Column 3: Online Players =======================
	Column3.HSplitTop(HeadlineHeight, &Label, &Column3);
	Ui()->DoLabel(&Label, Localize("Online Players"), HeadlineFontSize, TEXTALIGN_ML);
	Column3.HSplitTop(MarginSmall, nullptr, &Column3);

	static char s_aPlayerFilter[64] = "";
	static CLineInput s_PlayerFilterInput;
	s_PlayerFilterInput.SetBuffer(s_aPlayerFilter, sizeof(s_aPlayerFilter));
	s_PlayerFilterInput.SetEmptyText(Localize("Search players..."));
	Column3.HSplitTop(LineSize, &Row, &Column3);
	Ui()->DoEditBox(&s_PlayerFilterInput, &Row, 12.0f);
	Column3.HSplitTop(MarginSmall, nullptr, &Column3);

	static CListBox s_PlayerListBox;
	s_PlayerListBox.DoStart(24.0f, MAX_CLIENTS, 1, 3, -1, &Column3);
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_apPlayerInfos[i])
			continue;
		const CGameClient::CClientData &Client = GameClient()->m_aClients[i];
		if(s_aPlayerFilter[0] != '\0' && !str_find_nocase(Client.m_aName, s_aPlayerFilter) && !str_find_nocase(Client.m_aClan, s_aPlayerFilter))
			continue;

		const CListboxItem Item = s_PlayerListBox.DoNextItem(&GameClient()->m_aClients[i]);
		if(!Item.m_Visible)
			continue;

		CUIRect NameRect, ClanRect;
		Item.m_Rect.VSplitMid(&NameRect, &ClanRect);

		TextRender()->TextColor(GameClient()->m_WarList.GetWarData(i).m_NameColor);
		static CButtonContainer s_aNameButtons[MAX_CLIENTS];
		if(Ui()->DoButtonLogic(&s_aNameButtons[i], false, &NameRect, BUTTONFLAG_LEFT))
		{
			s_IsName = true;
			s_IsClan = false;
			str_copy(s_aEntryName, Client.m_aName);
		}
		Ui()->DoLabel(&NameRect, Client.m_aName, StandardFontSize, TEXTALIGN_ML);

		TextRender()->TextColor(GameClient()->m_WarList.GetWarData(i).m_ClanColor);
		static CButtonContainer s_aClanButtons[MAX_CLIENTS];
		if(Client.m_aClan[0] != '\0' && Ui()->DoButtonLogic(&s_aClanButtons[i], false, &ClanRect, BUTTONFLAG_LEFT))
		{
			s_IsName = false;
			s_IsClan = true;
			str_copy(s_aEntryClan, Client.m_aClan);
		}
		Ui()->DoLabel(&ClanRect, Client.m_aClan, StandardFontSize, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	s_PlayerListBox.DoEnd();
}
