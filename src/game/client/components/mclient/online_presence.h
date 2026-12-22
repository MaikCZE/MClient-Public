#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_ONLINE_PRESENCE_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_ONLINE_PRESENCE_H

#include <engine/http.h>

#include <game/client/component.h>

#include <chrono>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

// MClient: lightweight anonymous online presence across all MClient versions.
class CMcOnlinePresence : public CComponent
{
	struct SPlayerMeta
	{
		std::string m_Version;
		std::string m_Song;
	};

	std::shared_ptr<IHttpRequest> m_pRequest;
	std::chrono::nanoseconds m_NextBeatTime{0};
	std::string m_SessionId;

	int m_OnlineCount = 0;
	std::unordered_set<std::string> m_OnlineNames; // lowercased player names
	std::unordered_map<std::string, SPlayerMeta> m_PlayerMeta; // lowercased name -> version/song
	std::unordered_map<std::string, int> m_ServerCounts; // normalized server address -> count

	void EnsureSessionId();
	void StartHeartbeat();
	void HandleHeartbeatDone();
	static std::string NormalizeLower(const char *pStr);
	static std::string NormalizeServer(const char *pAddr);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnRender() override;

	int OnlineCount() const { return m_OnlineCount; }
	bool IsPlayerOnline(const char *pName) const;
	int CountOnServer(const char *pAddress) const;
	const char *GetPlayerVersion(const char *pName) const;
	const char *GetPlayerSong(const char *pName) const;
	const std::unordered_set<std::string> &OnlineNames() const { return m_OnlineNames; }
};

#endif
