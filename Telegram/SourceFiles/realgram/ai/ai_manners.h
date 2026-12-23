/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Ai {

// The mood the auto-reply writes in. A chat has its own, or its group's, or
// the usual one.
enum class Mood {
	Usual,
	Warm,
	Playful,
	Calm,
	Busy,
	Quarrel,
	Custom,
};
inline constexpr auto kMoodsCount = 7;

[[nodiscard]] QString MoodTitle(Mood mood);
[[nodiscard]] QString MoodHint(Mood mood);

struct ChatMood {
	Mood mood = Mood::Usual;
	QString customText;
};

// People written to in one manner: "Family", "Work".
struct PeopleGroup {
	int64 id = 0;
	QString name;
	QString manner;
	Mood mood = Mood::Usual;
	// A chat is in one group at most.
	std::vector<PeerId> chats;
};

struct GroupTemplate {
	QString name;
	QString manner;
};
[[nodiscard]] std::vector<GroupTemplate> GroupTemplates();

namespace Manners {

[[nodiscard]] std::optional<ChatMood> MoodOf(
	not_null<Main::Session*> session,
	PeerId chat);
void SetMood(
	not_null<Main::Session*> session,
	PeerId chat,
	std::optional<ChatMood> mood);

[[nodiscard]] std::vector<PeopleGroup> Groups(
	not_null<Main::Session*> session);
[[nodiscard]] std::optional<PeopleGroup> Group(
	not_null<Main::Session*> session,
	int64 id);
[[nodiscard]] std::optional<PeopleGroup> GroupOf(
	not_null<Main::Session*> session,
	PeerId chat);
[[nodiscard]] int64 AddGroup(
	not_null<Main::Session*> session,
	const QString &name,
	const QString &manner);
void ChangeGroup(
	not_null<Main::Session*> session,
	int64 id,
	Fn<void(PeopleGroup&)> change);
void RemoveGroup(not_null<Main::Session*> session, int64 id);
// Out of the group it was in; zero: to none.
void MoveToGroup(not_null<Main::Session*> session, PeerId chat, int64 id);

// The mood in force: the chat's own, else its group's.
[[nodiscard]] Mood EffectiveMood(
	not_null<Main::Session*> session,
	PeerId chat);

// What the auto-reply is told of the manner; empty when nothing is set.
[[nodiscard]] QString Prompt(not_null<Main::Session*> session, PeerId chat);

[[nodiscard]] rpl::producer<> Changes();

} // namespace Manners
} // namespace RealGram::Ai
