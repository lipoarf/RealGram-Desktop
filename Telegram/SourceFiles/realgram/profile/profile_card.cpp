/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/profile/profile_card.h"

#include "apiwrap.h"
#include "data/data_premium_limits.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>

namespace RealGram::Profile {
namespace {

const auto kBannersKey = u"profile.banners"_q;
const auto kGlowKey = u"profile.glow"_q;
const auto kHiddenKey = u"profile.hidden"_q;

struct Registry {
	std::map<std::pair<uint64, PeerId>, Card> cards;
	rpl::event_stream<std::pair<uint64, PeerId>> changes;
	rpl::event_stream<> options;
};

[[nodiscard]] Registry &All() {
	static auto result = Registry();
	return result;
}

[[nodiscard]] std::pair<uint64, PeerId> KeyOf(not_null<PeerData*> peer) {
	return { peer->session().uniqueId(), peer->id };
}

[[nodiscard]] uint64 IdOf(not_null<PeerData*> peer) {
	return uint64(peerToUser(peer->id).bare);
}

[[nodiscard]] bool ReadFlag(const QString &key) {
	return Storage::Read(key).toBool(true);
}

void WriteFlag(const QString &key, bool value) {
	Storage::Write(key, value);
	All().options.fire({});
}

} // namespace

QString TakeAbout(not_null<PeerData*> peer, const QString &about) {
	if (!peer->isUser()) {
		return about;
	}
	auto decoded = Decode(about, IdOf(peer));
	SetCard(peer, decoded.card);
	return decoded.about;
}

Card CardOf(not_null<PeerData*> peer) {
	const auto &cards = All().cards;
	const auto i = cards.find(KeyOf(peer));
	return (i != end(cards)) ? i->second : Card();
}

void SetCard(not_null<PeerData*> peer, const Card &card) {
	if (CardOf(peer) == card) {
		return;
	}
	const auto key = KeyOf(peer);
	if (card.empty()) {
		All().cards.erase(key);
	} else {
		All().cards[key] = card;
	}
	All().changes.fire_copy(key);
}

rpl::producer<> CardChanges(not_null<PeerData*> peer) {
	const auto key = KeyOf(peer);
	return All().changes.events() | rpl::filter([=](
			const std::pair<uint64, PeerId> &changed) {
		return (changed == key);
	}) | rpl::to_empty;
}

QString WithCode(not_null<Main::Session*> session, const QString &about) {
	const auto self = session->user();
	return about + Encode(CardOf(self), IdOf(self));
}

int TakenLength(not_null<Main::Session*> session) {
	return CodeLength(CardOf(session->user()));
}

int ExtraLength(
		not_null<Main::Session*> session,
		const QString &about,
		const Card &card) {
	if (card.empty()) {
		return 0;
	}
	const auto limits = Data::PremiumLimits(session);
	const auto limit = session->user()->isPremium()
		? limits.aboutLengthPremium()
		: limits.aboutLengthDefault();
	return std::max(int(about.size()) + CodeLength(card) - limit, 0);
}

void Save(
		not_null<Main::Session*> session,
		const Card &card,
		Fn<void(SaveResult)> done) {
	const auto self = session->user();
	const auto id = IdOf(self);
	const auto failed = [=](const MTP::Error &error) {
		done({ .error = SaveError::Failed, .type = error.type() });
	};
	const auto withAbout = [=](Fn<void(QString)> callback) {
		session->api().request(MTPusers_GetFullUser(
			MTP_inputUserSelf()
		)).done([=](const MTPusers_UserFull &result) {
			const auto &data = result.data();
			session->data().processUsers(data.vusers());
			session->data().processChats(data.vchats());
			const auto about = TakeAbout(self, qs(
				data.vfull_user().data().vabout().value_or_empty()));
			self->setAbout(about);
			callback(about);
		}).fail(failed).send();
	};
	// The text may have been changed on another device.
	withAbout([=](QString about) {
		if (const auto extra = ExtraLength(session, about, card)) {
			done({ .error = SaveError::TooLong, .extra = extra });
			return;
		}
		session->api().request(MTPaccount_UpdateProfile(
			MTP_flags(MTPaccount_UpdateProfile::Flag::f_about),
			MTPstring(),
			MTPstring(),
			MTP_string(about + Encode(card, id))
		)).done([=](const MTPUser &result) {
			session->data().processUser(result);

			// Whether Telegram has really kept it is seen only when asked.
			withAbout([=](QString) {
				done((CardOf(self) == card)
					? SaveResult()
					: SaveResult{ .error = SaveError::Lost });
			});
		}).fail(failed).send();
	});
}

bool ShowBanners() {
	return ReadFlag(kBannersKey);
}

void SetShowBanners(bool show) {
	WriteFlag(kBannersKey, show);
}

bool ShowGlow() {
	return ReadFlag(kGlowKey);
}

void SetShowGlow(bool show) {
	WriteFlag(kGlowKey, show);
}

bool IsHidden(not_null<PeerData*> peer) {
	return Storage::Read(kHiddenKey).toArray().contains(
		QString::number(IdOf(peer)));
}

void SetHidden(not_null<PeerData*> peer, bool hidden) {
	const auto id = QString::number(IdOf(peer));
	auto list = QJsonArray();
	for (const auto &value : Storage::Read(kHiddenKey).toArray()) {
		if (value.toString() != id) {
			list.push_back(value);
		}
	}
	if (hidden) {
		list.push_back(id);
	}
	Storage::Write(kHiddenKey, list);
	All().options.fire({});
}

rpl::producer<> OptionsChanges() {
	return All().options.events();
}

} // namespace RealGram::Profile
