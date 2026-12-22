#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_EXTRAS_PACK_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_EXTRAS_PACK_H

#include <engine/http.h>
#include <engine/input.h>

#include <game/client/component.h>

#include <cstdint>
#include <memory>
#include <string>

// MClient Extras Pack:
//  - #8 MClient's own update checker (Start Menu pill + one-click Download)
//  - #3 Team Finish Summary Card (Press ESC to close)
//  - #7 Live Map Progress Bar (thin glowing bar along top/bottom edge)
class CMcExtrasPack : public CComponent
{
	// #8 Update checker
	std::shared_ptr<IHttpRequest> m_pUpdateReq;
	bool m_UpdateCheckStarted = false;
	bool m_UpdateAvailable = false;
	std::string m_LatestVersion;
	std::string m_LatestUrl;

	// #3 Finish summary card
	bool m_SummaryOpen = false;
	std::string m_SummaryMap;
	std::string m_SummaryTime;
	std::string m_SummaryMvp;
	int m_SummaryFreezes = 0;
	int m_SummarySaves = 0;
	int m_LocalFreezes = 0;
	int m_LocalSaves = 0;
	bool m_LocalWasFrozen = false;
	std::string m_TrackedMap;

	void UpdateCheckTick();
	void RenderProgressBar();
	void RenderFinishSummary();

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnNewSnapshot() override;
	void OnRender() override;
	bool OnInput(const IInput::CEvent &Event) override;

	bool HasUpdate() const { return m_UpdateAvailable; }
	const char *LatestVersion() const { return m_LatestVersion.c_str(); }
	const char *LatestUrl() const { return m_LatestUrl.c_str(); }
};

#endif
