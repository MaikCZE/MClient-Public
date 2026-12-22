#include "extras_pack.h"

#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/external/json-parser/json.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>
#include <game/collision.h>
#include <game/version.h>

#include <algorithm>
#include <cstdio>

static constexpr const char *UPDATE_API_URL = "https://api.github.com/repos/MaikCZE/MClient-Public/releases/latest";

static int ParseVersionTuple(const char *pVer, int aOut[3])
{
	aOut[0] = aOut[1] = aOut[2] = 0;
	if(!pVer)
		return 0;
	if(*pVer == 'v' || *pVer == 'V')
		pVer++;
	return std::sscanf(pVer, "%d.%d.%d", &aOut[0], &aOut[1], &aOut[2]);
}

static bool IsNewerVersion(const char *pRemote, const char *pLocal)
{
	int aR[3], aL[3];
	if(ParseVersionTuple(pRemote, aR) < 2)
		return false;
	ParseVersionTuple(pLocal, aL);
	for(int i = 0; i < 3; i++)
	{
		if(aR[i] != aL[i])
			return aR[i] > aL[i];
	}
	return false;
}

void CMcExtrasPack::OnInit()
{
	m_LatestUrl = "https://github.com/MaikCZE/MClient-Public/releases/latest";
}

void CMcExtrasPack::UpdateCheckTick()
{
	if(!g_Config.m_McUpdateCheck)
		return;

	if(!m_UpdateCheckStarted && Http())
	{
		m_UpdateCheckStarted = true;
		std::shared_ptr<IHttpRequest> pReq = HttpGet(UPDATE_API_URL);
		pReq->Timeout(CTimeout{4000, 0, 500, 4});
		pReq->LogProgress(HTTPLOG::NONE);
		pReq->Header("User-Agent: MClient-UpdateCheck");
		m_pUpdateReq = pReq;
		Http()->Run(pReq);
	}

	if(m_pUpdateReq && m_pUpdateReq->Done())
	{
		if(m_pUpdateReq->State() == EHttpState::DONE && m_pUpdateReq->StatusCode() == 200)
		{
			unsigned char *pResult = nullptr;
			size_t Size = 0;
			m_pUpdateReq->Result(&pResult, &Size);
			if(pResult && Size > 0)
			{
				json_value *pRoot = json_parse(reinterpret_cast<const char *>(pResult), Size);
				if(pRoot && pRoot->type == json_object)
				{
					const json_value &Tag = (*pRoot)["tag_name"];
					const json_value &Url = (*pRoot)["html_url"];
					if(Tag.type == json_string && Tag.u.string.ptr[0] && IsNewerVersion(Tag.u.string.ptr, MCLIENT_VERSION))
					{
						m_UpdateAvailable = true;
						m_LatestVersion = Tag.u.string.ptr;
						if(Url.type == json_string && Url.u.string.ptr[0])
							m_LatestUrl = Url.u.string.ptr;
					}
				}
				if(pRoot)
					json_value_free(pRoot);
			}
		}
		m_pUpdateReq = nullptr;
	}
}

void CMcExtrasPack::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;

	const char *pMap = Client()->ServerInfo().m_aMap;
	if(pMap && m_TrackedMap != pMap)
	{
		m_TrackedMap = pMap;
		m_LocalFreezes = 0;
		m_LocalSaves = 0;
		m_LocalWasFrozen = false;
	}

	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalId >= 0 && LocalId < MAX_CLIENTS && GameClient()->m_aClients[LocalId].m_Active)
	{
		const bool Frozen = GameClient()->m_aClients[LocalId].m_Predicted.m_FreezeEnd > 0;
		if(Frozen && !m_LocalWasFrozen)
			m_LocalFreezes++;
		m_LocalWasFrozen = Frozen;
	}
}

void CMcExtrasPack::OnMessage(int MsgType, void *pRawMsg)
{
	if(!g_Config.m_McFinishSummary || Client()->State() != IClient::STATE_ONLINE)
		return;

	if(MsgType == NETMSGTYPE_SV_CHAT)
	{
		const CNetMsg_Sv_Chat *pMsg = static_cast<const CNetMsg_Sv_Chat *>(pRawMsg);
		if(pMsg->m_ClientId == -1 && pMsg->m_pMessage && g_Config.m_PlayerName[0])
		{
			if(str_find(pMsg->m_pMessage, g_Config.m_PlayerName) && str_find_nocase(pMsg->m_pMessage, "finished in:"))
			{
				m_SummaryOpen = true;
				m_SummaryMap = Client()->ServerInfo().m_aMap;
				const char *pTime = str_find_nocase(pMsg->m_pMessage, "finished in:");
				m_SummaryTime = pTime ? (pTime + 13) : "—";
				m_SummaryMvp = g_Config.m_PlayerName;
				m_SummaryFreezes = m_LocalFreezes;
				m_SummarySaves = m_LocalSaves;
			}
		}
	}
}

bool CMcExtrasPack::OnInput(const IInput::CEvent &Event)
{
	if(m_SummaryOpen && (Event.m_Flags & IInput::FLAG_PRESS) && Event.m_Key == KEY_ESCAPE)
	{
		m_SummaryOpen = false;
		return true;
	}
	return false;
}

void CMcExtrasPack::RenderProgressBar()
{
	if(!g_Config.m_McProgressBar || g_Config.m_McFocusMode || Client()->State() != IClient::STATE_ONLINE)
		return;

	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalId < 0 || LocalId >= MAX_CLIENTS || !Collision() || Collision()->GetWidth() <= 0)
		return;

	const float WorldW = std::max(1.0f, Collision()->GetWidth() * 32.0f);
	const float PosX = GameClient()->m_aClients[LocalId].m_Predicted.m_Pos.x;
	const float Pct = std::clamp(PosX / WorldW, 0.0f, 1.0f);

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, ScreenW, ScreenH));

	const float H = std::clamp(g_Config.m_McProgressBarHeight, 2, 8) * 0.65f;
	const float Y = (g_Config.m_McProgressBarPos == 1) ? (ScreenH - H) : 0.0f;

	Graphics()->DrawRect(0.0f, Y, ScreenW, H, ColorRGBA(0.05f, 0.04f, 0.09f, 0.45f), IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(0.0f, Y, ScreenW * Pct, H, McTheme::ACCENT.WithAlpha(0.92f), IGraphics::CORNER_NONE, 0.0f);
}

void CMcExtrasPack::RenderFinishSummary()
{
	if(!m_SummaryOpen)
		return;

	const float ScreenH = 300.0f;
	const float ScreenW = ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, ScreenW, ScreenH));

	const float W = 190.0f;
	const float H = 96.0f;
	const float X = (ScreenW - W) * 0.5f;
	const float Y = (ScreenH - H) * 0.42f;

	Graphics()->DrawRect(X, Y, W, H, ColorRGBA(0.06f, 0.04f, 0.11f, 0.92f), IGraphics::CORNER_ALL, 6.0f);
	Graphics()->DrawRect(X, Y + 4.0f, 2.8f, H - 8.0f, McTheme::ACCENT, IGraphics::CORNER_ALL, 1.4f);

	TextRender()->TextColor(McTheme::ACCENT.r * 0.45f + 0.55f, McTheme::ACCENT.g * 0.45f + 0.55f, McTheme::ACCENT.b * 0.45f + 0.55f, 1.0f);
	TextRender()->Text(X + 12.0f, Y + 8.0f, 10.5f, "MAP FINISHED!", -1);

	char aBuf[128];
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.95f);
	str_format(aBuf, sizeof(aBuf), "Map: %s", m_SummaryMap.c_str());
	TextRender()->Text(X + 12.0f, Y + 26.0f, 7.6f, aBuf, -1);

	str_format(aBuf, sizeof(aBuf), "Time: %s", m_SummaryTime.c_str());
	TextRender()->Text(X + 12.0f, Y + 39.0f, 7.6f, aBuf, -1);

	str_format(aBuf, sizeof(aBuf), "Freezes: %d   •   MVP: %s", m_SummaryFreezes, m_SummaryMvp.c_str());
	TextRender()->Text(X + 12.0f, Y + 52.0f, 7.4f, aBuf, -1);

	TextRender()->TextColor(0.75f, 0.72f, 0.85f, 0.92f);
	TextRender()->Text(X + 12.0f, Y + 74.0f, 7.0f, "Press ESC to close", -1);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CMcExtrasPack::OnRender()
{
	UpdateCheckTick();
	RenderProgressBar();
	RenderFinishSummary();
}
