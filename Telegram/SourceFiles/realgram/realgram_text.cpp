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

} // namespace RealGram
