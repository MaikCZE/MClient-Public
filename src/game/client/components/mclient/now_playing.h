#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_NOW_PLAYING_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_NOW_PLAYING_H

#include <engine/console.h>
#include <engine/graphics.h>
#include <engine/input.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// MClient: Windows Now Playing HUD overlay (reads Spotify, YouTube Music, YouTube,
// browsers, VLC, etc. via Windows GlobalSystemMediaTransportControlsSessionManager).
// Runs on a lightweight background thread so it has zero impact on game FPS.
// On non-Windows platforms this compiles cleanly as a no-op.
class CMcNowPlaying : public CComponent
{
	struct SMediaInfo
	{
		std::string m_Title;
		std::string m_Artist;
		std::string m_Source;
		bool m_IsPlaying = false;
		bool m_HasSession = false;
	};

	std::mutex m_Mutex;
	SMediaInfo m_Media;
	std::vector<uint8_t> m_vPendingArtBytes;
	bool m_ArtDirty = false;
	bool m_HasArt = false;
	IGraphics::CTextureHandle m_ArtTexture;
	std::string m_LastArtKey;
	std::atomic<int> m_PendingMediaCmd{0}; // 1=toggle, 2=next, 3=prev
	std::atomic<bool> m_StopThread{false};
	std::thread m_PollThread;

	static void ConMediaToggle(IConsole::IResult *pResult, void *pUserData);
	static void ConMediaNext(IConsole::IResult *pResult, void *pUserData);
	static void ConMediaPrev(IConsole::IResult *pResult, void *pUserData);

	// Interactive drag-to-position mode (matches CHud::StartCustomizingFinishPrediction)
	bool m_Customizing = false;
	int m_CustomizeStartX = 0;
	int m_CustomizeStartY = 0;
	float m_DragX = 0.0f;
	float m_DragY = 0.0f;

	float m_ScreenW = 300.0f * 16.0f / 9.0f;
	float m_ScreenH = 300.0f;

	void PollLoop();
	CUIRect GetCardRect(float Width, float Height) const;

public:
	~CMcNowPlaying() override;
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnInit() override;
	void OnShutdown() override;
	void OnRender() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;

	void StartCustomizing();
	bool IsCustomizing() const { return m_Customizing; }
	std::string GetCurrentSongText();
	void TriggerMediaToggle() { m_PendingMediaCmd = 1; }
	void TriggerMediaNext() { m_PendingMediaCmd = 2; }
	void TriggerMediaPrev() { m_PendingMediaCmd = 3; }
};

#endif
