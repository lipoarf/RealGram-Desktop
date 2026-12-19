/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_updates.h"

#include "base/timer.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace RealGram::Updates {
namespace {

constexpr auto kCheckEach = 6 * 60 * 60 * crl::time(1000);
constexpr auto kTimeout = 20'000;
constexpr auto kMaxSize = 1024 * 1024;
constexpr auto kMaxRules = 1500;

[[nodiscard]] QString ManifestKey() {
	return u"updates.manifest"_q;
}

[[nodiscard]] QString RulesKey() {
	return u"updates.usesRemoteRules"_q;
}

[[nodiscard]] rpl::event_stream<> &Stream() {
	static auto result = rpl::event_stream<>();
	return result;
}

void Check() {
	static const auto network = new QNetworkAccessManager();
	auto request = QNetworkRequest(QUrl(u"https://raw.githubusercontent.com/"
		"lipoarf/RealGram-updates/main/updates.json"_q));
	request.setAttribute(
		QNetworkRequest::CacheLoadControlAttribute,
		QNetworkRequest::AlwaysNetwork);
	request.setTransferTimeout(kTimeout);
	const auto reply = network->get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		const auto bytes = (reply->error() == QNetworkReply::NoError)
			? reply->readAll()
			: QByteArray();
		const auto manifest = (bytes.size() <= kMaxSize)
			? QJsonDocument::fromJson(bytes).object()
			: QJsonObject();
		if (manifest.value(u"releases"_q).isArray()
			&& Storage::Read(ManifestKey()).toObject() != manifest) {
			Storage::Write(ManifestKey(), manifest);
			Stream().fire({});
		}
	});
}

} // namespace

void Start() {
	static auto timer = base::Timer([] { Check(); });
	if (!timer.isActive()) {
		timer.callEach(kCheckEach);
		Check();
	}
}

std::vector<Release> Releases() {
	auto result = std::vector<Release>();
	const auto manifest = Storage::Read(ManifestKey()).toObject();
	for (const auto &value : manifest.value(u"releases"_q).toArray()) {
		const auto data = value.toObject();
		auto release = Release{
			.number = data.value(u"number"_q).toInt(),
			.version = data.value(u"version"_q).toString(),
			.title = data.value(u"title"_q).toString(),
		};
		for (const auto &entry : data.value(u"items"_q).toArray()) {
			const auto item = entry.toObject();
			release.items.emplace_back(
				item.value(u"title"_q).toString(),
				item.value(u"text"_q).toString());
		}
		result.push_back(std::move(release));
	}
	ranges::sort(result, ranges::greater(), &Release::number);
	return result;
}

rpl::producer<> Changes() {
	return Stream().events();
}

QString RemoteRules() {
	return Storage::Read(ManifestKey()).toObject().value(
		u"aiRules"_q).toString().trimmed().left(kMaxRules);
}

bool UsesRemoteRules() {
	return Storage::Read(RulesKey()).toBool(true);
}

void SetUsesRemoteRules(bool uses) {
	Storage::Write(RulesKey(), uses);
}

QString AiRules() {
	const auto rules = UsesRemoteRules() ? RemoteRules() : QString();
	return rules.isEmpty() ? rules : (u"\nAlso:\n"_q + rules);
}

} // namespace RealGram::Updates
