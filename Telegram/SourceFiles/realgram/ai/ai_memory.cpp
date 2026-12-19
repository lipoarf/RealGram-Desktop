/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_memory.h"

#include "base/unixtime.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace RealGram::Ai::Memory {
namespace {

constexpr auto kMaxNotes = 50;
constexpr auto kMaxAutoReplies = 300;

[[nodiscard]] QString Prefix(
		const QString &kind,
		not_null<Main::Session*> session) {
	return u"ai.%1.%2."_q.arg(kind, AccountId(session));
}

[[nodiscard]] QString NotesKey(
		not_null<Main::Session*> session,
		PeerId chat) {
	return Prefix(u"notes"_q, session)
		+ (chat ? ChatId(chat) : u"general"_q);
}

[[nodiscard]] QString AboutKey(
		not_null<Main::Session*> session,
		PeerId chat) {
	return Prefix(u"about"_q, session) + ChatId(chat);
}

[[nodiscard]] QString RepliesKey(
		not_null<Main::Session*> session,
		PeerId chat) {
	return Prefix(u"replies"_q, session) + ChatId(chat);
}

void SaveNotes(const QString &key, const std::vector<Note> &notes) {
	if (notes.empty()) {
		Storage::Remove(key);
		return;
	}
	auto array = QJsonArray();
	for (const auto &note : notes) {
		array.append(QJsonObject{
			{ u"text"_q, note.text },
			{ u"date"_q, note.date },
		});
	}
	Storage::Write(key, array);
}

} // namespace

std::vector<Note> Notes(not_null<Main::Session*> session, PeerId chat) {
	auto result = std::vector<Note>();
	for (const auto &value : Storage::Read(
			NotesKey(session, chat)).toArray()) {
		const auto note = value.toObject();
		result.push_back({
			.text = note.value(u"text"_q).toString(),
			.date = TimeId(note.value(u"date"_q).toInt()),
		});
	}
	return result;
}

void AddNote(
		not_null<Main::Session*> session,
		PeerId chat,
		const QString &text) {
	const auto trimmed = text.trimmed();
	if (trimmed.isEmpty()) {
		return;
	}
	auto notes = Notes(session, chat);
	notes.erase(ranges::remove_if(notes, [&](const Note &note) {
		return !note.text.compare(trimmed, Qt::CaseInsensitive);
	}), end(notes));
	notes.push_back({ .text = trimmed, .date = base::unixtime::now() });
	if (notes.size() > kMaxNotes) {
		notes.erase(begin(notes), end(notes) - kMaxNotes);
	}
	SaveNotes(NotesKey(session, chat), notes);
}

bool RemoveNote(not_null<Main::Session*> session, PeerId chat, int number) {
	auto notes = Notes(session, chat);
	if (number < 1 || number > int(notes.size())) {
		return false;
	}
	notes.erase(begin(notes) + number - 1);
	SaveNotes(NotesKey(session, chat), notes);
	return true;
}

std::optional<About> Description(
		not_null<Main::Session*> session,
		PeerId chat) {
	const auto data = Storage::Read(AboutKey(session, chat)).toObject();
	if (data.isEmpty()) {
		return std::nullopt;
	}
	return About{
		.text = data.value(u"text"_q).toString(),
		.date = TimeId(data.value(u"date"_q).toInt()),
		.lastMessageId = MsgId(int64(data.value(u"last"_q).toDouble())),
	};
}

void SetDescription(
		not_null<Main::Session*> session,
		PeerId chat,
		const QString &text,
		std::optional<MsgId> lastMessageId) {
	const auto key = AboutKey(session, chat);
	const auto trimmed = text.trimmed();
	if (trimmed.isEmpty()) {
		Storage::Remove(key);
		return;
	}
	const auto previous = Description(session, chat);
	const auto last = lastMessageId
		? *lastMessageId
		: previous
		? previous->lastMessageId
		: MsgId();
	Storage::Write(key, QJsonObject{
		{ u"text"_q, trimmed },
		{ u"date"_q, base::unixtime::now() },
		{ u"last"_q, double(last.bare) },
	});
}

int Count(not_null<Main::Session*> session) {
	auto result = int(Storage::Keys(Prefix(u"about"_q, session)).size());
	for (const auto &key : Storage::Keys(Prefix(u"notes"_q, session))) {
		result += int(Storage::Read(key).toArray().size());
	}
	return result;
}

void ClearAll(not_null<Main::Session*> session) {
	for (const auto &kind : { u"about"_q, u"notes"_q }) {
		for (const auto &key : Storage::Keys(Prefix(kind, session))) {
			Storage::Remove(key);
		}
	}
}

void RecordAutoReply(
		not_null<Main::Session*> session,
		PeerId chat,
		const QString &text) {
	const auto key = RepliesKey(session, chat);
	auto texts = Storage::Read(key).toArray();
	texts.append(text.trimmed().toLower());
	while (texts.size() > kMaxAutoReplies) {
		texts.removeFirst();
	}
	Storage::Write(key, texts);
}

bool IsAutoReply(
		not_null<Main::Session*> session,
		PeerId chat,
		const QString &text) {
	return Storage::Read(
		RepliesKey(session, chat)
	).toArray().contains(text.trimmed().toLower());
}

} // namespace RealGram::Ai::Memory
