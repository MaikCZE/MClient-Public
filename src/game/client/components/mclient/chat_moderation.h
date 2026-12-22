#ifndef GAME_CLIENT_COMPONENTS_MCLIENT_CHAT_MODERATION_H
#define GAME_CLIENT_COMPONENTS_MCLIENT_CHAT_MODERATION_H

enum class EMcModerationCategory
{
	NONE = 0,
	SLUR,
	HARM,
	INSULT,
	CHEAT_MENTION,
};

// MClient: live port of the KoG moderation website's analysis/chat_moderation.py _classify()
// logic, so a message that would get flagged there is highlighted live in the client too. pText
// is the raw (not pre-lowercased) UTF-8 chat message body - name/team prefix already stripped by
// the caller, since the client already keeps those separate from the message text.
EMcModerationCategory McClassifyChatMessage(const char *pText);

#endif
