/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_manners.h"

#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"
#include "realgram/realgram_text.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace RealGram::Ai {
namespace {

struct Stored {
	base::flat_map<PeerId, ChatMood> moods;
	std::vector<PeopleGroup> groups;
};

[[nodiscard]] rpl::event_stream<> &ChangesStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] QString Key(not_null<Main::Session*> session) {
	return u"ai.manners."_q + AccountId(session);
}

[[nodiscard]] QString MoodKey(Mood mood) {
	switch (mood) {
	case Mood::Usual: return u"usual"_q;
	case Mood::Warm: return u"warm"_q;
	case Mood::Playful: return u"playful"_q;
	case Mood::Calm: return u"calm"_q;
	case Mood::Busy: return u"busy"_q;
	case Mood::Quarrel: return u"quarrel"_q;
	case Mood::Custom: return u"custom"_q;
	}
	Unexpected("Mood in RealGram::Ai::MoodKey.");
}

[[nodiscard]] Mood ParseMood(const QString &key) {
	for (auto i = 0; i != kMoodsCount; ++i) {
		if (MoodKey(Mood(i)) == key) {
			return Mood(i);
		}
	}
	return Mood::Usual;
}

[[nodiscard]] PeerId ParseChat(const QString &id) {
	return PeerId(PeerIdHelper(id.toULongLong()));
}

[[nodiscard]] Stored Load(not_null<Main::Session*> session) {
	const auto data = Storage::Read(Key(session)).toObject();
	auto result = Stored();
	const auto moods = data.value(u"moods"_q).toObject();
	for (auto i = moods.begin(); i != moods.end(); ++i) {
		const auto mood = i.value().toObject();
		result.moods.emplace(ParseChat(i.key()), ChatMood{
			.mood = ParseMood(mood.value(u"mood"_q).toString()),
			.customText = mood.value(u"text"_q).toString(),
		});
	}
	for (const auto &value : data.value(u"groups"_q).toArray()) {
		const auto object = value.toObject();
		auto group = PeopleGroup{
			.id = object.value(u"id"_q).toString().toLongLong(),
			.name = object.value(u"name"_q).toString(),
			.manner = object.value(u"manner"_q).toString(),
			.mood = ParseMood(object.value(u"mood"_q).toString()),
		};
		for (const auto &chat : object.value(u"chats"_q).toArray()) {
			group.chats.push_back(ParseChat(chat.toString()));
		}
		result.groups.push_back(std::move(group));
	}
	return result;
}

void Update(
		not_null<Main::Session*> session,
		Fn<void(Stored&)> change) {
	auto stored = Load(session);
	change(stored);
	auto moods = QJsonObject();
	for (const auto &[chat, mood] : stored.moods) {
		moods.insert(ChatId(chat), QJsonObject{
			{ u"mood"_q, MoodKey(mood.mood) },
			{ u"text"_q, mood.customText },
		});
	}
	auto groups = QJsonArray();
	for (const auto &group : stored.groups) {
		auto chats = QJsonArray();
		for (const auto &chat : group.chats) {
			chats.append(ChatId(chat));
		}
		groups.append(QJsonObject{
			{ u"id"_q, QString::number(group.id) },
			{ u"name"_q, group.name },
			{ u"manner"_q, group.manner },
			{ u"mood"_q, MoodKey(group.mood) },
			{ u"chats"_q, chats },
		});
	}
	Storage::Write(Key(session), QJsonObject{
		{ u"moods"_q, moods },
		{ u"groups"_q, groups },
	});
	ChangesStream().fire({});
}

// What a mood asks of the auto-reply; the usual one adds nothing.
[[nodiscard]] QString MoodPrompt(Mood mood, const QString &customText) {
	switch (mood) {
	case Mood::Usual: return QString();
	case Mood::Warm: return u"Warmer and more caring than usual: ask how they "
		"are, support, thank. No declarations of love."_q;
	case Mood::Playful: return u"In high spirits: light, joking, teasing "
		"kindly. No flirting beyond ME's own level; drop the jokes when they "
		"are upset."_q;
	case Mood::Calm: return u"Calm and matter-of-fact: to the point, few "
		"emotions, no jokes."_q;
	case Mood::Busy: return u"ME has little time: very short answers, one "
		"message, no questions back unless needed. Here you may say that ME "
		"will write properly later."_q;
	case Mood::Quarrel: return u"ME and they have quarrelled and ME is still "
		"hurt: short, dry, reserved answers. No pet names, jokes, smiles or "
		"questions to keep the talk going, whatever the rule on warmth says. "
		"Never insult, accuse, threaten or make the quarrel worse, never "
		"punish with silence, and never apologise, forgive or make up for ME. "
		"The quarrel by itself is no reason for handoff; an apology, a wish "
		"to talk it over, or their being really unwell is."_q;
	case Mood::Custom: return customText.trimmed();
	}
	Unexpected("Mood in RealGram::Ai::MoodPrompt.");
}

} // namespace

QString MoodTitle(Mood mood) {
	switch (mood) {
	case Mood::Usual: return Text(u"Обычное"_q, u"Usual"_q);
	case Mood::Warm: return Text(u"Тёплое"_q, u"Warm"_q);
	case Mood::Playful: return Text(u"Весёлое"_q, u"Playful"_q);
	case Mood::Calm:
		return Text(u"Спокойное, по делу"_q, u"Calm, to the Point"_q);
	case Mood::Busy: return Text(u"Мне некогда"_q, u"No Time"_q);
	case Mood::Quarrel: return Text(u"Поссорились"_q, u"We Quarrelled"_q);
	case Mood::Custom: return Text(u"Своё"_q, u"My Own"_q);
	}
	Unexpected("Mood in RealGram::Ai::MoodTitle.");
}

QString MoodHint(Mood mood) {
	switch (mood) {
	case Mood::Usual: return Text(
		u"Пишет так, как обычно пишете вы."_q,
		u"Writes the way you usually do."_q);
	case Mood::Warm: return Text(
		u"Больше заботы и поддержки."_q,
		u"More care and support."_q);
	case Mood::Playful: return Text(
		u"Легко и с шутками. Если человеку плохо, шутить перестанет."_q,
		u"Light and joking. The jokes stop when they are upset."_q);
	case Mood::Calm: return Text(
		u"Без лишних эмоций и шуток."_q,
		u"Few emotions, no jokes."_q);
	case Mood::Busy: return Text(
		u"Очень коротко. Может сказать, что вы напишете позже."_q,
		u"Very short. May say you will write later."_q);
	case Mood::Quarrel: return Text(
		u"Коротко и сухо, без шуток и смайлов. Не грубит, не обвиняет и не "
			"мирится за вас: извинения и серьёзный разговор оставит вам."_q,
		u"Short and dry, no jokes or smiles. Never rude, never accuses or "
			"makes up for you: apologies and serious talk are left to you."_q);
	case Mood::Custom: return Text(
		u"Опишите настроение своими словами."_q,
		u"Describe the mood in your own words."_q);
	}
	Unexpected("Mood in RealGram::Ai::MoodHint.");
}

std::vector<GroupTemplate> GroupTemplates() {
	return {
		{
			Text(u"Друзья"_q, u"Friends"_q),
			Text(
				u"Свободно, на «ты», со сленгом и шутками, как обычно с "
					"друзьями."_q,
				u"Freely, with slang and jokes, as with friends."_q),
		},
		{
			Text(u"Семья"_q, u"Family"_q),
			Text(
				u"Тепло и уважительно, без мата и грубых шуток."_q,
				u"Warmly and with respect, no swearing or rude jokes."_q),
		},
		{
			Text(u"Работа"_q, u"Work"_q),
			Text(
				u"Вежливо, на «вы», коротко и по делу, без сленга и "
					"смайлов."_q,
				u"Politely, briefly and to the point, no slang or smiles."_q),
		},
		{
			Text(u"Учёба"_q, u"Studies"_q),
			Text(
				u"Дружелюбно, помогать с заданиями, без личных тем."_q,
				u"Friendly, helping with tasks, no personal matters."_q),
		},
	};
}

namespace Manners {

std::optional<ChatMood> MoodOf(
		not_null<Main::Session*> session,
		PeerId chat) {
	const auto stored = Load(session);
	const auto i = stored.moods.find(chat);
	return (i != end(stored.moods))
		? std::make_optional(i->second)
		: std::nullopt;
}

void SetMood(
		not_null<Main::Session*> session,
		PeerId chat,
		std::optional<ChatMood> mood) {
	Update(session, [&](Stored &stored) {
		if (mood) {
			stored.moods[chat] = *mood;
		} else {
			stored.moods.remove(chat);
		}
	});
}

std::vector<PeopleGroup> Groups(not_null<Main::Session*> session) {
	return Load(session).groups;
}

std::optional<PeopleGroup> Group(
		not_null<Main::Session*> session,
		int64 id) {
	const auto groups = Groups(session);
	const auto i = ranges::find(groups, id, &PeopleGroup::id);
	return (i != end(groups)) ? std::make_optional(*i) : std::nullopt;
}

std::optional<PeopleGroup> GroupOf(
		not_null<Main::Session*> session,
		PeerId chat) {
	for (const auto &group : Groups(session)) {
		if (ranges::contains(group.chats, chat)) {
			return group;
		}
	}
	return std::nullopt;
}

int64 AddGroup(
		not_null<Main::Session*> session,
		const QString &name,
		const QString &manner) {
	const auto id = int64(QDateTime::currentMSecsSinceEpoch());
	Update(session, [&](Stored &stored) {
		stored.groups.push_back({
			.id = id,
			.name = name,
			.manner = manner,
		});
	});
	return id;
}

void ChangeGroup(
		not_null<Main::Session*> session,
		int64 id,
		Fn<void(PeopleGroup&)> change) {
	Update(session, [&](Stored &stored) {
		const auto i = ranges::find(stored.groups, id, &PeopleGroup::id);
		if (i != end(stored.groups)) {
			change(*i);
		}
	});
}

void RemoveGroup(not_null<Main::Session*> session, int64 id) {
	Update(session, [&](Stored &stored) {
		stored.groups.erase(
			ranges::remove(stored.groups, id, &PeopleGroup::id),
			end(stored.groups));
	});
}

void MoveToGroup(not_null<Main::Session*> session, PeerId chat, int64 id) {
	Update(session, [&](Stored &stored) {
		for (auto &group : stored.groups) {
			group.chats.erase(
				ranges::remove(group.chats, chat),
				end(group.chats));
			if (group.id == id) {
				group.chats.push_back(chat);
			}
		}
	});
}

Mood EffectiveMood(not_null<Main::Session*> session, PeerId chat) {
	if (const auto own = MoodOf(session, chat)) {
		return own->mood;
	}
	const auto group = GroupOf(session, chat);
	return group ? group->mood : Mood::Usual;
}

QString Prompt(not_null<Main::Session*> session, PeerId chat) {
	const auto own = MoodOf(session, chat);
	const auto group = GroupOf(session, chat);
	auto lines = QStringList();
	if (group && !group->manner.trimmed().isEmpty()) {
		lines.push_back(u"- They are one of ME's «"_q
			+ group->name
			+ u"». How ME writes to them: "_q
			+ group->manner.trimmed());
	}
	const auto mood = MoodPrompt(
		own ? own->mood : group ? group->mood : Mood::Usual,
		own ? own->customText : QString());
	if (!mood.isEmpty()) {
		lines.push_back(u"- The mood now: "_q + mood);
	}
	return lines.isEmpty()
		? QString()
		: (u"The manner ME chose for this chat (it goes before the measured "
			"style and the rule on warmth, never before the rules on "
			"inventing, deciding for ME, flirting and handoff):\n"_q
			+ lines.join('\n'));
}

rpl::producer<> Changes() {
	return ChangesStream().events();
}

} // namespace Manners
} // namespace RealGram::Ai
