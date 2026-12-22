#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_STATUSBAR_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_STATUSBAR_H

#include <game/client/component.h>

// MClient (ported from TaterClient/TClient, zlib-licensed): sleek bottom status bar showing
// local time, FPS, ping, aim angle, coordinates, race time, velocity, and zoom.
class CMcStatusBar : public CComponent
{
	float m_FrameTimeAverage = 0.0f;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
};

#endif
