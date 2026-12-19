/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtCore/QJsonValue>

namespace RealGram::Storage {

// RealGram's own data, in tdata/realgram.json next to the accounts.
[[nodiscard]] QJsonValue Read(const QString &key);
void Write(const QString &key, const QJsonValue &value);
void Remove(const QString &key);
[[nodiscard]] QStringList Keys(const QString &prefix);

} // namespace RealGram::Storage
