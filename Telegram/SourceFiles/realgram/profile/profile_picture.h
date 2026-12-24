/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class PeerData;

namespace Main {
class Session;
} // namespace Main

// A person's own picture behind their profile. A sticker set is the only
// place where one person may leave a picture for everybody without a server
// and without a chat, so the picture is two halves in a set of its own. Its
// name is made of the person's id and a number from the code in the "Bio".

namespace RealGram::Profile {

inline constexpr auto kPictureHalf = 512;
[[nodiscard]] QSize PictureSize();

// Null until it is loaded, and null for good if there is no such set.
[[nodiscard]] QImage LookupPicture(not_null<PeerData*> peer, uint32 number);

// Loads it if it was not asked for yet, fires when it is here.
[[nodiscard]] rpl::producer<> PictureLoads(
	not_null<PeerData*> peer,
	uint32 number);

// As if it was loaded: for the one just chosen and for looking at.
void KeepPicture(
	not_null<PeerData*> peer,
	uint32 number,
	const QImage &picture);

[[nodiscard]] uint32 NewPictureNumber();

// The picture has to be of PictureSize().
void UploadPicture(
	not_null<Main::Session*> session,
	uint32 number,
	const QImage &picture,
	Fn<void()> done,
	Fn<void(QString)> fail);
void DeletePicture(not_null<Main::Session*> session, uint32 number);

} // namespace RealGram::Profile
