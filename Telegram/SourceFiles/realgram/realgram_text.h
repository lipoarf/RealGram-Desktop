/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram {

// RealGram's own texts are in two languages and not in the cloud language pack.
[[nodiscard]] QString Text(const QString &russian, const QString &english);

} // namespace RealGram
