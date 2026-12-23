/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/ai/ai_digest.h"

#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "data/notify/data_notify_settings.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "main/main_session.h"
#include "realgram/ai/ai_messages.h"
#include "realgram/ai/ai_text.h"
#include "realgram/realgram_text.h"

namespace RealGram::Ai {
namespace {

constexpr auto kMaxChats = 40;
constexpr auto kMaxCharacters = 60'000;
constexpr auto kPersonCharacters = 6000;
constexpr auto kOtherCharacters = 3000;
constexpr auto kPersonMessages = 60;
constexpr auto kOtherMessages = 30;

struct Collecting {
	std::vector<not_null<PeerData*>> chats;
	std::vector<Messages> histories;
	TimeId since = 0;
	int hours = 0;
	int left = 0;
	Fn<void(QString)> done;
};

// People first, then groups, then channels: what does not fit is cut from
// the end.
[[nodiscard]] int Rank(not_null<PeerData*> chat) {
	if (const auto user = chat->asUser()) {
		return user->isBot() ? 3 : 0;
	}
	return chat->isBroadcast() ? 2 : 1;
}

void Finish(const std::shared_ptr<Collecting> &data) {
	auto blocks = QStringList();
	auto waiting = QStringList();
	auto total = 0;
	auto omitted = 0;
	for (auto i = 0; i != int(data->chats.size()); ++i) {
		const auto chat = data->chats[i];
		auto &history = data->histories[i];
		const auto person = !Rank(chat);
		if (person && !history.empty() && !history.back().out) {
			waiting.push_back(u"«%1» (since %2)"_q.arg(
				chat->name(),
				DateTimeText(history.back().date)));
		}
		history.erase(ranges::remove_if(history, [&](const Message &value) {
			return value.date < data->since;
		}), end(history));
		if (history.empty()) {
			continue;
		} else if (total > kMaxCharacters) {
			++omitted;
			continue;
		}
		const auto text = Transcript(
			chat,
			history,
			person ? kPersonCharacters : kOtherCharacters);
		total += int(text.size());
		blocks.push_back(text);
	}
	auto result = u"New messages of the last %1 hours, one block a "
		"chat.\n"_q.arg(data->hours);
	result += waiting.isEmpty()
		? u"No one is waiting for the user's answer.\n"_q
		: (u"The last word is theirs, the user has not answered (tell only "
			"of those where an answer is called for): "_q
			+ waiting.join(u", "_q)
			+ u".\n"_q);
	result += blocks.join('\n');
	if (omitted) {
		result += u"\n(%1 more chats with new messages left out)"_q.arg(
			omitted);
	}
	if (const auto done = base::take(data->done)) {
		done(result);
	}
}

} // namespace

void CollectDigest(
		not_null<Main::Session*> session,
		int hours,
		Fn<void(QString)> done) {
	const auto since = base::unixtime::now() - TimeId(hours) * 60 * 60;
	auto recent = std::vector<not_null<History*>>();
	for (const auto &row : session->data().chatsList()->indexed()->all()) {
		const auto history = row->history();
		if (!history
			|| history->peer->isSelf()
			|| history->chatListTimeId() < since) {
			continue;
		}
		// Muted groups and channels are muted for a reason; a muted person
		// still waits for an answer.
		if (!history->peer->isUser()
			&& session->data().notifySettings().isMuted(history->peer)) {
			continue;
		}
		recent.push_back(history);
	}
	ranges::sort(recent, [](not_null<History*> a, not_null<History*> b) {
		const auto left = Rank(a->peer);
		const auto right = Rank(b->peer);
		return (left != right)
			? (left < right)
			: (a->chatListTimeId() > b->chatListTimeId());
	});
	if (int(recent.size()) > kMaxChats) {
		recent.erase(begin(recent) + kMaxChats, end(recent));
	}
	if (recent.empty()) {
		done(u"Nothing new in the last %1 hours."_q.arg(hours));
		return;
	}
	const auto data = std::make_shared<Collecting>(Collecting{
		.since = since,
		.hours = hours,
		.left = int(recent.size()),
		.done = std::move(done),
	});
	for (const auto &history : recent) {
		data->chats.push_back(history->peer);
	}
	data->histories.resize(recent.size());
	for (auto i = 0; i != int(data->chats.size()); ++i) {
		const auto limit = Rank(data->chats[i])
			? kOtherMessages
			: kPersonMessages;
		RecentMessages(data->chats[i], limit, [=](Messages messages) {
			data->histories[i] = std::move(messages);
			if (!--data->left) {
				Finish(data);
			}
		});
	}
}

QString DigestRequest() {
	return Text(
		u"Сделай сводку за последние сутки: сначала кому и на что мне стоит "
			"ответить, потом важное из личных чатов, потом коротко из групп и "
			"каналов. Без мелочей."_q,
		u"Sum up the last 24 hours: first whom I should answer and about "
			"what, then what matters in private chats, then groups and "
			"channels in brief. No trifles."_q);
}

} // namespace RealGram::Ai
