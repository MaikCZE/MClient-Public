#include "trails.h"

#include <base/color.h>
#include <base/math.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/gameclient.h>

#include <algorithm>
#include <cmath>
#include <vector>

void CMcTrails::ClearPlayer(int ClientId)
{
	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;
	m_aHead[ClientId] = 0;
	m_aCount[ClientId] = 0;
}

void CMcTrails::ClearAll()
{
	for(int i = 0; i < MAX_CLIENTS; i++)
		ClearPlayer(i);
}

void CMcTrails::OnReset()
{
	ClearAll();
}

void CMcTrails::OnRender()
{
	if(!g_Config.m_TcTeeTrail)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!GameClient()->m_Snap.m_pGameInfoObj)
		return;

	const int Tick = Client()->GameTick(g_Config.m_ClDummy);
	const int MaxLen = std::clamp(g_Config.m_TcTeeTrailLength, 5, MAX_HISTORY);
	const float BaseWidth = std::max(0.5f, (float)g_Config.m_TcTeeTrailWidth);
	const float BaseAlpha = std::clamp((float)g_Config.m_TcTeeTrailAlpha / 100.0f, 0.01f, 1.0f);
	const int ColorMode = g_Config.m_TcTeeTrailColorMode;
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;

	Graphics()->TextureClear();

	for(int Id = 0; Id < MAX_CLIENTS; Id++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[Id].m_Active)
		{
			if(m_aCount[Id] > 0)
				ClearPlayer(Id);
			continue;
		}
		if(Id != LocalId && !g_Config.m_TcTeeTrailOthers)
			continue;

		const vec2 CurPos = GameClient()->m_aClients[Id].m_RenderPos;

		// Push new point when moved enough or on a new tick
		bool ShouldPush = (m_aCount[Id] == 0);
		if(!ShouldPush)
		{
			const int LastIdx = (m_aHead[Id] - 1 + MAX_HISTORY) % MAX_HISTORY;
			const vec2 LastPos = m_aHistory[Id][LastIdx].m_Pos;
			if(distance(CurPos, LastPos) > 120.0f)
			{
				// Likely teleported or respawned — reset trail
				ClearPlayer(Id);
				ShouldPush = true;
			}
			else if(distance(CurPos, LastPos) >= 2.0f)
			{
				ShouldPush = true;
			}
		}

		if(ShouldPush)
		{
			m_aHistory[Id][m_aHead[Id]] = {CurPos, Tick};
			m_aHead[Id] = (m_aHead[Id] + 1) % MAX_HISTORY;
			if(m_aCount[Id] < MAX_HISTORY)
				m_aCount[Id]++;
		}

		const int DrawCount = std::min(m_aCount[Id], MaxLen);
		if(DrawCount < 2)
			continue;

		// Compute base color
		ColorRGBA BaseColor;
		if(ColorMode == 2) // Tee body color
			BaseColor = GameClient()->m_aClients[Id].m_RenderInfo.m_ColorBody;
		else if(ColorMode == 3) // Rainbow
			BaseColor = color_cast<ColorRGBA>(ColorHSLA(std::fmod(Client()->LocalTime() * 0.35f + Id * 0.1f, 1.0f), 0.9f, 0.55f));
		else if(ColorMode == 4) // Speed-based
		{
			const auto &Cur = GameClient()->m_Snap.m_aCharacters[Id].m_Cur;
			const float Speed = length(vec2((float)Cur.m_VelX, (float)Cur.m_VelY));
			const float t = std::clamp(Speed / 1200.0f, 0.0f, 1.0f);
			BaseColor = color_cast<ColorRGBA>(ColorHSLA(0.60f - 0.60f * t, 0.95f, 0.55f));
		}
		else // Solid configured color
			BaseColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_TcTeeTrailColor));

		Graphics()->QuadsBegin();
		for(int i = 0; i < DrawCount - 1; i++)
		{
			const int IdxA = (m_aHead[Id] - 1 - i + MAX_HISTORY) % MAX_HISTORY;
			const int IdxB = (m_aHead[Id] - 2 - i + MAX_HISTORY) % MAX_HISTORY;
			const vec2 A = m_aHistory[Id][IdxA].m_Pos;
			const vec2 B = m_aHistory[Id][IdxB].m_Pos;
			const vec2 Delta = A - B;
			const float Len = length(Delta);
			if(Len < 0.1f)
				continue;

			const float pA = 1.0f - (float)i / (float)(DrawCount - 1);
			const float pB = 1.0f - (float)(i + 1) / (float)(DrawCount - 1);

			const float wA = g_Config.m_TcTeeTrailTaper ? BaseWidth * pA : BaseWidth;
			const float wB = g_Config.m_TcTeeTrailTaper ? BaseWidth * pB : BaseWidth;
			const float aA = g_Config.m_TcTeeTrailFade ? BaseAlpha * pA : BaseAlpha;
			const float aB = g_Config.m_TcTeeTrailFade ? BaseAlpha * pB : BaseAlpha;

			const vec2 Normal = vec2(-Delta.y, Delta.x) / Len;

			IGraphics::CFreeformItem Item(
				A.x + Normal.x * wA * 0.5f, A.y + Normal.y * wA * 0.5f,
				A.x - Normal.x * wA * 0.5f, A.y - Normal.y * wA * 0.5f,
				B.x + Normal.x * wB * 0.5f, B.y + Normal.y * wB * 0.5f,
				B.x - Normal.x * wB * 0.5f, B.y - Normal.y * wB * 0.5f);

			const ColorRGBA ColA(BaseColor.r, BaseColor.g, BaseColor.b, aA);
			const ColorRGBA ColB(BaseColor.r, BaseColor.g, BaseColor.b, aB);
			Graphics()->SetColor4(ColA, ColA, ColB, ColB);
			Graphics()->QuadsDrawFreeform(&Item, 1);
		}
		Graphics()->QuadsEnd();
	}
}
