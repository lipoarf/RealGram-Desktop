/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_chat.h"

#include "base/unixtime.h"
#include "data/data_peer.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"
#include "realgram/realgram_text.h"

#include <QtCore/QJsonArray>

namespace RealGram::Ai {
namespace {

constexpr auto kKeptEntries = 300;
constexpr auto kRestoredTurns = 20;

using Key = std::pair<not_null<Main::Session*>, PeerData*>;

[[nodiscard]] std::map<Key, std::unique_ptr<Chat>> &Chats() {
	static auto result = std::map<Key, std::unique_ptr<Chat>>();
	return result;
}

[[nodiscard]] bool IsYes(const QString &text) {
	static const auto words = std::vector<QString>{
		u"да"_q,
		u"ага"_q,
		u"ок"_q,
		u"окей"_q,
		u"отправь"_q,
		u"отправляй"_q,
		u"давай"_q,
		u"yes"_q,
		u"ok"_q,
		u"okay"_q,
		u"send"_q,
		u"go"_q,
		u"y"_q,
		u"+"_q,
	};
	auto word = text.trimmed().toLower();
	while (word.size() > 1
		&& (word.endsWith('.') || word.endsWith('!') || word.endsWith(','))) {
		word.chop(1);
	}
	return ranges::contains(words, word);
}

} // namespace

Chat::Chat(not_null<Main::Session*> session, PeerData *focus)
: _session(session)
, _focus(focus)
, _agent(session, focus) {
	load();
	_agent.setActionCallback([=](QString text) {
		const auto entry = busyEntry();
		if (entry && entry->status) {
			entry->text = text + QChar(0x2026);
			_changes.fire({});
		}
	});
	_agent.setConfirmCallback([=](
			QString title,
			QString text,
			Fn<void(bool)> done) {
		confirm(title, text, std::move(done));
	});
}

not_null<Chat*> Chat::Get(
		not_null<Main::Session*> session,
		PeerData *focus) {
	const auto key = Key(session, focus);
	auto &chats = Chats();
	const auto i = chats.find(key);
	if (i != end(chats)) {
		return i->second.get();
	}
	session->lifetime().add([=] { Chats().erase(key); });
	return chats.emplace(
		key,
		std::make_unique<Chat>(session, focus)
	).first->second.get();
}

PeerData *Chat::focus() const {
	return _focus;
}

const std::vector<Chat::Entry> &Chat::entries() const {
	return _entries;
}

rpl::producer<> Chat::changes() const {
	return _changes.events();
}

bool Chat::busy() const {
	return _busyId != 0;
}

QString Chat::storageKey() const {
	return u"ai.chat.%1.%2"_q.arg(
		AccountId(_session),
		_focus ? ChatId(_focus->id) : u"all"_q);
}

void Chat::load() {
	auto past = std::vector<Agent::Past>();
	for (const auto &value : Storage::Read(storageKey()).toArray()) {
		const auto data = value.toObject();
		_entries.push_back({
			.id = _nextId++,
			.text = data.value(u"text"_q).toString(),
			.date = TimeId(data.value(u"date"_q).toInt()),
			.user = data.value(u"user"_q).toBool(),
		});
		const auto &entry = _entries.back();
		past.push_back({
			.text = entry.text,
			.date = entry.date,
			.user = entry.user,
		});
	}
	if (int(past.size()) > kRestoredTurns) {
		past.erase(begin(past), end(past) - kRestoredTurns);
	}
	_agent.restore(past);
}

void Chat::save() {
	auto array = QJsonArray();
	for (const auto &entry : _entries) {
		if (!entry.status) {
			array.append(QJsonObject{
				{ u"text"_q, entry.text },
				{ u"date"_q, entry.date },
				{ u"user"_q, entry.user },
			});
		}
	}
	while (array.size() > kKeptEntries) {
		array.removeFirst();
	}
	if (array.isEmpty()) {
		Storage::Remove(storageKey());
	} else {
		Storage::Write(storageKey(), array);
	}
}

void Chat::add(const QString &text, bool user, bool status) {
	_entries.push_back({
		.id = _nextId++,
		.text = text,
		.date = base::unixtime::now(),
		.user = user,
		.status = status,
	});
}

Chat::Entry *Chat::busyEntry() {
	const auto i = _busyId
		? ranges::find(_entries, _busyId, &Entry::id)
		: end(_entries);
	return (i != end(_entries)) ? &*i : nullptr;
}

void Chat::startThinking() {
	add(Text(u"Думаю…"_q, u"Thinking…"_q), false, true);
	_busyId = _entries.back().id;
}

void Chat::dropStatus() {
	const auto entry = busyEntry();
	if (entry && entry->status) {
		_entries.erase(begin(_entries) + (entry - _entries.data()));
	}
	_busyId = 0;
}

void Chat::clear() {
	_agent.reset();
	_pendingConfirmation = nullptr;
	_busyId = 0;
	_entries.clear();
	save();
	_changes.fire({});
}

void Chat::send(const QString &text) {
	const auto trimmed = text.trimmed();
	if (trimmed.isEmpty()) {
		return;
	} else if (trimmed == u"/clear"_q
		|| trimmed.toLower() == u"/очистить"_q) {
		clear();
		return;
	}
	const auto confirmation = base::take(_pendingConfirmation);
	if (_busyId) {
		_agent.stop();
		dropStatus();
	}
	add(trimmed, true);
	startThinking();
	save();
	_changes.fire({});
	if (confirmation && IsYes(trimmed)) {
		confirmation(true);
	} else if (confirmation) {
		confirmation(false);
		_agent.stop();
		ask(Text(u"Не отправляй это. "_q, u"Don't send that. "_q) + trimmed);
	} else {
		ask(trimmed);
	}
}

void Chat::ask(const QString &text) {
	_agent.send(text, [=](QString partial) {
		const auto entry = busyEntry();
		if (entry && !partial.isEmpty()) {
			entry->text = partial;
			entry->status = false;
			_changes.fire({});
		}
	}, [=](Answer answer) {
		finished(answer);
	});
}

void Chat::finished(const Answer &answer) {
	const auto text = !answer.error.isEmpty()
		? answer.error
		: !answer.turn.content.isEmpty()
		? answer.turn.content
		: Text(u"Готово."_q, u"Done."_q);
	if (const auto entry = busyEntry()) {
		entry->text = text;
		entry->status = false;
	} else {
		add(text, false);
	}
	_busyId = 0;
	save();
	_changes.fire({});
}

void Chat::confirm(
		const QString &title,
		const QString &text,
		Fn<void(bool)> done) {
	dropStatus();
	add(Text(
		u"Отправить в «%1»:\n\n%2\n\nОтветьте «да», чтобы отправить, или "
			"напишите, что изменить."_q,
		u"Send to «%1»:\n\n%2\n\nAnswer «yes» to send it, or say what to "
			"change."_q).arg(title, text), false);
	_pendingConfirmation = std::move(done);
	save();
	_changes.fire({});
}

TextWithEntities ParseMarkdown(const QString &text) {
	auto result = TextWithEntities();
	auto from = 0;
	while (from < text.size()) {
		const auto bold = text.indexOf(u"**"_q, from);
		const auto code = text.indexOf('`', from);
		const auto isBold = (bold >= 0) && (code < 0 || bold <= code);
		const auto open = isBold ? bold : code;
		if (open < 0) {
			break;
		}
		const auto marker = isBold ? u"**"_q : u"`"_q;
		const auto inner = open + marker.size();
		const auto close = text.indexOf(marker, inner);
		if (close <= inner) {
			break;
		}
		result.text.append(text.mid(from, open - from));
		const auto offset = int(result.text.size());
		result.text.append(text.mid(inner, close - inner));
		result.entities.push_back(EntityInText(
			isBold ? EntityType::Bold : EntityType::Code,
			offset,
			int(close - inner)));
		from = close + marker.size();
	}
	result.text.append(text.mid(from));
	return result;
}

} // namespace RealGram::Ai
