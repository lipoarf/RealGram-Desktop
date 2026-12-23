/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram {

// RealGram's own texts are in two languages and not in the cloud language pack.
[[nodiscard]] QString Text(const QString &russian, const QString &english);
[[nodiscard]] rpl::producer<QString> TextValue(
	const QString &russian,
	const QString &english);

// "1 чат, 2 чата, 5 чатов": the forms for one, for two and for five.
[[nodiscard]] QString Counted(
	int64 count,
	const std::array<QString, 3> &russian,
	const std::array<QString, 2> &english);

} // namespace RealGram
