/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_pins.h"

#include "apiwrap.h"
#include "data/data_channel.h"
#include "data/data_folder.h"
#include "data/data_forum.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "dialogs/dialogs_key.h"
#include "dialogs/dialogs_main_list.h"
#include "history/history.h"
#include "main/main_session.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace RealGram::Pins {
namespace {

constexpr auto kExtraLimit = 1000;
constexpr auto kArchive = 1;
constexpr auto kPerRequest = 50;

struct Record {
	PeerId id = 0;
	// To ask the server for a chat that is not loaded.
	uint64 accessHash = 0;
};

[[nodiscard]] QString UnlimitedKey() {
	return u"pins.unlimited"_q;
}

[[nodiscard]] QString Key(not_null<Main::Session*> session, int folder) {
	return u"pins.%1.%2"_q.arg(Ai::AccountId(session)).arg(folder);
}

[[nodiscard]] int FolderId(Data::Folder *folder) {
	return folder ? folder->id() : 0;
}

[[nodiscard]] std::vector<Record> Read(
		not_null<Main::Session*> session,
		int folder) {
	auto result = std::vector<Record>();
	for (const auto &value : Storage::Read(Key(session, folder)).toArray()) {
		const auto data = value.toObject();
		const auto id = data.value(u"id"_q).toString().toULongLong();
		if (id) {
			result.push_back({
				.id = PeerId(PeerIdHelper(id)),
				.accessHash = data.value(
					u"hash"_q).toString().toULongLong(),
			});
		}
	}
	return result;
}

void Write(
		not_null<Main::Session*> session,
		int folder,
		const std::vector<Record> &list) {
	auto array = QJsonArray();
	for (const auto &record : list) {
		array.append(QJsonObject{
			{ u"id"_q, QString::number(record.id.value) },
			{ u"hash"_q, QString::number(record.accessHash) },
		});
	}
	if (array.isEmpty()) {
		Storage::Remove(Key(session, folder));
	} else {
		Storage::Write(Key(session, folder), array);
	}
}

[[nodiscard]] Record MakeRecord(not_null<PeerData*> peer) {
	const auto user = peer->asUser();
	const auto channel = peer->asChannel();
	return {
		.id = peer->id,
		.accessHash = user
			? user->accessHash()
			: channel
			? channel->accessHash()
			: uint64(),
	};
}

[[nodiscard]] MTPInputPeer Input(const Record &record) {
	return peerIsUser(record.id)
		? MTP_inputPeerUser(
			peerToBareMTPInt(record.id),
			MTP_long(record.accessHash))
		: peerIsChannel(record.id)
		? MTP_inputPeerChannel(
			peerToBareMTPInt(record.id),
			MTP_long(record.accessHash))
		: MTP_inputPeerChat(peerToBareMTPInt(record.id));
}

} // namespace

bool Unlimited() {
	return Storage::Read(UnlimitedKey()).toBool(true);
}

void SetUnlimited(bool unlimited) {
	Storage::Write(UnlimitedKey(), unlimited);
}

int ExtraLimit() {
	return kExtraLimit;
}

bool IsLocal(Dialogs::Key key) {
	const auto history = key.history();
	if (!history || !history->folderKnown()) {
		return false;
	}
	return ranges::contains(
		Read(&history->session(), FolderId(history->folder())),
		history->peer->id,
		&Record::id);
}

int CountLocal(const std::vector<Dialogs::Key> &order) {
	return int(ranges::count_if(order, IsLocal));
}

bool Decide(Dialogs::Key key, bool pinned) {
	if (!pinned) {
		return IsLocal(key);
	} else if (const auto history = key.history()) {
		Forget(history);
	}
	return true;
}

void Restore(not_null<Data::Session*> owner, Data::Folder *folder) {
	const auto session = &owner->session();
	const auto list = owner->chatsList(folder)->pinned();
	const auto fromServer = list->order();
	for (const auto &record : Read(session, FolderId(folder))) {
		const auto history = owner->historyLoaded(record.id);
		if (!history
			|| !history->folderKnown()
			|| history->folder() != folder) {
			continue;
		} else if (ranges::contains(fromServer, Dialogs::Key(history))) {
			Forget(history);
		} else if (history->inChatList()) {
			list->addPinned(history);
		}
	}
}

bool Toggle(not_null<History*> history, bool pinned) {
	const auto owner = &history->owner();
	const auto session = &history->session();
	const auto channel = history->peer->asChannel();
	if (channel && channel->isCommunity()) {
		return false;
	} else if (!pinned) {
		if (!IsLocal(history)) {
			return false;
		}
		Forget(history);
		owner->setChatPinned(history, FilterId(), false);
		return true;
	} else if (!Unlimited() || owner->pinnedCanPin(history)) {
		return false;
	}
	const auto folder = FolderId(history->folder());
	auto list = Read(session, folder);
	list.push_back(MakeRecord(history->peer));
	Write(session, folder, list);
	owner->chatsList(history->folder())->pinned()->addPinned(history);
	owner->notifyPinnedDialogsOrderUpdated();
	return true;
}

void Forget(not_null<History*> history) {
	if (!history->folderKnown()) {
		return;
	}
	const auto session = &history->session();
	const auto folder = FolderId(history->folder());
	auto list = Read(session, folder);
	const auto i = ranges::find(list, history->peer->id, &Record::id);
	if (i != end(list)) {
		list.erase(i);
		Write(session, folder, list);
	}
}

void SaveOrder(
		not_null<Main::Session*> session,
		Data::Folder *folder,
		const std::vector<Dialogs::Key> &order) {
	const auto was = Read(session, FolderId(folder));
	if (was.empty()) {
		return;
	}
	auto now = std::vector<Record>();
	for (const auto &key : order) {
		const auto history = key.history();
		const auto i = history
			? ranges::find(was, history->peer->id, &Record::id)
			: end(was);
		if (i != end(was)) {
			now.push_back(*i);
		}
	}
	// Those that are not loaded yet.
	for (const auto &record : was) {
		if (!ranges::contains(now, record.id, &Record::id)) {
			now.push_back(record);
		}
	}
	Write(session, FolderId(folder), now);
}

void Load(not_null<Main::Session*> session) {
	auto records = Read(session, 0);
	const auto archived = Read(session, kArchive);
	records.insert(end(records), begin(archived), end(archived));
	for (auto i = 0; i < int(records.size()); i += kPerRequest) {
		auto peers = QVector<MTPInputDialogPeer>();
		const auto till = std::min(i + kPerRequest, int(records.size()));
		for (auto j = i; j != till; ++j) {
			peers.push_back(MTP_inputDialogPeer(Input(records[j])));
		}
		session->api().request(MTPmessages_GetPeerDialogs(
			MTP_vector<MTPInputDialogPeer>(std::move(peers))
		)).done([=](const MTPmessages_PeerDialogs &result) {
			auto &owner = session->data();
			const auto &data = result.data();
			owner.processUsers(data.vusers());
			owner.processChats(data.vchats());
			Data::ApplyResponseTopics(
				&owner,
				data.vtopics(),
				data.vmessages().v);
			owner.applyDialogs(
				nullptr,
				data.vmessages().v,
				data.vdialogs().v);
			owner.sendHistoryChangeNotifications();
			owner.notifyPinnedDialogsOrderUpdated();
		}).send();
	}
}

} // namespace RealGram::Pins
