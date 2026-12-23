/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_installer.h"

#include "base/zlib_help.h"
#include "core/application.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_updates.h"
#include "settings.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

namespace RealGram::Updates {
namespace {

using Step = Progress::Step;

constexpr auto kTimeout = 60'000;
constexpr auto kMaxFiles = 100;
constexpr auto kPart = 1024 * 1024;

struct State {
	int number = 0;
	Progress progress;
	std::vector<QString> files;
	rpl::event_stream<> changes;
};

[[nodiscard]] State &Shared() {
	static auto result = State();
	return result;
}

[[nodiscard]] QString ProgramName() {
	return u"RealGram.exe"_q;
}

[[nodiscard]] QString ReplacedSuffix() {
	return u".realgram-old"_q;
}

[[nodiscard]] QString Folder() {
	return cWorkingDir() + u"tdata/realgram-update/"_q;
}

[[nodiscard]] QString FilesFolder() {
	return Folder() + u"files/"_q;
}

[[nodiscard]] QString ArchivePath() {
	return Folder() + u"RealGram.zip"_q;
}

void SetProgress(Progress progress) {
	auto &state = Shared();
	if (state.progress != progress) {
		state.progress = std::move(progress);
		state.changes.fire({});
	}
}

void Fail(const QString &error) {
	QDir(Folder()).removeRecursively();
	SetProgress({ .step = Step::Failed, .error = error });
}

[[nodiscard]] QString CantWrite() {
	return Text(
		u"не получилось записать файл на диск."_q,
		u"the file could not be written to the disk."_q);
}

[[nodiscard]] QString Damaged() {
	return Text(
		u"файл пришёл повреждённым."_q,
		u"the file came damaged."_q);
}

// Inside the folder and nowhere else.
[[nodiscard]] bool SafeName(const QString &name) {
	return !name.isEmpty()
		&& !name.startsWith('/')
		&& !name.contains('\\')
		&& !name.contains(':')
		&& !name.contains(u".."_q);
}

[[nodiscard]] bool UnpackFile(
		zlib::FileToRead &archive,
		const QString &path) {
	auto file = QFile(path);
	if (!QDir().mkpath(QFileInfo(path).absolutePath())
		|| !file.open(QIODevice::WriteOnly)
		|| archive.openCurrentFile() != UNZ_OK) {
		return false;
	}
	auto part = QByteArray(kPart, Qt::Uninitialized);
	while (true) {
		const auto read = archive.readCurrentFile(part.data(), kPart);
		if (archive.error() != UNZ_OK || read < 0) {
			return false;
		} else if (!read) {
			break;
		} else if (file.write(part.constData(), read) != read) {
			return false;
		}
	}
	return (archive.closeCurrentFile() == UNZ_OK) && file.flush();
}

// The names of the unpacked files, none if something is wrong with them.
[[nodiscard]] std::vector<QString> Unpack(
		const QString &path,
		const QString &folder) {
	auto file = QFile(path);
	const auto data = file.open(QIODevice::ReadOnly)
		? file.map(0, file.size())
		: nullptr;
	if (!data) {
		return {};
	}
	auto archive = zlib::FileToRead(QByteArray::fromRawData(
		reinterpret_cast<const char*>(data),
		file.size()));
	auto info = unz_global_info();
	if (archive.getGlobalInfo(&info) != UNZ_OK
		|| info.number_entry > kMaxFiles) {
		return {};
	}
	auto result = std::vector<QString>();
	const auto count = int(info.number_entry);
	for (auto i = 0; i != count; ++i) {
		const auto name = archive.getCurrentFileName();
		if (!SafeName(name)) {
			return {};
		} else if (!name.endsWith('/')) {
			if (!UnpackFile(archive, folder + name)) {
				return {};
			}
			result.push_back(name);
		}
		if (i + 1 != count && archive.goToNextFile() != UNZ_OK) {
			return {};
		}
	}
	return ranges::contains(result, ProgramName())
		? result
		: std::vector<QString>();
}

void Prepare(const QByteArray &sha256) {
	SetProgress({ .step = Step::Preparing, .percent = 100 });
	crl::async([=, path = ArchivePath(), folder = FilesFolder()] {
		auto file = QFile(path);
		auto hash = QCryptographicHash(QCryptographicHash::Sha256);
		const auto genuine = file.open(QIODevice::ReadOnly)
			&& hash.addData(&file)
			&& (hash.result() == sha256);
		file.close();
		auto files = genuine
			? Unpack(path, folder)
			: std::vector<QString>();
		QFile::remove(path);
		crl::on_main([=, files = std::move(files)]() mutable {
			if (files.empty()) {
				Fail(genuine ? CantWrite() : Damaged());
			} else {
				Shared().files = std::move(files);
				SetProgress({ .step = Step::Ready, .percent = 100 });
			}
		});
	});
}

// A program that runs can't be written over, but it can be renamed.
[[nodiscard]] bool Replace(
		const std::vector<QString> &files,
		const QString &from,
		const QString &to) {
	struct Replaced {
		QString path;
		QString was;
	};
	auto done = std::vector<Replaced>();
	const auto revert = [&] {
		for (const auto &item : done | ranges::views::reverse) {
			QFile::remove(item.path);
			if (!item.was.isEmpty()) {
				QFile::rename(item.was, item.path);
			}
		}
		return false;
	};
	for (const auto &name : files) {
		const auto path = to + ((name == ProgramName())
			? cExeName()
			: name);
		if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
			return revert();
		}
		auto was = QString();
		if (QFile::exists(path)) {
			was = path + ReplacedSuffix();
			for (auto i = 1; QFile::exists(was) && !QFile::remove(was); ++i) {
				was = path + ReplacedSuffix() + QString::number(i);
			}
			if (!QFile::rename(path, was)) {
				return revert();
			}
		}
		done.push_back({ path, was });
		// Between disks this copies.
		if (!QFile::rename(from + name, path)) {
			return revert();
		}
	}
	return true;
}

} // namespace

Progress CurrentProgress(int number) {
	const auto &state = Shared();
	return (state.number == number) ? state.progress : Progress();
}

rpl::producer<> ProgressChanges() {
	return Shared().changes.events();
}

void Download(const Available &available) {
	auto &state = Shared();
	const auto step = state.progress.step;
	if (step == Step::Downloading
		|| step == Step::Preparing
		|| (step == Step::Ready
			&& state.number == available.release.number)) {
		return;
	}
	state.number = available.release.number;
	state.files.clear();
	QDir(Folder()).removeRecursively();
	QDir().mkpath(FilesFolder());

	static const auto network = new QNetworkAccessManager();
	auto request = QNetworkRequest(QUrl(available.url));
	request.setTransferTimeout(kTimeout);
	const auto reply = network->get(request);
	const auto file = new QFile(ArchivePath(), reply);
	if (!file->open(QIODevice::WriteOnly)) {
		reply->abort();
		reply->deleteLater();
		Fail(CantWrite());
		return;
	}
	SetProgress({ .step = Step::Downloading });
	const auto size = available.size;
	const auto written = std::make_shared<bool>(true);
	QObject::connect(reply, &QNetworkReply::readyRead, reply, [=] {
		const auto part = reply->readAll();
		if (file->write(part) != part.size() || file->pos() > size) {
			*written = false;
			reply->abort();
			return;
		}
		SetProgress({
			.step = Step::Downloading,
			.percent = int(file->pos() * 100 / size),
		});
	});
	QObject::connect(reply, &QNetworkReply::finished, reply, [
		=,
		sha256 = available.sha256
	] {
		reply->deleteLater();
		const auto ready = file->pos();
		const auto flushed = file->flush();
		file->close();
		if (!*written || !flushed) {
			Fail((ready > size) ? Damaged() : CantWrite());
		} else if (reply->error() != QNetworkReply::NoError) {
			Fail(reply->errorString());
		} else if (ready != size) {
			Fail(Damaged());
		} else {
			Prepare(sha256);
		}
	});
}

void InstallAndRestart() {
	auto &state = Shared();
	if (state.progress.step != Step::Ready) {
		return;
	} else if (!Replace(state.files, FilesFolder(), cExeDir())) {
		SetProgress({ .step = Step::Locked });
		return;
	}
	QDir(Folder()).removeRecursively();
	Core::Restart();
}

void RemoveReplaced() {
	const auto filter = QStringList(u"*"_q + ReplacedSuffix() + u"*"_q);
	const auto clear = [&](
			const QString &folder,
			QDirIterator::IteratorFlags flags) {
		auto files = QDirIterator(folder, filter, QDir::Files, flags);
		while (files.hasNext()) {
			QFile::remove(files.next());
		}
	};
	if (!cExeDir().isEmpty()) {
		clear(cExeDir(), QDirIterator::NoIteratorFlags);
		clear(cExeDir() + u"modules"_q, QDirIterator::Subdirectories);
	}
	if (Shared().progress.step == Step::Idle) {
		QDir(Folder()).removeRecursively();
	}
}

} // namespace RealGram::Updates
