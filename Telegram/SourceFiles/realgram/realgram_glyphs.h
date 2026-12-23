/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram {

// Line icons by name, drawn as vectors at any size and in any colour.
void PaintGlyph(
	QPainter &p,
	const QString &name,
	const QRectF &rect,
	const QColor &color);
[[nodiscard]] bool HasGlyph(const QString &name);

} // namespace RealGram
