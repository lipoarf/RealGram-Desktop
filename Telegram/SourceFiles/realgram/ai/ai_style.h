/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/ai/ai_messages.h"

namespace RealGram::Ai {

// How the user writes in a chat, measured from their own messages.
class Style final {
public:
	// The chat is for the bursts, more of the user's own messages for the rest.
	Style(const Messages &chat, const Messages &own);

	[[nodiscard]] int maxParts() const;
	[[nodiscard]] QString prompt(const QString &name) const;

private:
	int _samples = 0;
	int _medianLength = 0;
	int _longLength = 0;
	int _medianBurst = 1;
	int _longBurst = 1;
	double _lowercase = 0.;
	double _punctuation = 0.;
	double _emoji = 0.;
	double _bracketSmile = 0.;
	double _swearing = 0.;
	double _quotes = 0.;
	QStringList _examples;

};

} // namespace RealGram::Ai
