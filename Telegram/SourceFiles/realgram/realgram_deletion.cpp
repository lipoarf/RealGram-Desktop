/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_deletion.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "ayu/utils/telegram_helpers.h"
#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "data/data_chat_participant_status.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/view/history_view_element.h"
#include "main/main_session.h"
#include "realgram/realgram_storage.h"

namespace RealGram::DeletionNotice {
namespace {

// One notice for all that is deleted at once. Longer than the iPhone waits,
// so that its notice comes first and is seen here.
constexpr auto kGather = 8 * crl::time(1000);
constexpr auto kNotOftener = 30 * crl::time(1000);
constexpr auto kSameNotice = TimeId(60);
constexpr auto kLookedAt = 10;

struct ChatState {
	bool scheduled = false;
	crl::time sentAt = 0;
};

[[nodiscard]] QString Key(Where where) {
	return (where == Where::Groups)
		? u"deletion.noticeInGroups"_q
		: u"deletion.notice"_q;
}

[[nodiscard]] base::flat_map<not_null<PeerData*>, ChatState> &States() {
	static auto result = base::flat_map<not_null<PeerData*>, ChatState>();
	return result;
}

[[nodiscard]] bool Allowed(not_null<PeerData*> peer) {
	if (const auto user = peer->asUser()) {
		return Enabled(Where::PrivateChats)
			&& !user->isBot()
			&& !user->isSelf()
			&& !user->isServiceUser()
			&& Data::CanSendTexts(peer);
	}
	return (peer->isChat() || peer->isMegagroup())
		&& Enabled(Where::Groups)
		&& Data::CanSendTexts(peer);
}

// The iPhone with the same account may have told the chat already.
[[nodiscard]] bool AlreadyTold(not_null<History*> history) {
	const auto since = base::unixtime::now() - kSameNotice;
	auto looked = 0;
	for (const auto &block : history->blocks | ranges::views::reverse) {
		for (const auto &view : block->messages | ranges::views::reverse) {
			const auto item = view->data();
			if (++looked > kLookedAt || item->date() < since) {
				return false;
			} else if (item->out()
				&& item->originalText().text == NoticeText()) {
				return true;
			}
		}
	}
	return false;
}

void Send(not_null<History*> history) {
	const auto peer = history->peer;
	auto &state = States()[peer];
	state.scheduled = false;
	if (!Allowed(peer) || AlreadyTold(history)) {
		return;
	}
	state.sentAt = crl::now();
	auto action = Api::SendAction(history);
	action.clearDraft = false;
	auto message = Api::MessageToSend(action);
	message.textWithTags.text = NoticeText();
	peer->session().api().sendMessage(std::move(message));
}

void Owe(not_null<History*> history) {
	const auto peer = history->peer;
	if (!Allowed(peer)) {
		return;
	}
	auto &state = States()[peer];
	if (state.scheduled
		|| (state.sentAt && crl::now() < state.sentAt + kNotOftener)) {
		return;
	}
	state.scheduled = true;
	const auto session = &peer->session();
	base::call_delayed(kGather, session, [=] { Send(history); });
	static auto watched = base::flat_set<not_null<Main::Session*>>();
	if (watched.emplace(session).second) {
		session->lifetime().add([=] {
			watched.remove(session);
			auto &states = States();
			for (auto i = begin(states); i != end(states);) {
				if (&i->first->session() == session) {
					i = states.erase(i);
				} else {
					++i;
				}
			}
		});
	}
}

} // namespace

bool Enabled(Where where) {
	return Storage::Read(Key(where)).toBool(false);
}

void SetEnabled(Where where, bool enabled) {
	Storage::Write(Key(where), enabled);
}

QString NoticeText() {
	return u"Удалённое сообщение сохранено через систему RealGram · "
		"разработал Masezev"_q;
}

bool Keep(not_null<HistoryItem*> item) {
	if (!SaveDeletedMessage(item)) {
		return false;
	} else if (!item->out() && !item->isService() && item->isRegular()) {
		Owe(item->history());
	}
	return true;
}

} // namespace RealGram::DeletionNotice
