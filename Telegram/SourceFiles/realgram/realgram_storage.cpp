/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_storage.h"

#include "settings.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace RealGram::Storage {
namespace {

[[nodiscard]] QString Path() {
	return cWorkingDir() + u"tdata/realgram.json"_q;
}

[[nodiscard]] QJsonObject Load() {
	auto file = QFile(Path());
	if (!file.open(QIODevice::ReadOnly)) {
		return {};
	}
	const auto bytes = file.readAll();
	file.close();
	auto error = QJsonParseError();
	const auto document = QJsonDocument::fromJson(bytes, &error);
	if (error.error != QJsonParseError::NoError) {
		LOG(("RealGram Error: could not read realgram.json: %1"
			).arg(error.errorString()));
		QFile::copy(Path(), Path() + u".broken"_q);
		return {};
	}
	return document.object();
}

[[nodiscard]] QJsonObject &Data() {
	static auto result = Load();
	return result;
}

void Save() {
	auto file = QSaveFile(Path());
	if (!file.open(QIODevice::WriteOnly)) {
		LOG(("RealGram Error: could not open realgram.json for writing."));
		return;
	}
	file.write(QJsonDocument(Data()).toJson(QJsonDocument::Compact));
	if (!file.commit()) {
		LOG(("RealGram Error: could not write realgram.json."));
	}
}

} // namespace

QJsonValue Read(const QString &key) {
	return Data().value(key);
}

void Write(const QString &key, const QJsonValue &value) {
	auto &data = Data();
	if (data.contains(key) && data.value(key) == value) {
		return;
	}
	data.insert(key, value);
	Save();
}

void Remove(const QString &key) {
	if (Data().contains(key)) {
		Data().remove(key);
		Save();
	}
}

QStringList Keys(const QString &prefix) {
	auto result = QStringList();
	for (const auto &key : Data().keys()) {
		if (key.startsWith(prefix)) {
			result.push_back(key);
		}
	}
	return result;
}

} // namespace RealGram::Storage
