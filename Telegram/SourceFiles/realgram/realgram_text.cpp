/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_text.h"

#include "lang/lang_instance.h"

namespace RealGram {

QString Text(const QString &russian, const QString &english) {
	const auto &lang = Lang::GetInstance();
	return (lang.id().startsWith(u"ru"_q) || lang.baseId() == u"ru"_q)
		? russian
		: english;
}

rpl::producer<QString> TextValue(
		const QString &russian,
		const QString &english) {
	return rpl::single(Text(russian, english));
}

QString Counted(
		int64 count,
		const std::array<QString, 3> &russian,
		const std::array<QString, 2> &english) {
	const auto tens = count % 100;
	const auto ones = count % 10;
	const auto form = (tens >= 11 && tens <= 14)
		? 2
		: (ones == 1)
		? 0
		: (ones >= 2 && ones <= 4)
		? 1
		: 2;
	return QLocale().toString(count) + ' ' + Text(
		russian[form],
		english[(count == 1) ? 0 : 1]);
}

} // namespace RealGram
