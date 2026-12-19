/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_messages.h"

#include "api/api_transcribes.h"
#include "apiwrap.h"
#include "ayu/data/messages_storage.h"
#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_document.h"
#include "data/data_media_types.h"
#include "data/data_message_reaction_id.h"
#include "data/data_peer.h"
#include "data/data_search_controller.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"
#include "speech/speech_settings.h"
#include "speech/speech_transcriber.h"

#include <QtCore/QJsonObject>

namespace RealGram::Ai {
namespace {

constexpr auto kPageSize = 100;
constexpr auto kMaxPages = 60;
constexpr auto kKeptVersions = 3;
constexpr auto kDeletedLimit = 500;
constexpr auto kListenAmong = 20;
constexpr auto kServerCheckEach = crl::time(300);
constexpr auto kHeardLimit = 300;

using FailedKey = std::pair<uint64, FullMsgId>;

[[nodiscard]] base::flat_set<FailedKey> &FailedToHear() {
	static auto result = base::flat_set<FailedKey>();
	return result;
}

[[nodiscard]] FailedKey FailedKeyFor(
		not_null<PeerData*> chat,
		MsgId id) {
	return { chat->session().uniqueId(), FullMsgId(chat->id, id) };
}

[[nodiscard]] QString HeardKey(not_null<PeerData*> chat) {
	return u"ai.heard.%1.%2"_q.arg(
		AccountId(&chat->session()),
		ChatId(chat->id));
}

[[nodiscard]] QString HeardText(not_null<PeerData*> chat, MsgId id) {
	return Storage::Read(HeardKey(chat)).toObject().value(
		QString::number(id.bare)).toString();
}

void SaveHeardText(
		not_null<PeerData*> chat,
		MsgId id,
		const QString &text) {
	auto data = Storage::Read(HeardKey(chat)).toObject();
	while (data.size() >= kHeardLimit) {
		data.erase(data.begin());
	}
	data.insert(QString::number(id.bare), text);
	Storage::Write(HeardKey(chat), data);
}

[[nodiscard]] DocumentData *VoiceDocument(not_null<HistoryItem*> item) {
	const auto media = item->media();
	const auto document = media ? media->document() : nullptr;
	return (document
		&& (document->isVoiceMessage() || document->isVideoMessage()))
		? document
		: nullptr;
}

[[nodiscard]] QString SpokenText(not_null<HistoryItem*> item) {
	const auto chat = item->history()->peer;
	const auto &entry = chat->session().api().transcribes().entry(item);
	if (!entry.pending && !entry.failed && !entry.result.isEmpty()) {
		return entry.result.trimmed();
	}
	return HeardText(chat, item->id);
}

[[nodiscard]] QString ShownText(not_null<HistoryItem*> item) {
	if (const auto document = VoiceDocument(item)) {
		const auto seconds = int(document->duration() / 1000);
		const auto label = u"(%1 %2:%3"_q.arg(
			document->isVoiceMessage()
				? u"voice message"_q
				: u"round video message"_q
		).arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
		const auto spoken = SpokenText(item);
		return spoken.isEmpty()
			? (label + u", not heard)"_q)
			: (label + u") "_q + spoken);
	} else if (const auto media = item->media()
		; media && !item->isService()) {
		const auto text = media->notificationText().text;
		if (!text.isEmpty()) {
			return text;
		}
	}
	const auto &own = item->originalText().text;
	return own.isEmpty() ? item->notificationText().text : own;
}

[[nodiscard]] QString PeerName(PeerData *peer) {
	return peer ? peer->name() : QString();
}

[[nodiscard]] bool InChat(const Message &message) {
	return IsServerMsgId(message.id) && !message.deletedAt;
}

void SortUnique(Messages &messages) {
	ranges::stable_sort(messages, [](const Message &a, const Message &b) {
		return (a.id != b.id) ? (a.id < b.id) : (a.deletedAt > b.deletedAt);
	});
	messages.erase(
		std::unique(
			begin(messages),
			end(messages),
			[](const Message &a, const Message &b) { return a.id == b.id; }),
		end(messages));
}

[[nodiscard]] Messages WithDeleted(
		not_null<PeerData*> chat,
		Messages messages,
		bool toNewest) {
	const auto from = messages.empty() ? TimeId() : messages.front().date;
	const auto till = messages.empty() ? TimeId() : messages.back().date;
	for (auto &deleted : DeletedMessages(chat, kDeletedLimit)) {
		if (deleted.date >= from && (toNewest || deleted.date <= till)) {
			messages.push_back(std::move(deleted));
		}
	}
	SortUnique(messages);
	return messages;
}

[[nodiscard]] Messages Collect(
		not_null<PeerData*> chat,
		const std::vector<MsgId> &ids) {
	auto result = Messages();
	result.reserve(ids.size());
	for (const auto id : ids) {
		if (const auto item = chat->owner().message(chat, id)) {
			if (!item->isDeleted()) {
				result.push_back(MakeMessage(item));
			}
		}
	}
	return result;
}

struct Pages {
	Messages collected;
	MsgId offset = 0;
	int limit = 0;
	int left = 0;
	Fn<void(Messages)> done;
};

void FinishPages(const std::shared_ptr<Pages> &pages) {
	SortUnique(pages->collected);
	if (int(pages->collected.size()) > pages->limit) {
		pages->collected.erase(
			begin(pages->collected),
			end(pages->collected) - pages->limit);
	}
	if (const auto done = base::take(pages->done)) {
		done(std::move(pages->collected));
	}
}

void RequestPages(
		not_null<PeerData*> chat,
		std::shared_ptr<Pages> pages,
		Fn<void(MsgId, int, Fn<void(const MTPmessages_Messages*)>)> send) {
	const auto count = std::min(
		pages->limit - int(pages->collected.size()),
		kPageSize);
	send(pages->offset, count, [=](const MTPmessages_Messages *result) {
		if (!result) {
			FinishPages(pages);
			return;
		}
		const auto parsed = Api::ParseHistoryResult(
			chat,
			pages->offset,
			Data::LoadDirection::Before,
			*result);
		auto oldest = pages->offset;
		for (const auto id : parsed.messageIds) {
			if (!oldest || id < oldest) {
				oldest = id;
			}
		}
		const auto moved = (oldest != pages->offset);
		for (auto &message : Collect(chat, parsed.messageIds)) {
			pages->collected.push_back(std::move(message));
		}
		pages->offset = oldest;
		if (parsed.messageIds.empty()
			|| !moved
			|| --pages->left <= 0
			|| int(pages->collected.size()) >= pages->limit) {
			FinishPages(pages);
		} else {
			RequestPages(chat, pages, send);
		}
	});
}

void RequestHistory(
		not_null<PeerData*> chat,
		MsgId before,
		int limit,
		Fn<void(Messages)> done) {
	const auto pages = std::make_shared<Pages>(Pages{
		.offset = before,
		.limit = limit,
		.left = std::min(kMaxPages, limit / kPageSize + 2),
		.done = std::move(done),
	});
	RequestPages(chat, pages, [=](
			MsgId offset,
			int count,
			Fn<void(const MTPmessages_Messages*)> got) {
		chat->session().api().request(MTPmessages_GetHistory(
			chat->input(),
			MTP_int(offset),
			MTP_int(0), // offset_date
			MTP_int(0), // add_offset
			MTP_int(count),
			MTP_int(0), // max_id
			MTP_int(0), // min_id
			MTP_long(0) // hash
		)).done([=](const MTPmessages_Messages &result) {
			got(&result);
		}).fail([=] {
			got(nullptr);
		}).send();
	});
}

struct GlobalPages {
	Messages collected;
	int32 offsetRate = 0;
	FullMsgId offset;
	int left = 0;
	Fn<void(Messages)> done;
};

void FinishGlobal(const std::shared_ptr<GlobalPages> &pages) {
	ranges::stable_sort(pages->collected, ranges::less(), &Message::date);
	if (const auto done = base::take(pages->done)) {
		done(std::move(pages->collected));
	}
}

void RequestGlobal(
		not_null<Main::Session*> session,
		SearchQuery query,
		std::shared_ptr<GlobalPages> pages) {
	const auto offsetPeer = pages->offset
		? session->data().peerLoaded(pages->offset.peer)
		: nullptr;
	session->api().request(MTPmessages_SearchGlobal(
		MTP_flags(0),
		MTP_int(0), // folder_id
		MTPInputChannel(),
		MTP_string(query.words),
		MTP_inputMessagesFilterEmpty(),
		MTP_int(query.since),
		MTP_int(query.till),
		MTP_int(pages->offsetRate),
		offsetPeer ? offsetPeer->input() : MTP_inputPeerEmpty(),
		MTP_int(pages->offset.msg),
		MTP_int(kPageSize)
	)).done([=](const MTPmessages_Messages &result) {
		auto received = 0;
		auto nextRate = 0;
		result.match([](const MTPDmessages_messagesNotModified &) {
		}, [&](const auto &data) {
			auto &owner = session->data();
			owner.processUsers(data.vusers());
			owner.processChats(data.vchats());
			for (const auto &message : data.vmessages().v) {
				const auto item = owner.addNewMessage(
					message,
					MessageFlags(),
					NewMessageType::Existing);
				if (item) {
					++received;
					pages->offset = item->fullId();
					if (int(pages->collected.size()) < query.limit) {
						pages->collected.push_back(MakeMessage(item));
					}
				}
			}
		});
		result.match([&](const MTPDmessages_messagesSlice &data) {
			nextRate = data.vnext_rate().value_or_empty();
		}, [](const auto &) {});
		pages->offsetRate = nextRate;
		if (!received
			|| !nextRate
			|| --pages->left <= 0
			|| int(pages->collected.size()) >= query.limit) {
			FinishGlobal(pages);
		} else {
			RequestGlobal(session, query, pages);
		}
	}).fail([=] {
		FinishGlobal(pages);
	}).send();
}

[[nodiscard]] ReplyInfo MakeReply(
		not_null<HistoryItem*> item,
		not_null<const HistoryMessageReply*> reply) {
	const auto chat = item->history()->peer;
	const auto &fields = reply->fields();
	auto result = ReplyInfo{
		.id = fields.messageId,
		.quote = (fields.manualQuote || fields.externalPeerId)
			? fields.quote.text
			: QString(),
		.external = (fields.externalPeerId
			&& fields.externalPeerId != chat->id)
			|| !fields.messageId,
	};
	if (result.external) {
		const auto sender = fields.externalSenderId
			? chat->owner().peerLoaded(fields.externalSenderId)
			: nullptr;
		result.externalAuthor = sender
			? sender->name()
			: fields.externalSenderName;
	} else if (const auto to = chat->owner().message(chat, result.id)) {
		result.known = true;
		result.out = to->out();
		result.author = to->from();
		result.text = ShownText(to);
		result.deleted = to->isDeleted();
	}
	return result;
}

[[nodiscard]] bool ServerMayTranscribe(not_null<HistoryItem*> item) {
	const auto session = &item->history()->session();
	auto &transcribes = session->api().transcribes();
	if (transcribes.onDevice(item)) {
		return false;
	} else if (session->premium() || transcribes.freeFor(item)) {
		return true;
	}
	const auto document = VoiceDocument(item);
	return transcribes.trialsSupport()
		&& transcribes.trialsCount() > 0
		&& transcribes.trialsRefreshAt() <= base::unixtime::now()
		&& document
		&& document->duration() <= transcribes.trialsMaxLengthMs();
}

} // namespace

Message MakeMessage(not_null<HistoryItem*> item) {
	const auto chat = item->history()->peer;
	auto result = Message{
		.chat = chat,
		.author = item->from(),
		.id = item->id,
		.date = item->date(),
		.text = ShownText(item),
		.ownText = item->originalText().text,
		.views = std::max(item->viewsCount(), 0),
		.out = item->out(),
		.pinned = item->isPinned(),
	};
	for (const auto &reaction : item->reactions()) {
		result.reactions += reaction.count;
	}
	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		auto versions = AyuMessages::getEditedMessages(
			item,
			0,
			0,
			kKeptVersions);
		for (const auto &version : versions | ranges::views::reverse) {
			result.earlierTexts.push_back(
				QString::fromStdString(version.text));
		}
		result.edited = !result.earlierTexts.empty()
			|| !item->hideEditedBadge();
		result.editedAt = edited->date;
	}
	if (const auto reply = item->Get<HistoryMessageReply>()) {
		if (!reply->storyId()
			&& (reply->messageId() || reply->external())
			&& !(reply->topicPost()
				&& reply->messageId() == reply->topMessageId())) {
			result.reply = MakeReply(item, reply);
		}
	}
	if (item->Has<HistoryMessageForwarded>()) {
		const auto hidden = item->originalHiddenSenderInfo();
		result.forward = ForwardInfo{
			.from = (hidden
				? hidden->name
				: PeerName(item->originalSender())),
			.date = item->originalDate(),
		};
	}
	result.unheard = item->isRegular()
		&& VoiceDocument(item)
		&& SpokenText(item).isEmpty()
		&& !FailedToHear().contains(FailedKeyFor(chat, item->id));
	return result;
}

void RecentMessages(
		not_null<PeerData*> chat,
		int limit,
		Fn<void(Messages)> done) {
	RequestHistory(chat, 0, limit, [=](Messages messages) {
		done(WithDeleted(chat, std::move(messages), true));
	});
}

void MessagesBefore(
		not_null<PeerData*> chat,
		MsgId before,
		int limit,
		Fn<void(Messages)> done) {
	RequestHistory(chat, before, limit, [=](Messages messages) {
		done(messages.empty()
			? std::move(messages)
			: WithDeleted(chat, std::move(messages), false));
	});
}

void MessagesAround(
		not_null<PeerData*> chat,
		MsgId id,
		int count,
		Fn<void(Messages)> done) {
	const auto finish = [=](Messages messages) {
		SortUnique(messages);
		done(messages.empty()
			? std::move(messages)
			: WithDeleted(chat, std::move(messages), false));
	};
	chat->session().api().request(MTPmessages_GetHistory(
		chat->input(),
		MTP_int(id),
		MTP_int(0), // offset_date
		MTP_int(-count / 2),
		MTP_int(std::min(count, kPageSize)),
		MTP_int(0), // max_id
		MTP_int(0), // min_id
		MTP_long(0) // hash
	)).done([=](const MTPmessages_Messages &result) {
		finish(Collect(chat, Api::ParseHistoryResult(
			chat,
			id,
			Data::LoadDirection::Around,
			result).messageIds));
	}).fail([=] {
		finish({});
	}).send();
}

void SearchChat(
		not_null<PeerData*> chat,
		const SearchQuery &query,
		Fn<void(Messages)> done) {
	const auto pages = std::make_shared<Pages>(Pages{
		.limit = query.limit,
		.left = std::min(kMaxPages, query.limit / kPageSize + 2),
		.done = std::move(done),
	});
	RequestPages(chat, pages, [=](
			MsgId offset,
			int count,
			Fn<void(const MTPmessages_Messages*)> got) {
		using Flag = MTPmessages_Search::Flag;
		chat->session().api().request(MTPmessages_Search(
			MTP_flags(query.from ? Flag::f_from_id : Flag()),
			chat->input(),
			MTP_string(query.words),
			(query.from ? query.from->input() : MTP_inputPeerEmpty()),
			MTPInputPeer(), // saved_peer_id
			MTPVector<MTPReaction>(), // saved_reaction
			MTP_int(0), // top_msg_id
			MTP_inputMessagesFilterEmpty(),
			MTP_int(query.since),
			MTP_int(query.till),
			MTP_int(offset),
			MTP_int(0), // add_offset
			MTP_int(count),
			MTP_int(0), // max_id
			MTP_int(0), // min_id
			MTP_long(0) // hash
		)).done([=](const MTPmessages_Messages &result) {
			got(&result);
		}).fail([=] {
			got(nullptr);
		}).send();
	});
}

void SearchEverywhere(
		not_null<Main::Session*> session,
		const SearchQuery &query,
		Fn<void(Messages)> done) {
	RequestGlobal(session, query, std::make_shared<GlobalPages>(GlobalPages{
		.left = query.limit / kPageSize + 2,
		.done = std::move(done),
	}));
}

Messages DeletedMessages(not_null<PeerData*> chat, int limit) {
	const auto session = &chat->session();
	const auto self = static_cast<PeerData*>(session->user().get());
	const auto author = [&](ID bare) -> PeerData* {
		const auto &owner = session->data();
		if (BareId(bare) == session->userId().bare) {
			return self;
		} else if (chat->isUser() || chat->isBroadcast()) {
			return chat.get();
		} else if (const auto user = owner.userLoaded(UserId(BareId(bare)))) {
			return user;
		}
		return owner.channelLoaded(ChannelId(BareId(bare)));
	};
	auto result = Messages();
	for (const auto &stored : AyuMessages::getDeletedMessages(
			chat,
			0,
			0,
			0,
			limit)) {
		const auto text = QString::fromStdString(stored.text);
		const auto from = author(stored.fromId);
		result.push_back({
			.chat = chat,
			.author = from,
			.id = MsgId(stored.messageId),
			.date = stored.date,
			.deletedAt = std::max(stored.entityCreateDate, 1),
			.text = text,
			.ownText = text,
			.out = (from == self),
		});
	}
	SortUnique(result);
	return result;
}

Listener::Listener(
	not_null<PeerData*> chat,
	std::vector<MsgId> ids,
	crl::time wait,
	Fn<void()> done)
: _chat(chat)
, _ids(std::move(ids))
, _done(std::move(done))
, _serverTimer([=] { checkServer(); })
, _waitTimer([=] { finish(); }) {
	_waitTimer.callOnce(wait);
	crl::on_main(this, [=] { next(); });
}

Listener::~Listener() = default;

void Listener::next() {
	if (_ids.empty()) {
		finish();
		return;
	}
	_current = _ids.front();
	_ids.erase(begin(_ids));
	_text = QString();
	const auto item = _chat->owner().message(_chat, _current);
	if (!item || !VoiceDocument(item)) {
		next();
	} else if (VoiceDocument(item)->isVoiceMessage()) {
		listenLocally(item);
	} else {
		listenOnServer(item);
	}
}

void Listener::listenLocally(not_null<HistoryItem*> item) {
	using Result = Speech::TranscriptionResult;
	_transcriber = std::make_unique<Speech::Transcriber>(
		VoiceDocument(item),
		item->fullId(),
		[=](std::vector<Speech::Transcriber::Unit> units) {
			for (const auto &unit : units) {
				if (!_text.isEmpty() && !unit.join) {
					_text.append(' ');
				}
				_text.append(unit.text);
			}
		},
		crl::guard(this, [=](Result result) {
			crl::on_main(this, [=] {
				_transcriber = nullptr;
				const auto item = _chat->owner().message(_chat, _current);
				if (result == Result::Done && !_text.trimmed().isEmpty()) {
					finishCurrent(_text);
				} else if (item) {
					listenOnServer(item);
				} else {
					finishCurrent(QString());
				}
			});
		}));
	_transcriber->start();
}

void Listener::listenOnServer(not_null<HistoryItem*> item) {
	auto &transcribes = _chat->session().api().transcribes();
	const auto &entry = transcribes.entry(item);
	if (!entry.requestId && !entry.pending && entry.result.isEmpty()) {
		if (entry.failed || !ServerMayTranscribe(item)) {
			finishCurrent(QString());
			return;
		}
		transcribes.toggle(item);
	}
	_serverTimer.callEach(kServerCheckEach);
}

void Listener::checkServer() {
	const auto item = _chat->owner().message(_chat, _current);
	if (!item) {
		finishCurrent(QString());
		return;
	}
	const auto &entry = _chat->session().api().transcribes().entry(item);
	if (entry.requestId || entry.pending) {
		return;
	}
	finishCurrent(entry.failed ? QString() : entry.result);
}

void Listener::finishCurrent(const QString &text) {
	_serverTimer.cancel();
	if (text.trimmed().isEmpty()) {
		FailedToHear().emplace(FailedKeyFor(_chat, _current));
	} else {
		SaveHeardText(_chat, _current, text.trimmed());
	}
	next();
}

void Listener::finish() {
	_waitTimer.cancel();
	_serverTimer.cancel();
	if (const auto onstack = base::take(_done)) {
		onstack();
	}
}

bool HasUnheard(const Messages &messages) {
	const auto skip = std::max(int(messages.size()) - kListenAmong, 0);
	return ranges::any_of(
		messages | ranges::views::drop(skip),
		&Message::unheard);
}

void Listen(
		Messages messages,
		int limit,
		crl::time wait,
		Fn<void(Messages)> done) {
	auto ids = std::vector<MsgId>();
	const auto skip = std::max(int(messages.size()) - kListenAmong, 0);
	for (const auto &message : messages | ranges::views::drop(skip)) {
		if (message.unheard && InChat(message)) {
			ids.push_back(message.id);
		}
	}
	if (ids.empty()) {
		done(std::move(messages));
		return;
	}
	if (int(ids.size()) > limit) {
		ids.erase(begin(ids), end(ids) - limit);
	}
	const auto chat = not_null(messages.front().chat);
	const auto listener = std::make_shared<std::unique_ptr<Listener>>();
	const auto heard = ids;
	*listener = std::make_unique<Listener>(chat, std::move(ids), wait, [=] {
		auto updated = messages;
		for (auto &message : updated) {
			if (message.deletedAt || !ranges::contains(heard, message.id)) {
				continue;
			} else if (const auto item = chat->owner().message(
					chat,
					message.id)) {
				message = MakeMessage(item);
			}
		}
		done(std::move(updated));
		crl::on_main([=] { *listener = nullptr; });
	});
	chat->session().lifetime().add([=] { *listener = nullptr; });
}

TimeId ParseDate(const QString &text, bool endOfDay) {
	const auto trimmed = text.trimmed();
	for (const auto &format : { u"yyyy-MM-dd"_q, u"dd.MM.yyyy"_q }) {
		const auto date = QDate::fromString(trimmed.left(10), format);
		if (date.isValid()) {
			const auto moment = endOfDay
				? date.endOfDay()
				: date.startOfDay();
			return TimeId(moment.toSecsSinceEpoch());
		}
	}
	return 0;
}

} // namespace RealGram::Ai
