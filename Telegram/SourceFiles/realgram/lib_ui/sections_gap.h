/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtCore/QRect>

class QBrush;
class QPainter;

// The files of this folder are a part of the library lib_ui and not of the
// program: the library is somebody else's repository, so where it has to be
// different, its file is taken from here instead (see Telegram/CMakeLists.txt).

namespace RealGram::Islands {

// Settings, profiles and boxes are sections one under another with a grey gap
// between them. A gap gets round corners at its ends, so what is around it
// looks like cards. Part of the gap's height, "reach", belongs to the card.
//
// Zero leaves the gaps as they were.
void SetSectionsRounding(int radius, int reach);

// Paints nothing and gives false when the gap has to look like before.
[[nodiscard]] bool PaintSectionsGap(
	QPainter &p,
	const QRect &gap,
	const QBrush &brush,
	bool cardAbove,
	bool cardBelow);

} // namespace RealGram::Islands
