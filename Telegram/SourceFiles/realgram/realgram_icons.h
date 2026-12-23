/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace RealGram {

// RealGram's own icons, drawn as vector paths: it never uses emoji.
enum class Shape {
	Voice,
	Robot,
	Demon,
	Radio,
	Helium,
};

void PaintShape(
	QPainter &p,
	Shape shape,
	const QRectF &rect,
	const QColor &color);

struct IconColors {
	QColor top;
	QColor bottom;
};

namespace Colors {

[[nodiscard]] IconColors Violet();
[[nodiscard]] IconColors Ai();
[[nodiscard]] IconColors Red();
[[nodiscard]] IconColors Orange();
[[nodiscard]] IconColors Yellow();
[[nodiscard]] IconColors Green();
[[nodiscard]] IconColors Blue();
[[nodiscard]] IconColors Pink();
[[nodiscard]] IconColors Gray();

} // namespace Colors

// A rounded square of the colours with a white icon in its middle.
void PaintColoredIcon(
	QPainter &p,
	const QRect &rect,
	const IconColors &colors,
	Fn<void(QPainter &p, const QRectF &rect)> glyph);
void PaintColoredIcon(
	QPainter &p,
	const QRect &rect,
	const IconColors &colors,
	const style::icon &icon);

} // namespace RealGram
