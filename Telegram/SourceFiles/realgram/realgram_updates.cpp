/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_updates.h"

#include "base/timer.h"
#include "base/unixtime.h"
#include "realgram/realgram_releases.h"
#include "realgram/realgram_storage.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace RealGram::Updates {
namespace {

constexpr auto kCheckEach = 3 * 60 * 60 * crl::time(1000);
constexpr auto kTimeout = 20'000;
constexpr auto kMaxSize = 1024 * 1024;
constexpr auto kMaxRules = 1500;
constexpr auto kMaxPackage = int64(1024) * 1024 * 1024;

[[nodiscard]] QString ManifestKey() {
	return u"updates.manifest"_q;
}

[[nodiscard]] QString CheckedKey() {
	return u"updates.checkedAt"_q;
}

[[nodiscard]] QString RulesKey() {
	return u"updates.usesRemoteRules"_q;
}

// Where RealGram's versions are published, nothing else.
[[nodiscard]] QString PackagePrefix() {
	return u"https://github.com/lipoarf/RealGram-updates/releases/"
		"download/"_q;
}

[[nodiscard]] rpl::event_stream<> &Stream() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] std::vector<Release> Parse(const QJsonArray &list) {
	auto result = std::vector<Release>();
	for (const auto &value : list) {
		const auto data = value.toObject();
		auto release = Release{
			.number = data.value(u"number"_q).toInt(),
			.version = data.value(u"version"_q).toString(),
			.date = data.value(u"date"_q).toString(),
			.title = data.value(u"title"_q).toString(),
		};
		for (const auto &entry : data.value(u"items"_q).toArray()) {
			const auto item = entry.toObject();
			release.items.push_back({
				.title = item.value(u"title"_q).toString(),
				.text = item.value(u"text"_q).toString(),
				.icon = item.value(u"icon"_q).toString(),
			});
		}
		result.push_back(std::move(release));
	}
	ranges::sort(result, ranges::greater(), &Release::number);
	return result;
}

} // namespace

void Check(Fn<void(CheckResult)> done) {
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
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const auto bytes = (reply->error() == QNetworkReply::NoError)
			? reply->readAll()
			: QByteArray();
		const auto manifest = (bytes.size() <= kMaxSize)
			? QJsonDocument::fromJson(bytes).object()
			: QJsonObject();
		const auto readable = manifest.value(u"releases"_q).isArray();
		if (readable) {
			Storage::Write(CheckedKey(), base::unixtime::now());
			if (Storage::Read(ManifestKey()).toObject() != manifest) {
				Storage::Write(ManifestKey(), manifest);
			}
			Stream().fire({});
		}
		if (done) {
			done(readable
				? CheckResult::Read
				: status
				? CheckResult::Unreadable
				: CheckResult::NoNetwork);
		}
	});
}

void Start() {
	static auto timer = base::Timer([] { Check(); });
	if (!timer.isActive()) {
		timer.callEach(kCheckEach);
		Check();
	}
}

TimeId CheckedAt() {
	return TimeId(Storage::Read(CheckedKey()).toInteger());
}

std::vector<Release> Releases() {
	return Parse(Storage::Read(ManifestKey()).toObject().value(
		u"releases"_q).toArray());
}

rpl::producer<> Changes() {
	return Stream().events();
}

const std::vector<Release> &Own() {
	static const auto result = Parse(
		QJsonDocument::fromJson(OwnReleasesJson()).array());
	return result;
}

const Release &Current() {
	static const auto result = Own().empty() ? Release() : Own().front();
	return result;
}

std::optional<Available> Newer() {
	const auto windows = Storage::Read(ManifestKey()).toObject().value(
		u"windows"_q).toObject();
	const auto package = windows.value(u"package"_q).toObject();
	const auto number = package.value(u"number"_q).toInt();
	if (number <= Current().number) {
		return {};
	}
	const auto releases = Parse(windows.value(u"releases"_q).toArray());
	const auto i = ranges::find(releases, number, &Release::number);
	const auto url = package.value(u"url"_q).toString();
	const auto size = int64(package.value(u"size"_q).toInteger());
	const auto sha256 = QByteArray::fromHex(
		package.value(u"sha256"_q).toString().toLatin1());
	if (i == end(releases)
		|| !url.startsWith(PackagePrefix())
		|| url.contains(u".."_q)
		|| size <= 0
		|| size > kMaxPackage
		|| sha256.size() != 32) {
		return {};
	}
	return Available{
		.release = *i,
		.url = url,
		.size = size,
		.sha256 = sha256,
	};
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
