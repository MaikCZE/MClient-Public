#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_PRO_HUD_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_PRO_HUD_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/console.h>
#include <engine/input.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

#include <array>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

// MClient Pro HUD pack:
//  #1 Discord Rich Presence updater (map, team, optional Now Playing song)
//  #2 In-game Mini-Map Radar (map geometry + teammates + frozen dots)
//  #3 Hook/Hammer Practice Rings (timing feedback rings in world space)
//  #4 Live Ping Sparkline Graph (last 60 latency samples + jitter)
//  #6 Join-MClient Notification Toast (when another MClient user comes online)
//  #7 Quick-Chat Radial Wheel (bind <key> +mc_quickchat)
//  #8 Auto-Screenshot on Map Finish / PB
//  #9 Custom Crosshair Designer (Dot / Cross / Circle / Chevron)
class CMcProHud : public CComponent
{
	// #2 Minimap cache (crisp high-res grid matching real map aspect ratio)
	static constexpr int MM_W = 160;
	static constexpr int MM_H = 120;
	std::string m_CachedMap;
	int m_MapTilesW = 0;
	int m_MapTilesH = 0;
	int m_GridW = 0;
	int m_GridH = 0;
	std::array<uint8_t, MM_W * MM_H> m_aMinimapGrid{}; // 0=air, 1=solid, 2=freeze, 3=finish, 4=start
	void RebuildMinimapCache();

	// #3 Practice rings
	struct SPracticeRing
	{
		vec2 m_Pos;
		int64_t m_StartTime;
		bool m_IsHammer;
	};
	std::vector<SPracticeRing> m_vRings;
	int m_LastLocalAttackTick = -1;
	int m_PrevHookState = 0;

	// #4 Ping sparkline
	static constexpr int PING_HISTORY = 60;
	std::array<int, PING_HISTORY> m_aPingSamples{};
	int m_PingCursor = 0;
	int m_PingCount = 0;
	int64_t m_NextPingSampleTime = 0;

	// #6 Join toasts
	struct SJoinToast
	{
		std::string m_Text;
		int64_t m_StartTime;
	};
	std::vector<SJoinToast> m_vJoinToasts;
	std::unordered_set<std::string> m_KnownOnline;
	bool m_OnlineSeeded = false;

	// #7 Quick-Chat Radial Wheel
	bool m_QuickChatActive = false;
	vec2 m_QuickChatMouse{0.0f, 0.0f};
	int m_QuickChatSelected = -1;
	static void ConQuickChat(IConsole::IResult *pResult, void *pUserData);

	// #8 Auto-screenshot cooldown
	int64_t m_LastAutoSsTime = 0;

	// #1 Discord RPC throttle
	int64_t m_NextDiscordUpdate = 0;

	void UpdateDiscordRpc();
	void UpdateJoinToasts();
	void UpdatePingSamples();
	void RenderMinimap();
	void RenderPracticeRings();
	void RenderPingGraph();
	void RenderJoinToasts();
	void RenderQuickChatWheel();

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnNewSnapshot() override;
	void OnRender() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;
};

#endif
