/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Ui {
class GenericBox;
} // namespace Ui

namespace RealGram {

struct EditBoxArgs {
	QString title;
	QString value;
	QString placeholder;
	int limit = 0;
	bool multiline = false;
	Fn<void(const QString &)> save;
};
void EditBox(not_null<Ui::GenericBox*> box, EditBoxArgs &&args);

} // namespace RealGram
