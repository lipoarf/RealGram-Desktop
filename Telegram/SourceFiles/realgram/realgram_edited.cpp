/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_edited.h"

namespace RealGram {

AddedPart FindAdded(QStringView was, QStringView now) {
	const auto common = int(std::min(was.size(), now.size()));
	auto from = 0;
	while (from < common && was[from] == now[from]) {
		++from;
	}
	auto shared = 0;
	while (shared < common - from
		&& was[was.size() - 1 - shared] == now[now.size() - 1 - shared]) {
		++shared;
	}
	auto till = int(now.size()) - shared;
	if (from >= till) {
		return {};
	}
	while (from > 0
		&& !now[from - 1].isSpace()
		&& !now[from].isSpace()) {
		--from;
	}
	while (till < now.size()
		&& !now[till].isSpace()
		&& !now[till - 1].isSpace()) {
		++till;
	}
	while (from < till && now[from].isSpace()) {
		++from;
	}
	while (till > from && now[till - 1].isSpace()) {
		--till;
	}
	return ((till - from) * 5 > now.size() * 4)
		? AddedPart()
		: AddedPart{ from, till };
}

} // namespace RealGram
