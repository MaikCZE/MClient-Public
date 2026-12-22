/* MClient: personal per-map stats page (Settings -> MClient -> Stats). */
#include "menus.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/textrender.h>

#include <game/client/components/mclient/map_stats.h>
#include <game/client/gameclient.h>
#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>

#include <algorithm>
#include <ctime>
#include <vector>

namespace
{
enum
{
	MC_STATS_SORT_TIME = 0,
	MC_STATS_SORT_KILLS,
	MC_STATS_SORT_DEATHS,
	MC_STATS_SORT_SAVES,
	MC_STATS_SORT_ALIVE,
	MC_STATS_SORT_RECENT,
	MC_STATS_SORT_COUNT,
};

struct SMcStatsColumns
{
	CUIRect m_Map, m_Played, m_Spec, m_Kills, m_Deaths, m_Saves, m_Alive, m_Visits, m_Last;
};

SMcStatsColumns SplitStatsColumns(CUIRect Row)
{
	SMcStatsColumns Cols;
	Row.VSplitRight(110.0f, &Row, &Cols.m_Last);
	Row.VSplitRight(50.0f, &Row, &Cols.m_Visits);
	Row.VSplitRight(80.0f, &Row, &Cols.m_Alive);
	Row.VSplitRight(55.0f, &Row, &Cols.m_Saves);
	Row.VSplitRight(60.0f, &Row, &Cols.m_Deaths);
	Row.VSplitRight(50.0f, &Row, &Cols.m_Kills);
	Row.VSplitRight(80.0f, &Row, &Cols.m_Spec);
	Row.VSplitRight(80.0f, &Row, &Cols.m_Played);
	Cols.m_Map = Row;
	return Cols;
}
} // namespace

void CMenus::RenderMcMapStats(CUIRect MainView)
{
	const float MarginSmall = 5.0f;
	const float HeadlineFontSize = 20.0f;
	const float LineSize = 20.0f;
	const float FontSize = 13.0f;
	CUIRect Label, Row;

	const CMcMapStats &MapStats = GameClient()->m_McMapStats;
	const std::vector<SMcMapStats> &vAll = MapStats.AllStats();

	MainView.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &MainView);
	Ui()->DoLabel(&Label, "Map stats", HeadlineFontSize, TEXTALIGN_ML);

	MainView.HSplitTop(16.0f, &Label, &MainView);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, "Only stored on this PC, next to the MClient exe. Kills = respawns, deaths = times you got frozen, longest alive = longest time unfrozen after crossing the start, save = someone unfreezes within 3s after you hooked/hammered them.", 11.0f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
	MainView.HSplitTop(MarginSmall, nullptr, &MainView);

	char aBuf[256], aPlayed[32], aSpec[32];

	// Current map summary
	MainView.HSplitTop(LineSize, &Label, &MainView);
	if(const SMcMapStats *pCur = MapStats.CurrentStats())
	{
		CMcMapStats::FormatDuration(pCur->m_PlayedSeconds, aPlayed, sizeof(aPlayed));
		char aBest[32], aNow[32];
		CMcMapStats::FormatDuration(pCur->m_LongestAliveSeconds, aBest, sizeof(aBest));
		CMcMapStats::FormatDuration(MapStats.CurrentAliveSeconds(), aNow, sizeof(aNow));
		str_format(aBuf, sizeof(aBuf), "Now on %s: played %s, %d kills, %d deaths, %d saves, alive now %s (best %s)", pCur->m_Map.c_str(), aPlayed, pCur->m_Kills, pCur->m_Deaths, pCur->m_Saves, aNow, aBest);
		Ui()->DoLabel(&Label, aBuf, 14.0f, TEXTALIGN_ML);
	}
	else
	{
		Ui()->DoLabel(&Label, "Not on a map right now", 14.0f, TEXTALIGN_ML);
	}

	// Totals across all maps
	double TotalPlayed = 0.0, TotalSpec = 0.0;
	int TotalKills = 0, TotalDeaths = 0, TotalSaves = 0;
	for(const SMcMapStats &Stats : vAll)
	{
		TotalPlayed += Stats.m_PlayedSeconds;
		TotalSpec += Stats.m_SpecSeconds;
		TotalKills += Stats.m_Kills;
		TotalDeaths += Stats.m_Deaths;
		TotalSaves += Stats.m_Saves;
	}
	CMcMapStats::FormatDuration(TotalPlayed, aPlayed, sizeof(aPlayed));
	CMcMapStats::FormatDuration(TotalSpec, aSpec, sizeof(aSpec));
	MainView.HSplitTop(LineSize, &Label, &MainView);
	str_format(aBuf, sizeof(aBuf), "All maps (%d): played %s, spectated %s, %d kills, %d deaths, %d saves", (int)vAll.size(), aPlayed, aSpec, TotalKills, TotalDeaths, TotalSaves);
	Ui()->DoLabel(&Label, aBuf, 14.0f, TEXTALIGN_ML);
	MainView.HSplitTop(MarginSmall, nullptr, &MainView);

	// Search + sort
	static char s_aSearchBuf[64] = "";
	static CLineInput s_SearchInput;
	s_SearchInput.SetBuffer(s_aSearchBuf, sizeof(s_aSearchBuf));
	s_SearchInput.SetEmptyText("Search maps...");
	static int s_Sort = MC_STATS_SORT_TIME;
	static CButtonContainer s_aSortButtons[MC_STATS_SORT_COUNT];
	static const char *const s_apSortLabels[MC_STATS_SORT_COUNT] = {"Time", "Kills", "Deaths", "Saves", "Alive", "Recent"};

	MainView.HSplitTop(LineSize, &Row, &MainView);
	CUIRect SearchRect, SortRect;
	Row.VSplitMid(&SearchRect, &SortRect, 20.0f);
	Ui()->DoEditBox(&s_SearchInput, &SearchRect, 12.0f);
	CUIRect SortLabel;
	SortRect.VSplitLeft(50.0f, &SortLabel, &SortRect);
	Ui()->DoLabel(&SortLabel, "Sort:", 12.0f, TEXTALIGN_ML);
	const float SortButtonW = SortRect.w / MC_STATS_SORT_COUNT;
	for(int i = 0; i < MC_STATS_SORT_COUNT; i++)
	{
		CUIRect Button;
		SortRect.VSplitLeft(SortButtonW, &Button, &SortRect);
		Button.VMargin(1.5f, &Button);
		if(DoButton_Menu(&s_aSortButtons[i], s_apSortLabels[i], s_Sort == i, &Button, BUTTONFLAG_LEFT))
			s_Sort = i;
	}
	MainView.HSplitTop(MarginSmall, nullptr, &MainView);

	std::vector<int> vShown;
	vShown.reserve(vAll.size());
	for(int i = 0; i < (int)vAll.size(); i++)
	{
		if(s_aSearchBuf[0] != '\0' && !str_find_nocase(vAll[i].m_Map.c_str(), s_aSearchBuf))
			continue;
		vShown.push_back(i);
	}
	std::stable_sort(vShown.begin(), vShown.end(), [&](int A, int B) {
		const SMcMapStats &SA = vAll[A];
		const SMcMapStats &SB = vAll[B];
		switch(s_Sort)
		{
		case MC_STATS_SORT_KILLS: return SA.m_Kills > SB.m_Kills;
		case MC_STATS_SORT_DEATHS: return SA.m_Deaths > SB.m_Deaths;
		case MC_STATS_SORT_SAVES: return SA.m_Saves > SB.m_Saves;
		case MC_STATS_SORT_ALIVE: return SA.m_LongestAliveSeconds > SB.m_LongestAliveSeconds;
		case MC_STATS_SORT_RECENT: return SA.m_LastSeen > SB.m_LastSeen;
		default: return SA.m_PlayedSeconds + SA.m_SpecSeconds > SB.m_PlayedSeconds + SB.m_SpecSeconds;
		}
	});

	// Column headers
	MainView.HSplitTop(LineSize, &Row, &MainView);
	{
		SMcStatsColumns Cols = SplitStatsColumns(Row);
		Cols.m_Map.VSplitLeft(4.0f, nullptr, &Cols.m_Map);
		TextRender()->TextColor(ms_ThemeTextMuted);
		Ui()->DoLabel(&Cols.m_Map, "Map", 12.0f, TEXTALIGN_ML);
		Ui()->DoLabel(&Cols.m_Played, "Played", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Spec, "Spectated", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Kills, "Kills", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Deaths, "Deaths", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Saves, "Saves", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Alive, "Longest alive", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Visits, "Visits", 12.0f, TEXTALIGN_MR);
		Ui()->DoLabel(&Cols.m_Last, "Last played", 12.0f, TEXTALIGN_MR);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}

	if(vShown.empty())
	{
		MainView.HSplitTop(LineSize, &Label, &MainView);
		TextRender()->TextColor(0.6f, 0.6f, 0.6f, 1.0f);
		Ui()->DoLabel(&Label, vAll.empty() ? "No maps played yet - join a server and your stats will show up here" : "No maps match", 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		return;
	}

	const SMcMapStats *pCurrent = MapStats.CurrentStats();
	static CListBox s_ListBox;
	s_ListBox.DoStart(20.0f, vShown.size(), 1, 3, -1, &MainView);
	for(int Index : vShown)
	{
		const SMcMapStats &Stats = vAll[Index];
		const CListboxItem Item = s_ListBox.DoNextItem(&vAll[Index]);
		if(!Item.m_Visible)
			continue;

		SMcStatsColumns Cols = SplitStatsColumns(Item.m_Rect);
		Cols.m_Map.VSplitLeft(4.0f, nullptr, &Cols.m_Map);
		Cols.m_Last.VSplitRight(4.0f, &Cols.m_Last, nullptr);

		if(pCurrent == &Stats)
			TextRender()->TextColor(0.4f, 0.9f, 1.0f, 1.0f);

		SLabelProperties MapProps;
		MapProps.m_EnableWidthCheck = false;
		MapProps.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Cols.m_Map, Stats.m_Map.c_str(), FontSize, TEXTALIGN_ML, MapProps);

		CMcMapStats::FormatDuration(Stats.m_PlayedSeconds, aBuf, sizeof(aBuf));
		Ui()->DoLabel(&Cols.m_Played, aBuf, FontSize, TEXTALIGN_MR);
		CMcMapStats::FormatDuration(Stats.m_SpecSeconds, aBuf, sizeof(aBuf));
		Ui()->DoLabel(&Cols.m_Spec, aBuf, FontSize, TEXTALIGN_MR);
		str_format(aBuf, sizeof(aBuf), "%d", Stats.m_Kills);
		Ui()->DoLabel(&Cols.m_Kills, aBuf, FontSize, TEXTALIGN_MR);
		str_format(aBuf, sizeof(aBuf), "%d", Stats.m_Deaths);
		Ui()->DoLabel(&Cols.m_Deaths, aBuf, FontSize, TEXTALIGN_MR);
		str_format(aBuf, sizeof(aBuf), "%d", Stats.m_Saves);
		Ui()->DoLabel(&Cols.m_Saves, aBuf, FontSize, TEXTALIGN_MR);
		CMcMapStats::FormatDuration(Stats.m_LongestAliveSeconds, aBuf, sizeof(aBuf));
		Ui()->DoLabel(&Cols.m_Alive, aBuf, FontSize, TEXTALIGN_MR);
		str_format(aBuf, sizeof(aBuf), "%d", Stats.m_Visits);
		Ui()->DoLabel(&Cols.m_Visits, aBuf, FontSize, TEXTALIGN_MR);
		if(Stats.m_LastSeen > 0)
			str_timestamp_ex((time_t)Stats.m_LastSeen, aBuf, sizeof(aBuf), "%Y-%m-%d %H:%M");
		else
			str_copy(aBuf, "-");
		Ui()->DoLabel(&Cols.m_Last, aBuf, FontSize, TEXTALIGN_MR);

		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
	s_ListBox.DoEnd();
}
