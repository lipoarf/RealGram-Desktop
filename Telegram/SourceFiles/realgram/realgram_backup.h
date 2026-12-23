/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Ui {
class GenericBox;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace RealGram {

namespace Backup {

// WHY: the AI key is never in it: the file may be sent somewhere. Nor is the
// address the key goes to, which a file from someone else must not change.
[[nodiscard]] QByteArray Make();
// Puts a backup in place of what there is now. False: not a backup.
[[nodiscard]] bool Restore(const QByteArray &bytes);

} // namespace Backup

void BackupBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller);

} // namespace RealGram
