/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_memory.h"

#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_text.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace RealGram::Ai::Memory {
namespace {

constexpr auto kMaxNotes = 200;
constexpr auto kMaxAutoReplies = 300;
constexpr auto kPromptCharacters = 5000;
constexpr auto kSearchCharacters = 12'000;

[[nodiscard]] rpl::event_stream<> &ChangesStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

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
	auto array = QJsonArray();
	for (const auto &note : notes) {
		auto object = QJsonObject{
			{ u"text"_q, note.text },
			{ u"date"_q, note.date },
		};
		if (note.automatic) {
			object.insert(u"automatic"_q, true);
		}
		if (note.pinned) {
			object.insert(u"pinned"_q, true);
		}
		array.append(object);
	}
	if (array.isEmpty()) {
		Storage::Remove(key);
	} else {
		Storage::Write(key, array);
	}
	ChangesStream().fire({});
}

// Letters and digits only, to tell whether two notes say the same.
[[nodiscard]] QString Normalized(const QString &text) {
	auto result = QString();
	for (const auto ch : text.toLower()) {
		if (ch.isLetterOrNumber()) {
			result.append((ch == QChar(0x0451)) ? QChar(0x0435) : ch);
		}
	}
	return result;
}

// The oldest of the least important kind.
void DropOne(std::vector<Note> &notes) {
	auto i = ranges::find_if(notes, [](const Note &note) {
		return note.automatic && !note.pinned;
	});
	if (i == end(notes)) {
		i = ranges::find(notes, false, &Note::pinned);
	}
	notes.erase((i == end(notes)) ? begin(notes) : i);
}

[[nodiscard]] int Rank(const Note &note) {
	return note.pinned ? 0 : note.automatic ? 2 : 1;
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
			.automatic = note.value(u"automatic"_q).toBool(),
			.pinned = note.value(u"pinned"_q).toBool(),
		});
	}
	return result;
}

void AddNote(
		not_null<Main::Session*> session,
		PeerId chat,
		const QString &text,
		bool automatic) {
	const auto trimmed = text.trimmed();
	const auto normalized = Normalized(trimmed);
	if (normalized.isEmpty()) {
		return;
	}
	auto notes = Notes(session, chat);
	auto known = false;
	auto pinned = false;
	notes.erase(ranges::remove_if(notes, [&](const Note &note) {
		const auto same = (Normalized(note.text) == normalized);
		known = known || same;
		pinned = pinned || (same && note.pinned);
		return same;
	}), end(notes));
	if (automatic && known) {
		// The user's own note stays as it is.
		return;
	}
	notes.push_back({
		.text = trimmed,
		.date = base::unixtime::now(),
		.automatic = automatic,
		.pinned = pinned,
	});
	while (int(notes.size()) > kMaxNotes) {
		DropOne(notes);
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

void ReplaceNote(
		not_null<Main::Session*> session,
		PeerId chat,
		const Note &note,
		std::optional<Note> replacement) {
	auto notes = Notes(session, chat);
	const auto i = ranges::find(notes, note);
	if (i == end(notes)) {
		return;
	} else if (replacement && !replacement->text.trimmed().isEmpty()) {
		*i = *replacement;
	} else {
		notes.erase(i);
	}
	SaveNotes(NotesKey(session, chat), notes);
}

QStringList NoteLines(not_null<Main::Session*> session, PeerId chat) {
	const auto notes = Notes(session, chat);
	auto order = std::vector<int>();
	for (auto i = 0; i != int(notes.size()); ++i) {
		order.push_back(i);
	}
	ranges::sort(order, [&](int a, int b) {
		const auto left = Rank(notes[a]);
		const auto right = Rank(notes[b]);
		return (left != right) ? (left < right) : (a > b);
	});
	auto kept = std::vector<int>();
	auto total = 0;
	for (const auto index : order) {
		total += int(notes[index].text.size());
		if (total > kPromptCharacters && !kept.empty()) {
			break;
		}
		kept.push_back(index);
	}
	ranges::sort(kept);

	auto result = QStringList();
	for (const auto index : kept) {
		result.push_back(QString::number(index + 1)
			+ u". "_q
			+ notes[index].text
			+ u" (saved "_q
			+ DateTimeText(notes[index].date)
			+ ')');
	}
	if (kept.size() < notes.size()) {
		result.push_back(
			u"(%1 older notes are kept and not shown here)"_q.arg(
				notes.size() - kept.size()));
	}
	return result;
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
		.edited = data.value(u"edited"_q).toBool(),
	};
}

void SetDescription(
		not_null<Main::Session*> session,
		PeerId chat,
		const QString &text,
		std::optional<MsgId> lastMessageId,
		bool edited) {
	const auto key = AboutKey(session, chat);
	const auto trimmed = text.trimmed();
	if (trimmed.isEmpty()) {
		Storage::Remove(key);
		ChangesStream().fire({});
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
		{ u"edited"_q, edited || (previous && previous->edited) },
	});
	ChangesStream().fire({});
}

std::vector<PeerId> Chats(not_null<Main::Session*> session) {
	auto result = base::flat_set<PeerId>();
	for (const auto &kind : { u"about"_q, u"notes"_q }) {
		const auto prefix = Prefix(kind, session);
		for (const auto &key : Storage::Keys(prefix)) {
			if (const auto id = key.mid(prefix.size()).toULongLong()) {
				result.emplace(PeerId(PeerIdHelper(id)));
			}
		}
	}
	return { begin(result), end(result) };
}

QString Search(not_null<Main::Session*> session, const QString &query) {
	auto words = QStringList();
	static const auto separator = QRegularExpression(
		u"[^\\p{L}\\p{N}]+"_q,
		QRegularExpression::UseUnicodePropertiesOption);
	for (const auto &word : query.toLower().split(
			separator,
			Qt::SkipEmptyParts)) {
		// A long word without its ending: "Казани" finds "Казань".
		if (word.size() > 1) {
			words.push_back((word.size() > 5)
				? word.chopped(2)
				: (word.size() > 3)
				? word.chopped(1)
				: word);
		}
	}
	struct Found {
		int score = 0;
		QString text;
	};
	auto found = std::vector<Found>();
	const auto add = [&](const QString &whose, const QString &text) {
		const auto line = whose + u": "_q + text;
		const auto lowered = line.toLower();
		const auto score = words.isEmpty()
			? 1
			: int(ranges::count_if(words, [&](const QString &word) {
				return lowered.contains(word);
			}));
		if (score > 0) {
			found.push_back({ score, line });
		}
	};
	auto index = 0;
	for (const auto &note : Notes(session)) {
		add(u"About the user, note %1"_q.arg(++index), note.text);
	}
	for (const auto &id : Chats(session)) {
		const auto peer = session->data().peerLoaded(id);
		const auto whose = u"«%1» chat_id %2"_q.arg(
			peer ? peer->name() : u"?"_q,
			ChatId(id));
		if (const auto about = Description(session, id)) {
			add(whose + u", description"_q, about->text);
		}
		auto number = 0;
		for (const auto &note : Notes(session, id)) {
			add(whose + u", note %1"_q.arg(++number), note.text);
		}
	}
	if (found.empty()) {
		return u"Nothing in the memory about that. Look in the chats."_q;
	}
	ranges::stable_sort(found, ranges::greater(), &Found::score);
	auto result = QString();
	for (const auto &item : found) {
		if (result.size() + item.text.size() > kSearchCharacters
			&& !result.isEmpty()) {
			break;
		}
		result += item.text + '\n';
	}
	return result;
}

int Count(not_null<Main::Session*> session) {
	auto result = int(Storage::Keys(Prefix(u"about"_q, session)).size());
	for (const auto &key : Storage::Keys(Prefix(u"notes"_q, session))) {
		result += int(Storage::Read(key).toArray().size());
	}
	return result;
}

void ClearChat(not_null<Main::Session*> session, PeerId chat) {
	Storage::Remove(NotesKey(session, chat));
	Storage::Remove(AboutKey(session, chat));
	ChangesStream().fire({});
}

void ClearAll(not_null<Main::Session*> session) {
	for (const auto &kind : { u"about"_q, u"notes"_q }) {
		for (const auto &key : Storage::Keys(Prefix(kind, session))) {
			Storage::Remove(key);
		}
	}
	ChangesStream().fire({});
}

rpl::producer<> Changes() {
	return ChangesStream().events();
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
