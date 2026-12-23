/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/recap/recap_counter.h"

#include "base/call_delayed.h"
#include "data/data_session.h"
#include "data/data_types.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_memory.h"
#include "realgram/realgram_storage.h"
#include "settings.h"
#include "ui/emoji_config.h"

#include <QtCore/QDateTime>
#include <QtCore/QJsonDocument>
#include <QtCore/QSaveFile>

namespace RealGram::Recap {
namespace {

constexpr auto kChatsPerPage = 100;
constexpr auto kMessagesPerPage = 100;
constexpr auto kMaxRetries = 3;
constexpr auto kArchive = 1;

// This year, and in January the last.
[[nodiscard]] int CurrentYear() {
	const auto today = QDate::currentDate();
	return today.year() - ((today.month() == 1) ? 1 : 0);
}

[[nodiscard]] TimeId YearStart(int year) {
	return TimeId(QDate(year, 1, 1).startOfDay().toSecsSinceEpoch());
}

[[nodiscard]] bool Suits(not_null<UserData*> user) {
	return !user->isSelf()
		&& !user->isBot()
		&& !user->isServiceUser()
		&& !user->isRepliesChat();
}

void ReadMedia(Message &to, const MTPMessageMedia &media) {
	media.match([](const MTPDmessageMediaEmpty &) {
	}, [](const MTPDmessageMediaWebPage &) {
	}, [&](const MTPDmessageMediaPhoto &) {
		to.kind = Kind::Photo;
	}, [&](const MTPDmessageMediaDocument &data) {
		to.kind = Kind::File;
		const auto document = data.vdocument();
		if (!document || document->type() != mtpc_document) {
			return;
		}
		auto sticker = false;
		auto animated = false;
		for (const auto &attribute
			: document->c_document().vattributes().v) {
			attribute.match([&](const MTPDdocumentAttributeSticker &) {
				sticker = true;
			}, [&](const MTPDdocumentAttributeAnimated &) {
				animated = true;
			}, [&](const MTPDdocumentAttributeVideo &data) {
				to.kind = data.is_round_message()
					? Kind::Round
					: Kind::Video;
				to.duration = int(data.vduration().v);
			}, [&](const MTPDdocumentAttributeAudio &data) {
				if (data.is_voice()) {
					to.kind = Kind::Voice;
					to.duration = data.vduration().v;
				}
			}, [](const auto &) {
			});
		}
		if (sticker) {
			to.kind = Kind::Sticker;
		} else if (animated && to.kind == Kind::Video) {
			to.kind = Kind::Gif;
		}
	}, [&](const auto &) {
		to.kind = Kind::Other;
	});
}

// Of the service messages only calls are something people did together.
[[nodiscard]] std::optional<Message> Read(const MTPMessage &message) {
	return message.match([](const MTPDmessage &data) {
		auto result = Message{
			.date = data.vdate().v,
			.own = data.is_out(),
		};
		if (const auto media = data.vmedia()) {
			ReadMedia(result, *media);
		}
		if (result.own && !data.vfwd_from()) {
			result.text = qs(data.vmessage());
		}
		return std::make_optional(std::move(result));
	}, [](const MTPDmessageService &data) {
		if (data.vaction().type() != mtpc_messageActionPhoneCall) {
			return std::optional<Message>();
		}
		const auto &call = data.vaction().c_messageActionPhoneCall();
		return std::make_optional(Message{
			.date = data.vdate().v,
			.kind = Kind::Call,
			.duration = call.vduration().value_or_empty(),
			.own = data.is_out(),
		});
	}, [](const MTPDmessageEmpty &) {
		return std::optional<Message>();
	});
}

[[nodiscard]] int FindEmojiLength(QStringView text) {
	auto result = 0;
	return Ui::Emoji::Find(text, &result) ? result : 0;
}

} // namespace

Counter::Counter(not_null<Main::Session*> session)
: _session(session)
, _number(CurrentYear())
, _from(YearStart(_number))
, _till(YearStart(_number + 1))
, _api(&session->mtp())
, _tally(_number) {
	const auto saved = Storage::Read(key()).toObject();
	if (!saved.isEmpty()) {
		_year = Year::Parse(saved);
		_state = State{ .phase = Phase::Done };
	}
}

not_null<Counter*> Counter::Of(not_null<Main::Session*> session) {
	static auto counters = base::flat_map<
		not_null<Main::Session*>,
		not_null<Counter*>>();
	const auto i = counters.find(session);
	if (i != end(counters)) {
		return i->second;
	}
	const auto result = session->lifetime().make_state<Counter>(session);
	counters.emplace(session, result);
	session->lifetime().add([=] { counters.remove(session); });
	return result;
}

Counter::State Counter::state() const {
	return _state.current();
}

rpl::producer<Counter::State> Counter::stateValue() const {
	return _state.value();
}

const Year &Counter::year() const {
	return _year;
}

QString Counter::key() const {
	return u"recap.%1.%2"_q.arg(Ai::AccountId(_session)).arg(_number);
}

QString Counter::tallyPath() const {
	return cWorkingDir() + u"tdata/realgram-recap-%1-%2.json"_q.arg(
		Ai::AccountId(_session)).arg(_number);
}

void Counter::start(bool again) {
	const auto phase = _state.current().phase;
	if (phase == Phase::Looking
		|| phase == Phase::Reading
		|| (phase == Phase::Done && !again && _year.total())) {
		return;
	}
	_tally = Tally(_number);
	auto file = QFile(tallyPath());
	if (again) {
		file.remove();
	} else if (file.open(QIODevice::ReadOnly)) {
		_tally = Tally::Parse(
			QJsonDocument::fromJson(file.readAll()).object());
	}
	_pending.clear();
	_messages.clear();
	_readBefore = _total = _tally.total();
	_retries = 0;
	_state = State{ .phase = Phase::Looking };
	requestChats(0, {});
}

void Counter::requestChats(int folder, Offset offset) {
	using Flag = MTPmessages_GetDialogs::Flag;
	_api.request(MTPmessages_GetDialogs(
		// The pinned ones come once, before the first page.
		MTP_flags(Flag::f_folder_id
			| (offset.date ? Flag::f_exclude_pinned : Flag())),
		MTP_int(folder),
		MTP_int(offset.date),
		MTP_int(offset.id),
		offset.peer ? offset.peer->input() : MTP_inputPeerEmpty(),
		MTP_int(kChatsPerPage),
		MTP_long(0)
	)).done([=](const MTPmessages_Dialogs &result) {
		auto next = Offset();
		auto last = true;
		result.match([](const MTPDmessages_dialogsNotModified &) {
		}, [&](const auto &data) {
			auto &owner = _session->data();
			owner.processUsers(data.vusers());
			owner.processChats(data.vchats());
			auto dates = base::flat_map<std::pair<PeerId, MsgId>, TimeId>();
			for (const auto &message : data.vmessages().v) {
				dates.emplace(
					std::pair(
						PeerFromMessage(message),
						IdFromMessage(message)),
					DateFromMessage(message));
			}
			for (const auto &dialog : data.vdialogs().v) {
				if (dialog.type() != mtpc_dialog) {
					continue;
				}
				const auto &fields = dialog.c_dialog();
				const auto id = peerFromMTP(fields.vpeer());
				const auto top = MsgId(fields.vtop_message().v);
				const auto i = dates.find(std::pair(id, top));
				if (i == end(dates) || !i->second) {
					continue;
				}
				const auto date = i->second;
				if (!fields.is_pinned()) {
					next = {
						.date = date,
						.id = top,
						.peer = owner.peerLoaded(id),
					};
				}
				const auto user = peerIsUser(id)
					? owner.userLoaded(peerToUser(id))
					: nullptr;
				if (user
					&& date >= _from
					&& Suits(user)
					&& !_tally.counted(user->id.value)
					&& !ranges::contains(
						_pending,
						not_null(user),
						&Pending::user)) {
					_pending.push_back({ user });
				}
			}
			last = (result.type() == mtpc_messages_dialogs)
				|| data.vdialogs().v.isEmpty()
				|| !next.date
				|| !next.peer
				|| (next.date < _from)
				|| (next.date == offset.date && next.id == offset.id);
		});
		if (!last) {
			requestChats(folder, next);
		} else if (!folder) {
			requestChats(kArchive, {});
		} else {
			requestCount(0);
		}
	}).fail([=] {
		// Somebody without an archive, for one.
		if (!folder) {
			requestChats(kArchive, {});
		} else {
			requestCount(0);
		}
	}).send();
}

// One request at a time: the server slows down whoever asks for many.
void Counter::requestCount(int index) {
	if (index >= int(_pending.size())) {
		_pending.erase(ranges::remove(
			_pending,
			0,
			&Pending::expected), end(_pending));
		ranges::stable_sort(
			_pending,
			ranges::greater(),
			&Pending::expected);
		for (const auto &chat : _pending) {
			_total += chat.expected;
		}
		readNext();
		return;
	}
	_state = State{
		.phase = Phase::Looking,
		.ready = index,
		.total = int(_pending.size()),
	};
	_api.request(MTPmessages_Search(
		MTP_flags(0),
		_pending[index].user->input(),
		MTP_string(),
		MTP_inputPeerEmpty(),
		MTPInputPeer(),
		MTPVector<MTPReaction>(),
		MTP_int(0), // top_msg_id
		MTP_inputMessagesFilterEmpty(),
		MTP_int(_from),
		MTP_int(_till - 1),
		MTP_int(0), // offset_id
		MTP_int(0), // add_offset
		MTP_int(1), // limit
		MTP_int(0), // max_id
		MTP_int(0), // min_id
		MTP_long(0)
	)).done([=](const MTPmessages_Messages &result) {
		_pending[index].expected = result.match([](
				const MTPDmessages_messages &data) {
			return int(data.vmessages().v.size());
		}, [](const auto &data) {
			return data.vcount().v;
		});
		requestCount(index + 1);
	}).fail([=] {
		// A chat the server did not count is still read.
		_pending[index].expected = 1;
		requestCount(index + 1);
	}).send();
}

void Counter::readNext() {
	if (_pending.empty()) {
		finish();
		return;
	}
	_messages.clear();
	_retries = 0;
	requestPage(0);
}

void Counter::requestPage(MsgId offset) {
	const auto read = _readBefore + int(_messages.size());
	_state = State{
		.phase = Phase::Reading,
		.ready = read,
		.total = std::max(_total, read),
	};
	const auto user = _pending.front().user;
	_api.request(MTPmessages_GetHistory(
		user->input(),
		MTP_int(offset),
		MTP_int(offset ? 0 : _till),
		MTP_int(0), // add_offset
		MTP_int(kMessagesPerPage),
		MTP_int(0), // max_id
		MTP_int(0), // min_id
		MTP_long(0)
	)).done([=](const MTPmessages_Messages &result) {
		_retries = 0;
		auto next = MsgId();
		auto reachedStart = false;
		result.match([](const MTPDmessages_messagesNotModified &) {
		}, [&](const auto &data) {
			for (const auto &message : data.vmessages().v) {
				const auto id = IdFromMessage(message);
				next = next ? std::min(next, id) : id;
				auto read = Read(message);
				if (!read) {
					continue;
				} else if (read->date < _from) {
					reachedStart = true;
				} else if (read->date < _till) {
					read->automatic = !read->text.isEmpty()
						&& Ai::Memory::IsAutoReply(
							_session,
							user->id,
							read->text);
					_messages.push_back(std::move(*read));
				}
			}
		});
		if (next && !reachedStart && (!offset || next < offset)) {
			requestPage(next);
		} else {
			chatRead(true);
		}
	}).fail([=] {
		pageFailed(offset);
	}).send();
}

void Counter::pageFailed(MsgId offset) {
	if (++_retries > kMaxRetries) {
		// The server refuses this chat: it is left as read.
		chatRead(false);
		return;
	}
	base::call_delayed(_retries * crl::time(2000), this, [=] {
		requestPage(offset);
	});
}

void Counter::chatRead(bool complete) {
	const auto user = _pending.front().user;
	_pending.erase(begin(_pending));
	auto messages = base::take(_messages);
	ranges::reverse(messages);
	_readBefore += int(messages.size());
	crl::async([
		=,
		tally = base::take(_tally),
		messages = std::move(messages),
		peer = user->id.value,
		name = user->name(),
		path = tallyPath(),
		weak = base::make_weak(this)
	]() mutable {
		tally.add(peer, name, messages, complete, FindEmojiLength);
		auto file = QSaveFile(path);
		if (file.open(QIODevice::WriteOnly)) {
			file.write(QJsonDocument(tally.serialize()).toJson(
				QJsonDocument::Compact));
			file.commit();
		}
		crl::on_main(weak, [=, tally = std::move(tally)]() mutable {
			_tally = std::move(tally);
			readNext();
		});
	});
}

void Counter::finish() {
	_year = _tally.finished();
	if (_year.total()) {
		Storage::Write(key(), _year.serialize());
	}
	QFile::remove(tallyPath());
	_tally = Tally(_number);
	_state = State{ .phase = Phase::Done };
}

} // namespace RealGram::Recap
