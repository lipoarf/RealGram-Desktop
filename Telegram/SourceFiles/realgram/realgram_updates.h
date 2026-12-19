/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram::Updates {

struct Release {
	int number = 0;
	QString version;
	QString title;
	std::vector<std::pair<QString, QString>> items;
};

// Reads the list of versions from the internet now and every few hours.
void Start();

// Newest first, empty until it was read for the first time.
[[nodiscard]] std::vector<Release> Releases();
[[nodiscard]] rpl::producer<> Changes();

// WHY: short rules added to the AI's prompts, for fixes between versions.
// They come from the same file, so they can be looked at and turned off.
[[nodiscard]] QString AiRules();
[[nodiscard]] QString RemoteRules();
[[nodiscard]] bool UsesRemoteRules();
void SetUsesRemoteRules(bool uses);

} // namespace RealGram::Updates
