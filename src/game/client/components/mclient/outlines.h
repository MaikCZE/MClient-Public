#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_OUTLINES_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_OUTLINES_H

#include <game/client/component.h>

// MClient (ported from TaterClient/TClient, zlib-licensed): draws crisp tile outlines around
// freeze/deep/live-freeze (and optionally solid, unfreeze, kill, teleporter) tiles.
class CMcOutlines : public CComponent
{
	ivec2 m_MapDataSize;
	int *m_pMapData = nullptr;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnMapLoad() override;
	void OnRender() override;
	~CMcOutlines() override { delete[] m_pMapData; }
};

#endif
