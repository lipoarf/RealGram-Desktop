/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram::Updates {

struct ReleaseItem {
	QString title;
	QString text;
	QString icon;
};

struct Release {
	int number = 0;
	QString version;
	QString date;
	QString title;
	std::vector<ReleaseItem> items;
};

// A version for Windows newer than this one, and where to get it.
struct Available {
	Release release;
	QString url;
	int64 size = 0;
	QByteArray sha256;
};

// Reads the list of versions from the internet now and every few hours.
void Start();

enum class CheckResult {
	Read,
	// Nothing is published, or it is not readable.
	Unreadable,
	NoNetwork,
};
void Check(Fn<void(CheckResult)> done = nullptr);
[[nodiscard]] TimeId CheckedAt();

// WHY: these are the iPhone's versions, which RealGram's channel tells of.
// Newest first, empty until they were read for the first time.
[[nodiscard]] std::vector<Release> Releases();
[[nodiscard]] rpl::producer<> Changes();

// The versions for Windows up to this one, newest first.
[[nodiscard]] const std::vector<Release> &Own();
[[nodiscard]] const Release &Current();
[[nodiscard]] std::optional<Available> Newer();

// WHY: short rules added to the AI's prompts, for fixes between versions.
// They come from the same file, so they can be looked at and turned off.
[[nodiscard]] QString AiRules();
[[nodiscard]] QString RemoteRules();
[[nodiscard]] bool UsesRemoteRules();
void SetUsesRemoteRules(bool uses);

} // namespace RealGram::Updates
