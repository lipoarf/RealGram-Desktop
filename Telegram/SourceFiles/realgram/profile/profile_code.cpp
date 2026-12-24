/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/profile/profile_code.h"

#include <optional>
#include <vector>

namespace RealGram::Profile {
namespace {

constexpr auto kSeparator = ushort(0x200C);
constexpr auto kFirst = ushort(0xFE00);
constexpr auto kLast = ushort(0xFE0F);
constexpr auto kDrawn = 1;
constexpr auto kPicture = 2;
constexpr auto kDrawnDigits = 1 + 2 + 1 + 2;
constexpr auto kPictureDigits = 1 + 2 + 1 + 6 + 2;
constexpr auto kMinDigits = kDrawnDigits;

using Digits = std::vector<int>;

[[nodiscard]] int Checksum(const int *digits, int count, uint64_t userId) {
	auto result = 2166136261U;
	const auto add = [&](uint32_t value) {
		result = (result ^ value) * 16777619U;
	};
	for (auto i = 0; i != 8; ++i) {
		add(uint32_t((userId >> (8 * i)) & 0xFF));
	}
	for (auto i = 0; i != count; ++i) {
		add(uint32_t(digits[i]));
	}
	return int((result ^ (result >> 8) ^ (result >> 16) ^ (result >> 24))
		& 0xFF);
}

[[nodiscard]] std::optional<Card> Parse(const Digits &digits, uint64_t userId) {
	const auto count = int(digits.size());
	const auto version = digits.empty() ? 0 : digits[0];
	const auto expected = (version == kDrawn)
		? kDrawnDigits
		: (version == kPicture)
		? kPictureDigits
		: 0;
	if (!expected || count != expected) {
		return {};
	}
	const auto sum = (digits[count - 2] << 4) | digits[count - 1];
	if (Checksum(digits.data(), count - 2, userId) != sum) {
		return {};
	}
	auto result = Card();
	const auto scene = Scene((digits[1] << 4) | digits[2]);
	const auto frame = Frame(digits[3]);
	// A newer RealGram may know more of them.
	result.scene = Known(scene) ? scene : Scene::None;
	result.frame = Known(frame) ? frame : Frame::None;
	if (version == kPicture) {
		for (auto i = 0; i != 6; ++i) {
			result.picture = (result.picture << 4) | uint32_t(digits[4 + i]);
		}
	}
	return result;
}

} // namespace

QString Encode(const Card &card, uint64_t userId) {
	if (card.empty()) {
		return QString();
	}
	auto digits = Digits();
	digits.push_back(card.picture ? kPicture : kDrawn);
	digits.push_back(int(card.scene) >> 4);
	digits.push_back(int(card.scene) & 0x0F);
	digits.push_back(int(card.frame) & 0x0F);
	if (card.picture) {
		for (auto i = 5; i >= 0; --i) {
			digits.push_back(int((card.picture >> (4 * i)) & 0x0F));
		}
	}
	const auto sum = Checksum(digits.data(), int(digits.size()), userId);
	digits.push_back(sum >> 4);
	digits.push_back(sum & 0x0F);

	auto result = QString(QChar(kSeparator));
	for (const auto digit : digits) {
		result.append(QChar(ushort(kFirst + digit)));
	}
	return result;
}

int CodeLength(const Card &card) {
	return card.empty()
		? 0
		: 1 + (card.picture ? kPictureDigits : kDrawnDigits);
}

Decoded Decode(const QString &about, uint64_t userId) {
	auto result = Decoded{ about, {} };
	auto from = 0;
	while (true) {
		const auto start = result.about.indexOf(QChar(kSeparator), from);
		if (start < 0) {
			break;
		}
		auto digits = Digits();
		auto till = start + 1;
		for (; till != result.about.size(); ++till) {
			const auto code = result.about[till].unicode();
			if (code < kFirst || code > kLast) {
				break;
			}
			digits.push_back(code - kFirst);
		}
		if (int(digits.size()) < kMinDigits) {
			// Just a character some languages use.
			from = till;
			continue;
		}
		if (const auto card = Parse(digits, userId)) {
			result.card = *card;
		}
		result.about.remove(start, till - start);
		from = start;
	}
	return result;
}

} // namespace RealGram::Profile
