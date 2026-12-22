// TClient: ported from https://github.com/TaterClient/TClient/blob/master/src/game/client/components/tclient/player_indicator.h
#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_PLAYER_INDICATOR_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_PLAYER_INDICATOR_H

#include <game/client/component.h>

// TClient: radial on-screen markers pointing toward other tees (optionally filtered/colored by
// the war list) - useful for spotting an enemy even when they're off-screen.
class CPlayerIndicator : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
};

#endif
