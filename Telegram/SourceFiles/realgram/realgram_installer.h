/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram::Updates {

struct Available;

// Downloads a newer RealGram, checks that it is the very file that was
// published, and puts it in place of this one. Main thread only.
struct Progress {
	enum class Step {
		Idle,
		Downloading,
		// Checking and unpacking.
		Preparing,
		Ready,
		Failed,
		// The folder of the program can't be written to.
		Locked,
	};
	Step step = Step::Idle;
	int percent = 0;
	QString error;

	friend inline bool operator==(
		const Progress &,
		const Progress &) = default;
};

// Of the download of this version: another's does not count.
[[nodiscard]] Progress CurrentProgress(int number);
[[nodiscard]] rpl::producer<> ProgressChanges();

void Download(const Available &available);
void InstallAndRestart();

// What an earlier version left when it was replaced.
void RemoveReplaced();

} // namespace RealGram::Updates
