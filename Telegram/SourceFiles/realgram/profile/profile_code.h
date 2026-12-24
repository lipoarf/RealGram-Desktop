/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/profile/profile_scenes.h"

#include <QtCore/QString>

// How a person has decorated their profile. RealGram has no server of its
// own, so this is kept where every RealGram may read it and nobody else sees
// it: a few invisible characters at the end of the person's "Bio".
//
// The characters: U+200C, then U+FE00..U+FE0F, four bits each:
//   version          1: a drawn banner, 2: the person's own picture
//   scene            two of them, zero for none
//   frame            zero for none
//   picture          six of them, in version 2 only
//   checksum         two of them, of the person's id and all of the above
// A code copied from another person does not match and is not used.

namespace RealGram::Profile {

struct Card {
	Scene scene = Scene::None;
	Frame frame = Frame::None;

	// A part of the name of the set the person's own picture is in.
	uint32_t picture = 0;

	[[nodiscard]] bool hasBanner() const {
		return picture || (scene != Scene::None);
	}
	[[nodiscard]] bool empty() const {
		return !hasBanner() && (frame == Frame::None);
	}

	friend inline bool operator==(const Card &, const Card &) = default;
};

[[nodiscard]] QString Encode(const Card &card, uint64_t userId);
[[nodiscard]] int CodeLength(const Card &card);

struct Decoded {
	QString about;
	Card card;
};
[[nodiscard]] Decoded Decode(const QString &about, uint64_t userId);

} // namespace RealGram::Profile
