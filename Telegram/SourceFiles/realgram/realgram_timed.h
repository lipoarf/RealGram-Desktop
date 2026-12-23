/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class HistoryItem;

namespace RealGram::TimedMedia {

// Photos, videos and voice messages with a timer and those for one viewing
// open as often as wanted, and the sender is not told of it.
[[nodiscard]] bool Kept();
void SetKept(bool kept);

// Whether it is such a message that somebody sent and nobody opened yet.
[[nodiscard]] bool Keeps(not_null<HistoryItem*> item);

} // namespace RealGram::TimedMedia
