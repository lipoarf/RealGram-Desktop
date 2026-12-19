/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/ai/ai_messages.h"

namespace RealGram::Ai {

// At most this many characters of a chat go into one request.
inline constexpr auto kContextCharacters = 240'000;

// Who wrote each message: "ME" for the user, everyone else by name, made
// unique when two share one.
class Labels final {
public:
	Labels(not_null<PeerData*> chat, const Messages &messages);

	struct Person {
		QString label;
		QString detail;
	};
	[[nodiscard]] QString of(const Message &message) const;
	[[nodiscard]] QString of(PeerData *peer) const;
	[[nodiscard]] const std::vector<Person> &people() const;

private:
	base::flat_map<not_null<PeerData*>, QString> _labels;
	std::vector<Person> _people;

};

[[nodiscard]] QString ChatKind(not_null<PeerData*> chat);
[[nodiscard]] QString ChatLine(not_null<PeerData*> chat);
[[nodiscard]] QString DateTimeText(TimeId date);
[[nodiscard]] QString NowText();
[[nodiscard]] QString ReadingRules(const QString &userName);
[[nodiscard]] QString GeneralMemory(not_null<Main::Session*> session);
[[nodiscard]] QString OwnInstructions();

[[nodiscard]] QString MessageNumber(const Message &message);
[[nodiscard]] QString MessageLine(
	const Message &message,
	const Labels &labels,
	bool fullDate = false);
[[nodiscard]] QString Transcript(
	not_null<PeerData*> chat,
	const Messages &messages,
	int maxCharacters = kContextCharacters);
[[nodiscard]] QString SearchHits(const Messages &messages);

// The oldest of the messages that are still in the chat.
[[nodiscard]] MsgId OldestId(const Messages &messages);

} // namespace RealGram::Ai
