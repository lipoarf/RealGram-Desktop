/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_agent.h"

#include "apiwrap.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "realgram/ai/ai_actions.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_digest.h"
#include "realgram/ai/ai_memory.h"
#include "realgram/ai/ai_text.h"

namespace RealGram::Ai {
namespace {

constexpr auto kFoundChats = 20;
constexpr auto kLastMessageLimit = 120;
constexpr auto kDigestHours = 24;
constexpr auto kMaxDigestHours = 72;

[[nodiscard]] QString UnknownChat() {
	return u"Unknown chat_id. Look the chat up with list_chats or "
		"find_chat."_q;
}

// Models give numbers as text and text as numbers now and then.
[[nodiscard]] QString StringArgument(
		const QJsonObject &arguments,
		const QString &name) {
	const auto value = arguments.value(name);
	return (value.isDouble()
		? QString::number(value.toInteger())
		: value.toString()).trimmed();
}

[[nodiscard]] std::optional<int> IntArgument(
		const QJsonObject &arguments,
		const QString &name) {
	auto ok = false;
	auto text = StringArgument(arguments, name);
	if (text.startsWith('#')) {
		text = text.mid(1);
	}
	const auto result = text.toInt(&ok);
	return ok ? std::make_optional(result) : std::nullopt;
}

[[nodiscard]] int LimitArgument(
		const QJsonObject &arguments,
		const QString &name,
		int byDefault,
		int max) {
	return std::clamp(
		IntArgument(arguments, name).value_or(byDefault),
		1,
		max);
}

[[nodiscard]] bool BoolArgument(
		const QJsonObject &arguments,
		const QString &name) {
	const auto value = arguments.value(name);
	return value.isString()
		? !value.toString().compare(u"true"_q, Qt::CaseInsensitive)
		: value.toBool();
}

[[nodiscard]] ToolParameter Text(
		const QString &name,
		const QString &description) {
	return { name, u"string"_q, description };
}

[[nodiscard]] ToolParameter Number(
		const QString &name,
		const QString &description) {
	return { name, u"integer"_q, description };
}

[[nodiscard]] ToolParameter Flag(
		const QString &name,
		const QString &description) {
	return { name, u"boolean"_q, description };
}

[[nodiscard]] std::vector<Tool> PrepareTools() {
	const auto chat = Text(u"chat_id"_q, u"The chat."_q);
	const auto since = Text(
		u"from_date"_q,
		u"Not before this day, 'yyyy-MM-dd'."_q);
	const auto till = Text(
		u"to_date"_q,
		u"Not after this day, 'yyyy-MM-dd'."_q);
	auto result = std::vector<Tool>();
	result.push_back({
		.name = u"list_chats"_q,
		.description = u"The user's recent chats, newest first: chat_id, "
			"title, type, unread count, last message."_q,
		.parameters = {
			Number(
				u"limit"_q,
				u"How many chats (default 30, at most 100)."_q),
		},
	});
	result.push_back({
		.name = u"find_chat"_q,
		.description = u"Find chats, contacts and people the account knows "
			"by name or username."_q,
		.parameters = {
			Text(
				u"query"_q,
				u"A name, part of a name or a username."_q),
		},
		.required = { u"query"_q },
	});
	result.push_back({
		.name = u"resolve_username"_q,
		.description = u"Find any public user, bot, group or channel by its "
			"@username."_q,
		.parameters = {
			Text(u"username"_q, u"The username, with or without @."_q),
		},
		.required = { u"username"_q },
	});
	result.push_back({
		.name = u"read_chat"_q,
		.description = u"A chat's messages, oldest first, as lines '#id "
			"[date] author: text': the last ones, or with before_id the ones "
			"just before that message (call again with the oldest id you got "
			"to go further back, as far as the chat goes)."_q,
		.parameters = {
			chat,
			Number(
				u"limit"_q,
				u"How many messages (default 200, at most 1000)."_q),
			Number(
				u"before_id"_q,
				u"Only messages older than this message id."_q),
		},
		.required = { u"chat_id"_q },
	});
	result.push_back({
		.name = u"search_chat"_q,
		.description = u"Search one chat's whole history on the server: "
			"messages containing the words, or every message of a sender or "
			"of a date range when query is empty. Newest hits, given oldest "
			"first."_q,
		.parameters = {
			chat,
			Text(
				u"query"_q,
				u"Words to find (may be empty with from_me, from_chat_id or "
					"dates)."_q),
			Flag(u"from_me"_q, u"Only the user's own messages."_q),
			Text(
				u"from_chat_id"_q,
				u"Only messages of this member (a user's chat_id)."_q),
			since,
			till,
			Number(
				u"limit"_q,
				u"How many hits (default 50, at most 500)."_q),
		},
		.required = { u"chat_id"_q },
	});
	result.push_back({
		.name = u"search_all"_q,
		.description = u"Search messages in all of the user's chats on the "
			"server. Each hit names its chat_id and chat."_q,
		.parameters = {
			Text(u"query"_q, u"Words to find."_q),
			since,
			till,
			Number(
				u"limit"_q,
				u"How many hits (default 40, at most 300)."_q),
		},
		.required = { u"query"_q },
	});
	result.push_back({
		.name = u"read_around"_q,
		.description = u"The messages around one message of a chat (before "
			"and after it), for the context of a search hit."_q,
		.parameters = {
			chat,
			Number(
				u"message_id"_q,
				u"The message's id (the number after #)."_q),
			Number(
				u"count"_q,
				u"How many messages in all (default 30, at most 100)."_q),
		},
		.required = { u"chat_id"_q, u"message_id"_q },
	});
	result.push_back({
		.name = u"deleted_messages"_q,
		.description = u"The messages others deleted in a chat that RealGram "
			"kept, oldest first. read_chat shows them too, among the "
			"rest."_q,
		.parameters = {
			chat,
			Number(
				u"limit"_q,
				u"How many of the newest, 1-300, 50 by default."_q),
		},
		.required = { u"chat_id"_q },
	});
	result.push_back({
		.name = u"listen"_q,
		.description = u"Listen to voice or round video messages marked 'not "
			"heard': gives what was said in them. Takes a while; only when "
			"their content matters."_q,
		.parameters = {
			chat,
			Text(
				u"message_ids"_q,
				u"The messages' ids, separated by commas, at most 10."_q),
		},
		.required = { u"chat_id"_q, u"message_ids"_q },
	});
	result.push_back({
		.name = u"get_chat_info"_q,
		.description = u"A chat's title, type, username and whether it is "
			"muted."_q,
		.parameters = { chat },
		.required = { u"chat_id"_q },
	});
	result.push_back({
		.name = u"send_message"_q,
		.description = u"Send a text message to a chat from the user's "
			"account, optionally as a reply to one of its messages."_q,
		.parameters = {
			chat,
			Text(
				u"text"_q,
				u"The message, exactly as it should be sent."_q),
			Number(
				u"reply_to"_q,
				u"The id of the message to reply to (optional)."_q),
		},
		.required = { u"chat_id"_q, u"text"_q },
	});
	result.push_back({
		.name = u"remember"_q,
		.description = u"Save a note to remember from now on: about one chat "
			"(give chat_id) or about the user in general (no chat_id). Notes "
			"come back in every later conversation and auto-reply about that "
			"chat."_q,
		.parameters = {
			Text(
				u"note"_q,
				u"One short fact, in the user's language, standing on its "
					"own (who, what, when)."_q),
			Text(
				u"chat_id"_q,
				u"The chat it is about; leave out for a fact about the "
					"user."_q),
		},
		.required = { u"note"_q },
	});
	result.push_back({
		.name = u"forget"_q,
		.description = u"Delete a saved note that is no longer true, by its "
			"number in <memory>."_q,
		.parameters = {
			Number(u"number"_q, u"The note's number."_q),
			Text(
				u"chat_id"_q,
				u"The chat whose note it is; leave out for a note about the "
					"user."_q),
		},
		.required = { u"number"_q },
	});
	result.push_back({
		.name = u"describe_chat"_q,
		.description = u"Replace the description of a chat: who the other "
			"person is, who the user is to them, how they talk, facts about "
			"both, what is going on."_q,
		.parameters = {
			chat,
			Text(
				u"text"_q,
				u"The whole new description, in the user's language, at most "
					"1200 characters; an empty text deletes it."_q),
		},
		.required = { u"chat_id"_q, u"text"_q },
	});
	result.push_back({
		.name = u"search_memory"_q,
		.description = u"Search what you remember in all chats and about the "
			"user: notes and chat descriptions."_q,
		.parameters = {
			Text(
				u"query"_q,
				u"Words to look for; leave out for everything."_q),
		},
	});
	result.push_back({
		.name = u"day_digest"_q,
		.description = u"The new messages of the user's chats in the last "
			"hours, chat by chat, in one call, and who is waiting for the "
			"user's answer."_q,
		.parameters = {
			Number(
				u"hours"_q,
				u"How many hours back (default 24, at most 72)."_q),
		},
	});
	result.push_back({
		.name = u"set_auto_reply"_q,
		.description = u"Turn the AI's automatic replies on or off for a "
			"private chat: while on, RealGram answers new messages there by "
			"itself."_q,
		.parameters = {
			Text(u"chat_id"_q, u"The private chat."_q),
			Flag(u"enabled"_q, u"On or off."_q),
		},
		.required = { u"chat_id"_q, u"enabled"_q },
	});
	return result;
}

} // namespace

const std::vector<Tool> &Agent::Tools() {
	static const auto result = PrepareTools();
	return result;
}

PeerData *Agent::chat(const QJsonObject &arguments) const {
	return FindChat(_session, StringArgument(arguments, u"chat_id"_q));
}

void Agent::run(const ToolCall &call, Done done) {
	using Method = void (Agent::*)(const QJsonObject &, Done);
	static const auto methods = std::map<QString, Method>{
		{ u"list_chats"_q, &Agent::listChats },
		{ u"find_chat"_q, &Agent::findChat },
		{ u"resolve_username"_q, &Agent::resolveUsername },
		{ u"read_chat"_q, &Agent::readChat },
		{ u"search_chat"_q, &Agent::searchChat },
		{ u"search_all"_q, &Agent::searchAll },
		{ u"read_around"_q, &Agent::readAround },
		{ u"deleted_messages"_q, &Agent::deletedMessages },
		{ u"listen"_q, &Agent::listen },
		{ u"get_chat_info"_q, &Agent::chatInfo },
		{ u"send_message"_q, &Agent::sendMessage },
		{ u"remember"_q, &Agent::remember },
		{ u"forget"_q, &Agent::forget },
		{ u"describe_chat"_q, &Agent::describeChat },
		{ u"search_memory"_q, &Agent::searchMemory },
		{ u"day_digest"_q, &Agent::dayDigest },
		{ u"set_auto_reply"_q, &Agent::setAutoReply },
	};
	const auto i = methods.find(call.name);
	if (i != end(methods)) {
		const auto method = i->second;
		(this->*method)(call.parsed(), std::move(done));
	} else {
		done(u"Unknown tool %1."_q.arg(call.name));
	}
}

void Agent::listChats(const QJsonObject &arguments, Done done) {
	say(u"Смотрю список чатов"_q, u"Looking at the chats"_q);
	const auto limit = LimitArgument(arguments, u"limit"_q, 30, 100);
	auto chats = std::vector<not_null<History*>>();
	for (const auto &row : _session->data().chatsList()->indexed()->all()) {
		if (const auto history = row->history()) {
			chats.push_back(history);
		}
	}
	ranges::sort(chats, [](not_null<History*> a, not_null<History*> b) {
		return a->chatListTimeId() > b->chatListTimeId();
	});
	auto lines = QStringList();
	for (const auto &history : chats) {
		if (lines.size() >= limit) {
			break;
		}
		auto line = ChatLine(history->peer);
		if (const auto unread = history->unreadCount(); unread > 0) {
			line += u" | unread %1"_q.arg(unread);
		}
		if (history->muted()) {
			line += u" | muted"_q;
		}
		if (const auto item = history->lastMessage()) {
			line += u" | last: "_q
				+ (item->out() ? u"me: "_q : QString())
				+ MakeMessage(item).text.replace('\n', ' ').left(
					kLastMessageLimit);
		}
		lines.push_back(line);
	}
	done(lines.isEmpty() ? u"No chats."_q : lines.join('\n'));
}

void Agent::findChat(const QJsonObject &arguments, Done done) {
	const auto query = StringArgument(arguments, u"query"_q);
	if (query.isEmpty()) {
		done(u"Give a name to look for."_q);
		return;
	}
	say(u"Ищу «%1»"_q.arg(query), u"Searching «%1»"_q.arg(query));
	const auto found = std::make_shared<std::vector<not_null<PeerData*>>>();
	const auto add = [=](not_null<PeerData*> peer) {
		if (found->size() < kFoundChats && !ranges::contains(*found, peer)) {
			found->push_back(peer);
		}
	};
	const auto name = query.startsWith('@') ? query.mid(1) : query;
	const auto check = [&](not_null<Dialogs::IndexedList*> list) {
		for (const auto &row : list->all()) {
			const auto history = row->history();
			if (!history) {
				continue;
			}
			const auto peer = history->peer;
			if (peer->name().contains(name, Qt::CaseInsensitive)
				|| peer->username().contains(name, Qt::CaseInsensitive)) {
				add(peer);
			}
		}
	};
	const auto session = _session;
	check(session->data().chatsList()->indexed());
	check(session->data().contactsNoChatsList());
	const auto finish = [=] {
		auto lines = QStringList();
		for (const auto &peer : *found) {
			lines.push_back(ChatLine(peer));
		}
		done(lines.isEmpty()
			? u"Nothing found. Try resolve_username or list_chats."_q
			: lines.join('\n'));
	};
	session->api().request(MTPcontacts_Search(
		MTP_flags(0),
		MTP_string(query),
		MTP_int(kFoundChats)
	)).done([=](const MTPcontacts_Found &result) {
		const auto &data = result.data();
		session->data().processUsers(data.vusers());
		session->data().processChats(data.vchats());
		const auto addAll = [&](const QVector<MTPPeer> &list) {
			for (const auto &id : list) {
				if (const auto peer = session->data().peerLoaded(
						peerFromMTP(id))) {
					add(peer);
				}
			}
		};
		addAll(data.vmy_results().v);
		addAll(data.vresults().v);
		finish();
	}).fail([=] {
		finish();
	}).send();
}

void Agent::resolveUsername(const QJsonObject &arguments, Done done) {
	auto username = StringArgument(arguments, u"username"_q);
	if (username.startsWith('@')) {
		username = username.mid(1);
	}
	say(u"Ищу @%1"_q.arg(username), u"Looking up @%1"_q.arg(username));
	const auto nobody = u"No one has the username @%1."_q.arg(username);
	const auto session = _session;
	session->api().request(MTPcontacts_ResolveUsername(
		MTP_flags(0),
		MTP_string(username),
		MTP_string()
	)).done([=](const MTPcontacts_ResolvedPeer &result) {
		const auto &data = result.data();
		session->data().processUsers(data.vusers());
		session->data().processChats(data.vchats());
		const auto peer = session->data().peerLoaded(
			peerFromMTP(data.vpeer()));
		done(peer ? ChatLine(peer) : nobody);
	}).fail([=] {
		done(nobody);
	}).send();
}

void Agent::readChat(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer) {
		done(UnknownChat());
		return;
	}
	const auto limit = LimitArgument(arguments, u"limit"_q, 200, 1000);
	const auto before = IntArgument(arguments, u"before_id"_q);
	const auto name = peer->name();
	const auto got = [=](Messages messages) {
		if (messages.empty()) {
			done(before
				? u"No older messages: this is the start of the chat."_q
				: u"The chat has no messages."_q);
			return;
		}
		auto text = Transcript(peer, messages);
		if (int(messages.size()) >= limit) {
			text += u"\n(older ones: read_chat with before_id %1)"_q.arg(
				OldestId(messages).bare);
		}
		done(text);
	};
	if (before) {
		say(u"Читаю старые сообщения «%1»"_q.arg(name),
			u"Reading older messages of «%1»"_q.arg(name));
		MessagesBefore(peer, MsgId(*before), limit, got);
	} else {
		say(u"Читаю «%1»"_q.arg(name), u"Reading «%1»"_q.arg(name));
		RecentMessages(peer, limit, got);
	}
}

void Agent::searchChat(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer) {
		done(UnknownChat());
		return;
	}
	auto query = SearchQuery{
		.words = StringArgument(arguments, u"query"_q),
		.from = FindChat(
			_session,
			StringArgument(arguments, u"from_chat_id"_q)),
		.since = ParseDate(
			StringArgument(arguments, u"from_date"_q),
			false),
		.till = ParseDate(StringArgument(arguments, u"to_date"_q), true),
		.limit = LimitArgument(arguments, u"limit"_q, 50, 500),
	};
	if (BoolArgument(arguments, u"from_me"_q)) {
		query.from = _session->user().get();
	}
	if (query.words.isEmpty()
		&& !query.from
		&& !query.since
		&& !query.till) {
		done(u"Give a query, a sender or dates; to read the chat use "
			"read_chat."_q);
		return;
	}
	const auto name = peer->name();
	if (query.words.isEmpty()) {
		say(u"Ищу в «%1»"_q.arg(name), u"Searching «%1»"_q.arg(name));
	} else {
		say(u"Ищу «%1» в «%2»"_q.arg(query.words, name),
			u"Searching «%1» in «%2»"_q.arg(query.words, name));
	}
	SearchChat(peer, query, [=](Messages messages) {
		done(messages.empty()
			? u"Nothing found. Try other words (a shorter form of the word) "
				"or no dates."_q
			: (u"%1 found:\n"_q.arg(messages.size())
				+ Transcript(peer, messages)));
	});
}

void Agent::searchAll(const QJsonObject &arguments, Done done) {
	const auto query = SearchQuery{
		.words = StringArgument(arguments, u"query"_q),
		.since = ParseDate(
			StringArgument(arguments, u"from_date"_q),
			false),
		.till = ParseDate(StringArgument(arguments, u"to_date"_q), true),
		.limit = LimitArgument(arguments, u"limit"_q, 40, 300),
	};
	if (query.words.isEmpty()) {
		done(u"Give words to search for."_q);
		return;
	}
	say(u"Ищу «%1» во всех чатах"_q.arg(query.words),
		u"Searching «%1» in all chats"_q.arg(query.words));
	SearchEverywhere(_session, query, [=](Messages messages) {
		done(messages.empty()
			? u"Nothing found."_q
			: (u"%1 found:\n"_q.arg(messages.size())
				+ SearchHits(messages)));
	});
}

void Agent::readAround(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	const auto id = IntArgument(arguments, u"message_id"_q);
	if (!peer || !id) {
		done(peer ? u"Give message_id."_q : UnknownChat());
		return;
	}
	const auto count = LimitArgument(arguments, u"count"_q, 30, 100);
	say(u"Смотрю контекст в «%1»"_q.arg(peer->name()),
		u"Reading around a message in «%1»"_q.arg(peer->name()));
	MessagesAround(peer, MsgId(*id), count, [=](Messages messages) {
		done(messages.empty()
			? u"There are no messages around that one."_q
			: Transcript(peer, messages));
	});
}

void Agent::deletedMessages(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer) {
		done(UnknownChat());
		return;
	}
	say(u"Смотрю удалённые сообщения"_q,
		u"Looking at the deleted messages"_q);
	const auto messages = DeletedMessages(
		peer,
		LimitArgument(arguments, u"limit"_q, 50, 300));
	done(messages.empty()
		? u"RealGram has kept no deleted messages of this chat."_q
		: Transcript(peer, messages));
}

void Agent::listen(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer) {
		done(UnknownChat());
		return;
	}
	auto messages = Messages();
	const auto ids = StringArgument(arguments, u"message_ids"_q).split(
		QRegularExpression(u"\\D+"_q),
		Qt::SkipEmptyParts);
	for (const auto &id : ids.mid(0, 10)) {
		const auto item = peer->owner().message(
			peer->id,
			MsgId(int64(id.toLongLong())));
		if (item) {
			messages.push_back(MakeMessage(item));
		}
	}
	if (messages.empty()) {
		done(u"Those messages are not loaded: read them with read_chat "
			"first."_q);
		return;
	}
	say(u"Слушаю голосовые"_q, u"Listening to voice messages"_q);
	const auto heard = [=](Messages updated) {
		done(Transcript(peer, updated));
	};
	Listen(std::move(messages), 10, 120 * crl::time(1000), heard);
}

void Agent::chatInfo(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer) {
		done(UnknownChat());
		return;
	}
	auto result = ChatLine(peer);
	if (peer->owner().history(peer)->muted()) {
		result += u" | muted"_q;
	}
	if (const auto user = peer->asUser()) {
		if (!user->phone().isEmpty()) {
			result += u" | phone +"_q + user->phone();
		}
		result += AutoReplyEnabled(peer)
			? u" | AI auto-reply on"_q
			: u" | AI auto-reply off"_q;
	}
	done(result);
}

void Agent::sendMessage(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	const auto text = arguments.value(u"text"_q).toString().trimmed();
	const auto replyTo = IntArgument(arguments, u"reply_to"_q).value_or(0);
	if (!peer) {
		done(u"Not sent: unknown chat_id."_q);
		return;
	} else if (text.isEmpty()) {
		done(u"Not sent: the text is empty."_q);
		return;
	}
	const auto name = peer->name();
	const auto alive = this->alive();
	const auto send = [=] {
		say(u"Отправляю в «%1»"_q.arg(name), u"Sending to «%1»"_q.arg(name));
		SendText(peer, text, MsgId(replyTo));
		done(u"Sent to %1."_q.arg(name));
	};
	if (!CurrentConfig().confirmBeforeSending || !_confirm) {
		send();
		return;
	}
	_confirm(name, text, [=](bool confirmed) {
		if (!alive()) {
			return;
		} else if (confirmed) {
			send();
		} else {
			done(u"The user cancelled sending this message."_q);
		}
	});
}

void Agent::remember(const QJsonObject &arguments, Done done) {
	const auto note = StringArgument(arguments, u"note"_q);
	const auto peer = chat(arguments);
	if (note.isEmpty()) {
		done(u"Nothing to remember: the note is empty."_q);
		return;
	} else if (!peer && !StringArgument(
			arguments,
			u"chat_id"_q).isEmpty()) {
		done(UnknownChat());
		return;
	}
	Memory::AddNote(_session, peer ? peer->id : PeerId(), note);
	say(u"Запомнил"_q, u"Remembered"_q);
	done(peer
		? u"Saved about chat_id %1."_q.arg(ChatId(peer->id))
		: u"Saved about the user."_q);
}

void Agent::forget(const QJsonObject &arguments, Done done) {
	const auto number = IntArgument(arguments, u"number"_q);
	const auto peer = chat(arguments);
	if (!number) {
		done(u"Give the note's number."_q);
	} else if (!peer && !StringArgument(
			arguments,
			u"chat_id"_q).isEmpty()) {
		done(UnknownChat());
	} else if (Memory::RemoveNote(
			_session,
			peer ? peer->id : PeerId(),
			*number)) {
		say(u"Забыл заметку"_q, u"Forgot a note"_q);
		done(u"Deleted note %1."_q.arg(*number));
	} else {
		done(u"There is no note %1 there."_q.arg(*number));
	}
}

void Agent::describeChat(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer) {
		done(UnknownChat());
		return;
	}
	Memory::SetDescription(
		_session,
		peer->id,
		arguments.value(u"text"_q).toString().left(2000),
		std::nullopt,
		true);
	say(u"Обновил описание чата"_q, u"Updated the chat's description"_q);
	done(u"Saved the description of chat_id %1."_q.arg(ChatId(peer->id)));
}

void Agent::searchMemory(const QJsonObject &arguments, Done done) {
	say(u"Вспоминаю"_q, u"Looking in my memory"_q);
	done(Memory::Search(_session, StringArgument(arguments, u"query"_q)));
}

void Agent::dayDigest(const QJsonObject &arguments, Done done) {
	say(u"Собираю новое по чатам"_q, u"Gathering what is new"_q);
	const auto hours = LimitArgument(
		arguments,
		u"hours"_q,
		kDigestHours,
		kMaxDigestHours);
	const auto alive = this->alive();
	CollectDigest(_session, hours, [=](QString text) {
		if (alive()) {
			done(text);
		}
	});
}

void Agent::setAutoReply(const QJsonObject &arguments, Done done) {
	const auto peer = chat(arguments);
	if (!peer || !CanAutoReply(peer)) {
		done(u"Auto-reply works in private chats only."_q);
		return;
	}
	const auto enabled = BoolArgument(arguments, u"enabled"_q);
	const auto name = peer->name();
	SetAutoReplyEnabled(peer, enabled);
	if (enabled) {
		say(u"Автоответ включён: «%1»"_q.arg(name),
			u"Auto-reply on: «%1»"_q.arg(name));
	} else {
		say(u"Автоответ выключен: «%1»"_q.arg(name),
			u"Auto-reply off: «%1»"_q.arg(name));
	}
	done(u"Auto-reply is %1 for %2."_q.arg(
		enabled ? u"on"_q : u"off"_q,
		name));
}

} // namespace RealGram::Ai
