/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_journal.h"

#include "base/unixtime.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"
#include "realgram/realgram_text.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace RealGram::Ai::Journal {
namespace {

constexpr auto kLimit = 200;
constexpr auto kTextLimit = 500;

[[nodiscard]] rpl::event_stream<> &ChangesStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] QString Key(not_null<Main::Session*> session) {
	return u"ai.journal."_q + AccountId(session);
}

} // namespace

std::vector<Entry> Entries(not_null<Main::Session*> session) {
	auto result = std::vector<Entry>();
	for (const auto &value : Storage::Read(Key(session)).toArray()) {
		const auto entry = value.toObject();
		const auto kind = entry.value(u"kind"_q).toInt();
		if (kind < 0 || kind > int(Kind::Guest)) {
			continue;
		}
		result.push_back({
			.chat = PeerId(PeerIdHelper(
				entry.value(u"chat"_q).toString().toULongLong())),
			.date = TimeId(entry.value(u"date"_q).toInt()),
			.kind = Kind(kind),
			.text = entry.value(u"text"_q).toString(),
		});
	}
	return result;
}

void Add(
		not_null<Main::Session*> session,
		PeerId chat,
		Kind kind,
		const QString &text) {
	auto entries = Storage::Read(Key(session)).toArray();
	entries.append(QJsonObject{
		{ u"chat"_q, ChatId(chat) },
		{ u"date"_q, base::unixtime::now() },
		{ u"kind"_q, int(kind) },
		{ u"text"_q, text.left(kTextLimit) },
	});
	while (entries.size() > kLimit) {
		entries.removeFirst();
	}
	Storage::Write(Key(session), entries);
	ChangesStream().fire({});
}

void Clear(not_null<Main::Session*> session) {
	Storage::Remove(Key(session));
	ChangesStream().fire({});
}

rpl::producer<> Changes() {
	return ChangesStream().events();
}

QString EntryText(const Entry &entry) {
	return (entry.kind == Kind::Sent)
		? (Text(u"Ответил: "_q, u"Replied: "_q) + entry.text)
		: (entry.text.left(1).toUpper() + entry.text.mid(1));
}

} // namespace RealGram::Ai::Journal
