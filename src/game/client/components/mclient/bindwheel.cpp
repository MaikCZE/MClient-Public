#include "bindwheel.h"

#include <base/color.h>
#include <base/io.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/console.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/linereader.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/mclient_theme.h>

#include <cmath>

static constexpr const char *BINDWHEEL_FILE = "mclient_bindwheel.cfg";

void CMcBindWheel::EnsureDefaults()
{
	if(!m_vBinds.empty())
		return;
	m_vBinds.push_back({"Kill", "kill"});
	m_vBinds.push_back({"Spec", "say /spec"});
	m_vBinds.push_back({"Pause", "say /pause"});
	m_vBinds.push_back({"Entities", "toggle cl_overlay_entities 0 100"});
	m_vBinds.push_back({"Outlines", "toggle tc_outline 0 1"});
	m_vBinds.push_back({"Trails", "toggle tc_tee_trail 0 1"});
}

void CMcBindWheel::Load()
{
	m_vBinds.clear();
	char aPath[IO_MAX_PATH_LENGTH];
	Storage()->GetBinaryPathAbsolute(BINDWHEEL_FILE, aPath, sizeof(aPath));

	CLineReader Reader;
	if(Reader.OpenFile(Storage()->OpenFile(aPath, IOFLAG_READ, IStorage::TYPE_ABSOLUTE)))
	{
		while(const char *pLine = Reader.Get())
		{
			if(pLine[0] == '\0' || pLine[0] == '#')
				continue;
			const char *pTab = str_find(pLine, "\t");
			if(!pTab || pTab == pLine)
				continue;
			SBind Bind;
			Bind.m_Name.assign(pLine, pTab - pLine);
			Bind.m_Command = pTab + 1;
			if(!Bind.m_Name.empty() && !Bind.m_Command.empty())
				m_vBinds.push_back(std::move(Bind));
		}
	}
	EnsureDefaults();
}

void CMcBindWheel::Save()
{
	char aPath[IO_MAX_PATH_LENGTH];
	Storage()->GetBinaryPathAbsolute(BINDWHEEL_FILE, aPath, sizeof(aPath));
	IOHANDLE File = Storage()->OpenFile(aPath, IOFLAG_WRITE, IStorage::TYPE_ABSOLUTE);
	if(!File)
		return;
	const char *pHeader = "# MClient bind wheel entries: name<TAB>command\n";
	io_write(File, pHeader, str_length(pHeader));
	for(const SBind &Bind : m_vBinds)
	{
		io_write(File, Bind.m_Name.c_str(), Bind.m_Name.size());
		io_write(File, "\t", 1);
		io_write(File, Bind.m_Command.c_str(), Bind.m_Command.size());
		io_write_newline(File);
	}
	io_close(File);
}

void CMcBindWheel::AddBind(const char *pName, const char *pCommand)
{
	if(!pName || !pName[0] || !pCommand || !pCommand[0])
		return;
	if(m_vBinds.size() >= 16)
		return;
	m_vBinds.push_back({pName, pCommand});
	Save();
}

void CMcBindWheel::RemoveBind(int Index)
{
	if(Index < 0 || Index >= (int)m_vBinds.size())
		return;
	m_vBinds.erase(m_vBinds.begin() + Index);
	Save();
}

void CMcBindWheel::ConOpenBindwheel(IConsole::IResult *pResult, void *pUserData)
{
	CMcBindWheel *pSelf = static_cast<CMcBindWheel *>(pUserData);
	const bool Open = pResult->GetInteger(0) != 0;
	if(Open && !pSelf->m_Active)
	{
		pSelf->m_Active = true;
		pSelf->m_Selected = -1;
		if(g_Config.m_TcResetBindWheelMouse)
			pSelf->m_Mouse = vec2(0.0f, 0.0f);
	}
	else if(!Open && pSelf->m_Active)
	{
		if(pSelf->m_Selected >= 0 && pSelf->m_Selected < (int)pSelf->m_vBinds.size())
			pSelf->Console()->ExecuteLine(pSelf->m_vBinds[pSelf->m_Selected].m_Command.c_str(), IConsole::CLIENT_ID_UNSPECIFIED);
		pSelf->m_Active = false;
		pSelf->m_Selected = -1;
	}
}

void CMcBindWheel::ConAddBindwheel(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CMcBindWheel *>(pUserData)->AddBind(pResult->GetString(0), pResult->GetString(1));
}

void CMcBindWheel::ConRemoveBindwheel(IConsole::IResult *pResult, void *pUserData)
{
	CMcBindWheel *pSelf = static_cast<CMcBindWheel *>(pUserData);
	const char *pName = pResult->GetString(0);
	for(int i = 0; i < (int)pSelf->m_vBinds.size(); i++)
	{
		if(str_comp_nocase(pSelf->m_vBinds[i].m_Name.c_str(), pName) == 0)
		{
			pSelf->RemoveBind(i);
			break;
		}
	}
}

void CMcBindWheel::ConClearBindwheel(IConsole::IResult *pResult, void *pUserData)
{
	CMcBindWheel *pSelf = static_cast<CMcBindWheel *>(pUserData);
	pSelf->m_vBinds.clear();
	pSelf->Save();
}

void CMcBindWheel::OnConsoleInit()
{
	Console()->Register("+bindwheel", "", CFGFLAG_CLIENT, ConOpenBindwheel, this, "Hold to open the radial bind wheel");
	Console()->Register("add_bindwheel", "s[name] r[command]", CFGFLAG_CLIENT, ConAddBindwheel, this, "Add an entry to the bind wheel");
	Console()->Register("remove_bindwheel", "s[name]", CFGFLAG_CLIENT, ConRemoveBindwheel, this, "Remove an entry from the bind wheel");
	Console()->Register("remove_all_bindwheel_binds", "", CFGFLAG_CLIENT, ConClearBindwheel, this, "Clear all bind wheel entries");
	Load();
}

void CMcBindWheel::OnReset()
{
	m_Active = false;
	m_Selected = -1;
}

void CMcBindWheel::OnRelease()
{
	m_Active = false;
	m_Selected = -1;
}

bool CMcBindWheel::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_Active)
		return false;
	m_Mouse += vec2(x, y);
	const float MaxDist = 110.0f;
	if(length(m_Mouse) > MaxDist)
		m_Mouse = normalize(m_Mouse) * MaxDist;
	return true;
}

bool CMcBindWheel::OnInput(const IInput::CEvent &Event)
{
	if(!m_Active)
		return false;
	if(Event.m_Flags & IInput::FLAG_PRESS && Event.m_Key == KEY_ESCAPE)
	{
		m_Active = false;
		m_Selected = -1;
		return true;
	}
	return false;
}

void CMcBindWheel::OnRender()
{
	if(!m_Active || m_vBinds.empty())
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	const float ScreenHeight = 300.0f;
	const float ScreenWidth = ScreenHeight * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(vec2(0.0f, 0.0f), vec2(ScreenWidth, ScreenHeight)));

	const vec2 Center(ScreenWidth * 0.5f, ScreenHeight * 0.5f);
	const int Count = (int)m_vBinds.size();
	const float OuterR = 76.0f;
	const float InnerR = 24.0f;
	const float LabelR = (OuterR + InnerR) * 0.5f;

	// Determine selected slice
	m_Selected = -1;
	if(length(m_Mouse) >= 14.0f)
	{
		float Ang = std::atan2(m_Mouse.y, m_Mouse.x) + pi * 0.5f;
		if(Ang < 0.0f)
			Ang += pi * 2.0f;
		m_Selected = (int)(Ang / (pi * 2.0f) * Count) % Count;
	}

	// Draw wheel backdrop
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(McTheme::HudPanel(0.86f));
	Graphics()->DrawCircle(Center.x, Center.y, OuterR + 4.0f, 48);
	Graphics()->SetColor(ColorRGBA(0.0f, 0.0f, 0.0f, 0.55f));
	Graphics()->DrawCircle(Center.x, Center.y, InnerR, 32);
	Graphics()->QuadsEnd();

	// Highlight selected slice pill + draw labels
	for(int i = 0; i < Count; i++)
	{
		const float MidAng = ((float)i + 0.5f) / (float)Count * (pi * 2.0f) - pi * 0.5f;
		const vec2 Pos = Center + vec2(std::cos(MidAng), std::sin(MidAng)) * LabelR;
		const bool Selected = (i == m_Selected);

		const float FontSize = Selected ? 7.6f : 6.8f;
		const float Tw = TextRender()->TextWidth(FontSize, m_vBinds[i].m_Name.c_str());
		if(Selected)
			Graphics()->DrawRect(Pos.x - Tw * 0.5f - 4.0f, Pos.y - FontSize * 0.65f, Tw + 8.0f, FontSize * 1.3f, McTheme::ACCENT.WithAlpha(0.85f), IGraphics::CORNER_ALL, 3.5f);

		TextRender()->TextColor(Selected ? ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f) : McTheme::TEXT);
		TextRender()->Text(Pos.x - Tw * 0.5f, Pos.y - FontSize * 0.52f, FontSize, m_vBinds[i].m_Name.c_str(), -1.0f);
	}

	// Draw small cursor dot inside the wheel
	const vec2 Dot = Center + m_Mouse * 0.5f;
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(McTheme::ACCENT);
	Graphics()->DrawCircle(Dot.x, Dot.y, 2.5f, 12);
	Graphics()->QuadsEnd();

	TextRender()->TextColor(TextRender()->DefaultTextColor());
}
