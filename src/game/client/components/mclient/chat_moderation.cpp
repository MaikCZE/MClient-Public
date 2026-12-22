// MClient: live port of the KoG moderation website's analysis/chat_moderation.py _classify()
// logic (see that file's own docstring for the full tier rationale). Ported here as plain
// substring/whole-word checks against a UTF-8-lowercased copy of the message rather than
// std::regex for the bulk of the word lists, since std::regex's case-insensitivity is ASCII-only
// and this list is heavily multi-language (Cyrillic, Turkish, etc.) - lowercasing once up front
// with DDNet's own UTF-8-aware str_utf8_tolower and then doing plain matching sidesteps that
// entirely. The handful of genuine leetspeak/character-class patterns (evasions like "n1gger")
// still use std::regex, since those are pure-ASCII patterns unaffected by the UTF-8 question.
//
// Deliberate simplification vs. the Python original: nearly every entry there is already a
// \bword\b whole-word match, so this port treats ALL literal word/phrase entries as whole-word
// (safer default for a live highlight - fewer spurious cyan flashes), except for a short list of
// Russian stems the Python source itself matches as a bare substring (see COMMENT there) which
// are kept as substring checks here too for fidelity.

#include "chat_moderation.h"

#include <base/str.h>

#include <cctype>
#include <cstring>
#include <regex>

namespace
{
bool IsWordByte(unsigned char c)
{
	// ASCII alnum/underscore, or any UTF-8 lead/continuation byte (>= 0x80) - treat multi-byte
	// sequences as "inside a word" so boundaries only land on ASCII whitespace/punctuation.
	return (c < 0x80 && (std::isalnum(c) || c == '_')) || c >= 0x80;
}

// Whole-"word" (or whole-phrase, for multi-word entries) match: pNeedle must appear in
// pHaystackLower with a non-word byte (or string start/end) on both sides.
bool ContainsWholeWord(const char *pHaystackLower, const char *pNeedle)
{
	const size_t NeedleLen = str_length(pNeedle);
	if(NeedleLen == 0)
		return false;
	const char *pSearch = pHaystackLower;
	while(true)
	{
		const char *pFound = str_find(pSearch, pNeedle);
		if(!pFound)
			return false;
		const bool LeftOk = (pFound == pHaystackLower) || !IsWordByte((unsigned char)pFound[-1]);
		const bool RightOk = !IsWordByte((unsigned char)pFound[NeedleLen]);
		if(LeftOk && RightOk)
			return true;
		pSearch = pFound + 1;
	}
}

bool ContainsSubstring(const char *pHaystackLower, const char *pNeedle)
{
	return str_find(pHaystackLower, pNeedle) != nullptr;
}

bool ContainsAnyWholeWord(const char *pHaystackLower, const char *const *ppWords, int NumWords)
{
	for(int i = 0; i < NumWords; i++)
	{
		if(ContainsWholeWord(pHaystackLower, ppWords[i]))
			return true;
	}
	return false;
}

bool ContainsAnySubstring(const char *pHaystackLower, const char *const *ppWords, int NumWords)
{
	for(int i = 0; i < NumWords; i++)
	{
		if(ContainsSubstring(pHaystackLower, ppWords[i]))
			return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Tier 1: slurs - always flagged regardless of context.
// ---------------------------------------------------------------------------
const char *const s_apSlurWords[] = {
	"chink", "gook", "spic", "kike", "wetback", "towelhead", "sandnigger", "paki",
	"tranny", "dyke",
	"neger", "kanake",
	"ibne", "gavat",
	"negro de mierda", "veado", "bicha",
	"bougnoule", "pd",
	"nig",
	// Russian/Cyrillic (whole-word where the source pattern had \b on both sides)
	"хач", "хохол", "гомик",
	// Polish
	"pedał",
	// Italian
	"frocio",
	// NOTE: Serbian/Croatian/Bosnian "peder" deliberately NOT added -- collides with "Peder", a
	// common Scandinavian first name, too high a false-positive risk for an unconditional slur.
	// Hungarian
	"buzi",
	// Greek
	"πούστης",
};
// Russian stems the Python source matches as a bare substring (no \b at all in that pattern).
const char *const s_apSlurSubstrings[] = {
	"хач", "хохол", "жидяра", "чурка", "чурбан", "черножоп", "черномазн",
	"узкоглаз", "пидор", "негр", "жид",
	// Bulgarian
	"педал",
};
// Leetspeak/character-class evasions - ASCII only, safe to run std::regex on UTF-8 text as-is.
const std::regex &SlurLeetRegex()
{
	static const std::regex s_Regex(
		R"(n[i1!|]+[gq6]+[e3]+r+s?\b)"
		R"(|n[i1!|]+[gq6]+[e3]+[ao4]+\b)"
		R"(|n[i1!|]+g+a+h?\b)"
		R"(|\bf[a4]g+[o0]?t?s?\b)",
		std::regex::ECMAScript | std::regex::icase | std::regex::optimize);
	return s_Regex;
}

// ---------------------------------------------------------------------------
// Tier 2: wishing death/bodily harm on someone.
// ---------------------------------------------------------------------------
// Plain substring checks (no word boundary) - matches the Python source's own patterns, which
// have no \b either for these (word order/phrase matters, not word isolation).
const char *const s_apHarmSubstrings[] = {
	"kill yourself", "kill your self", "go die",
	"i hope you die", "i hope u die",
	"hope you get hit", "hope you get killed", "hope u get hit", "hope u get killed",
	"you should die",
	"i'll kill you", "i will kill you", "i'll kill u", "i will kill u",
	"go kill yourself", "go kill your self", "go kill urself",
	// Russian
	"убей себя", "сдохни", "чтоб ты сдох",
	"мать твою еб", "твою мать еб",
	// Spanish/Portuguese
	"матате", "матате", "ojalá te mueras", "mátate", "vai morrer",
	// Turkish
	"kendini öldür", "geber",
	// French
	"va te tuer", "crève",
	// German
	"bring dich um", "stirb",
	// Polish
	"zdechnij", "spierdalaj i zdechnij",
	// Italian
	"vai a morire", "ammazzati",
	// Dutch
	"ga dood", "rot op en sterf",
	// Romanian
	"du-te și mori",
	// Bulgarian
	"иди да умреш",
	// Swedish/Norwegian/Danish
	"gå og dø", "gå och dö",
	// Finnish
	"mene kuolemaan",
	// Czech/Slovak
	"jdi chcípnout",
	// Hungarian
	"dögölj meg",
	// Greek
	"πήγαινε πέθανε",
	// Indonesian/Malay
	"mati saja",
	// Vietnamese
	"đi chết đi",
	// Hindi/Urdu (Latin script)
	"mar ja",
	// Chinese (Pinyin)
	"qu si",
	// Japanese - script only, not romaji "shine" (collides with the common English word)
	"死ね",
};
// These need a real word boundary (unlike the phrases above) - checked via ContainsWholeWord,
// since as bare substrings they collide with ordinary words/names (e.g. "kys" inside
// "luckystrike"). Matches the Python source's \bkys\b / \banan[ıi]\b.
const char *const s_apHarmWords[] = {
	"kys", "anani", "ananı",
	"mori", "umri", "chcípni", "jugeo",
};

// ---------------------------------------------------------------------------
// Tier 3a: insult words that (almost) always refer to a person - flagged unconditionally.
// ---------------------------------------------------------------------------
const char *const s_apInsultUnconditional[] = {
	"bastard", "asshole", "bitch", "whore", "slut", "scumbag",
	"motherfucker", "subhuman", "garbage human",
	"mother fucker", "muther fucker", "mutha fucker", "mothafucker",
	"mf", "mfcking", "mfer", "mfker", "mofo",
	// Russian
	"тварь", "ублюдок", "шлюха", "долбоеб", "мразь", "гнида", "выродок",
	"уебок", "быдло", "скотина",
	"уебка", "уебку", "уебком", "уебке",
	"ублюдка", "ублюдку", "ублюдком", "ублюдке",
	"выродка", "выродку", "выродком", "выродке",
	"долбоеба", "долбоебу", "долбоебом", "долбоебе",
	"мрази", "мразью",
	"гниды", "гниде", "гниду", "гнидой",
	"быдла", "быдлу", "быдлом", "быдле",
	"скотины", "скотине", "скотину", "скотиной",
	"твари", "тварью",
	"шлюхи", "шлюхе", "шлюху", "шлюхой",
	"dolboeb", "dolbaeb", "dolbayob", "dolboyob",
	"иди нахуй", "идите нахуй",
	// "fuck off"/"get lost" - always an aggressive dismissal aimed at someone, same as "иди
	// нахуй" above. Both common spellings (ъ/ь).
	"отъебись", "отьебись",
	// Turkish
	"orospu",
	// Spanish
	"maricón",
	// Portuguese
	"escroto",
	// French
	"connard", "enculé", "salope", "pute",
	// "p'tite/petite merde" ("little shit") is a compound insult phrase always aimed at a
	// person, same shape as "dumb shit"/"dumbshit" above - kept unconditional even though bare
	// "merde" alone (below, ambiguous tier) is often just a non-personal exclamation ("damn").
	"p'tite merde", "petite merde",
	// German
	"hurensohn", "wichser",
	// Polish
	"skurwysyn", "spierdalaj", "pierdol się",
	// Italian
	"stronzo", "stronza", "puttana", "vaffanculo",
	// Dutch
	"klootzak", "hoer",
	// Romanian - diacritic spelling only, not bare "curva" (collides with Italian "curva",
	// meaning "curve" - a real word for map/track geometry in this game)
	"curvă", "nenorocit", "labagiu",
	// Serbian/Croatian/Bosnian
	"pizda", "jebem ti mamu",
	// Bulgarian
	"путка", "копеле",
	// Swedish/Norwegian/Danish - NOT "hora" (collides with the very common Spanish/Portuguese
	// word for "hour")
	"fitta",
	// Finnish
	"huora", "paskiainen",
	// Czech/Slovak
	"hajzl",
	// Hungarian
	"picsa",
	// Greek
	"σκύλα",
	// Arabic (Latin transliteration)
	"sharmoota", "ibn el kalb",
	// Indonesian/Malay
	"bangsat", "anjing",
	// Vietnamese
	"con chó", "đĩ",
	// Hindi/Urdu (Latin script)
	"chutiya", "madarchod", "behenchod", "gandu",
	// Persian/Farsi (Latin transliteration)
	"kos kesh", "madar jende",
	// Chinese (Pinyin)
	"sha bi", "cao ni ma",
	// Korean (romanized)
	"gaesaekki",
};

// ---------------------------------------------------------------------------
// Tier 3b: insult words that also commonly describe a thing, not a person - only counted
// combined with a targeting signal.
// ---------------------------------------------------------------------------
const char *const s_apInsultAmbiguous[] = {
	"idiot", "moron", "dumbass", "loser", "pathetic", "trash", "clown",
	"braindead", "brain dead", "stupid", "dumb", "retard", "retarded",
	"dumb shit", "dumbshit", "stupid shit",
	// Russian
	"дебил", "тупой", "идиот", "мудак", "сука", "ебан", "чмо", "даун",
	// Turkish
	"salak", "aptal", "gerizekalı", "pislik",
	// Spanish
	"idiota", "imbécil", "pendejo", "estúpido",
	// Portuguese
	"burro", "otário", "imbecil",
	// French
	"abruti", "merde",
	// German
	"arschloch", "spast",
	// Polish
	"kurwa", "debil", "gnój",
	// Italian ("merda" shares its spelling with French, already covered above)
	"coglione", "cretino",
	// Dutch
	"kanker", "sukkel", "eikel",
	// Romanian
	"prost", "proastă",
	// Serbian/Croatian/Bosnian
	"kurac", "kreten",
	// Bulgarian
	"тъпак",
	// Swedish
	"jävla",
	// Finnish
	"vittu", "idiootti",
	// Czech/Slovak ("debil" shares its spelling with Polish, already covered above)
	"kokot",
	// Hungarian
	"hülye", "barom",
	// Greek
	"μαλάκας",
	// Arabic (Latin transliteration)
	"kalb", "khara",
	// Indonesian/Malay
	"bego", "goblok", "kontol",
	// Vietnamese
	"đồ ngu",
	// Hindi/Urdu (Latin script)
	"kutta", "kutte",
	// Persian/Farsi (Latin transliteration)
	"ahmagh",
	// NOTE: Chinese "gun" ("get lost") deliberately NOT added - collides with the "gun" weapon
	// in this game itself.
	// Japanese (romaji)
	"baka", "kuso",
	// Korean (romanized)
	"babo",
};

// Racist "low-IQ animal" trope words - flagged unconditionally in ANY context per Maik's
// explicit request (2026-08-13): previously required an IQ mention nearby, since "monkey" also
// has a legitimate non-racist use in this specific game (some maps have "monkey bar" hook-chain
// sections) - Maik confirmed he'd rather accept that false-positive risk than miss real
// discrimination. Covers common translations across the same language set as the rest of this file.
const char *const s_apPrimateWords[] = {
	"monkey", "monkeys", "ape", "apes", "gorilla", "gorillas",
	// Russian
	"обезьяна", "обезьяны", "обезьян",
	// Turkish
	"maymun", "maymunlar",
	// Spanish
	"mono", "monos",
	// Portuguese
	"macaco", "macacos",
	// French
	"singe", "singes",
	// German
	"affe", "affen",
	// Polish
	"małpa", "małpy",
	// Italian
	"scimmia", "scimmie",
	// Dutch
	"aap", "apen",
	// Romanian
	"maimuță", "maimuțe",
	// Serbian/Croatian/Bosnian
	"majmun", "majmuni",
	// Bulgarian
	"маймуна", "маймуни",
	// Swedish/Norwegian - NOT "aber" (collides with the extremely common German word for "but")
	"apa", "ape",
	// Finnish
	"apina", "apinat",
	// Czech/Slovak
	"opice",
	// Hungarian
	"majom", "majmok",
	// Greek
	"μαϊμού",
};

const char *const s_apAmbiguousSwears[] = {
	"fuck", "fucking", "fck", "fuk", "хули", "хуле", "нахуя", "хуево",
	// French "putain" is overwhelmingly just an exclamation ("damn"/"fuck") - same ambiguity
	// as "fuck" itself, not unconditional like "pute" above.
	"putain",
};

// Signals a message is aimed AT someone rather than about a situation.
const char *const s_apTargetingWords[] = {
	"you", "u", "ur", "your", "yourself",
	"your mom", "your mother", "your mum", "your dad", "your father", "your family",
	"ты", "тебя", "твою", "твоя мать", "твоя мама",
	"sen", "senin", "annen", "ananı", "anani",
	"tu", "ton", "ta mère", "ta race",
	"tu madre", "tu familia",
	// German - also covers Dutch (jij/jou/jouw share enough overlap it'd be noise to split further)
	"du", "dich", "dir", "deine", "deinen", "deiner", "deine mutter", "dein vater",
	"jij", "jou", "jouw", "jouw moeder",
	// Polish
	"ty", "ciebie", "twoja", "twój", "twoja matka",
	// Serbian/Croatian/Bosnian
	"ti", "tvoja", "tvoj", "tvoja majka",
	// Bulgarian
	"ти", "твоя", "твоята майка",
	// Swedish/Norwegian/Danish - NOT Swedish "dig" (collides with the common English word "dig")
	"din", "deg", "din mamma",
	// Finnish - NOT "sun" (collides with the common English word "sun")
	"sinä", "sinun",
	// Czech/Slovak
	"tvoje", "tvoje matka",
	// Hungarian
	"te", "anyád",
	// Greek
	"εσύ", "εσένα",
	// Indonesian/Malay
	"kamu", "elu",
	// Vietnamese
	"mày",
	// Hindi/Urdu (Latin script)
	"tera", "teri", "tumhari maa",
	// Chinese
	"你",
	// Japanese
	"omae", "temee",
	// Korean
	"neo",
};

bool HasTargetingSignal(const char *pTextLower)
{
	return ContainsAnyWholeWord(pTextLower, s_apTargetingWords, std::size(s_apTargetingWords));
}

// ---------------------------------------------------------------------------
// Cheat/bot mentions - flagged in any context, no targeting needed.
// ---------------------------------------------------------------------------
const char *const s_apCheatMentionWords[] = {
	"bot", "bots", "botting", "botter", "botters", "krx",
};
bool IsCheatMention(const char *pTextLower)
{
	if(ContainsAnyWholeWord(pTextLower, s_apCheatMentionWords, std::size(s_apCheatMentionWords)))
		return true;
	// "bot client", "cheat"/"cheats"/"cheating"/"cheater"/"cheaters" (prefix stem match).
	if(ContainsSubstring(pTextLower, "bot client") || ContainsSubstring(pTextLower, "botclient"))
		return true;
	if(ContainsWholeWord(pTextLower, "cheat") || ContainsWholeWord(pTextLower, "cheats") ||
		ContainsWholeWord(pTextLower, "cheating") || ContainsWholeWord(pTextLower, "cheater") ||
		ContainsWholeWord(pTextLower, "cheaters"))
		return true;
	return false;
}

// Skips a leading "name: " prefix if present (e.g. "Kanker: hello" -> "hello") - a whisper's
// embedded sender name shouldn't combine with an unrelated word match elsewhere in the
// message to produce a false "targeted insult" (confirmed for real: "Kanker: just think you
// on hard and min main" got flagged purely because "kanker" happened to be someone's name and
// "you" appeared later in the actual message - "kanker" itself was never used as an insult).
// Matches the Python source's _strip_name_prefix, now applied the same way here.
const char *SkipNamePrefix(const char *pTextLower)
{
	const char *p = pTextLower;
	while(*p == ' ' || *p == '\t')
		++p;
	const char *pNameStart = p;
	while(*p != '\0' && *p != ':' && *p != '\n')
		++p;
	if(*p != ':' || p == pNameStart)
		return pTextLower; // no "name:" prefix found
	++p; // skip the colon
	while(*p == ' ' || *p == '\t')
		++p;
	return p;
}

// A message that is nothing but an ambiguous insult word (plus optional leading/trailing
// punctuation/whitespace) has no object left for it to describe - e.g. a standalone "stupid."
bool IsBareAmbiguousInsult(const char *pTextLower)
{
	const char *pStart = pTextLower;
	while(*pStart != '\0' && !IsWordByte((unsigned char)*pStart))
		++pStart;
	const char *pEnd = pStart;
	while(*pEnd != '\0' && IsWordByte((unsigned char)*pEnd))
		++pEnd;
	const char *pTrail = pEnd;
	while(*pTrail != '\0' && !IsWordByte((unsigned char)*pTrail))
		++pTrail;
	if(*pTrail != '\0')
		return false; // more word content after the trailing punctuation - not "bare"
	const size_t WordLen = pEnd - pStart;
	if(WordLen == 0 || WordLen >= 32)
		return false;
	char aWord[32];
	str_copy(aWord, pStart, WordLen + 1);
	for(const char *pCandidate : s_apInsultAmbiguous)
	{
		if(str_comp(aWord, pCandidate) == 0)
			return true;
	}
	return false;
}
} // namespace

EMcModerationCategory McClassifyChatMessage(const char *pText)
{
	if(!pText || pText[0] == '\0')
		return EMcModerationCategory::NONE;

	char aLower[1024];
	str_utf8_tolower(pText, aLower, sizeof(aLower));

	if(ContainsAnyWholeWord(aLower, s_apSlurWords, std::size(s_apSlurWords)) ||
		ContainsAnySubstring(aLower, s_apSlurSubstrings, std::size(s_apSlurSubstrings)) ||
		std::regex_search(aLower, SlurLeetRegex()))
		return EMcModerationCategory::SLUR;

	if(ContainsAnySubstring(aLower, s_apHarmSubstrings, std::size(s_apHarmSubstrings)) ||
		ContainsAnyWholeWord(aLower, s_apHarmWords, std::size(s_apHarmWords)))
		return EMcModerationCategory::HARM;

	if(IsCheatMention(aLower))
		return EMcModerationCategory::CHEAT_MENTION;

	// Racist "low-IQ animal" trope word - flagged unconditionally now, in any context (see
	// s_apPrimateWords' comment). No longer requires an IQ mention.
	if(ContainsAnyWholeWord(aLower, s_apPrimateWords, std::size(s_apPrimateWords)))
		return EMcModerationCategory::SLUR;

	if(ContainsAnyWholeWord(aLower, s_apInsultUnconditional, std::size(s_apInsultUnconditional)))
		return EMcModerationCategory::INSULT;

	// From here on, work off the name-prefix-stripped text - see SkipNamePrefix's comment.
	const char *pStripped = SkipNamePrefix(aLower);

	if(HasTargetingSignal(pStripped))
	{
		if(ContainsAnyWholeWord(pStripped, s_apInsultAmbiguous, std::size(s_apInsultAmbiguous)))
			return EMcModerationCategory::INSULT;
		if(ContainsAnyWholeWord(pStripped, s_apAmbiguousSwears, std::size(s_apAmbiguousSwears)))
			return EMcModerationCategory::INSULT;
	}

	if(IsBareAmbiguousInsult(pStripped))
		return EMcModerationCategory::INSULT;

	return EMcModerationCategory::NONE;
}
