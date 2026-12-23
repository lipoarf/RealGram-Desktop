/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram::Updates {

// The versions of RealGram for Windows up to this one, as in the list on the
// internet. realgram/publish-update.py reads them from the source.
[[nodiscard]] QByteArray OwnReleasesJson();

} // namespace RealGram::Updates
