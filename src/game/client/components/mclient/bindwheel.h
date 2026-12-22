#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_BINDWHEEL_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_BINDWHEEL_H

#include <engine/console.h>
#include <engine/input.h>

#include <game/client/component.h>

#include <string>
#include <vector>

// MClient (ported from TaterClient/TClient, zlib-licensed): radial bind wheel triggered with +bindwheel.
class CMcBindWheel : public CComponent
{
public:
	struct SBind
	{
		std::string m_Name;
		std::string m_Command;
	};

private:
	std::vector<SBind> m_vBinds;
	bool m_Active = false;
	int m_Selected = -1;
	vec2 m_Mouse = vec2(0.0f, 0.0f);

	void Load();
	void Save();
	void EnsureDefaults();

	static void ConOpenBindwheel(IConsole::IResult *pResult, void *pUserData);
	static void ConAddBindwheel(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveBindwheel(IConsole::IResult *pResult, void *pUserData);
	static void ConClearBindwheel(IConsole::IResult *pResult, void *pUserData);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnReset() override;
	void OnRelease() override;
	bool OnCursorMove(float x, float y, IInput::ECursorType CursorType) override;
	bool OnInput(const IInput::CEvent &Event) override;
	void OnRender() override;

	bool IsActive() const { return m_Active; }
	const std::vector<SBind> &Binds() const { return m_vBinds; }
	void AddBind(const char *pName, const char *pCommand);
	void RemoveBind(int Index);
};

#endif
