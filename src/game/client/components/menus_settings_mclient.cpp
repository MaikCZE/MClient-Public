/* MClient: Aspect Ratio + Fast Input settings, ported from BestClient/TClient. */
#include "menus.h"

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/mclient/inputs.h>
#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>
#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>
#include <game/version.h>

#include <algorithm>
#include <cstdio>

// MClient: split into categories (Movement / Chat / HUD) so a page never has to cram every
// section onto one screen at once - it was overflowing past the bottom of the panel before.
enum
{
	MC_SETTINGS_CATEGORY_MOVEMENT = 0,
	MC_SETTINGS_CATEGORY_CHAT,
	MC_SETTINGS_CATEGORY_HUD,
	MC_SETTINGS_CATEGORY_GENERAL,
	MC_SETTINGS_CATEGORY_STATS,
	MC_SETTINGS_CATEGORY_TCLIENT,
	MC_SETTINGS_CATEGORY_EXTRAS,
	MC_SETTINGS_CATEGORY_PRO,
	MC_SETTINGS_CATEGORY_COUNT,
};

void CMenus::RenderSettingsMClient(CUIRect MainView)
{
	const float MarginSmall = 5.0f;
	const float MarginBetweenSections = 20.0f;

	CUIRect CategoryBar, LeftColumn, RightColumn;
	MainView.HSplitTop(24.0f, &CategoryBar, &MainView);
	MainView.HSplitTop(MarginSmall, nullptr, &MainView);

	static CButtonContainer s_aCategoryTabs[MC_SETTINGS_CATEGORY_COUNT];
	static const char *const s_apCategoryLabels[MC_SETTINGS_CATEGORY_COUNT] = {"Movement", "Chat", "HUD", "General", "Stats", "TClient", "Extras", "Pro"};
	static int s_McSettingsCategory = MC_SETTINGS_CATEGORY_MOVEMENT;
	const float TabWidth = CategoryBar.w / MC_SETTINGS_CATEGORY_COUNT;
	for(int i = 0; i < MC_SETTINGS_CATEGORY_COUNT; i++)
	{
		CUIRect Tab;
		CategoryBar.VSplitLeft(TabWidth, &Tab, &CategoryBar);
		Tab.VMargin(1.5f, &Tab);
		if(DoButton_Menu(&s_aCategoryTabs[i], s_apCategoryLabels[i], s_McSettingsCategory == i, &Tab, BUTTONFLAG_LEFT))
			s_McSettingsCategory = i;
	}

	if(s_McSettingsCategory == MC_SETTINGS_CATEGORY_STATS)
	{
		RenderMcMapStats(MainView);
		return;
	}

	MainView.VSplitMid(&LeftColumn, &RightColumn, MarginBetweenSections);

	switch(s_McSettingsCategory)
	{
	case MC_SETTINGS_CATEGORY_MOVEMENT:
		RenderMcAspectRatio(LeftColumn);
		RenderMcFastInput(RightColumn);
		break;
	case MC_SETTINGS_CATEGORY_CHAT:
		RenderMcChatModeration(LeftColumn);
		RenderMcChatTranslation(RightColumn);
		break;
	case MC_SETTINGS_CATEGORY_HUD:
		RenderMcFinishPrediction(LeftColumn);
		LeftColumn.HSplitTop(10.0f, nullptr, &LeftColumn);
		RenderMcCursor(LeftColumn);
		RenderMcTeamFreezeHud(RightColumn);
		break;
	case MC_SETTINGS_CATEGORY_GENERAL:
		RenderMcGeneral(LeftColumn);
		RenderMcOutlines(RightColumn);
		break;
	case MC_SETTINGS_CATEGORY_TCLIENT:
		RenderMcTClientFeatures(LeftColumn, RightColumn);
		break;
	case MC_SETTINGS_CATEGORY_EXTRAS:
		RenderMcUniqueFeatures(LeftColumn, RightColumn);
		break;
	case MC_SETTINGS_CATEGORY_PRO:
		RenderMcProFeatures(LeftColumn, RightColumn);
		break;
	}
}

void CMenus::RenderMcOutlines(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row, Button;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Outlines (TClient)", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutline, "Enable tile outlines", &g_Config.m_TcOutline, &Row, LineSize);
	if(g_Config.m_TcOutline)
	{
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutlineEntities, "Only show in entities", &g_Config.m_TcOutlineEntities, &Row, LineSize);

		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutlineFreeze, "Freeze / deep / live freeze", &g_Config.m_TcOutlineFreeze, &Row, LineSize);
		if(g_Config.m_TcOutlineFreeze)
		{
			Column.HSplitTop(LineSize, &Button, &Column);
			Ui()->DoScrollbarOption(&g_Config.m_TcOutlineWidthFreeze, &g_Config.m_TcOutlineWidthFreeze, &Button, "Freeze width", 1, 16, &CUi::ms_LinearScrollbarScale, 0, "px");
			static CButtonContainer s_FreezeColor;
			DoLine_ColorPicker(&s_FreezeColor, LineSize, 12.0f, MarginSmall, &Column, "Freeze color", &g_Config.m_TcOutlineColorFreeze, color_cast<ColorRGBA>(ColorHSLA(4294901760, true)));
		}

		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutlineUnfreeze, "Unfreeze / undeep", &g_Config.m_TcOutlineUnfreeze, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutlineSolid, "Solid / hook / unhook", &g_Config.m_TcOutlineSolid, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutlineKill, "Kill tiles", &g_Config.m_TcOutlineKill, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOutlineTele, "Teleporters", &g_Config.m_TcOutlineTele, &Row, LineSize);
	}

	Column.HSplitTop(MarginSmall * 2.0f, nullptr, &Column);
	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Extras (TClient)", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcNameplatePingCircle, "Ping circle on nameplates", &g_Config.m_TcNameplatePingCircle, &Row, LineSize);
	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcNameplateCountry, "Country flag on nameplates", &g_Config.m_TcNameplateCountry, &Row, LineSize);
	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcNameplateSkins, "Skin name on nameplates", &g_Config.m_TcNameplateSkins, &Row, LineSize);
	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcShowCenter, "Center screen crosshair", &g_Config.m_TcShowCenter, &Row, LineSize);
	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcRenderCursorSpec, "Center cursor in freeview spec", &g_Config.m_TcRenderCursorSpec, &Row, LineSize);
}

void CMenus::RenderMcTClientFeatures(CUIRect LeftColumn, CUIRect RightColumn)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row, Button;

	// Left column: Gameplay / Visuals / Ghosts / Bind Wheel
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Visuals & Gameplay", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcFrozenKatana, "Frozen katana", &g_Config.m_TcFrozenKatana, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcOldTeamColors, "Old rainbow team colors", &g_Config.m_TcOldTeamColors, &Row, LineSize);

	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);
	{
		static std::vector<CButtonContainer> s_aHammerButtons(3);
		static const std::vector<const char *> s_aHammerLabels = {"Off", "Rotate", "Swing"};
		static const std::vector<int> s_aHammerValues = {0, 1, 2};
		int Value = g_Config.m_TcHammerRotatesWithCursor;
		if(DoLine_RadioMenu(LeftColumn, "Hammer rotation", s_aHammerButtons, s_aHammerLabels, s_aHammerValues, Value))
			g_Config.m_TcHammerRotatesWithCursor = Value;
	}

	LeftColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &LeftColumn);
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Other Players' Ghosts", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcShowOthersGhosts, "Show unpredicted ghosts", &g_Config.m_TcShowOthersGhosts, &Row, LineSize);
	if(g_Config.m_TcShowOthersGhosts)
	{
		LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcHideFrozenGhosts, "Hide frozen ghosts", &g_Config.m_TcHideFrozenGhosts, &Row, LineSize);
		LeftColumn.HSplitTop(LineSize, &Button, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_TcUnpredGhostsAlpha, &g_Config.m_TcUnpredGhostsAlpha, &Button, "Ghost alpha", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	}

	LeftColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &LeftColumn);
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Bind Wheel", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcResetBindWheelMouse, "Reset mouse on open", &g_Config.m_TcResetBindWheelMouse, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Label, &LeftColumn);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, "F1: bind <key> +bindwheel", 12.0f, TEXTALIGN_ML);
	LeftColumn.HSplitTop(LineSize, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "add_bindwheel <name> <cmd>", 12.0f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());

	// Right column: Motion Trails & Status Bar
	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	Ui()->DoLabel(&Label, "Motion Trails", HeadlineFontSize, TEXTALIGN_ML);
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcTeeTrail, "Enable tee trails", &g_Config.m_TcTeeTrail, &Row, LineSize);
	if(g_Config.m_TcTeeTrail)
	{
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcTeeTrailOthers, "Show for other players", &g_Config.m_TcTeeTrailOthers, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcTeeTrailTaper, "Taper width over length", &g_Config.m_TcTeeTrailTaper, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcTeeTrailFade, "Fade alpha over length", &g_Config.m_TcTeeTrailFade, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Button, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_TcTeeTrailWidth, &g_Config.m_TcTeeTrailWidth, &Button, "Width", 1, 20, &CUi::ms_LinearScrollbarScale, 0, "");
		RightColumn.HSplitTop(LineSize, &Button, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_TcTeeTrailLength, &g_Config.m_TcTeeTrailLength, &Button, "Length", 5, 200, &CUi::ms_LinearScrollbarScale, 0, "");
		RightColumn.HSplitTop(LineSize, &Button, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_TcTeeTrailAlpha, &g_Config.m_TcTeeTrailAlpha, &Button, "Alpha", 1, 100, &CUi::ms_LinearScrollbarScale, 0, "%");

		static std::vector<CButtonContainer> s_aTrailModeButtons(4);
		static const std::vector<const char *> s_aTrailModeLabels = {"Solid", "Tee", "Rainbow", "Speed"};
		static const std::vector<int> s_aTrailModeValues = {1, 2, 3, 4};
		int Mode = g_Config.m_TcTeeTrailColorMode;
		if(DoLine_RadioMenu(RightColumn, "Color", s_aTrailModeButtons, s_aTrailModeLabels, s_aTrailModeValues, Mode))
			g_Config.m_TcTeeTrailColorMode = Mode;

		if(g_Config.m_TcTeeTrailColorMode == 1)
		{
			static CButtonContainer s_TrailColor;
			DoLine_ColorPicker(&s_TrailColor, LineSize, 12.0f, MarginSmall, &RightColumn, "Trail color", &g_Config.m_TcTeeTrailColor, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f));
		}
	}

	RightColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &RightColumn);
	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	Ui()->DoLabel(&Label, "Status Bar", HeadlineFontSize, TEXTALIGN_ML);
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcStatusBar, "Enable status bar", &g_Config.m_TcStatusBar, &Row, LineSize);
	if(g_Config.m_TcStatusBar)
	{
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcStatusBarLabels, "Show item labels", &g_Config.m_TcStatusBarLabels, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcStatusBar12HourClock, "12-hour clock", &g_Config.m_TcStatusBar12HourClock, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcStatusBarLocalTimeSeconds, "Show seconds", &g_Config.m_TcStatusBarLocalTimeSeconds, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Button, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_TcStatusBarHeight, &g_Config.m_TcStatusBarHeight, &Button, "Height", 4, 16, &CUi::ms_LinearScrollbarScale, 0, "");
		RightColumn.HSplitTop(LineSize, &Button, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_TcStatusBarAlpha, &g_Config.m_TcStatusBarAlpha, &Button, "Opacity", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
}

void CMenus::RenderMcUniqueFeatures(CUIRect LeftColumn, CUIRect RightColumn)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row;

	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Gameplay & Team Alerts", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McSplitDelta, "PB split delta (+/-s) at milestones", &g_Config.m_McSplitDelta, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McClutchMode, "Clutch mode badge & edge pulse", &g_Config.m_McClutchMode, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McSavedByToast, "'Saved by <name>!' toast", &g_Config.m_McSavedByToast, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McTeamMvp, "Team MVP crown (Team Stats HUD)", &g_Config.m_McTeamMvp, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McTeamCompass, "Team compass dot ring around tee", &g_Config.m_McTeamCompass, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McRescueArrow, "Off-screen frozen teammate arrows", &g_Config.m_McRescueArrow, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McAfkBadge, "AFK timer badge (30s+ idle)", &g_Config.m_McAfkBadge, &Row, LineSize);

	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	Ui()->DoLabel(&Label, "Visuals & Utilities", HeadlineFontSize, TEXTALIGN_ML);
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McCleanAura, "Clean run aura (30s/60s/120s)", &g_Config.m_McCleanAura, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFinishBurst, "Finish celebration burst", &g_Config.m_McFinishBurst, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFreezeMarkers, "Last 5 freeze spot markers", &g_Config.m_McFreezeMarkers, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McToastBanner, "Save streak & milestone toasts", &g_Config.m_McToastBanner, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McDemoMarkers, "Auto demo highlight markers", &g_Config.m_McDemoMarkers, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McAutoTheme, "Auto theme & wallpaper (time of day)", &g_Config.m_McAutoTheme, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McMuteUnfocused, "Auto-mute sound when alt-tabbed", &g_Config.m_McMuteUnfocused, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McSessionCard, "Show live session summary card", &g_Config.m_McSessionCard, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Label, &RightColumn);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, "F1: bind <key> \"toggle mc_session_card 0 1\"", 11.5f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());

	// Live Keystrokes Overlay (#4)
	LeftColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &LeftColumn);
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Live Keystrokes Overlay", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McKeystrokes, "Show keystrokes (A / D / Jump)", &g_Config.m_McKeystrokes, &Row, LineSize);
	if(g_Config.m_McKeystrokes)
	{
		CUIRect Slider;
		LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McKeystrokesMouse, "Show Fire / Hook", &g_Config.m_McKeystrokesMouse, &Row, LineSize);
		LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McKeystrokesSpec, "Show while spectating", &g_Config.m_McKeystrokesSpec, &Row, LineSize);
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McKeystrokesX, &g_Config.m_McKeystrokesX, &Slider, "Position X", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McKeystrokesY, &g_Config.m_McKeystrokesY, &Slider, "Position Y", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McKeystrokesScale, &g_Config.m_McKeystrokesScale, &Slider, "Scale", 60, 180, &CUi::ms_LinearScrollbarScale, 0, "%");
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McKeystrokesAlpha, &g_Config.m_McKeystrokesAlpha, &Slider, "Opacity", 20, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	}

	// Smooth Spec Camera (#7)
	RightColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &RightColumn);
	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	Ui()->DoLabel(&Label, "Smooth Spec Camera", HeadlineFontSize, TEXTALIGN_ML);
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McSmoothSpecCam, "Smooth spectate camera easing", &g_Config.m_McSmoothSpecCam, &Row, LineSize);
	if(g_Config.m_McSmoothSpecCam)
	{
		CUIRect Slider;
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McSmoothSpecCamSpeed, &g_Config.m_McSmoothSpecCamSpeed, &Slider, "Ease speed", 2, 30, &CUi::ms_LinearScrollbarScale, 0, "");
	}

	// Now Playing HUD (Spotify / YouTube Music / YouTube via Windows SMTC)
	RightColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &RightColumn);
	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	Ui()->DoLabel(&Label, "Now Playing HUD", HeadlineFontSize, TEXTALIGN_ML);
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McNowPlaying, "Show playing song (Spotify / YT Music)", &g_Config.m_McNowPlaying, &Row, LineSize);
	if(g_Config.m_McNowPlaying)
	{
		CUIRect Slider, Button;
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McNowPlayingShowPaused, "Show dimmed when paused", &g_Config.m_McNowPlayingShowPaused, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McNowPlayingShowSource, "Show app/browser name", &g_Config.m_McNowPlayingShowSource, &Row, LineSize);
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McNowPlayingScale, &g_Config.m_McNowPlayingScale, &Slider, "Scale", 60, 180, &CUi::ms_LinearScrollbarScale, 0, "%");
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McNowPlayingAlpha, &g_Config.m_McNowPlayingAlpha, &Slider, "Opacity", 20, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McNowPlayingMaxWidth, &g_Config.m_McNowPlayingMaxWidth, &Slider, "Max width", 120, 420, &CUi::ms_LinearScrollbarScale, 0, "");
		RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);
		RightColumn.HSplitTop(LineSize + 2.0f, &Button, &RightColumn);
		static CButtonContainer s_CustomizeNowPlayingBtn;
		if(DoButton_Menu(&s_CustomizeNowPlayingBtn, "Customize position (drag)", 0, &Button, BUTTONFLAG_LEFT))
			GameClient()->m_McNowPlaying.StartCustomizing();
	}
}

void CMenus::RenderMcProFeatures(CUIRect LeftColumn, CUIRect RightColumn)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row, Slider;

	// Left Column: Discord RPC, Presence Song, Media Controls, Mini-Map Radar
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Discord & Social", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McDiscordRpc, "Rich MClient Discord status", &g_Config.m_McDiscordRpc, &Row, LineSize);
	if(g_Config.m_McDiscordRpc)
	{
		LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McDiscordRpcSong, "Include Now Playing song in Discord", &g_Config.m_McDiscordRpcSong, &Row, LineSize);
	}
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McJoinToasts, "Notify when MClient player comes online", &g_Config.m_McJoinToasts, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McPresenceShareSong, "Share my playing song in MClient list", &g_Config.m_McPresenceShareSong, &Row, LineSize);
	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McNowPlayingArt, "Show album art in Now Playing HUD", &g_Config.m_McNowPlayingArt, &Row, LineSize);

	LeftColumn.HSplitTop(LineSize, &Label, &LeftColumn);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, "F1: mc_media_toggle / mc_media_next / mc_media_prev", 10.5f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());

	LeftColumn.HSplitTop(MarginSmall * 2.0f, nullptr, &LeftColumn);
	LeftColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &LeftColumn);
	Ui()->DoLabel(&Label, "Mini-Map Radar", HeadlineFontSize, TEXTALIGN_ML);
	LeftColumn.HSplitTop(MarginSmall, nullptr, &LeftColumn);

	LeftColumn.HSplitTop(LineSize, &Row, &LeftColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McMinimap, "Enable in-game mini-map radar", &g_Config.m_McMinimap, &Row, LineSize);
	if(g_Config.m_McMinimap)
	{
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McMinimapX, &g_Config.m_McMinimapX, &Slider, "Position X", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McMinimapY, &g_Config.m_McMinimapY, &Slider, "Position Y", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McMinimapSize, &g_Config.m_McMinimapSize, &Slider, "Size", 60, 180, &CUi::ms_LinearScrollbarScale, 0, "%");
		LeftColumn.HSplitTop(LineSize, &Slider, &LeftColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McMinimapAlpha, &g_Config.m_McMinimapAlpha, &Slider, "Opacity", 25, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	}

	// Right Column: Ping Graph, Practice Rings, Quick-Chat, Auto-SS, Crosshair Designer
	RightColumn.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &RightColumn);
	Ui()->DoLabel(&Label, "Gameplay & Tools", HeadlineFontSize, TEXTALIGN_ML);
	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);

	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McPracticeRings, "Hook/hammer practice timing rings", &g_Config.m_McPracticeRings, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McQuickChatWheel, "Quick-Chat radial wheel (+mc_quickchat)", &g_Config.m_McQuickChatWheel, &Row, LineSize);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McAutoSsFinish, "Auto-screenshot on map finish", &g_Config.m_McAutoSsFinish, &Row, LineSize);
	if(g_Config.m_McAutoSsFinish)
	{
		RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McAutoSsPbOnly, "Only screenshot on new PB", &g_Config.m_McAutoSsPbOnly, &Row, LineSize);
	}

	RightColumn.HSplitTop(MarginSmall, nullptr, &RightColumn);
	RightColumn.HSplitTop(LineSize, &Row, &RightColumn);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McPingGraph, "Live ping sparkline graph", &g_Config.m_McPingGraph, &Row, LineSize);
	if(g_Config.m_McPingGraph)
	{
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McPingGraphX, &g_Config.m_McPingGraphX, &Slider, "Graph X", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McPingGraphY, &g_Config.m_McPingGraphY, &Slider, "Graph Y", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		RightColumn.HSplitTop(LineSize, &Slider, &RightColumn);
		Ui()->DoScrollbarOption(&g_Config.m_McPingGraphScale, &g_Config.m_McPingGraphScale, &Slider, "Graph scale", 60, 180, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
}

void CMenus::RenderMcGeneral(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row;

	static CScrollRegion s_ScrollRegion;
	CScrollRegionParams ScrollParams;
	ScrollParams.m_ScrollUnit = 60.0f;
	s_ScrollRegion.Begin(&Column, &ScrollParams);
	if(s_ScrollRegion.ScrollbarShown())
		Column.VSplitRight(14.0f, &Column, nullptr);

	auto AddHeight = [&](float H, CUIRect *pOut) {
		CUIRect Tmp;
		Column.HSplitTop(H, pOut ? pOut : &Tmp, &Column);
		s_ScrollRegion.AddRect(pOut ? *pOut : Tmp);
	};

	AddHeight(HeadlineFontSize + MarginSmall, &Label);
	Ui()->DoLabel(&Label, "General", HeadlineFontSize, TEXTALIGN_ML);
	AddHeight(MarginSmall, nullptr);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McMiniVote, "Compact single-row vote HUD", &g_Config.m_McMiniVote, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McMovingTilesEntities, "Show moving tiles in entities", &g_Config.m_McMovingTilesEntities, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFocusMode, "Focus mode (hide HUD, chat & overlays)", &g_Config.m_McFocusMode, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McOnlinePresence, "Show MClient online count & [M] badges", &g_Config.m_McOnlinePresence, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McUpdateCheck, "Check for new MClient updates on startup", &g_Config.m_McUpdateCheck, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFinishSummary, "Finish summary card (Press ESC to close)", &g_Config.m_McFinishSummary, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McProgressBar, "Edge map progress bar", &g_Config.m_McProgressBar, &Row, LineSize);
	if(g_Config.m_McProgressBar)
	{
		CUIRect PbSlider;
		AddHeight(LineSize, &PbSlider);
		Ui()->DoScrollbarOption(&g_Config.m_McProgressBarPos, &g_Config.m_McProgressBarPos, &PbSlider, "Edge (0=Top, 1=Bottom)", 0, 1, &CUi::ms_LinearScrollbarScale, 0, "");
		AddHeight(LineSize, &PbSlider);
		Ui()->DoScrollbarOption(&g_Config.m_McProgressBarHeight, &g_Config.m_McProgressBarHeight, &PbSlider, "Bar thickness", 2, 8, &CUi::ms_LinearScrollbarScale, 0, "px");
	}

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFreezeMarkers, "Last 5 freeze spot markers", &g_Config.m_McFreezeMarkers, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McToastBanner, "Save streak & milestone toasts", &g_Config.m_McToastBanner, &Row, LineSize);

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McRescueArrow, "Off-screen frozen teammate arrows", &g_Config.m_McRescueArrow, &Row, LineSize);

	AddHeight(MarginSmall * 2.0f, nullptr);
	AddHeight(HeadlineFontSize + MarginSmall, &Label);
	Ui()->DoLabel(&Label, "UI Theme", HeadlineFontSize, TEXTALIGN_ML);
	AddHeight(MarginSmall, nullptr);

	static CButtonContainer s_aThemeButtons[McTheme::NUM_PRESETS];
	for(int i = 0; i < McTheme::NUM_PRESETS; i++)
	{
		CUIRect ThemeBtn, Swatch;
		AddHeight(22.0f, &ThemeBtn);
		AddHeight(3.0f, nullptr);
		ThemeBtn.VSplitLeft(18.0f, &Swatch, &ThemeBtn);
		Swatch.Margin(4.0f, &Swatch);
		Swatch.Draw(McTheme::PRESETS[i].m_Accent, IGraphics::CORNER_ALL, 4.0f);
		ThemeBtn.VSplitLeft(4.0f, nullptr, &ThemeBtn);
		if(DoButton_Menu(&s_aThemeButtons[i], McTheme::PRESETS[i].m_pName, g_Config.m_McUiTheme == i, &ThemeBtn, BUTTONFLAG_LEFT))
		{
			g_Config.m_McUiTheme = i;
			UpdateColors();
		}
	}

	AddHeight(MarginSmall, nullptr);
	const int PrevCustomAccent = g_Config.m_McThemeCustomAccent;
	const int PrevAccentColor = g_Config.m_McThemeAccentColor;
	const int PrevPanelAlpha = g_Config.m_McThemePanelAlpha;
	const int PrevRounding = g_Config.m_McThemeRounding;

	AddHeight(LineSize, &Row);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McThemeCustomAccent, "Custom accent color", &g_Config.m_McThemeCustomAccent, &Row, LineSize);
	if(g_Config.m_McThemeCustomAccent)
	{
		static CButtonContainer s_CustomAccentColor;
		CUIRect PickerArea;
		AddHeight(LineSize + MarginSmall, &PickerArea);
		DoLine_ColorPicker(&s_CustomAccentColor, LineSize, 12.0f, MarginSmall, &PickerArea, "Accent color", &g_Config.m_McThemeAccentColor, color_cast<ColorRGBA>(ColorHSLA(10813439, false)));
	}
	AddHeight(LineSize, &Row);
	Ui()->DoScrollbarOption(&g_Config.m_McThemePanelAlpha, &g_Config.m_McThemePanelAlpha, &Row, "Panel opacity", 30, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	AddHeight(LineSize, &Row);
	Ui()->DoScrollbarOption(&g_Config.m_McThemeRounding, &g_Config.m_McThemeRounding, &Row, "Corner roundness", 0, 14, &CUi::ms_LinearScrollbarScale, 0, "px");

	if(PrevCustomAccent != g_Config.m_McThemeCustomAccent || PrevAccentColor != g_Config.m_McThemeAccentColor || PrevPanelAlpha != g_Config.m_McThemePanelAlpha || PrevRounding != g_Config.m_McThemeRounding)
		UpdateColors();

	AddHeight(MarginSmall * 2.0f, nullptr);
	AddHeight(HeadlineFontSize + MarginSmall, &Label);
	CUIRect RefreshBtn;
	Label.VSplitRight(76.0f, &Label, &RefreshBtn);
	Ui()->DoLabel(&Label, "Menu Wallpaper", HeadlineFontSize, TEXTALIGN_ML);
	static CButtonContainer s_RefreshWpButton;
	RefreshBtn.HMargin(2.0f, &RefreshBtn);
	if(DoButton_Menu(&s_RefreshWpButton, "Refresh", 0, &RefreshBtn, BUTTONFLAG_LEFT))
		RefreshMcWallpapers();
	AddHeight(MarginSmall, nullptr);

	// Auto-loader from data/themes/*.png (#2)
	static CButtonContainer s_NoneWpButton;
	CUIRect WpBtn;
	AddHeight(20.0f, &WpBtn);
	AddHeight(2.0f, nullptr);
	if(DoButton_Menu(&s_NoneWpButton, "None", g_Config.m_McMenuWallpaper == 0, &WpBtn, BUTTONFLAG_LEFT))
		g_Config.m_McMenuWallpaper = 0;

	static std::vector<CButtonContainer> s_vWpButtons;
	if(s_vWpButtons.size() < m_vMcWallpapers.size())
		s_vWpButtons.resize(m_vMcWallpapers.size());

	for(size_t i = 0; i < m_vMcWallpapers.size(); i++)
	{
		AddHeight(20.0f, &WpBtn);
		AddHeight(2.0f, nullptr);
		const bool Selected = g_Config.m_McMenuWallpaper > 0 && str_comp_nocase(g_Config.m_McMenuWallpaperFile, m_vMcWallpapers[i].m_Filename.c_str()) == 0;
		if(DoButton_Menu(&s_vWpButtons[i], m_vMcWallpapers[i].m_DisplayName.c_str(), Selected, &WpBtn, BUTTONFLAG_LEFT))
		{
			g_Config.m_McMenuWallpaper = static_cast<int>(i) + 1;
			str_copy(g_Config.m_McMenuWallpaperFile, m_vMcWallpapers[i].m_Filename.c_str(), sizeof(g_Config.m_McMenuWallpaperFile));
			if(str_comp_nocase(m_vMcWallpapers[i].m_Filename.c_str(), "vice_sunset.png") == 0)
			{
				g_Config.m_McUiTheme = 1;
				UpdateColors();
			}
			else if(str_comp_nocase(m_vMcWallpapers[i].m_Filename.c_str(), "neon_city.png") == 0)
			{
				g_Config.m_McUiTheme = 5;
				UpdateColors();
			}
			else if(str_comp_nocase(m_vMcWallpapers[i].m_Filename.c_str(), "deep_space.png") == 0)
			{
				g_Config.m_McUiTheme = 4;
				UpdateColors();
			}
			else if(str_comp_nocase(m_vMcWallpapers[i].m_Filename.c_str(), "digital_rain.png") == 0)
			{
				g_Config.m_McUiTheme = 2;
				UpdateColors();
			}
		}
	}

	if(g_Config.m_McMenuWallpaper > 0)
	{
		CUIRect DimBtn;
		AddHeight(MarginSmall, nullptr);
		AddHeight(LineSize, &DimBtn);
		Ui()->DoScrollbarOption(&g_Config.m_McMenuWallpaperDim, &g_Config.m_McMenuWallpaperDim, &DimBtn, "Darken", 0, 80, &CUi::ms_LinearScrollbarScale, 0, "%");
	}

	AddHeight(LineSize, &Label);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, "Drop any .png into data/themes/ & click Refresh", 11.0f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());

	AddHeight(MarginSmall, nullptr);
	AddHeight(LineSize, &Label);
	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "MClient version: %s", MCLIENT_VERSION);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, aBuf, 13.0f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());

	s_ScrollRegion.End();
}

void CMenus::DoMcStepperScrollbarOption(CButtonContainer *pMinusButton, CButtonContainer *pPlusButton, int *pOption, const CUIRect *pRect, const char *pStr, int Min, int Max)
{
	CUIRect ScrollbarArea, MinusButton, PlusButton;
	pRect->VSplitRight(18.0f, &ScrollbarArea, &PlusButton);
	ScrollbarArea.VSplitRight(2.0f, &ScrollbarArea, nullptr);
	ScrollbarArea.VSplitRight(18.0f, &ScrollbarArea, &MinusButton);
	ScrollbarArea.VSplitRight(2.0f, &ScrollbarArea, nullptr);

	Ui()->DoScrollbarOption(pOption, pOption, &ScrollbarArea, pStr, Min, Max);

	if(Ui()->DoButton_FontIcon(pMinusButton, FontIcon::MINUS, 0, &MinusButton, BUTTONFLAG_LEFT) && *pOption > Min)
		(*pOption)--;
	if(Ui()->DoButton_FontIcon(pPlusButton, FontIcon::PLUS, 0, &PlusButton, BUTTONFLAG_LEFT) && *pOption < Max)
		(*pOption)++;
}

void CMenus::RenderMcAspectRatio(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Button, Row;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Aspect Ratio", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	const int RawAspectMode = std::clamp(g_Config.m_McCustomAspectRatioMode, -1, 2);
	const int AspectMode = RawAspectMode >= 0 ? RawAspectMode : (g_Config.m_McCustomAspectRatio > 0 ? 1 : 0);

	{
		static std::vector<CButtonContainer> s_aModeButtons(4);
		static const std::vector<const char *> s_aModeLabels = {"Auto", "Off", "Preset", "Custom"};
		static const std::vector<int> s_aModeValues = {-1, 0, 1, 2};
		int Value = g_Config.m_McCustomAspectRatioMode;
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		if(DoLine_RadioMenu(Column, "Mode", s_aModeButtons, s_aModeLabels, s_aModeValues, Value))
			g_Config.m_McCustomAspectRatioMode = Value;
	}

	{
		static std::vector<CButtonContainer> s_aApplyButtons(3);
		static const std::vector<const char *> s_aApplyLabels = {"Game only", "Full", "Game, no HUD"};
		static const std::vector<int> s_aApplyValues = {0, 1, 2};
		int Value = g_Config.m_McCustomAspectRatioApplyMode;
		if(DoLine_RadioMenu(Column, "Apply to", s_aApplyButtons, s_aApplyLabels, s_aApplyValues, Value))
			g_Config.m_McCustomAspectRatioApplyMode = Value;
	}

	if(AspectMode == 1)
	{
		// Presets, expressed as ratio x100
		static CButtonContainer s_aPresetButtons[5];
		struct SPreset
		{
			const char *m_pLabel;
			int m_Ratio;
		};
		static const SPreset s_aPresets[5] = {
			{"5:4", 125},
			{"4:3", 133},
			{"16:10", 160},
			{"16:9", 178},
			{"21:9", 233},
		};
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Row, &Column);
		const float ButtonWidth = Row.w / std::size(s_aPresets);
		for(size_t i = 0; i < std::size(s_aPresets); i++)
		{
			CUIRect PresetButton;
			Row.VSplitLeft(ButtonWidth, &PresetButton, &Row);
			PresetButton.VMargin(2.0f, &PresetButton);
			const bool Checked = g_Config.m_McCustomAspectRatio == s_aPresets[i].m_Ratio;
			if(DoButton_Menu(&s_aPresetButtons[i], s_aPresets[i].m_pLabel, Checked, &PresetButton))
				g_Config.m_McCustomAspectRatio = s_aPresets[i].m_Ratio;
		}
	}
	else if(AspectMode == 2)
	{
		// MClient: the scrollbar alone can't reliably land on an exact value (e.g. 1750 vs
		// 1751) since it maps a wide 1-3840/1-2160 range onto a fixed-width drag bar - flanking
		// +/- stepper buttons nudge by exactly 1 so an exact target is actually reachable.
		static CButtonContainer s_NumMinus, s_NumPlus, s_DenMinus, s_DenPlus;
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Button, &Column);
		DoMcStepperScrollbarOption(&s_NumMinus, &s_NumPlus, &g_Config.m_McCustomAspectRatioNum, &Button, "Width", 1, 3840);
		Column.HSplitTop(LineSize, &Button, &Column);
		DoMcStepperScrollbarOption(&s_DenMinus, &s_DenPlus, &g_Config.m_McCustomAspectRatioDen, &Button, "Height", 1, 2160);

		if(g_Config.m_McCustomAspectRatioNum > 0 && g_Config.m_McCustomAspectRatioDen > 0)
			g_Config.m_McCustomAspectRatio = std::clamp((int)std::round(100.0 * g_Config.m_McCustomAspectRatioNum / g_Config.m_McCustomAspectRatioDen), 100, 1000);
	}

	if(AspectMode > 0 && g_Config.m_McCustomAspectRatio > 0)
	{
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Label, &Column);
		char aBuf[64];
		if(AspectMode == 2 && g_Config.m_McCustomAspectRatioNum > 0 && g_Config.m_McCustomAspectRatioDen > 0)
			str_format(aBuf, sizeof(aBuf), "Effective ratio: %d:%d (%.3f)", g_Config.m_McCustomAspectRatioNum, g_Config.m_McCustomAspectRatioDen, g_Config.m_McCustomAspectRatioNum / (float)g_Config.m_McCustomAspectRatioDen);
		else
			str_format(aBuf, sizeof(aBuf), "Effective ratio: %.3f", g_Config.m_McCustomAspectRatio / 100.0f);
		Ui()->DoLabel(&Label, aBuf, 13.0f, TEXTALIGN_ML);
	}
}

void CMenus::RenderMcFastInput(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Button, Row;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Fast Input", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	{
		static CButtonContainer s_aModeTabs[7];
		static const char *s_apModeLabels[7] = {"Off", "Fast", "Best", "Saiko", "Delta", "F", "Cloud"};
		Column.HSplitTop(LineSize + 4.0f, &Row, &Column);
		const float TabWidth = Row.w / 7;
		for(int i = 0; i < 7; i++)
		{
			CUIRect Tab;
			Row.VSplitLeft(TabWidth, &Tab, &Row);
			Tab.VMargin(1.5f, &Tab);
			int Corner = IGraphics::CORNER_ALL;
			if(DoButton_Menu(&s_aModeTabs[i], s_apModeLabels[i], g_Config.m_McInputs == i, &Tab, BUTTONFLAG_LEFT, nullptr, Corner))
				g_Config.m_McInputs = i;
		}
	}

	Column.HSplitTop(MarginSmall, nullptr, &Column);

	{
		Column.HSplitTop(16.0f, &Label, &Column);
		TextRender()->TextColor(ms_ThemeTextMuted);
		Ui()->DoLabel(&Label, "MClient inputs", 12.5f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		Column.HSplitTop(2.0f, nullptr, &Column);

		static CButtonContainer s_aMcModeTabs[3];
		static const char *s_apMcModeLabels[3] = {"MDrift", "MFlow", "MPulse"};
		static const int s_aMcModeValues[3] = {MC_INPUTS_DRIFT, MC_INPUTS_FLOW, MC_INPUTS_PULSE};
		Column.HSplitTop(LineSize + 4.0f, &Row, &Column);
		const float TabWidth = Row.w / 3.0f;
		for(int i = 0; i < 3; i++)
		{
			CUIRect Tab;
			Row.VSplitLeft(TabWidth, &Tab, &Row);
			Tab.VMargin(1.5f, &Tab);
			if(DoButton_Menu(&s_aMcModeTabs[i], s_apMcModeLabels[i], g_Config.m_McInputs == s_aMcModeValues[i], &Tab, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL))
				g_Config.m_McInputs = s_aMcModeValues[i];
		}
	}

	Column.HSplitTop(MarginSmall, nullptr, &Column);

	const auto TickAmountSlider = [&](const char *pLabel, int *pValue, int Max) {
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(pValue, pValue, &Button, pLabel, 0, Max, &CUi::ms_LinearScrollbarScale, 0, " (0.01 ticks)");
	};

	switch(g_Config.m_McInputs)
	{
	case MC_INPUTS_FAST:
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McFastInputAmount, &g_Config.m_McFastInputAmount, &Button, "Amount", 1, 100, &CUi::ms_LinearScrollbarScale, 0, "ms");
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFastInputOthers, "Apply to other players", &g_Config.m_McFastInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_BEST:
		TickAmountSlider("Amount", &g_Config.m_McBestInputAmount, 1000);
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McBestInputSmoothing, &g_Config.m_McBestInputSmoothing, &Button, "Smoothing", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McBestInputLatencyComp, &g_Config.m_McBestInputLatencyComp, &Button, "Latency comp.", 0, 50, &CUi::ms_LinearScrollbarScale, 0, "%");
		{
			static std::vector<CButtonContainer> s_aInterpButtons(3);
			static const std::vector<const char *> s_aInterpLabels = {"Linear", "Cubic", "Smooth"};
			static const std::vector<int> s_aInterpValues = {1, 2, 3};
			int Value = g_Config.m_McBestInputInterpolation;
			if(DoLine_RadioMenu(Column, "Interpolation", s_aInterpButtons, s_aInterpLabels, s_aInterpValues, Value))
				g_Config.m_McBestInputInterpolation = Value;
		}
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McBestInputOthers, "Apply to other players", &g_Config.m_McBestInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_SAIKO:
		TickAmountSlider("Amount", &g_Config.m_McSaikoInputAmount, 500);
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McSaikoInputOthers, "Apply to other players", &g_Config.m_McSaikoInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_DELTA:
		TickAmountSlider("Amount", &g_Config.m_McDeltaInputAmount, 500);
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McDeltaInputOthers, "Apply to other players", &g_Config.m_McDeltaInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_F:
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McFInputAmount, &g_Config.m_McFInputAmount, &Button, "Amount", 0, 5000, &CUi::ms_LinearScrollbarScale, 0, " (0.001 ticks)");
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFInputOthers, "Apply to other players", &g_Config.m_McFInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_CLOUD:
		TickAmountSlider("Amount", &g_Config.m_McCloudInputAmount, 500);
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McCloudInputOthers, "Apply to other players", &g_Config.m_McCloudInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_DRIFT:
	{
		Column.HSplitTop(16.0f, &Label, &Column);
		TextRender()->TextColor(ms_ThemeTextMuted);
		const int LivePingMs = GameClient()->m_Snap.m_pLocalInfo ? std::max(0, GameClient()->m_Snap.m_pLocalInfo->m_Latency) : 0;
		char aDriftInfo[96];
		str_format(aDriftInfo, sizeof(aDriftInfo), "Auto ping-adaptive  (live: %.2f ticks @ %dms)", McInputs::EffectiveOffsetTicks(LivePingMs), LivePingMs);
		Ui()->DoLabel(&Label, aDriftInfo, 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McDriftInputBias, &g_Config.m_McDriftInputBias, &Button, "Bias", -100, 200, &CUi::ms_LinearScrollbarScale, 0, " (0.01 ticks)");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McDriftInputCap, &g_Config.m_McDriftInputCap, &Button, "Max cap", 50, 500, &CUi::ms_LinearScrollbarScale, 0, " (0.01 ticks)");
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McDriftInputOthers, "Apply to other players", &g_Config.m_McDriftInputOthers, &Column, LineSize);
		break;
	}
	case MC_INPUTS_FLOW:
		Column.HSplitTop(16.0f, &Label, &Column);
		TextRender()->TextColor(ms_ThemeTextMuted);
		Ui()->DoLabel(&Label, "Velocity-smart: crisp when fast, smooth when slow", 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		TickAmountSlider("Amount", &g_Config.m_McFlowInputAmount, 500);
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McFlowInputSmooth, &g_Config.m_McFlowInputSmooth, &Button, "Low-speed smooth", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McFlowInputOthers, "Apply to other players", &g_Config.m_McFlowInputOthers, &Column, LineSize);
		break;
	case MC_INPUTS_PULSE:
	{
		Column.HSplitTop(16.0f, &Label, &Column);
		TextRender()->TextColor(ms_ThemeTextMuted);
		const int LivePingMs = GameClient()->m_Snap.m_pLocalInfo ? std::max(0, GameClient()->m_Snap.m_pLocalInfo->m_Latency) : 0;
		char aPulseInfo[96];
		str_format(aPulseInfo, sizeof(aPulseInfo), "Combined 0.001-tick + ping + smart  (live: %.3f ticks)", McInputs::EffectiveOffsetTicks(LivePingMs));
		Ui()->DoLabel(&Label, aPulseInfo, 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McPulseInputAmount, &g_Config.m_McPulseInputAmount, &Button, "Amount", 0, 5000, &CUi::ms_LinearScrollbarScale, 0, " (0.001 ticks)");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McPulseInputPingScale, &g_Config.m_McPulseInputPingScale, &Button, "Ping scale", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McPulseInputOthers, "Apply to other players", &g_Config.m_McPulseInputOthers, &Column, LineSize);
		break;
	}
	default:
		Column.HSplitTop(LineSize, &Label, &Column);
		TextRender()->TextColor(ms_ThemeTextMuted);
		Ui()->DoLabel(&Label, "Pick a mode above to configure it.", 13.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		break;
	}
}

void CMenus::RenderMcChatModeration(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Chat Moderation", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McModerationRainbow, "Rainbow color for flagged messages", &g_Config.m_McModerationRainbow, &Row, LineSize);

	if(!g_Config.m_McModerationRainbow)
	{
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		static CButtonContainer s_ModerationColor;
		DoLine_ColorPicker(&s_ModerationColor, LineSize, 12.0f, MarginSmall, &Column, "Flagged message color", &g_Config.m_McModerationColor, ColorRGBA(0.15f, 0.95f, 0.95f, 1.0f));
	}
}

void CMenus::RenderMcChatTranslation(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Chat Translation", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	struct STranslateLanguageOption
	{
		const char *m_pCode;
		const char *m_pLabel;
	};
	static const STranslateLanguageOption s_aLanguageOptions[] = {
		{"ru", "Russian"},
		{"en", "English"},
		{"de", "German"},
		{"fr", "French"},
		{"es", "Spanish"},
		{"pl", "Polish"},
		{"zh", "Chinese"},
		{"pt", "Brazilian"},
		{"tr", "Turkish"},
	};
	static const int s_NumLanguageOptions = std::size(s_aLanguageOptions);
	static const char *s_apLanguageLabels[std::size(s_aLanguageOptions)] = {};
	for(int i = 0; i < s_NumLanguageOptions; i++)
		s_apLanguageLabels[i] = s_aLanguageOptions[i].m_pLabel;

	auto LanguageIndex = [](const char *pCode) {
		for(int i = 0; i < s_NumLanguageOptions; i++)
		{
			if(str_comp_nocase(pCode, s_aLanguageOptions[i].m_pCode) == 0)
				return i;
		}
		return 1; // default to English
	};

	Column.HSplitTop(LineSize, &Row, &Column);
	{
		CUIRect CheckboxArea, DropDownBox;
		Row.VSplitRight(100.0f, &CheckboxArea, &DropDownBox);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McTranslateAutoIncoming, "Translate incoming chat into:", &g_Config.m_McTranslateAutoIncoming, &CheckboxArea, LineSize);

		static CUi::SDropDownState s_IncomingDropDownState;
		static CScrollRegion s_IncomingDropDownScrollRegion;
		s_IncomingDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_IncomingDropDownScrollRegion;
		const int OldIndex = LanguageIndex(g_Config.m_McTranslateIncomingTarget);
		const int NewIndex = Ui()->DoDropDown(&DropDownBox, OldIndex, s_apLanguageLabels, s_NumLanguageOptions, s_IncomingDropDownState);
		if(NewIndex != OldIndex)
			str_copy(g_Config.m_McTranslateIncomingTarget, s_aLanguageOptions[NewIndex].m_pCode, sizeof(g_Config.m_McTranslateIncomingTarget));
	}

	Column.HSplitTop(LineSize, &Row, &Column);
	{
		CUIRect CheckboxArea, DropDownBox;
		Row.VSplitRight(100.0f, &CheckboxArea, &DropDownBox);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McTranslateAutoOutgoing, "Translate my outgoing chat into:", &g_Config.m_McTranslateAutoOutgoing, &CheckboxArea, LineSize);

		static CUi::SDropDownState s_OutgoingDropDownState;
		static CScrollRegion s_OutgoingDropDownScrollRegion;
		s_OutgoingDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_OutgoingDropDownScrollRegion;
		const int OldIndex = LanguageIndex(g_Config.m_McTranslateOutgoingTarget);
		const int NewIndex = Ui()->DoDropDown(&DropDownBox, OldIndex, s_apLanguageLabels, s_NumLanguageOptions, s_OutgoingDropDownState);
		if(NewIndex != OldIndex)
			str_copy(g_Config.m_McTranslateOutgoingTarget, s_aLanguageOptions[NewIndex].m_pCode, sizeof(g_Config.m_McTranslateOutgoingTarget));
	}

	Column.HSplitTop(MarginSmall, nullptr, &Column);
	{
		static std::vector<CButtonContainer> s_aBackendButtons(3);
		static const std::vector<const char *> s_aBackendLabels = {"Google", "FreeTranslateAPI", "LibreTranslate"};
		static const std::vector<int> s_aBackendValues = {0, 1, 2};
		int Value = 0;
		if(str_comp_nocase(g_Config.m_McTranslateBackend, "ftapi") == 0)
			Value = 1;
		else if(str_comp_nocase(g_Config.m_McTranslateBackend, "libretranslate") == 0)
			Value = 2;
		if(DoLine_RadioMenu(Column, "Service", s_aBackendButtons, s_aBackendLabels, s_aBackendValues, Value))
		{
			static const char *s_apBackendNames[3] = {"google", "ftapi", "libretranslate"};
			str_copy(g_Config.m_McTranslateBackend, s_apBackendNames[Value], sizeof(g_Config.m_McTranslateBackend));
		}
	}

	Column.HSplitTop(LineSize, &Label, &Column);
	TextRender()->TextColor(ms_ThemeTextMuted);
	Ui()->DoLabel(&Label, "Language codes: en, ru, de, fr, es, pl, zh, pt, tr, ...", 11.0f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMenus::RenderMcFinishPrediction(CUIRect &Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Row;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Finish Prediction", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcFinishPrediction, "Enable", &g_Config.m_BcFinishPrediction, &Row, LineSize);

	if(g_Config.m_BcFinishPrediction)
	{
		CUIRect Button;
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcFinishPredictionShowAlways, "Show before race start", &g_Config.m_BcFinishPredictionShowAlways, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcFinishPredictionShowTime, "Show time", &g_Config.m_BcFinishPredictionShowTime, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcFinishPredictionShowPercentage, "Show percentage", &g_Config.m_BcFinishPredictionShowPercentage, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcFinishPredictionShowMillis, "Show milliseconds", &g_Config.m_BcFinishPredictionShowMillis, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcFinishPredictionAnalyseTeleFreeze, "Analyse teleports/pass-through freeze", &g_Config.m_BcFinishPredictionAnalyseTeleFreeze, &Row, LineSize);

		Column.HSplitTop(MarginSmall, nullptr, &Column);
		static std::vector<CButtonContainer> s_aTimeModeButtons(2);
		static const std::vector<const char *> s_aTimeModeLabels = {"Time remaining", "Predicted finish time"};
		static const std::vector<int> s_aTimeModeValues = {0, 1};
		int TimeModeValue = g_Config.m_BcFinishPredictionTimeMode;
		if(DoLine_RadioMenu(Column, "Time mode", s_aTimeModeButtons, s_aTimeModeLabels, s_aTimeModeValues, TimeModeValue))
			g_Config.m_BcFinishPredictionTimeMode = TimeModeValue;

		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_BcFinishPredictionScale, &g_Config.m_BcFinishPredictionScale, &Button, "Size", 50, 200, &CUi::ms_LinearScrollbarScale, 0, "%");

		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Button, &Column);
		static CButtonContainer s_CustomizePositionButton;
		if(DoButton_Menu(&s_CustomizePositionButton, "Customize position", 0, &Button))
			GameClient()->m_Hud.StartCustomizingFinishPrediction();
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		Column.HSplitTop(LineSize, &Label, &Column);
		TextRender()->TextColor(ms_ThemeTextMuted);
		Ui()->DoLabel(&Label, "Drag it to where you want, then press Enter", 12.0f, TEXTALIGN_ML);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
}

void CMenus::RenderMcCursor(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Button;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Cursor", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	Column.HSplitTop(LineSize, &Button, &Column);
	Ui()->DoScrollbarOption(&g_Config.m_TcCursorScale, &g_Config.m_TcCursorScale, &Button, "Cursor size", 0, 500, &CUi::ms_LinearScrollbarScale, 0, "%");

	Column.HSplitTop(10.0f, nullptr, &Column);
	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Team stats HUD", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	CUIRect Row;
	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_McTeamStats, "Show when in a team", &g_Config.m_McTeamStats, &Row, LineSize);
	if(g_Config.m_McTeamStats)
	{
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McTeamStatsX, &g_Config.m_McTeamStatsX, &Button, "Horizontal position", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McTeamStatsY, &g_Config.m_McTeamStatsY, &Button, "Vertical position", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_McTeamStatsScale, &g_Config.m_McTeamStatsScale, &Button, "Scale", 60, 180, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
}

void CMenus::RenderMcTeamFreezeHud(CUIRect Column)
{
	const float LineSize = 20.0f;
	const float HeadlineFontSize = 20.0f;
	const float MarginSmall = 5.0f;
	CUIRect Label, Button, Row;

	Column.HSplitTop(HeadlineFontSize + MarginSmall, &Label, &Column);
	Ui()->DoLabel(&Label, "Team Freeze HUD", HeadlineFontSize, TEXTALIGN_ML);
	Column.HSplitTop(MarginSmall, nullptr, &Column);

	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcShowFrozenHud, "Show team tee icons (alive/frozen row)", &g_Config.m_TcShowFrozenHud, &Row, LineSize);
	if(g_Config.m_TcShowFrozenHud)
	{
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcShowFrozenHudSkins, "Use real skins (darkened when frozen)", &g_Config.m_TcShowFrozenHudSkins, &Row, LineSize);
		Column.HSplitTop(LineSize, &Row, &Column);
		DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcFrozenHudTeamOnly, "Only show while actually in a team", &g_Config.m_TcFrozenHudTeamOnly, &Row, LineSize);
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_TcFrozenHudTeeSize, &g_Config.m_TcFrozenHudTeeSize, &Button, "Tee size", 8, 20, &CUi::ms_LinearScrollbarScale, 0, "");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_TcFrozenMaxRows, &g_Config.m_TcFrozenMaxRows, &Button, "Max rows", 1, 6, &CUi::ms_LinearScrollbarScale, 0, "");
	}

	Column.HSplitTop(MarginSmall, nullptr, &Column);
	{
		static std::vector<CButtonContainer> s_aFrozenTextButtons(3);
		static const std::vector<const char *> s_aFrozenTextLabels = {"Off", "Show alive count", "Show frozen count"};
		static const std::vector<int> s_aFrozenTextValues = {0, 1, 2};
		int Value = g_Config.m_TcShowFrozenText;
		if(DoLine_RadioMenu(Column, "Count text", s_aFrozenTextButtons, s_aFrozenTextLabels, s_aFrozenTextValues, Value))
			g_Config.m_TcShowFrozenText = Value;
	}

	Column.HSplitTop(MarginSmall, nullptr, &Column);
	Column.HSplitTop(LineSize, &Row, &Column);
	DoButton_CheckBoxAutoVMarginAndSet(&g_Config.m_TcNotifyWhenLast, "Notify when you're the last unfrozen player", &g_Config.m_TcNotifyWhenLast, &Row, LineSize);

	if(g_Config.m_TcNotifyWhenLast)
	{
		Column.HSplitTop(MarginSmall, nullptr, &Column);
		static CLineInput s_NotifyTextInput;
		s_NotifyTextInput.SetBuffer(g_Config.m_TcNotifyWhenLastText, sizeof(g_Config.m_TcNotifyWhenLastText));
		s_NotifyTextInput.SetEmptyText("Last!");
		Column.HSplitTop(LineSize, &Row, &Column);
		Ui()->DoEditBox(&s_NotifyTextInput, &Row, 12.0f);

		Column.HSplitTop(MarginSmall, nullptr, &Column);
		static CButtonContainer s_NotifyColor;
		DoLine_ColorPicker(&s_NotifyColor, LineSize, 12.0f, MarginSmall, &Column, "Text color", &g_Config.m_TcNotifyWhenLastColor, ColorRGBA(1.0f, 0.3f, 0.3f, 1.0f));

		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_TcNotifyWhenLastX, &g_Config.m_TcNotifyWhenLastX, &Button, "Horizontal position", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_TcNotifyWhenLastY, &g_Config.m_TcNotifyWhenLastY, &Button, "Vertical position", 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		Column.HSplitTop(LineSize, &Button, &Column);
		Ui()->DoScrollbarOption(&g_Config.m_TcNotifyWhenLastSize, &g_Config.m_TcNotifyWhenLastSize, &Button, "Font size", 1, 50, &CUi::ms_LinearScrollbarScale, 0, "");
	}
}
