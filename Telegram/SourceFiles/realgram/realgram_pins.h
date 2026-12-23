/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

class History;

namespace Data {
class Folder;
class Session;
} // namespace Data

namespace Dialogs {
class Key;
} // namespace Dialogs

namespace Main {
class Session;
} // namespace Main

namespace RealGram::Pins {

// WHY: past Telegram's limit a chat is pinned on this computer only. The
// server never hears of such pins, so whatever it says of a chat they stay,
// and they are left out of everything that is sent to it.
[[nodiscard]] bool Unlimited();
void SetUnlimited(bool unlimited);

// The pinned lists hold this many more chats than Telegram allows.
[[nodiscard]] int ExtraLimit();

[[nodiscard]] bool IsLocal(Dialogs::Key key);
[[nodiscard]] int CountLocal(const std::vector<Dialogs::Key> &order);

// The server says whether a chat is pinned. Returns whether it is to be: a
// chat pinned there is no longer pinned only here.
[[nodiscard]] bool Decide(Dialogs::Key key, bool pinned);

// After the server's list replaced the one on screen.
void Restore(not_null<Data::Session*> owner, Data::Folder *folder);

// False when this is for the server.
[[nodiscard]] bool Toggle(not_null<History*> history, bool pinned);
void Forget(not_null<History*> history);
void SaveOrder(
	not_null<Main::Session*> session,
	Data::Folder *folder,
	const std::vector<Dialogs::Key> &order);

// Asks for the pinned chats that are too far down the list to be loaded.
void Load(not_null<Main::Session*> session);

} // namespace RealGram::Pins
