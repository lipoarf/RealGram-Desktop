/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtGui/QPainterPath>

class QPainter;

namespace RealGram::Islands {

// The window as separate panels with round corners, the way it is on the
// iPhone: the folders, the chats, the chat, what is open beside it, and inside
// of the chat its header and its message field floating over the wallpaper.
//
// Without it every size below is zero, so code that lays things out may add
// them always. It is read once, at start: a change needs a restart.
[[nodiscard]] bool Enabled();
[[nodiscard]] bool EnabledAfterRestart();
void SetEnabledAfterRestart(bool enabled);

// Has to be called after the styles are loaded and before the first widget.
void Start();

// Around the panels of the window and between them.
[[nodiscard]] int Gap();
[[nodiscard]] int TopGap();
[[nodiscard]] int Radius();

// Around the bars that float in a chat.
[[nodiscard]] int Inner();
[[nodiscard]] int InnerRadius();

// A rectangle with the corners of the iPhone: they start to bend earlier than
// a circle would and have no visible joint with the sides.
[[nodiscard]] QPainterPath Rounded(const QRectF &rect, double radius);

// What is behind the panels, the window's title has the same colour.
void FillBase(QPainter &p, const QRect &rect);
void PaintShadow(QPainter &p, const QRect &panel);

// The upper end of a section at the bottom of what is over it.
void PaintSectionTop(QPainter &p, const QRect &above, const QBrush &section);
[[nodiscard]] QColor BorderColor();

// A panel that has nothing but its own background to make round, like a list
// of suggestions over a message field.
void FillPanel(QPainter &p, const QRect &panel, const QBrush &brush);

// A row of a list: the highlight does not touch the list's sides.
void FillRow(
	QPainter &p,
	const QRect &row,
	const QBrush &list,
	const QBrush *highlight);
[[nodiscard]] QImage RowRippleMask(QSize size);

} // namespace RealGram::Islands
