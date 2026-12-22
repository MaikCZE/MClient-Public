#include "now_playing.h"

#include <base/color.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>

#include <algorithm>
#include <chrono>
#include <cmath>

#if defined(CONF_FAMILY_WINDOWS)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma comment(lib, "windowsapp")

static std::string WideToUtf8(const winrt::hstring &Str)
{
	if(Str.empty())
		return {};
	const int Len = WideCharToMultiByte(CP_UTF8, 0, Str.c_str(), static_cast<int>(Str.size()), nullptr, 0, nullptr, nullptr);
	if(Len <= 0)
		return {};
	std::string Out(Len, '\0');
	WideCharToMultiByte(CP_UTF8, 0, Str.c_str(), static_cast<int>(Str.size()), Out.data(), Len, nullptr, nullptr);
	return Out;
}

static std::string FriendlySourceName(const std::string &AppId)
{
	if(AppId.empty())
		return {};
	if(str_find_nocase(AppId.c_str(), "spotify"))
		return "Spotify";
	if(str_find_nocase(AppId.c_str(), "youtube") || str_find_nocase(AppId.c_str(), "ytmusic"))
		return "YouTube Music";
	if(str_find_nocase(AppId.c_str(), "chrome"))
		return "Chrome";
	if(str_find_nocase(AppId.c_str(), "firefox"))
		return "Firefox";
	if(str_find_nocase(AppId.c_str(), "msedge") || str_find_nocase(AppId.c_str(), "edge"))
		return "Edge";
	if(str_find_nocase(AppId.c_str(), "brave"))
		return "Brave";
	if(str_find_nocase(AppId.c_str(), "opera"))
		return "Opera";
	if(str_find_nocase(AppId.c_str(), "vlc"))
		return "VLC";
	if(str_find_nocase(AppId.c_str(), "tidal"))
		return "TIDAL";
	if(str_find_nocase(AppId.c_str(), "apple") || str_find_nocase(AppId.c_str(), "itunes"))
		return "Apple Music";
	if(str_find_nocase(AppId.c_str(), "soundcloud"))
		return "SoundCloud";
	if(str_find_nocase(AppId.c_str(), "foobar"))
		return "foobar2000";

	// Fallback: trim trailing ".exe"
	std::string Clean = AppId;
	const size_t ExePos = Clean.rfind(".exe");
	if(ExePos != std::string::npos)
		Clean.resize(ExePos);
	const size_t BangPos = Clean.rfind('!');
	if(BangPos != std::string::npos && BangPos + 1 < Clean.size())
		Clean = Clean.substr(BangPos + 1);
	if(Clean.size() > 18)
		Clean.resize(18);
	return Clean;
}
#endif

CMcNowPlaying::~CMcNowPlaying()
{
	OnShutdown();
}

void CMcNowPlaying::ConMediaToggle(IConsole::IResult *, void *pUserData) { static_cast<CMcNowPlaying *>(pUserData)->TriggerMediaToggle(); }
void CMcNowPlaying::ConMediaNext(IConsole::IResult *, void *pUserData) { static_cast<CMcNowPlaying *>(pUserData)->TriggerMediaNext(); }
void CMcNowPlaying::ConMediaPrev(IConsole::IResult *, void *pUserData) { static_cast<CMcNowPlaying *>(pUserData)->TriggerMediaPrev(); }

void CMcNowPlaying::OnConsoleInit()
{
	Console()->Register("mc_media_toggle", "", CFGFLAG_CLIENT, ConMediaToggle, this, "Play/pause current Spotify/YT Music/browser media");
	Console()->Register("mc_media_next", "", CFGFLAG_CLIENT, ConMediaNext, this, "Skip to next track");
	Console()->Register("mc_media_prev", "", CFGFLAG_CLIENT, ConMediaPrev, this, "Go to previous track");
}

void CMcNowPlaying::OnInit()
{
#if defined(CONF_FAMILY_WINDOWS)
	m_StopThread = false;
	if(!m_PollThread.joinable())
		m_PollThread = std::thread(&CMcNowPlaying::PollLoop, this);
#endif
}

void CMcNowPlaying::OnShutdown()
{
	m_StopThread = true;
	if(m_PollThread.joinable())
		m_PollThread.join();
	if(m_HasArt)
	{
		Graphics()->UnloadTexture(&m_ArtTexture);
		m_HasArt = false;
	}
}

std::string CMcNowPlaying::GetCurrentSongText()
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	if(!m_Media.m_HasSession || !m_Media.m_IsPlaying || m_Media.m_Title.empty())
		return {};
	if(!m_Media.m_Artist.empty())
		return m_Media.m_Title + " - " + m_Media.m_Artist;
	return m_Media.m_Title;
}

void CMcNowPlaying::PollLoop()
{
#if defined(CONF_FAMILY_WINDOWS)
	try
	{
		winrt::init_apartment();
	}
	catch(...)
	{
		return;
	}

	std::string LastThumbKey;
	winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager Manager{nullptr};
	while(!m_StopThread)
	{
		SMediaInfo Next;
		try
		{
			if(!Manager)
				Manager = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();

			if(Manager)
			{
				auto Session = Manager.GetCurrentSession();
				if(Session)
				{
					const int Cmd = m_PendingMediaCmd.exchange(0);
					if(Cmd == 1)
						Session.TryTogglePlayPauseAsync().get();
					else if(Cmd == 2)
						Session.TrySkipNextAsync().get();
					else if(Cmd == 3)
						Session.TrySkipPreviousAsync().get();

					auto Playback = Session.GetPlaybackInfo();
					Next.m_IsPlaying = Playback && Playback.PlaybackStatus() == winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
					Next.m_Source = FriendlySourceName(WideToUtf8(Session.SourceAppUserModelId()));

					auto Props = Session.TryGetMediaPropertiesAsync().get();
					if(Props)
					{
						Next.m_Title = WideToUtf8(Props.Title());
						Next.m_Artist = WideToUtf8(Props.Artist());
						Next.m_HasSession = !Next.m_Title.empty();

						const std::string TrackKey = Next.m_Title + "|" + Next.m_Artist;
						if(Next.m_HasSession && TrackKey != LastThumbKey)
						{
							LastThumbKey = TrackKey;
							std::vector<uint8_t> ArtBytes;
							auto Thumb = Props.Thumbnail();
							if(Thumb)
							{
								auto Stream = Thumb.OpenReadAsync().get();
								const uint64_t Size = Stream.Size();
								if(Size > 0 && Size <= 2 * 1024 * 1024)
								{
									winrt::Windows::Storage::Streams::DataReader Reader(Stream.GetInputStreamAt(0));
									const uint32_t Loaded = Reader.LoadAsync(static_cast<uint32_t>(Size)).get();
									ArtBytes.resize(Loaded);
									Reader.ReadBytes(winrt::array_view<uint8_t>(ArtBytes.data(), ArtBytes.data() + Loaded));
								}
							}
							std::lock_guard<std::mutex> Lock(m_Mutex);
							m_vPendingArtBytes = std::move(ArtBytes);
							m_ArtDirty = true;
						}
					}
				}
			}
		}
		catch(...)
		{
			Manager = nullptr;
		}

		{
			std::lock_guard<std::mutex> Lock(m_Mutex);
			m_Media = std::move(Next);
		}

		for(int i = 0; i < 8 && !m_StopThread; i++)
		{
			if(m_PendingMediaCmd.load() != 0)
				break;
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}

	winrt::uninit_apartment();
#endif
}

CUIRect CMcNowPlaying::GetCardRect(float Width, float Height) const
{
	const float Margin = 4.0f;
	const float PosX = Margin + (std::max(0.0f, m_ScreenW - Width - Margin * 2.0f)) * (std::clamp(g_Config.m_McNowPlayingX, 0, 100) / 100.0f);
	const float PosY = Margin + (std::max(0.0f, m_ScreenH - Height - Margin * 2.0f)) * (std::clamp(g_Config.m_McNowPlayingY, 0, 100) / 100.0f);
	return {PosX, PosY, Width, Height};
}

void CMcNowPlaying::StartCustomizing()
{
	m_Customizing = true;
	m_CustomizeStartX = g_Config.m_McNowPlayingX;
	m_CustomizeStartY = g_Config.m_McNowPlayingY;
	m_DragX = static_cast<float>(g_Config.m_McNowPlayingX);
	m_DragY = static_cast<float>(g_Config.m_McNowPlayingY);
	GameClient()->m_Menus.SetActive(false);
}

bool CMcNowPlaying::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_Customizing)
		return false;

	const float WindowW = static_cast<float>(Graphics()->WindowWidth());
	const float WindowH = static_cast<float>(Graphics()->WindowHeight());
	if(WindowW > 0.0f && WindowH > 0.0f && m_ScreenW > 0.0f && m_ScreenH > 0.0f)
	{
		const float Scale = std::clamp(g_Config.m_McNowPlayingScale, 60, 180) / 100.0f;
		const float CardW = 148.0f * Scale;
		const float CardH = 30.0f * Scale;
		const float Sensitivity = 5.0f;
		const float RangeX = std::max(1.0f, m_ScreenW - CardW - 8.0f);
		const float RangeY = std::max(1.0f, m_ScreenH - CardH - 8.0f);
		const float DeltaUiX = x / WindowW * m_ScreenW * Sensitivity;
		const float DeltaUiY = y / WindowH * m_ScreenH * Sensitivity;
		m_DragX = std::clamp(m_DragX + DeltaUiX / RangeX * 100.0f, 0.0f, 100.0f);
		m_DragY = std::clamp(m_DragY + DeltaUiY / RangeY * 100.0f, 0.0f, 100.0f);
		g_Config.m_McNowPlayingX = static_cast<int>(std::round(m_DragX));
		g_Config.m_McNowPlayingY = static_cast<int>(std::round(m_DragY));
	}
	return true;
}

bool CMcNowPlaying::OnInput(const IInput::CEvent &Event)
{
	if(!m_Customizing)
		return false;

	if(Event.m_Flags & IInput::FLAG_PRESS)
	{
		if(Event.m_Key == KEY_RETURN || Event.m_Key == KEY_RETURN2 || Event.m_Key == KEY_MOUSE_1)
		{
			m_Customizing = false;
			GameClient()->m_Menus.SetActive(true);
			return true;
		}
		if(Event.m_Key == KEY_ESCAPE)
		{
			g_Config.m_McNowPlayingX = m_CustomizeStartX;
			g_Config.m_McNowPlayingY = m_CustomizeStartY;
			m_Customizing = false;
			GameClient()->m_Menus.SetActive(true);
			return true;
		}
	}
	return false;
}

void CMcNowPlaying::OnRender()
{
	if(!g_Config.m_McNowPlaying && !m_Customizing)
		return;
	if(g_Config.m_McFocusMode && !m_Customizing)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	SMediaInfo Info;
	std::vector<uint8_t> NewArtBytes;
	bool ArtDirty = false;
	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		Info = m_Media;
		if(m_ArtDirty)
		{
			NewArtBytes = std::move(m_vPendingArtBytes);
			m_ArtDirty = false;
			ArtDirty = true;
		}
	}

	if(ArtDirty)
	{
		if(m_HasArt)
		{
			Graphics()->UnloadTexture(&m_ArtTexture);
			m_HasArt = false;
		}
		if(!NewArtBytes.empty())
		{
			CImageInfo Img;
			if(Graphics()->LoadPng(Img, NewArtBytes.data(), NewArtBytes.size(), "now_playing_art"))
			{
				m_ArtTexture = Graphics()->LoadTextureRaw(Img, 0, "now_playing_art");
				m_HasArt = m_ArtTexture.IsValid();
			}
		}
	}

	if(!m_Customizing)
	{
		if(!Info.m_HasSession)
			return;
		if(!Info.m_IsPlaying && !g_Config.m_McNowPlayingShowPaused)
			return;
	}
	else if(!Info.m_HasSession)
	{
		Info.m_Title = "Gimme Love";
		Info.m_Artist = "Joji";
		Info.m_Source = "Preview";
		Info.m_IsPlaying = true;
		Info.m_HasSession = true;
	}

	m_ScreenH = 300.0f;
	m_ScreenW = m_ScreenH * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, m_ScreenW, m_ScreenH));

	const float Scale = std::clamp(g_Config.m_McNowPlayingScale, 60, 180) / 100.0f;
	const float Alpha = std::clamp(g_Config.m_McNowPlayingAlpha, 20, 100) / 100.0f;
	const float CardH = 30.0f * Scale;
	const float PadX = 6.0f * Scale;
	const bool ShowArt = g_Config.m_McNowPlayingArt && m_HasArt && m_ArtTexture.IsValid();
	const float EqAreaW = ShowArt ? (24.0f * Scale) : (14.0f * Scale);
	const float TitleSize = 8.2f * Scale;
	const float SubSize = 6.6f * Scale;
	const float MaxTextW = std::clamp(g_Config.m_McNowPlayingMaxWidth, 120, 420) * 0.45f * Scale;

	std::string SubText = Info.m_Artist;
	if(g_Config.m_McNowPlayingShowSource && !Info.m_Source.empty())
	{
		if(!SubText.empty())
			SubText += "  \xC2\xB7  ";
		SubText += Info.m_Source;
	}
	if(!Info.m_IsPlaying)
		SubText = SubText.empty() ? "Paused" : (SubText + " (Paused)");

	const float TitleW = std::min(MaxTextW, TextRender()->TextWidth(TitleSize, Info.m_Title.c_str(), -1));
	const float SubW = std::min(MaxTextW, TextRender()->TextWidth(SubSize, SubText.c_str(), -1));
	const float CardW = PadX + EqAreaW + std::max(TitleW, SubW) + PadX * 1.4f;

	const CUIRect Card = GetCardRect(CardW, CardH);
	const ColorRGBA Accent = McTheme::ACCENT;
	const ColorRGBA Bg(0.05f, 0.04f, 0.09f, (Info.m_IsPlaying ? 0.85f : 0.62f) * Alpha);

	// Card background
	Graphics()->DrawRect(Card.x, Card.y, Card.w, Card.h, Bg, IGraphics::CORNER_ALL, 4.5f * Scale);
	// Left accent strip
	Graphics()->DrawRect(Card.x, Card.y + 3.0f * Scale, 2.2f * Scale, Card.h - 6.0f * Scale, Accent.WithAlpha(Alpha), IGraphics::CORNER_ALL, 1.0f * Scale);

	// Highlight border when dragging/customizing
	if(m_Customizing)
	{
		Graphics()->DrawRect(Card.x - 1.0f, Card.y - 1.0f, Card.w + 2.0f, 1.0f, Accent, IGraphics::CORNER_NONE, 0.0f);
		Graphics()->DrawRect(Card.x - 1.0f, Card.y + Card.h, Card.w + 2.0f, 1.0f, Accent, IGraphics::CORNER_NONE, 0.0f);
		Graphics()->DrawRect(Card.x - 1.0f, Card.y, 1.0f, Card.h, Accent, IGraphics::CORNER_NONE, 0.0f);
		Graphics()->DrawRect(Card.x + Card.w, Card.y, 1.0f, Card.h, Accent, IGraphics::CORNER_NONE, 0.0f);

		const char *pHint = "Move mouse to position Now Playing HUD  \xC2\xB7  Enter/Click to save  \xC2\xB7  Esc to cancel";
		const float HintSize = 7.5f;
		const float HintW = TextRender()->TextWidth(HintSize, pHint, -1);
		Graphics()->DrawRect((m_ScreenW - HintW) * 0.5f - 6.0f, 14.0f, HintW + 12.0f, 16.0f, ColorRGBA(0.05f, 0.04f, 0.09f, 0.85f), IGraphics::CORNER_ALL, 4.0f);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.95f);
		TextRender()->Text((m_ScreenW - HintW) * 0.5f, 17.5f, HintSize, pHint, -1);
	}

	// Album art thumbnail (PNG) or mini animated 3-bar equalizer
	if(ShowArt)
	{
		const float ArtSize = 20.0f * Scale;
		const float ArtX = Card.x + PadX;
		const float ArtY = Card.y + (Card.h - ArtSize) * 0.5f;
		Graphics()->TextureSet(m_ArtTexture);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
		IGraphics::CQuadItem Quad(ArtX, ArtY, ArtSize, ArtSize);
		Graphics()->QuadsDrawTL(&Quad, 1);
		Graphics()->QuadsEnd();
	}
	else
	{
		const float EqX = Card.x + PadX + 1.0f * Scale;
		const float EqBaseY = Card.y + Card.h * 0.5f + 5.5f * Scale;
		const float BarW = 2.0f * Scale;
		const float BarGap = 1.6f * Scale;
		const double T = time_get() / static_cast<double>(time_freq());
		for(int i = 0; i < 3; i++)
		{
			float H;
			if(Info.m_IsPlaying)
			{
				const float Phase = static_cast<float>(T * (5.2 + i * 1.1) + i * 1.7);
				H = (3.5f + 7.5f * (0.5f + 0.5f * std::sin(Phase))) * Scale;
			}
			else
			{
				H = (i == 1 ? 0.0f : 9.0f) * Scale;
			}
			if(H > 0.1f)
				Graphics()->DrawRect(EqX + i * (BarW + BarGap), EqBaseY - H, BarW, H, Accent.WithAlpha(Alpha), IGraphics::CORNER_ALL, 0.8f * Scale);
		}
	}

	// Song title + artist/source text
	const float TextX = Card.x + PadX + EqAreaW;
	const float TitleY = SubText.empty() ? (Card.y + (Card.h - TitleSize) * 0.45f) : (Card.y + 4.8f * Scale);

	CTextCursor TitleCursor;
	TitleCursor.m_FontSize = TitleSize;
	TitleCursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
	TitleCursor.m_LineWidth = MaxTextW;
	TitleCursor.SetPosition(vec2(TextX, TitleY));
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, (Info.m_IsPlaying ? 0.96f : 0.72f) * Alpha);
	TextRender()->TextEx(&TitleCursor, Info.m_Title.c_str(), -1);

	if(!SubText.empty())
	{
		CTextCursor SubCursor;
		SubCursor.m_FontSize = SubSize;
		SubCursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
		SubCursor.m_LineWidth = MaxTextW;
		SubCursor.SetPosition(vec2(TextX, Card.y + 15.8f * Scale));
		TextRender()->TextColor(0.75f, 0.72f, 0.85f, 0.88f * Alpha);
		TextRender()->TextEx(&SubCursor, SubText.c_str(), -1);
	}

	TextRender()->TextColor(TextRender()->DefaultTextColor());
}
