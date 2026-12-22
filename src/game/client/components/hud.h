/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_HUD_H
#define GAME_CLIENT_COMPONENTS_HUD_H
#include <engine/client.h>
#include <engine/shared/protocol.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

#include <vector>

struct SScoreInfo
{
	SScoreInfo()
	{
		Reset();
	}

	void Reset()
	{
		m_TextRankContainerIndex.Reset();
		m_TextScoreContainerIndex.Reset();
		m_RoundRectQuadContainerIndex = -1;
		m_OptionalNameTextContainerIndex.Reset();
		m_aScoreText[0] = 0;
		m_aRankText[0] = 0;
		m_aPlayerNameText[0] = 0;
		m_ScoreTextWidth = 0.f;
		m_Initialized = false;
	}

	STextContainerIndex m_TextRankContainerIndex;
	STextContainerIndex m_TextScoreContainerIndex;
	float m_ScoreTextWidth;
	char m_aScoreText[16];
	char m_aRankText[16];
	char m_aPlayerNameText[MAX_NAME_LENGTH];
	int m_RoundRectQuadContainerIndex;
	STextContainerIndex m_OptionalNameTextContainerIndex;

	bool m_Initialized;
};

class CHud : public CComponent
{
	float m_Width, m_Height;

	int m_HudQuadContainerIndex;
	SScoreInfo m_aScoreInfo[2];
	STextContainerIndex m_FPSTextContainerIndex;
	STextContainerIndex m_DDRaceEffectsTextContainerIndex;
	STextContainerIndex m_PlayerAngleTextContainerIndex;
	float m_PlayerPrevAngle;
	STextContainerIndex m_aPlayerSpeedTextContainers[2];
	float m_aPlayerPrevSpeed[2];
	int m_aPlayerSpeed[2];
	enum class ESpeedChange
	{
		NONE,
		INCREASE,
		DECREASE
	};
	ESpeedChange m_aLastPlayerSpeedChange[2];
	STextContainerIndex m_aPlayerPositionContainers[2];
	float m_aPlayerPrevPosition[2];

	void RenderCursor();

	void RenderTextInfo();
	void RenderConnectionWarning();
	void RenderTeambalanceWarning();

	void PrepareAmmoHealthAndArmorQuads();
	void RenderAmmoHealthAndArmor(const CNetObj_Character *pCharacter);

	void PreparePlayerStateQuads();
	void RenderPlayerState(int ClientId);

	int m_LastSpectatorCountTick;
	void RenderSpectatorCount();
	void RenderDummyActions();
	void RenderMovementInformation();

	void UpdateMovementInformationTextContainer(STextContainerIndex &TextContainer, float FontSize, float Value, float &PrevValue);
	void RenderMovementInformationTextContainer(STextContainerIndex &TextContainer, const ColorRGBA &Color, float X, float Y);

	class CMovementInformation
	{
	public:
		vec2 m_Pos;
		vec2 m_Speed;
		float m_Angle = 0.0f;
	};
	class CMovementInformation GetMovementInformation(int ClientId, int Conn) const;

	void RenderGameTimer();
	void RenderPauseNotification();
	void RenderSuddenDeath();

	void RenderScoreHud();
	int m_LastLocalClientId = -1;

	void RenderSpectatorHud();
	void RenderWarmupTimer();
	void RenderLocalTime(float x);

	static constexpr float MOVEMENT_INFORMATION_LINE_HEIGHT = 8.0f;

public:
	CHud();
	int Sizeof() const override { return sizeof(*this); }

	void ResetHudContainers();
	void OnWindowResize() override;
	void OnReset() override;
	void OnRender() override;
	void OnInit() override;
	void OnNewSnapshot() override;

	// DDRace

	void OnMessage(int MsgType, void *pRawMsg) override;
	void RenderNinjaBarPos(float x, float y, float Width, float Height, float Progress, float Alpha = 1.0f);

	// MClient: interactive drag-to-position mode for the Finish Prediction HUD element, entered
	// via a "Customize" button in settings instead of X/Y sliders. Registered in
	// CGameClient::m_vpInput (see gameclient.cpp) so it can intercept mouse movement.
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;
	void StartCustomizingFinishPrediction();

private:
	bool m_FinishPredictionCustomizing = false;
	int m_FinishPredictionCustomizeStartX = 0;
	int m_FinishPredictionCustomizeStartY = 0;
	// Float-precision working position while dragging - rounding every frame's tiny delta
	// straight to an int would throw small movements away entirely (until they crossed a full
	// percentage point), making fine adjustment impossible. Only g_Config gets rounded, this
	// accumulator keeps the sub-percent remainder between frames.
	float m_FinishPredictionDragX = 0.0f;
	float m_FinishPredictionDragY = 0.0f;
	// Sample-text-based sizing, independent of GetFinishPredictionRect()/GetFinishPredictionState()
	// (which require an active race) so the customize preview works any time you're connected.
	CUIRect GetFinishPredictionPreviewRect() const;
	void RenderFinishPredictionCustomizeOverlay();

	void RenderRecord();
	void RenderDDRaceEffects();
	float m_TimeCpDiff;
	float m_aPlayerRecord[NUM_DUMMIES];
	float m_FinishTimeDiff;
	int m_DDRaceTime;
	int m_FinishTimeLastReceivedTick;
	int m_TimeCpLastReceivedTick;
	bool m_ShowFinishTime;

	inline float GetMovementInformationBoxHeight();
	inline int GetDigitsIndex(int Value, int Max);

	// BestClient: "Finish Prediction" - map progress % and predicted time remaining, based on a
	// pathfinding distance-to-finish computed once per map (see RebuildFinishPredictionPathData).
	// Positioned fixed at the left-middle of the screen (see RenderFinishPrediction), unlike
	// BestClient's own draggable HUD layout system which this fork doesn't have.
	struct SFinishPredictionState
	{
		bool m_Valid = false;
		bool m_HasPredictedTime = false;
		float m_Progress = 0.0f;
		int64_t m_CurrentTimeMs = 0;
		int64_t m_PredictedFinishTimeMs = 0;
		int64_t m_RemainingTimeMs = 0;
	};
	bool RebuildFinishPredictionPathData() const;
	friend class CMcTeamStatsHud; // MClient: reuses finish-prediction distance field for team progress %
	friend class CMcExtrasHud; // MClient: reuses finish-prediction distance field for milestone toasts
	bool EnsureFinishPredictionPathData() const;
	float GetFinishPredictionDistanceAtPos(vec2 Pos) const;
	float GetFinishPredictionStartDistance() const;
	int64_t GetFinishPredictionScoreboardTimeMs(int ClientId) const;
	int64_t GetFinishPredictionBestTimeMs() const;
	int64_t GetFinishPredictionPersonalBestTimeMs() const;
	int64_t GetFinishPredictionAverageTimeMs() const;
	bool GetFinishPredictionState(SFinishPredictionState &State) const;
	void ResetFinishPredictionState(bool ClearFinishedRace = true) const;
	CUIRect GetFinishPredictionRect() const;
	void RenderFinishPrediction();

	// TClient: team freeze status - "last alive" notification, the alive/frozen count text, and
	// the row of team tee icons (see config_variables_tclient.h TcNotifyWhenLast*/TcFrozen*)
	void RenderFrozenTeamHud();
	mutable std::vector<int> m_vFinishPredictionDistances;
	mutable std::vector<unsigned char> m_vFinishPredictionPassable;
	mutable std::vector<ivec2> m_vFinishPredictionStartTiles;
	mutable std::vector<ivec2> m_vFinishPredictionFinishTiles;
	mutable int m_FinishPredictionMapWidth = 0;
	mutable int m_FinishPredictionMapHeight = 0;
	mutable int m_FinishPredictionRaceStartTick = -1;
	mutable float m_FinishPredictionRaceStartDistance = -1.0f;
	mutable float m_FinishPredictionLastProgress = 0.0f;
	mutable int64_t m_FinishPredictionSmoothedFinishTimeMs = -1;
	mutable int m_FinishPredictionLastPredictTick = -1;
	mutable int m_FinishPredictionFinishedRaceTick = -1;
	mutable bool m_FinishPredictionAnalyseTeleFreeze = false;

	// Quad Offsets
	int m_aAmmoOffset[NUM_WEAPONS];
	int m_HealthOffset;
	int m_EmptyHealthOffset;
	int m_ArmorOffset;
	int m_EmptyArmorOffset;
	int m_aCursorOffset[NUM_WEAPONS];
	int m_FlagOffset;
	int m_AirjumpOffset;
	int m_AirjumpEmptyOffset;
	int m_aWeaponOffset[NUM_WEAPONS];
	int m_EndlessJumpOffset;
	int m_EndlessHookOffset;
	int m_JetpackOffset;
	int m_TeleportGrenadeOffset;
	int m_TeleportGunOffset;
	int m_TeleportLaserOffset;
	int m_SoloOffset;
	int m_CollisionDisabledOffset;
	int m_HookHitDisabledOffset;
	int m_HammerHitDisabledOffset;
	int m_GunHitDisabledOffset;
	int m_ShotgunHitDisabledOffset;
	int m_GrenadeHitDisabledOffset;
	int m_LaserHitDisabledOffset;
	int m_DeepFrozenOffset;
	int m_LiveFrozenOffset;
	int m_DummyHammerOffset;
	int m_DummyCopyOffset;
	int m_PracticeModeOffset;
	int m_Team0ModeOffset;
	int m_LockModeOffset;
};

#endif
