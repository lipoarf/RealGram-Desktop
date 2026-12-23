/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <memory>

namespace RealGram {

// Says texts aloud with the voices of Windows.
class Speaker final {
public:
	Speaker();
	~Speaker();

	// Whether there is a voice for the language of the text.
	[[nodiscard]] bool canSpeak(const QString &text) const;
	void speak(const QString &text);
	void stop();

	[[nodiscard]] bool speaking();
	// Where in the text the word being said begins.
	[[nodiscard]] int position() const;
	// How loud it is, 0 to 1.
	[[nodiscard]] double level() const;

private:
	struct Private;
	const std::unique_ptr<Private> _private;

};

[[nodiscard]] bool IsRussianText(const QString &text);

} // namespace RealGram
