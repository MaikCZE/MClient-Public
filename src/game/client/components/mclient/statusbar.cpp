#include "statusbar.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

void CMcStatusBar::OnRender()
{
	if(!g_Config.m_TcStatusBar || g_Config.m_McFocusMode)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(GameClient()->m_Menus.IsActive())
		return;

	const float Dt = Client()->RenderFrameTime();
	if(m_FrameTimeAverage <= 0.0f)
		m_FrameTimeAverage = Dt;
	else
		m_FrameTimeAverage = m_FrameTimeAverage * 0.9f + Dt * 0.1f;

	const float ScreenHeight = 300.0f;
	const float ScreenWidth = ScreenHeight * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenWidth, ScreenHeight)));

	const float BarH = (float)std::clamp(g_Config.m_TcStatusBarHeight, 4, 16);
	const float BarY = ScreenHeight - BarH;
	const float FontSize = BarH * 0.68f;
	const float Alpha = std::clamp((float)g_Config.m_TcStatusBarAlpha / 100.0f, 0.0f, 1.0f);

	Graphics()->DrawRect(0.0f, BarY, ScreenWidth, BarH, McTheme::HudPanel(Alpha), IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(0.0f, BarY, ScreenWidth, 0.6f, ColorRGBA(McTheme::ACCENT.r, McTheme::ACCENT.g, McTheme::ACCENT.b, 0.45f), IGraphics::CORNER_NONE, 0.0f);

	const bool Labels = g_Config.m_TcStatusBarLabels != 0;
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	const char *pScheme = g_Config.m_TcStatusBarScheme;
	if(!pScheme || pScheme[0] == '\0')
		pScheme = "l f p a c r";

	std::string Line;
	auto AppendItem = [&](const char *pText) {
		if(!Line.empty())
			Line += "   ";
		Line += pText;
	};

	char aBuf[64];
	for(const char *p = pScheme; *p != '\0'; ++p)
	{
		switch(*p)
		{
		case 'l':
		{
			const std::time_t Now = std::time(nullptr);
			std::tm TmLocal;
#if defined(CONF_FAMILY_WINDOWS)
			localtime_s(&TmLocal, &Now);
#else
			localtime_r(&Now, &TmLocal);
#endif
			const int Hour = g_Config.m_TcStatusBar12HourClock ? ((TmLocal.tm_hour % 12) ? (TmLocal.tm_hour % 12) : 12) : TmLocal.tm_hour;
			if(g_Config.m_TcStatusBarLocalTimeSeconds)
				str_format(aBuf, sizeof(aBuf), g_Config.m_TcStatusBar12HourClock ? "%d:%02d:%02d %s" : "%02d:%02d:%02d", Hour, TmLocal.tm_min, TmLocal.tm_sec, TmLocal.tm_hour >= 12 ? "PM" : "AM");
			else
				str_format(aBuf, sizeof(aBuf), g_Config.m_TcStatusBar12HourClock ? "%d:%02d %s" : "%02d:%02d", Hour, TmLocal.tm_min, TmLocal.tm_hour >= 12 ? "PM" : "AM");
			AppendItem(aBuf);
			break;
		}
		case 'f':
		{
			const int Fps = m_FrameTimeAverage > 0.0001f ? (int)std::round(1.0f / m_FrameTimeAverage) : 0;
			str_format(aBuf, sizeof(aBuf), Labels ? "FPS %d" : "%d", Fps);
			AppendItem(aBuf);
			break;
		}
		case 'p':
		{
			int Ping = 0;
			if(LocalId >= 0 && LocalId < MAX_CLIENTS && GameClient()->m_Snap.m_apPlayerInfos[LocalId])
				Ping = GameClient()->m_Snap.m_apPlayerInfos[LocalId]->m_Latency;
			str_format(aBuf, sizeof(aBuf), Labels ? "Ping %dms" : "%dms", Ping);
			AppendItem(aBuf);
			break;
		}
		case 'a':
		{
			const vec2 Target = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];
			float Deg = std::atan2(Target.y, Target.x) * (180.0f / pi);
			if(Deg < 0.0f)
				Deg += 360.0f;
			str_format(aBuf, sizeof(aBuf), Labels ? "Ang %.1f°" : "%.1f°", Deg);
			AppendItem(aBuf);
			break;
		}
		case 'c':
		{
			if(LocalId >= 0 && LocalId < MAX_CLIENTS && GameClient()->m_Snap.m_aCharacters[LocalId].m_Active)
			{
				const vec2 Pos = GameClient()->m_aClients[LocalId].m_RenderPos / 32.0f;
				str_format(aBuf, sizeof(aBuf), Labels ? "Pos %.1f, %.1f" : "%.1f, %.1f", Pos.x, Pos.y);
				AppendItem(aBuf);
			}
			break;
		}
		case 'r':
		{
			const int RaceTick = GameClient()->LastRaceTick();
			if(RaceTick >= 0)
			{
				const float Sec = (float)(Client()->GameTick(g_Config.m_ClDummy) - RaceTick) / (float)Client()->GameTickSpeed();
				const int Min = (int)(Sec / 60.0f);
				const float Rem = Sec - Min * 60.0f;
				str_format(aBuf, sizeof(aBuf), Labels ? "Time %02d:%05.2f" : "%02d:%05.2f", Min, Rem);
				AppendItem(aBuf);
			}
			break;
		}
		case 'v':
		{
			if(LocalId >= 0 && LocalId < MAX_CLIENTS && GameClient()->m_Snap.m_aCharacters[LocalId].m_Active)
			{
				const auto &Cur = GameClient()->m_Snap.m_aCharacters[LocalId].m_Cur;
				str_format(aBuf, sizeof(aBuf), Labels ? "Vel %d, %d" : "%d, %d", Cur.m_VelX, Cur.m_VelY);
				AppendItem(aBuf);
			}
			break;
		}
		case 'z':
		{
			str_format(aBuf, sizeof(aBuf), Labels ? "Zoom %.2f" : "%.2f", GameClient()->m_Camera.m_Zoom);
			AppendItem(aBuf);
			break;
		}
		default:
			break;
		}
	}

	if(!Line.empty())
	{
		const float Tw = TextRender()->TextWidth(FontSize, Line.c_str());
		TextRender()->TextColor(McTheme::TEXT);
		TextRender()->Text((ScreenWidth - Tw) * 0.5f, BarY + (BarH - FontSize) * 0.42f, FontSize, Line.c_str(), -1.0f);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	}
}
