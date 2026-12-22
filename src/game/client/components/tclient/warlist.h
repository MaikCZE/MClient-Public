// TClient: ported from https://github.com/TaterClient/TClient/blob/master/src/game/client/components/tclient/warlist.h
#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_WARLIST_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_WARLIST_H

#include <base/str.h>

#include <engine/console.h>
#include <engine/shared/protocol.h>

#include <game/client/component.h>

enum
{
	MAX_WARLIST_TYPE_LENGTH = 16,
	MAX_WARLIST_REASON_LENGTH = 256
};

class CWarType
{
public:
	// Intentionally named redundantly because it was confusing otherwise
	char m_aWarName[MAX_WARLIST_TYPE_LENGTH] = "";
	ColorRGBA m_Color = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
	bool m_Removable = true;
	int m_Index = 0;
	CWarType(const char *pName, ColorRGBA Color = ColorRGBA(1, 1, 1, 1), bool Removable = true)
	{
		str_copy(m_aWarName, pName);
		m_Color = Color;
		m_Removable = Removable;
	}

	bool operator==(const CWarType &Other) const
	{
		return str_comp(m_aWarName, Other.m_aWarName) == 0;
	}
};

class CWarEntry
{
public:
	// a war entry can have a name, or clan, but not both
	// name matches the user with that name
	// clan matches all users with that clan
	char m_aName[MAX_NAME_LENGTH] = "";
	char m_aClan[MAX_CLAN_LENGTH] = "";
	char m_aReason[MAX_WARLIST_REASON_LENGTH] = "";

	CWarType *m_pWarType = nullptr;

	CWarEntry(CWarType *pWarType)
	{
		m_pWarType = pWarType;
	}

	CWarEntry(CWarType *pWarType, const char *pName, const char *pClan, const char *pReason)
	{
		m_pWarType = pWarType;
		str_copy(m_aName, pName);
		str_copy(m_aClan, pClan);
		str_copy(m_aReason, pReason);
	}

	bool operator==(const CWarEntry &Other) const
	{
		bool NameMatch = str_comp(m_aName, Other.m_aName) == 0 && str_comp(m_aName, "") != 0;
		bool ClanMatch = str_comp(m_aClan, Other.m_aClan) == 0 && str_comp(m_aClan, "") != 0;
		return (NameMatch || ClanMatch) && m_pWarType == Other.m_pWarType;
	}
};

class CWarDataCache
{
public:
	ColorRGBA m_NameColor = ColorRGBA(1, 1, 1, 1);
	ColorRGBA m_ClanColor = ColorRGBA(1, 1, 1, 1);
	bool m_WarName = false;
	bool m_WarClan = false;

	// Index i is true if this player currently matches m_WarTypes[i] - lets the player indicator
	// filter by a specific group ("enemy"/"team") without caring which color won display priority.
	std::vector<char> m_WarGroupMatches;

	char m_aReason[MAX_WARLIST_REASON_LENGTH] = "";
};

// TClient: mark players/clans as "enemy", "team", or a custom war-type with a color and reason -
// their name (and optionally clan) then renders in that color in chat/scoreboard/spectator list.
// Session-local config, saved via ConfigSaveCallback like the rest of settings.cfg.
class CWarList : public CComponent
{
	static void ConName(IConsole::IResult *pResult, void *pUserData);
	static void ConClan(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveName(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveClan(IConsole::IResult *pResult, void *pUserData);

	// In-game commands (war type referenced by index, for scoreboard-popup quick actions)
	static void ConNameIndex(IConsole::IResult *pResult, void *pUserData);
	static void ConClanIndex(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveNameIndex(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveClanIndex(IConsole::IResult *pResult, void *pUserData);

	// Backend Commands for config file
	static void ConAddWarEntry(IConsole::IResult *pResult, void *pUserData);
	static void ConUpsertWarType(IConsole::IResult *pResult, void *pUserData);

	static void ConfigSaveCallback(IConfigManager *pConfigManager, void *pUserData);

public:
	CWarList();
	~CWarList() override;

	// duplicate war types are NOT allowed
	std::vector<CWarType *> m_WarTypes = {
		new CWarType("none", ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), false),
		new CWarType("enemy", ColorRGBA(1.0f, 0.2f, 0.2f, 1.0f), false),
		new CWarType("team", ColorRGBA(0.0f, 0.9f, 0.2f, 1.0f), false),
	};

	// None type war entries will float to the top of the list, so they can be assigned a type
	CWarType *m_pWarTypeNone = m_WarTypes[0];

	// Duplicate war entries ARE allowed
	std::vector<CWarEntry> m_vWarEntries;

	CWarDataCache m_WarPlayers[MAX_CLIENTS];

	int Sizeof() const override { return sizeof(*this); }
	void OnNewSnapshot() override;
	void OnConsoleInit() override;

	void UpdateWarPlayers();

	// Adds a new war entry if the specified index is not found
	void UpsertWarType(int Index, const char *pType, ColorRGBA Color);

	void AddWarEntryInGame(int WarType, const char *pName, const char *pReason, bool IsClan);
	void RemoveWarEntryInGame(int WarType, const char *pName, bool IsClan);

	void AddWarEntry(const char *pName, const char *pClan, const char *pReason, const char *pType);
	void AddWarType(const char *pType, ColorRGBA Color);

	void RemoveWarEntry(const char *pName, const char *pClan, const char *pType);
	void RemoveWarType(const char *pType);
	void RemoveWarEntryDuplicates(const char *pName, const char *pClan);

	void RemoveWarEntry(CWarEntry *pEntry);

	ColorRGBA GetPriorityColor(int ClientId);
	ColorRGBA GetNameplateColor(int ClientId);
	ColorRGBA GetClanColor(int ClientId);
	bool GetAnyWar(int ClientId);
	bool GetNameWar(int ClientId);
	bool GetClanWar(int ClientId);

	void GetReason(char *pReason, int ClientId);
	CWarDataCache &GetWarData(int ClientId);

	CWarType *FindWarType(const char *pType);
	CWarEntry *FindWarEntry(const char *pName, const char *pClan, const char *pType);

	// MClient: name/clan lookups that don't need a live ClientId/snapshot - for matching players
	// in the server browser's friends-style list (players on servers you're not connected to,
	// where GetAnyWar's cached m_WarPlayers[] state doesn't apply).
	bool IsNameOrClanWarred(const char *pName, const char *pClan) const;
	ColorRGBA GetPriorityColorByNameOrClan(const char *pName, const char *pClan) const;
};

#endif
