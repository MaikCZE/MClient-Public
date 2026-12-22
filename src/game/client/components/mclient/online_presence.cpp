#include "online_presence.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/external/json-parser/json.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>
#include <engine/shared/jsonwriter.h>

#include <game/client/gameclient.h>
#include <game/version.h>

#include <cctype>
#include <random>

static constexpr const char *PRESENCE_HEARTBEAT_URL = "https://mclient-presence.maikcze.workers.dev/heartbeat";
static constexpr int HEARTBEAT_INTERVAL_SECONDS = 45;

std::string CMcOnlinePresence::NormalizeLower(const char *pStr)
{
	if(!pStr)
		return {};
	std::string Out;
	Out.reserve(str_length(pStr));
	for(const char *p = pStr; *p; p++)
		Out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*p))));
	return Out;
}

std::string CMcOnlinePresence::NormalizeServer(const char *pAddr)
{
	if(!pAddr || !pAddr[0])
		return {};
	std::string Out = NormalizeLower(pAddr);
	const size_t Scheme = Out.find("://");
	if(Scheme != std::string::npos)
		Out = Out.substr(Scheme + 3);
	while(!Out.empty() && Out.back() == '/')
		Out.pop_back();
	return Out;
}

void CMcOnlinePresence::EnsureSessionId()
{
	if(!m_SessionId.empty())
		return;
	std::random_device Rd;
	std::mt19937_64 Gen(Rd());
	char aBuf[48];
	str_format(aBuf, sizeof(aBuf), "mc-%016llx%08x", static_cast<unsigned long long>(Gen()), static_cast<unsigned int>(Gen() & 0xffffffff));
	m_SessionId = aBuf;
}

void CMcOnlinePresence::OnInit()
{
	EnsureSessionId();
	m_NextBeatTime = time_get_nanoseconds() + std::chrono::seconds(2);
}

void CMcOnlinePresence::StartHeartbeat()
{
	IHttp *pHttp = Http();
	if(!pHttp || m_pRequest)
		return;

	EnsureSessionId();

	const char *pName = g_Config.m_PlayerName[0] ? g_Config.m_PlayerName : "Player";
	const char *pServer = "menu";
	if(Client()->State() == IClient::STATE_ONLINE)
	{
		const char *pAddr = Client()->ServerInfo().m_aAddress;
		if(pAddr && pAddr[0])
			pServer = pAddr;
	}

	std::string Song;
	if(g_Config.m_McPresenceShareSong)
		Song = GameClient()->m_McNowPlaying.GetCurrentSongText();

	CJsonStringWriter Writer;
	Writer.BeginObject();
	Writer.WriteAttribute("id");
	Writer.WriteStrValue(m_SessionId.c_str());
	Writer.WriteAttribute("name");
	Writer.WriteStrValue(pName);
	Writer.WriteAttribute("server");
	Writer.WriteStrValue(pServer);
	Writer.WriteAttribute("version");
	Writer.WriteStrValue(MCLIENT_VERSION);
	if(!Song.empty())
	{
		Writer.WriteAttribute("song");
		Writer.WriteStrValue(Song.c_str());
	}
	Writer.EndObject();

	std::shared_ptr<IHttpRequest> pReq = HttpPostJson(PRESENCE_HEARTBEAT_URL, Writer.GetOutputString().c_str());
	pReq->Timeout(CTimeout{4000, 0, 500, 4});
	pReq->LogProgress(HTTPLOG::NONE);
	m_pRequest = pReq;
	pHttp->Run(pReq);
}

void CMcOnlinePresence::HandleHeartbeatDone()
{
	if(!m_pRequest)
		return;

	if(m_pRequest->State() == EHttpState::DONE && m_pRequest->StatusCode() == 200)
	{
		unsigned char *pResult = nullptr;
		size_t ResultSize = 0;
		m_pRequest->Result(&pResult, &ResultSize);
		if(pResult && ResultSize > 0)
		{
			json_value *pRoot = json_parse(reinterpret_cast<const char *>(pResult), ResultSize);
			if(pRoot && pRoot->type == json_object)
			{
				const json_value &CountVal = (*pRoot)["count"];
				const json_value &PlayersVal = (*pRoot)["players"];

				std::unordered_set<std::string> NewNames;
				std::unordered_map<std::string, SPlayerMeta> NewMeta;
				std::unordered_map<std::string, int> NewServers;

				if(PlayersVal.type == json_array)
				{
					for(unsigned i = 0; i < PlayersVal.u.array.length; i++)
					{
						const json_value &Item = *PlayersVal.u.array.values[i];
						if(Item.type != json_object)
							continue;
						const json_value &NameVal = Item["name"];
						const json_value &SrvVal = Item["server"];
						const json_value &VerVal = Item["version"];
						const json_value &SongVal = Item["song"];
						if(NameVal.type == json_string && NameVal.u.string.ptr[0])
						{
							const std::string Lower = NormalizeLower(NameVal.u.string.ptr);
							NewNames.insert(Lower);
							SPlayerMeta Meta;
							if(VerVal.type == json_string)
								Meta.m_Version = VerVal.u.string.ptr;
							if(SongVal.type == json_string)
								Meta.m_Song = SongVal.u.string.ptr;
							NewMeta[Lower] = std::move(Meta);
						}
						if(SrvVal.type == json_string && SrvVal.u.string.ptr[0])
						{
							const std::string Srv = NormalizeServer(SrvVal.u.string.ptr);
							if(!Srv.empty() && Srv != "menu")
								NewServers[Srv]++;
						}
					}
				}

				m_OnlineNames = std::move(NewNames);
				m_PlayerMeta = std::move(NewMeta);
				m_ServerCounts = std::move(NewServers);
				if(CountVal.type == json_integer)
					m_OnlineCount = static_cast<int>(CountVal.u.integer);
				else
					m_OnlineCount = static_cast<int>(m_OnlineNames.size());
			}
			if(pRoot)
				json_value_free(pRoot);
		}
	}

	m_pRequest = nullptr;
	m_NextBeatTime = time_get_nanoseconds() + std::chrono::seconds(HEARTBEAT_INTERVAL_SECONDS);
}

void CMcOnlinePresence::OnRender()
{
	if(!g_Config.m_McOnlinePresence)
	{
		m_OnlineCount = 0;
		m_OnlineNames.clear();
		m_PlayerMeta.clear();
		m_ServerCounts.clear();
		m_pRequest = nullptr;
		return;
	}

	if(m_pRequest)
	{
		if(m_pRequest->Done())
			HandleHeartbeatDone();
		return;
	}

	if(time_get_nanoseconds() >= m_NextBeatTime)
		StartHeartbeat();
}

bool CMcOnlinePresence::IsPlayerOnline(const char *pName) const
{
	if(!g_Config.m_McOnlinePresence || !pName || !pName[0])
		return false;
	return m_OnlineNames.find(NormalizeLower(pName)) != m_OnlineNames.end();
}

int CMcOnlinePresence::CountOnServer(const char *pAddress) const
{
	if(!g_Config.m_McOnlinePresence || !pAddress || !pAddress[0])
		return 0;
	const auto It = m_ServerCounts.find(NormalizeServer(pAddress));
	return It != m_ServerCounts.end() ? It->second : 0;
}

const char *CMcOnlinePresence::GetPlayerVersion(const char *pName) const
{
	if(!pName || !pName[0])
		return "";
	const auto It = m_PlayerMeta.find(NormalizeLower(pName));
	return It != m_PlayerMeta.end() ? It->second.m_Version.c_str() : "";
}

const char *CMcOnlinePresence::GetPlayerSong(const char *pName) const
{
	if(!pName || !pName[0])
		return "";
	const auto It = m_PlayerMeta.find(NormalizeLower(pName));
	return It != m_PlayerMeta.end() ? It->second.m_Song.c_str() : "";
}
