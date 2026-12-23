/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/recap/recap_count.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>

namespace RealGram::Recap {
namespace {

constexpr auto kNewTalkAfter = TimeId(6 * 60 * 60);
constexpr auto kPause = TimeId(20 * 60);
constexpr auto kEnoughForTalk = 10;
constexpr auto kEnoughForStreak = 3;
constexpr auto kMinWord = 4;

// Words everyone uses all the time say nothing about the user.
[[nodiscard]] const std::set<QString> &CommonWords() {
	static const auto result = [] {
		const auto list = QString::fromUtf8(
		"если когда тебя меня тебе мне было были была будет буду быть "
		"есть чтобы чтоб этого этот этом эта это эти этой того тоже "
		"также просто может можно могу надо нужно потом сейчас "
		"сегодня завтра вчера очень только ещё еще уже даже вообще "
		"либо или как так там тут здесь где куда откуда почему зачем "
		"потому поэтому какой какая какие какое каких него неё нее "
		"них ними ними нами вами вас нас она они оно твой твоя твои "
		"моей моего моих мой моя мои свой свои себя себе один одна "
		"одно всего всех всем весь всё все вроде типа короче хотя "
		"через после перед между более менее больше меньше лучше "
		"ничего никто нету нет нигде всегда никогда иногда опять "
		"снова знаю знаешь хочу хочешь хочет думаю думаешь сделать "
		"делать делаю говорю говорит сказал сказала давай ладно "
		"хорошо понял поняла такое такой такая такие тогда теперь "
		"пока сколько который которая которые которое чего чему кого "
		"кому точно блин конечно наверное кстати that this with have "
		"what your just like from they will would there their about "
		"when were been them then than some only also here where "
		"which could should because really want know think going "
		"gonna yeah okay good well much more very dont don't it's i'm "
		"you're ").split(' ', Qt::SkipEmptyParts);
		return std::set<QString>(list.begin(), list.end());
	}();
	return result;
}

[[nodiscard]] std::vector<Counted> Top(
		const std::map<QString, int> &counts,
		int limit) {
	auto result = std::vector<Counted>();
	for (const auto &[text, count] : counts) {
		if (count > 1) {
			result.push_back({ text, count });
		}
	}
	ranges::stable_sort(result, ranges::greater(), &Counted::count);
	if (int(result.size()) > limit) {
		result.resize(limit);
	}
	return result;
}

template <typename Array>
[[nodiscard]] QJsonArray ToJson(const Array &numbers) {
	auto result = QJsonArray();
	for (const auto number : numbers) {
		result.push_back(number);
	}
	return result;
}

template <typename Array>
void FromJson(Array &numbers, const QJsonValue &value) {
	const auto list = value.toArray();
	for (auto i = 0; i != int(numbers.size()); ++i) {
		numbers[i] = list.at(i).toInt();
	}
}

[[nodiscard]] QJsonArray ToJson(const std::vector<Counted> &list) {
	auto result = QJsonArray();
	for (const auto &item : list) {
		result.push_back(QJsonArray{ item.text, item.count });
	}
	return result;
}

[[nodiscard]] std::vector<Counted> CountedFrom(const QJsonValue &value) {
	auto result = std::vector<Counted>();
	for (const auto &item : value.toArray()) {
		const auto pair = item.toArray();
		result.push_back({ pair.at(0).toString(), pair.at(1).toInt() });
	}
	return result;
}

[[nodiscard]] QJsonObject ToJson(const std::map<QString, int> &counts) {
	auto result = QJsonObject();
	for (const auto &[text, count] : counts) {
		result.insert(text, count);
	}
	return result;
}

[[nodiscard]] std::map<QString, int> CountsFrom(const QJsonValue &value) {
	auto result = std::map<QString, int>();
	const auto data = value.toObject();
	for (auto i = data.begin(); i != data.end(); ++i) {
		result.emplace(i.key(), i.value().toInt());
	}
	return result;
}

// The numbers of a year, by their names in the file.
template <typename YearType, typename Callback>
void EachNumber(YearType &year, Callback callback) {
	callback(u"year"_q, year.year);
	callback(u"startedByUser"_q, year.startedByUser);
	callback(u"startedByOthers"_q, year.startedByOthers);
	callback(u"activeDays"_q, year.activeDays);
	callback(u"busiestDayCount"_q, year.busiestDayCount);
	callback(u"photos"_q, year.photos);
	callback(u"videos"_q, year.videos);
	callback(u"rounds"_q, year.rounds);
	callback(u"voices"_q, year.voices);
	callback(u"voiceSeconds"_q, year.voiceSeconds);
	callback(u"stickers"_q, year.stickers);
	callback(u"gifs"_q, year.gifs);
	callback(u"calls"_q, year.calls);
	callback(u"callSeconds"_q, year.callSeconds);
	callback(u"automatic"_q, year.automatic);
	callback(u"unread"_q, year.unread);
}

void CountText(
		const QString &text,
		std::map<QString, int> &words,
		std::map<QString, int> &emoji,
		const EmojiLength &emojiLength) {
	auto word = QString();
	const auto finish = [&] {
		if (word.size() >= kMinWord && !CommonWords().contains(word)) {
			++words[word];
		}
		word.clear();
	};
	for (const auto &part : text.simplified().split(' ')) {
		if (part.contains(u"://"_q)
			|| part.startsWith('@')
			|| part.startsWith('/')) {
			continue;
		}
		for (const auto &ch : part) {
			if (ch.isLetter() || (ch == '-' && !word.isEmpty())) {
				word.append(ch.toLower());
			} else {
				finish();
			}
		}
		while (word.endsWith('-')) {
			word.chop(1);
		}
		finish();
	}
	if (!emojiLength) {
		return;
	}
	const auto view = QStringView(text);
	for (auto i = qsizetype(0); i < view.size();) {
		// Letters and spaces begin no emoji and are most of any text.
		const auto length = (view[i].isLetter() || view[i].isSpace())
			? 0
			: emojiLength(view.mid(i));
		if (length > 0) {
			++emoji[view.mid(i, length).toString()];
		}
		i += std::max(length, 1);
	}
}

} // namespace

int Year::total() const {
	auto result = 0;
	for (const auto &chat : chats) {
		result += chat.count;
	}
	return result;
}

int Year::sent() const {
	auto result = 0;
	for (const auto &chat : chats) {
		result += chat.sent;
	}
	return result;
}

std::optional<int> Year::busiestHour() const {
	auto result = std::optional<int>();
	auto most = 0;
	for (auto hour = 0; hour != 24; ++hour) {
		const auto sum = hours[hour]
			+ hours[(hour + 1) % 24]
			+ hours[(hour + 2) % 24];
		if (sum > most) {
			most = sum;
			result = hour;
		}
	}
	return result;
}

std::optional<int> Year::busiestMonth() const {
	const auto most = std::max_element(months.begin(), months.end());
	return *most
		? std::make_optional(int(most - months.begin()))
		: std::nullopt;
}

QJsonObject Year::serialize() const {
	auto result = QJsonObject();
	EachNumber(*this, [&](const QString &key, int value) {
		result.insert(key, value);
	});
	auto list = QJsonArray();
	for (const auto &chat : chats) {
		list.push_back(QJsonArray{
			QString::number(chat.peer),
			chat.name,
			chat.count,
			chat.sent,
		});
	}
	result.insert(u"chats"_q, list);
	result.insert(u"hours"_q, ToJson(hours));
	result.insert(u"weekdays"_q, ToJson(weekdays));
	result.insert(u"months"_q, ToJson(months));
	result.insert(u"busiestDay"_q, busiestDay.toString(Qt::ISODate));
	result.insert(u"words"_q, ToJson(words));
	result.insert(u"emoji"_q, ToJson(emoji));
	result.insert(u"characters"_q, double(characters));
	result.insert(u"longest"_q, QJsonArray{
		QString::number(longest.peer),
		longest.name,
		longest.count,
		int(longest.from),
		int(longest.till),
	});
	result.insert(u"streak"_q, QJsonArray{
		QString::number(streak.peer),
		streak.name,
		streak.days,
	});
	return result;
}

Year Year::Parse(const QJsonObject &data) {
	auto result = Year();
	EachNumber(result, [&](const QString &key, int &value) {
		value = data.value(key).toInt();
	});
	for (const auto &value : data.value(u"chats"_q).toArray()) {
		const auto chat = value.toArray();
		result.chats.push_back({
			.peer = chat.at(0).toString().toULongLong(),
			.name = chat.at(1).toString(),
			.count = chat.at(2).toInt(),
			.sent = chat.at(3).toInt(),
		});
	}
	FromJson(result.hours, data.value(u"hours"_q));
	FromJson(result.weekdays, data.value(u"weekdays"_q));
	FromJson(result.months, data.value(u"months"_q));
	result.busiestDay = QDate::fromString(
		data.value(u"busiestDay"_q).toString(),
		Qt::ISODate);
	result.words = CountedFrom(data.value(u"words"_q));
	result.emoji = CountedFrom(data.value(u"emoji"_q));
	result.characters = int64(data.value(u"characters"_q).toDouble());
	const auto longest = data.value(u"longest"_q).toArray();
	result.longest = {
		.peer = longest.at(0).toString().toULongLong(),
		.name = longest.at(1).toString(),
		.count = longest.at(2).toInt(),
		.from = TimeId(longest.at(3).toInt()),
		.till = TimeId(longest.at(4).toInt()),
	};
	const auto streak = data.value(u"streak"_q).toArray();
	result.streak = {
		.peer = streak.at(0).toString().toULongLong(),
		.name = streak.at(1).toString(),
		.days = streak.at(2).toInt(),
	};
	return result;
}

Tally::Tally(int year) {
	_year.year = year;
}

bool Tally::counted(uint64 peer) const {
	return _counted.contains(peer);
}

int Tally::total() const {
	return _year.total();
}

void Tally::add(
		uint64 peer,
		const QString &name,
		const std::vector<Message> &messages,
		bool complete,
		const EmojiLength &emojiLength) {
	_counted.emplace(peer);
	if (!complete) {
		++_year.unread;
	}
	if (messages.empty()) {
		return;
	}
	auto chat = Chat{
		.peer = peer,
		.name = name,
		.count = int(messages.size()),
	};
	auto previous = TimeId(0);
	auto previousDay = 0;
	auto streak = 0;
	auto start = 0;
	auto hasOwn = false;
	auto hasOthers = false;
	for (auto i = 0; i != int(messages.size()); ++i) {
		const auto &message = messages[i];
		if (previous && message.date - previous >= kNewTalkAfter) {
			++(message.own ? _year.startedByUser : _year.startedByOthers);
		}
		if (previous && message.date - previous > kPause) {
			start = i;
			hasOwn = hasOthers = false;
		}
		previous = message.date;
		(message.own ? hasOwn : hasOthers) = true;
		if (message.own) {
			++chat.sent;
		}
		// A conversation has both of them in it.
		const auto count = i - start + 1;
		if (hasOwn
			&& hasOthers
			&& count >= kEnoughForTalk
			&& count > _year.longest.count) {
			_year.longest = {
				.peer = peer,
				.name = name,
				.count = count,
				.from = messages[start].date,
				.till = message.date,
			};
		}

		const auto when = QDateTime::fromSecsSinceEpoch(message.date);
		const auto date = when.date();
		const auto day = int(date.toJulianDay());
		++_days[day];
		++_year.weekdays[date.dayOfWeek() - 1];
		++_year.months[date.month() - 1];
		if (day != previousDay) {
			streak = (previousDay == day - 1) ? (streak + 1) : 1;
			previousDay = day;
			if (streak >= kEnoughForStreak && streak > _year.streak.days) {
				_year.streak = {
					.peer = peer,
					.name = name,
					.days = streak,
				};
			}
		}

		if (message.kind == Kind::Call) {
			if (message.duration > 0) {
				++_year.calls;
				_year.callSeconds += message.duration;
			}
		} else if (message.automatic) {
			++_year.automatic;
		} else if (message.own) {
			addOwn(message, when.time().hour(), emojiLength);
		}
	}
	_year.chats.push_back(std::move(chat));
}

void Tally::addOwn(
		const Message &message,
		int hour,
		const EmojiLength &emojiLength) {
	++_year.hours[hour];
	_year.characters += message.text.size();
	CountText(message.text, _words, _emoji, emojiLength);
	switch (message.kind) {
	case Kind::Photo: ++_year.photos; break;
	case Kind::Video: ++_year.videos; break;
	case Kind::Round: ++_year.rounds; break;
	case Kind::Voice:
		++_year.voices;
		_year.voiceSeconds += message.duration;
		break;
	case Kind::Sticker: ++_year.stickers; break;
	case Kind::Gif: ++_year.gifs; break;
	case Kind::Text:
	case Kind::File:
	case Kind::Call:
	case Kind::Other: break;
	}
}

Year Tally::finished() const {
	auto result = _year;
	ranges::stable_sort(result.chats, ranges::greater(), &Chat::count);
	result.words = Top(_words, 8);
	result.emoji = Top(_emoji, 6);
	result.activeDays = int(_days.size());
	for (const auto &[day, count] : _days) {
		if (count > result.busiestDayCount) {
			result.busiestDayCount = count;
			result.busiestDay = QDate::fromJulianDay(day);
		}
	}
	return result;
}

QJsonObject Tally::serialize() const {
	auto counted = QJsonArray();
	for (const auto peer : _counted) {
		counted.push_back(QString::number(peer));
	}
	auto days = QJsonObject();
	for (const auto &[day, count] : _days) {
		days.insert(QString::number(day), count);
	}
	return {
		{ u"year"_q, _year.serialize() },
		{ u"counted"_q, counted },
		{ u"words"_q, ToJson(_words) },
		{ u"emoji"_q, ToJson(_emoji) },
		{ u"days"_q, days },
	};
}

Tally Tally::Parse(const QJsonObject &data) {
	auto result = Tally();
	result._year = Year::Parse(data.value(u"year"_q).toObject());
	for (const auto &value : data.value(u"counted"_q).toArray()) {
		result._counted.emplace(value.toString().toULongLong());
	}
	result._words = CountsFrom(data.value(u"words"_q));
	result._emoji = CountsFrom(data.value(u"emoji"_q));
	const auto days = data.value(u"days"_q).toObject();
	for (auto i = days.begin(); i != days.end(); ++i) {
		result._days.emplace(i.key().toInt(), i.value().toInt());
	}
	return result;
}

} // namespace RealGram::Recap
