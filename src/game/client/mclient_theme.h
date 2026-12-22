/* MClient: shared dark/flat/minimal theme palette. Originally only CMenus's ms_Theme* statics
   (menus.cpp) consumed this palette for menu chrome (buttons/tabs/checkboxes/backgrounds); this
   header pulls the same values out to a single source of truth so HUD/scoreboard/vote/popup code
   in other components can match it instead of using their own hardcoded greys. */
#ifndef GAME_CLIENT_MCLIENT_THEME_H
#define GAME_CLIENT_MCLIENT_THEME_H

#include <base/vmath.h>

#include <algorithm>

namespace McTheme
{
	struct SPreset
	{
		const char *m_pName;
		ColorRGBA m_Bg;
		ColorRGBA m_Panel;
		ColorRGBA m_PanelHover;
		ColorRGBA m_Accent;
		ColorRGBA m_Text;
		ColorRGBA m_TextMuted;
	};

	inline constexpr int NUM_PRESETS = 6;
	inline const SPreset PRESETS[NUM_PRESETS] = {
		// 0: Default Midnight Blue (original MClient theme)
		{"Midnight Blue", ColorRGBA(0.055f, 0.055f, 0.063f, 1.0f), ColorRGBA(0.106f, 0.106f, 0.122f, 1.0f), ColorRGBA(0.153f, 0.153f, 0.176f, 1.0f), ColorRGBA(0.35f, 0.58f, 1.0f, 1.0f), ColorRGBA(0.94f, 0.94f, 0.96f, 1.0f), ColorRGBA(0.60f, 0.60f, 0.65f, 1.0f)},
		// 1: Violet Pulse
		{"Violet Pulse", ColorRGBA(0.060f, 0.048f, 0.082f, 1.0f), ColorRGBA(0.112f, 0.090f, 0.148f, 1.0f), ColorRGBA(0.165f, 0.132f, 0.215f, 1.0f), ColorRGBA(0.64f, 0.36f, 0.98f, 1.0f), ColorRGBA(0.95f, 0.93f, 0.98f, 1.0f), ColorRGBA(0.64f, 0.58f, 0.72f, 1.0f)},
		// 2: Emerald Night
		{"Emerald Night", ColorRGBA(0.045f, 0.065f, 0.056f, 1.0f), ColorRGBA(0.084f, 0.118f, 0.104f, 1.0f), ColorRGBA(0.126f, 0.174f, 0.152f, 1.0f), ColorRGBA(0.20f, 0.84f, 0.54f, 1.0f), ColorRGBA(0.92f, 0.97f, 0.94f, 1.0f), ColorRGBA(0.56f, 0.68f, 0.62f, 1.0f)},
		// 3: Crimson Dark
		{"Crimson Dark", ColorRGBA(0.068f, 0.046f, 0.052f, 1.0f), ColorRGBA(0.126f, 0.086f, 0.096f, 1.0f), ColorRGBA(0.184f, 0.126f, 0.140f, 1.0f), ColorRGBA(0.95f, 0.29f, 0.38f, 1.0f), ColorRGBA(0.97f, 0.93f, 0.94f, 1.0f), ColorRGBA(0.68f, 0.58f, 0.60f, 1.0f)},
		// 4: Amber Carbon
		{"Amber Carbon", ColorRGBA(0.062f, 0.058f, 0.048f, 1.0f), ColorRGBA(0.118f, 0.110f, 0.092f, 1.0f), ColorRGBA(0.172f, 0.160f, 0.132f, 1.0f), ColorRGBA(0.98f, 0.68f, 0.18f, 1.0f), ColorRGBA(0.96f, 0.95f, 0.92f, 1.0f), ColorRGBA(0.66f, 0.64f, 0.56f, 1.0f)},
		// 5: Pure OLED Cyan
		{"Pure OLED", ColorRGBA(0.012f, 0.012f, 0.016f, 1.0f), ColorRGBA(0.055f, 0.060f, 0.070f, 1.0f), ColorRGBA(0.105f, 0.118f, 0.136f, 1.0f), ColorRGBA(0.18f, 0.85f, 0.98f, 1.0f), ColorRGBA(0.96f, 0.98f, 1.0f, 1.0f), ColorRGBA(0.55f, 0.62f, 0.68f, 1.0f)},
	};

	inline ColorRGBA BG = PRESETS[0].m_Bg;
	inline ColorRGBA PANEL = PRESETS[0].m_Panel;
	inline ColorRGBA PANEL_HOVER = PRESETS[0].m_PanelHover;
	inline ColorRGBA ACCENT = PRESETS[0].m_Accent;
	inline ColorRGBA ACCENT_DIM = ColorRGBA(PRESETS[0].m_Accent.r, PRESETS[0].m_Accent.g, PRESETS[0].m_Accent.b, 0.18f);
	inline ColorRGBA TEXT = PRESETS[0].m_Text;
	inline ColorRGBA TEXT_MUTED = PRESETS[0].m_TextMuted;
	inline float ROUNDING = 8.0f;

	inline void ApplyPreset(int Index)
	{
		const SPreset &P = PRESETS[std::clamp(Index, 0, NUM_PRESETS - 1)];
		BG = P.m_Bg;
		PANEL = P.m_Panel;
		PANEL_HOVER = P.m_PanelHover;
		ACCENT = P.m_Accent;
		ACCENT_DIM = ColorRGBA(P.m_Accent.r, P.m_Accent.g, P.m_Accent.b, 0.18f);
		TEXT = P.m_Text;
		TEXT_MUTED = P.m_TextMuted;
	}

	inline void ApplyCustomAccent(const ColorRGBA &CustomAccent, float Rounding)
	{
		ACCENT = CustomAccent;
		ACCENT_DIM = ColorRGBA(CustomAccent.r, CustomAccent.g, CustomAccent.b, 0.18f);
		ROUNDING = std::clamp(Rounding, 0.0f, 14.0f);
	}

	// HUD/scoreboard/vote-box panels sit on top of live gameplay, so they stay translucent
	// (panel color tinted black-ish, not opaque) rather than a solid fill - readability over the
	// game world comes first there, unlike menu panels which can be fully opaque.
	inline ColorRGBA HudPanel(float Alpha)
	{
		return ColorRGBA(PANEL.r, PANEL.g, PANEL.b, Alpha);
	}
}

#endif
