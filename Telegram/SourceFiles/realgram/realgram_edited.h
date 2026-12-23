/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram {

struct AddedPart {
	int from = 0;
	int till = 0;

	explicit operator bool() const {
		return from < till;
	}
};

// What an edit put in: the part of the text between what it shares with the
// one before at its start and at its end, out to whole words. Empty when
// nothing was added, or when so much changed that marking it tells nothing.
[[nodiscard]] AddedPart FindAdded(QStringView was, QStringView now);

} // namespace RealGram
