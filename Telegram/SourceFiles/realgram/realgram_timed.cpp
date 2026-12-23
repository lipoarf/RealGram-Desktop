/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_timed.h"

#include "data/data_media_types.h"
#include "history/history_item.h"
#include "realgram/realgram_storage.h"

namespace RealGram::TimedMedia {
namespace {

[[nodiscard]] QString Key() {
	return u"media.keepTimed"_q;
}

} // namespace

bool Kept() {
	return Storage::Read(Key()).toBool(true);
}

void SetKept(bool kept) {
	Storage::Write(Key(), kept);
}

bool Keeps(not_null<HistoryItem*> item) {
	const auto media = item->media();
	return media
		&& media->ttlSeconds()
		&& item->isIncomingUnreadMedia()
		&& Kept();
}

} // namespace RealGram::TimedMedia
