/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/profile/profile_picture.h"

#include "api/api_stickers_creator.h"
#include "apiwrap.h"
#include "base/random.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "ui/image/image_prepare.h"

#include <QtCore/QBuffer>

namespace RealGram::Profile {
namespace {

constexpr auto kHalves = 2;
constexpr auto kQuality = 92;
constexpr auto kLowestQuality = 50;

// Telegram takes static stickers of up to 512 KB.
constexpr auto kMaxBytes = 500 * 1024;

// A set of stickers has to have a word for each of them.
const auto kEmoji = QString::fromUtf8("\xF0\x9F\x96\xBC");

using Key = std::pair<uint64, QString>;

struct Loading {
	QImage picture;
	std::vector<std::shared_ptr<Data::DocumentMedia>> halves;
	bool requested = false;
	rpl::lifetime lifetime;
};

struct Registry {
	std::map<Key, Loading> list;
	rpl::event_stream<Key> loaded;
};

[[nodiscard]] Registry &All() {
	static auto result = Registry();
	return result;
}

[[nodiscard]] QString SetName(uint64 userId, uint32 number) {
	return u"rg_%1_%2"_q.arg(
		QString::number(userId, 36),
		QString::number(number, 36));
}

[[nodiscard]] uint64 IdOf(not_null<PeerData*> peer) {
	return uint64(peerToUser(peer->id).bare);
}

[[nodiscard]] Key KeyOf(not_null<PeerData*> peer, uint32 number) {
	return { peer->session().uniqueId(), SetName(IdOf(peer), number) };
}

[[nodiscard]] QImage Join(
		const std::vector<std::shared_ptr<Data::DocumentMedia>> &halves) {
	auto result = QImage(PictureSize(), QImage::Format_RGB32);
	result.fill(Qt::black);
	auto p = QPainter(&result);
	for (auto i = 0; i != kHalves; ++i) {
		const auto half = Images::Read({
			.content = halves[i]->bytes(),
			.forceOpaque = true,
		}).image;
		if (half.isNull()) {
			return QImage();
		}
		p.drawImage(
			QRect(i * kPictureHalf, 0, kPictureHalf, kPictureHalf),
			half);
	}
	p.end();
	return result;
}

void CheckLoaded(const Key &key) {
	const auto i = All().list.find(key);
	if (i == end(All().list) || !i->second.picture.isNull()) {
		return;
	}
	auto &loading = i->second;
	if (int(loading.halves.size()) != kHalves) {
		return;
	}
	for (const auto &half : loading.halves) {
		if (!half->loaded(true)) {
			return;
		}
	}
	loading.picture = Join(loading.halves);
	loading.halves.clear();
	const auto good = !loading.picture.isNull();
	crl::on_main([=] {
		// Not from inside of the subscription that is destroyed here.
		const auto i = All().list.find(key);
		if (i != end(All().list)) {
			i->second.lifetime.destroy();
		}
		if (good) {
			All().loaded.fire_copy(key);
		}
	});
}

void Request(not_null<Main::Session*> session, const Key &key) {
	auto &loading = All().list[key];
	if (loading.requested) {
		return;
	}
	loading.requested = true;
	session->lifetime().add([=] { All().list.erase(key); });
	session->api().request(MTPmessages_GetStickerSet(
		MTP_inputStickerSetShortName(MTP_string(key.second)),
		MTP_int(0)
	)).done([=](const MTPmessages_StickerSet &result) {
		result.match([&](const MTPDmessages_stickerSet &data) {
			const auto &set = data.vset().data();
			const auto origin = Data::FileOriginStickerSet(
				set.vid().v,
				set.vaccess_hash().v);
			const auto &documents = data.vdocuments().v;
			if (documents.size() < kHalves) {
				return;
			}
			auto &loading = All().list[key];
			for (auto i = 0; i != kHalves; ++i) {
				const auto document = session->data().processDocument(
					documents[i]);
				if (document->size > 2 * kMaxBytes) {
					loading.halves.clear();
					return;
				}
				loading.halves.push_back(document->createMediaView());
				document->save(origin, QString());
			}
			session->downloaderTaskFinished(
			) | rpl::on_next([=] {
				CheckLoaded(key);
			}, loading.lifetime);
			CheckLoaded(key);
		}, [](const MTPDmessages_stickerSetNotModified &) {
		});
	}).fail([=] {
		// The next time the profile is opened it is asked for again.
		const auto i = All().list.find(key);
		if (i != end(All().list)) {
			i->second.requested = false;
		}
	}).send();
}

[[nodiscard]] QByteArray ToBytes(const QImage &half) {
	for (auto quality = kQuality; quality >= kLowestQuality; quality -= 7) {
		auto result = QByteArray();
		auto buffer = QBuffer(&result);
		buffer.open(QIODevice::WriteOnly);
		if (!half.save(&buffer, "WEBP", quality)) {
			return QByteArray();
		} else if (result.size() <= kMaxBytes) {
			return result;
		}
	}
	return QByteArray();
}

struct Upload {
	std::vector<std::unique_ptr<Api::StickerUpload>> halves;
	std::vector<std::optional<MTPInputDocument>> documents;
	bool finished = false;
};

} // namespace

QSize PictureSize() {
	return { kHalves * kPictureHalf, kPictureHalf };
}

QImage LookupPicture(not_null<PeerData*> peer, uint32 number) {
	const auto i = All().list.find(KeyOf(peer, number));
	return (i != end(All().list)) ? i->second.picture : QImage();
}

rpl::producer<> PictureLoads(not_null<PeerData*> peer, uint32 number) {
	const auto key = KeyOf(peer, number);
	const auto i = All().list.find(key);
	if (i == end(All().list) || i->second.picture.isNull()) {
		Request(&peer->session(), key);
	}
	return All().loaded.events() | rpl::filter([=](const Key &loaded) {
		return (loaded == key);
	}) | rpl::to_empty;
}

void KeepPicture(
		not_null<PeerData*> peer,
		uint32 number,
		const QImage &picture) {
	const auto key = KeyOf(peer, number);
	auto &loading = All().list[key];
	if (!loading.requested) {
		loading.requested = true;
		peer->session().lifetime().add([=] { All().list.erase(key); });
	}
	loading.picture = picture;
	All().loaded.fire_copy(key);
}

uint32 NewPictureNumber() {
	auto result = uint32();
	do {
		result = base::RandomValue<uint32>() & 0xFFFFFF;
	} while (!result);
	return result;
}

void UploadPicture(
		not_null<Main::Session*> session,
		uint32 number,
		const QImage &picture,
		Fn<void()> done,
		Fn<void(QString)> fail) {
	Expects(picture.size() == PictureSize());

	const auto state = std::make_shared<Upload>();
	const auto finish = [=](Fn<void()> callback) {
		if (state->finished) {
			return;
		}
		state->finished = true;
		crl::on_main(session, [=] {
			// One of them may be calling this right now.
			state->halves.clear();
			callback();
		});
	};
	const auto failed = [=](const QString &type) {
		finish([=] { fail(type); });
	};
	const auto create = [=] {
		auto list = QVector<MTPInputStickerSetItem>();
		for (const auto &document : state->documents) {
			list.push_back(MTP_inputStickerSetItem(
				MTP_flags(0),
				*document,
				MTP_string(kEmoji),
				MTPMaskCoords(),
				MTPstring()));
		}
		const auto name = SetName(session->userId().bare, number);
		session->api().request(MTPstickers_CreateStickerSet(
			MTP_flags(0),
			MTP_inputUserSelf(),
			MTP_string(u"RealGram Profile"_q),
			MTP_string(name),
			MTPInputDocument(),
			MTP_vector<MTPInputStickerSetItem>(std::move(list)),
			MTPstring()
		)).done([=](const MTPmessages_StickerSet &result) {
			// It is not for sending: there is no use of it in the panel.
			session->api().request(MTPmessages_UninstallStickerSet(
				MTP_inputStickerSetShortName(MTP_string(name))
			)).send();
			KeepPicture(session->user(), number, picture);
			finish(done);
		}).fail([=](const MTP::Error &error) {
			failed(error.type());
		}).handleFloodErrors().send();
	};
	state->documents.resize(kHalves);
	for (auto i = 0; i != kHalves; ++i) {
		const auto bytes = ToBytes(picture.copy(
			i * kPictureHalf,
			0,
			kPictureHalf,
			kPictureHalf));
		if (bytes.isEmpty()) {
			failed(QString());
			return;
		}
		state->halves.push_back(std::make_unique<Api::StickerUpload>(
			session,
			StickerSetIdentifier(),
			bytes,
			QSize(kPictureHalf, kPictureHalf),
			kEmoji));
	}
	for (auto i = 0; i != kHalves; ++i) {
		state->halves[i]->startWithoutSet([=](MTPInputDocument document) {
			state->documents[i] = document;
			if (ranges::all_of(state->documents, [](const auto &value) {
				return value.has_value();
			})) {
				create();
			}
		}, failed);
	}
}

void DeletePicture(not_null<Main::Session*> session, uint32 number) {
	if (!number) {
		return;
	}
	session->api().request(MTPstickers_DeleteStickerSet(
		MTP_inputStickerSetShortName(
			MTP_string(SetName(session->userId().bare, number)))
	)).send();
}

} // namespace RealGram::Profile
