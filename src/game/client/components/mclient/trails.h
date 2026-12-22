#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_TRAILS_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_TRAILS_H

#include <engine/shared/protocol.h>

#include <game/client/component.h>

// MClient (ported from TaterClient/TClient, zlib-licensed): smooth fading motion trails behind tees.
class CMcTrails : public CComponent
{
	struct SPoint
	{
		vec2 m_Pos = vec2(0.0f, 0.0f);
		int m_Tick = -1;
	};

	static constexpr int MAX_HISTORY = 200;
	SPoint m_aHistory[MAX_CLIENTS][MAX_HISTORY];
	int m_aHead[MAX_CLIENTS] = {};
	int m_aCount[MAX_CLIENTS] = {};

	void ClearAll();
	void ClearPlayer(int ClientId);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnReset() override;
	void OnRender() override;
};

#endif
