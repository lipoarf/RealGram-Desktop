/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_kept.h"

#include "ayu/data/ayu_database.h"
#include "ayu/utils/telegram_helpers.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"

namespace RealGram::Kept {
namespace {

constexpr auto kDeletedLimit = 5000;
constexpr auto kEditedLimit = 3000;
constexpr auto kDay = TimeId(24 * 60 * 60);
constexpr auto kFirstClearingDelay = 60 * crl::time(1000);
constexpr auto kClearingEach = 6 * 60 * 60 * crl::time(1000);

const auto kKeepDaysKey = u"storage.keepDays"_q;

[[nodiscard]] ID AccountOf(not_null<Main::Session*> session) {
	return ID(session->userId().bare & PeerId::kChatTypeMask);
}

[[nodiscard]] PeerData *PeerOf(
		not_null<Main::Session*> session,
		ID dialogId) {
	auto &owner = session->data();
	if (dialogId >= 0) {
		return owner.userLoaded(UserId(BareId(dialogId)));
	}
	const auto bare = BareId(-dialogId);
	if (const auto channel = owner.channelLoaded(ChannelId(bare))) {
		return channel;
	}
	return owner.chatLoaded(::ChatId(bare));
}

template <typename Message>
void Append(
		not_null<Main::Session*> session,
		std::vector<Item> &to,
		const std::vector<Message> &list,
		bool deleted) {
	auto seen = base::flat_set<std::pair<ID, int>>();
	for (const auto &message : list) {
		// The latest of an edited message's texts stands for all of them.
		if (!deleted
			&& !seen.emplace(message.dialogId, message.messageId).second) {
			continue;
		}
		const auto peer = PeerOf(session, message.dialogId);
		if (!peer) {
			continue;
		}
		to.push_back({
			.peer = peer,
			.author = session->data().userLoaded(
				UserId(BareId(message.fromId))),
			.id = MsgId(message.messageId),
			.date = TimeId(message.entityCreateDate),
			.text = QString::fromStdString(message.text),
			.deleted = deleted,
		});
	}
}

} // namespace

void Load(
		not_null<Main::Session*> session,
		Fn<void(std::vector<Item>)> done) {
	const auto account = AccountOf(session);
	crl::async([=, weak = base::make_weak(session)] {
		auto deleted = AyuDatabase::getLatestDeletedMessages(
			account,
			kDeletedLimit);
		auto edited = AyuDatabase::getLatestEditedMessages(
			account,
			kEditedLimit);
		crl::on_main(weak, [
			=,
			deleted = std::move(deleted),
			edited = std::move(edited)
		] {
			auto result = std::vector<Item>();
			Append(session, result, deleted, true);
			Append(session, result, edited, false);
			ranges::stable_sort(result, ranges::greater(), &Item::date);
			done(std::move(result));
		});
	});
}

void CountUsage(not_null<Main::Session*> session, Fn<void(Usage)> done) {
	const auto account = AccountOf(session);
	crl::async([=, weak = base::make_weak(session)] {
		auto deleted = AyuDatabase::countDeletedMessages(account);
		auto edited = AyuDatabase::countEditedMessages(account);
		crl::on_main(weak, [
			=,
			deleted = std::move(deleted),
			edited = std::move(edited)
		] {
			auto result = Usage();
			auto chats = base::flat_map<not_null<PeerData*>, ChatUsage>();
			const auto add = [&](
					const AyuDatabase::KeptCount &count,
					bool isDeleted) {
				(isDeleted ? result.deleted : result.edited) += count.count;
				result.size += count.size;
				const auto peer = PeerOf(session, count.dialogId);
				if (!peer) {
					return;
				}
				auto &chat = chats.emplace(
					not_null(peer),
					ChatUsage{ .peer = peer }).first->second;
				(isDeleted ? chat.deleted : chat.edited) += count.count;
				chat.size += count.size;
			};
			for (const auto &count : deleted) {
				add(count, true);
			}
			for (const auto &count : edited) {
				add(count, false);
			}
			for (const auto &[peer, chat] : chats) {
				result.chats.push_back(chat);
			}
			ranges::stable_sort(
				result.chats,
				ranges::greater(),
				&ChatUsage::size);
			done(std::move(result));
		});
	});
}

void Clear(
		not_null<Main::Session*> session,
		PeerData *chat,
		Fn<void()> done) {
	const auto account = AccountOf(session);
	const auto dialog = chat ? getDialogIdFromPeer(chat) : ID();
	crl::async([=, weak = base::make_weak(session)] {
		AyuDatabase::removeKeptMessages(account, dialog, 0);
		crl::on_main(weak, done);
	});
}

int KeepDays() {
	return Storage::Read(kKeepDaysKey).toInt();
}

void SetKeepDays(int days) {
	Storage::Write(kKeepDaysKey, days);
}

void ClearOld(not_null<Main::Session*> session, Fn<void()> done) {
	const auto days = KeepDays();
	if (days <= 0) {
		done();
		return;
	}
	const auto account = AccountOf(session);
	const auto before = base::unixtime::now() - days * kDay;
	crl::async([=, weak = base::make_weak(session)] {
		AyuDatabase::removeKeptMessages(account, 0, before);
		crl::on_main(weak, done);
	});
}

void StartClearing(not_null<Main::Session*> session) {
	const auto timer = session->lifetime().make_state<base::Timer>();
	const auto key = u"storage.clearedAt."_q + Ai::AccountId(session);
	timer->setCallback([=] {
		const auto now = base::unixtime::now();
		if (KeepDays() > 0
			&& now - TimeId(Storage::Read(key).toInt()) >= kDay) {
			Storage::Write(key, int(now));
			ClearOld(session, [] {});
		}
		timer->callOnce(kClearingEach);
	});
	timer->callOnce(kFirstClearingDelay);
}

} // namespace RealGram::Kept
