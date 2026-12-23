/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtCore/QJsonObject>

namespace RealGram::Recap {

enum class Kind {
	Text,
	Photo,
	Video,
	Round,
	Voice,
	Sticker,
	Gif,
	File,
	Call,
	Other,
};

// One message as the statistics see it.
struct Message {
	TimeId date = 0;
	Kind kind = Kind::Text;
	// Seconds of a voice message, a video message or a call.
	int duration = 0;
	// Needed only for the user's own words.
	QString text;
	bool own = false;
	// The AI wrote it: it says nothing of the user.
	bool automatic = false;
};

struct Chat {
	uint64 peer = 0;
	QString name;
	int count = 0;
	int sent = 0;
};

struct Conversation {
	uint64 peer = 0;
	QString name;
	int count = 0;
	TimeId from = 0;
	TimeId till = 0;
};

// Days in a row with a message in a chat.
struct Streak {
	uint64 peer = 0;
	QString name;
	int days = 0;
};

struct Counted {
	QString text;
	int count = 0;
};

// A year of the user's private chats in numbers.
struct Year {
	int year = 0;
	// By the number of messages, most first.
	std::vector<Chat> chats;
	// Who wrote first after a pause of six hours or more.
	int startedByUser = 0;
	int startedByOthers = 0;
	// The user's messages by the hour of the day.
	std::array<int, 24> hours = {};
	// Everyone's messages by the day of the week, Monday first.
	std::array<int, 7> weekdays = {};
	std::array<int, 12> months = {};
	int activeDays = 0;
	QDate busiestDay;
	int busiestDayCount = 0;
	std::vector<Counted> words;
	std::vector<Counted> emoji;
	Conversation longest;
	Streak streak;
	// What the user sent.
	int64 characters = 0;
	int photos = 0;
	int videos = 0;
	int rounds = 0;
	int voices = 0;
	int voiceSeconds = 0;
	int stickers = 0;
	int gifs = 0;
	// Calls that were answered, whoever called.
	int calls = 0;
	int callSeconds = 0;
	// Answers the AI sent for the user.
	int automatic = 0;
	// Chats the server did not give to the end.
	int unread = 0;

	[[nodiscard]] int total() const;
	[[nodiscard]] int sent() const;
	// The first of the three hours in a row the user wrote most in.
	[[nodiscard]] std::optional<int> busiestHour() const;
	// 0 to 11.
	[[nodiscard]] std::optional<int> busiestMonth() const;

	[[nodiscard]] QJsonObject serialize() const;
	[[nodiscard]] static Year Parse(const QJsonObject &data);
};

// How long the emoji a text begins with is, 0 if it begins with none.
using EmojiLength = Fn<int(QStringView)>;

// The count under way, chat by chat. It can be saved between them, so that a
// count cut short goes on where it stopped.
class Tally final {
public:
	explicit Tally(int year = 0);

	// A chat's messages of the year, oldest first.
	void add(
		uint64 peer,
		const QString &name,
		const std::vector<Message> &messages,
		bool complete,
		const EmojiLength &emojiLength);

	[[nodiscard]] bool counted(uint64 peer) const;
	[[nodiscard]] int total() const;
	[[nodiscard]] Year finished() const;

	[[nodiscard]] QJsonObject serialize() const;
	[[nodiscard]] static Tally Parse(const QJsonObject &data);

private:
	void addOwn(
		const Message &message,
		int hour,
		const EmojiLength &emojiLength);

	Year _year;
	std::set<uint64> _counted;
	std::map<QString, int> _words;
	std::map<QString, int> _emoji;
	// By the Julian day.
	std::map<int, int> _days;

};

} // namespace RealGram::Recap
