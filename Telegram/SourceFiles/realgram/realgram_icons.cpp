/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_icons.h"

#include "ui/painter.h"
#include "ui/style/style_core.h"

#include <QtGui/QPainterPath>

namespace RealGram {
namespace {

constexpr auto kSide = 24.;

// A 24 by 24 field: "|" separates layers drawn one after another, ";" the
// shapes of a layer, of which each next one cuts a hole where it lies on
// another. A shape is "rect x y width height radius", "circle x y radius"
// or "path M ... L ... C ... Z".
[[nodiscard]] QString Description(Shape shape) {
	switch (shape) {
	case Shape::Voice: return u"rect 2.6 9.6 1.9 4.8 0.95 | rect 6.8 6.4 1.9 11.2 0.95 | rect 11.05 2.8 1.9 18.4 0.95 | rect 15.3 6.4 1.9 11.2 0.95 | rect 19.5 9.6 1.9 4.8 0.95"_q;
	case Shape::Robot: return u"circle 12 2.9 1.5 | rect 11.3 3.6 1.4 3.4 0 | rect 1.2 10.4 1.9 5.2 0.95 | rect 20.9 10.4 1.9 5.2 0.95 | rect 4 6.4 16 14 4.4; circle 8.8 12.2 1.65; circle 15.2 12.2 1.65; rect 8 16 8 1.7 0.85"_q;
	case Shape::Demon: return u"path M 3.2 1.8 C 2.4 5.4 3.4 8.1 5.5 9.6 C 4.8 10.8 4.5 12.2 4.5 13.5 C 4.5 18.1 7.8 22 12 22 C 16.2 22 19.5 18.1 19.5 13.5 C 19.5 12.2 19.2 10.8 18.5 9.6 C 20.6 8.1 21.6 5.4 20.8 1.8 C 19.6 4.4 17.8 5.8 15.6 6.4 C 14.5 6 13.3 5.8 12 5.8 C 10.7 5.8 9.5 6 8.4 6.4 C 6.2 5.8 4.4 4.4 3.2 1.8 Z; path M 7.2 11.4 L 11 13.3 C 10.7 14.7 9.6 15.2 8.6 14.7 C 7.7 14.2 7.1 12.9 7.2 11.4 Z; path M 16.8 11.4 L 13 13.3 C 13.3 14.7 14.4 15.2 15.4 14.7 C 16.3 14.2 16.9 12.9 16.8 11.4 Z; path M 8.2 16.9 C 9.3 17.7 10.6 18 12 18 C 13.4 18 14.7 17.7 15.8 16.9 C 15.2 19 13.8 20 12 20 C 10.2 20 8.8 19 8.2 16.9 Z"_q;
	case Shape::Radio: return u"rect 7 1.2 2.3 7.6 1.15 | rect 13.6 4.9 3 2.4 0.8 | rect 6 7 12 15.6 3; rect 8.5 9.7 7 3.7 1; rect 8.5 15.4 7 1.3 0.65; rect 8.5 18.1 7 1.3 0.65"_q;
	case Shape::Helium: return u"path M 12 1.2 C 16.5 1.2 19.6 4.6 19.6 8.9 C 19.6 13.2 16.3 16.7 13 17.6 L 14 19.4 L 10 19.4 L 11 17.6 C 7.7 16.7 4.4 13.2 4.4 8.9 C 4.4 4.6 7.5 1.2 12 1.2 Z; path M 7 8.9 C 6.9 6.2 8.5 4.2 10.9 3.8 C 11.7 3.7 11.9 4.9 11.2 5.1 C 9.4 5.7 8.4 7.1 8.4 8.9 C 8.4 9.8 7.1 9.8 7 8.9 Z | path M 11.4 20.3 L 12.7 20.3 C 12.9 21.4 11.9 21.7 12.2 23.2 L 10.9 23.2 C 10.6 21.7 11.6 21.4 11.4 20.3 Z"_q;
	}
	Unexpected("Shape in RealGram::Description.");
}

void AddShape(QPainterPath &path, const QString &shape) {
	const auto words = shape.split(' ', Qt::SkipEmptyParts);
	const auto number = [&](int index) {
		return (index < words.size()) ? words[index].toDouble() : 0.;
	};
	const auto kind = words.value(0);
	if (kind == u"rect"_q) {
		path.addRoundedRect(
			QRectF(number(1), number(2), number(3), number(4)),
			number(5),
			number(5));
	} else if (kind == u"circle"_q) {
		path.addEllipse(
			QPointF(number(1), number(2)),
			number(3),
			number(3));
	} else if (kind == u"path"_q) {
		auto index = 1;
		const auto point = [&] {
			index += 2;
			return QPointF(number(index - 2), number(index - 1));
		};
		while (index < words.size()) {
			const auto command = words[index++];
			if (command == u"M"_q) {
				path.moveTo(point());
			} else if (command == u"L"_q) {
				path.lineTo(point());
			} else if (command == u"C"_q) {
				const auto first = point();
				const auto second = point();
				path.cubicTo(first, second, point());
			} else {
				path.closeSubpath();
			}
		}
	}
}

[[nodiscard]] std::vector<QPainterPath> ParseLayers(Shape shape) {
	auto result = std::vector<QPainterPath>();
	for (const auto &layer : Description(shape).split('|')) {
		auto path = QPainterPath();
		path.setFillRule(Qt::OddEvenFill);
		for (const auto &part : layer.split(';')) {
			AddShape(path, part);
		}
		result.push_back(std::move(path));
	}
	return result;
}

[[nodiscard]] const std::vector<QPainterPath> &Layers(Shape shape) {
	static auto cache = base::flat_map<Shape, std::vector<QPainterPath>>();
	const auto i = cache.find(shape);
	return (i != end(cache))
		? i->second
		: cache.emplace(shape, ParseLayers(shape)).first->second;
}

} // namespace

void PaintShape(
		QPainter &p,
		Shape shape,
		const QRectF &rect,
		const QColor &color) {
	const auto scale = std::min(rect.width(), rect.height()) / kSide;
	auto hq = PainterHighQualityEnabler(p);
	p.save();
	p.translate(
		rect.center().x() - scale * kSide / 2.,
		rect.center().y() - scale * kSide / 2.);
	p.scale(scale, scale);
	for (const auto &path : Layers(shape)) {
		p.fillPath(path, color);
	}
	p.restore();
}

namespace Colors {

IconColors Violet() {
	return { QColor(156, 92, 255), QColor(89, 48, 209) };
}

IconColors Ai() {
	return { QColor(92, 140, 255), QColor(148, 69, 242) };
}

IconColors Red() {
	return { QColor(255, 107, 97), QColor(227, 51, 56) };
}

IconColors Orange() {
	return { QColor(255, 158, 61), QColor(245, 97, 31) };
}

IconColors Yellow() {
	return { QColor(255, 194, 51), QColor(245, 138, 26) };
}

IconColors Green() {
	return { QColor(92, 204, 128), QColor(41, 158, 102) };
}

IconColors Blue() {
	return { QColor(51, 184, 250), QColor(31, 122, 230) };
}

IconColors Pink() {
	return { QColor(250, 92, 143), QColor(217, 41, 102) };
}

IconColors Gray() {
	return { QColor(115, 120, 135), QColor(69, 74, 87) };
}

} // namespace Colors

void PaintColoredIcon(
		QPainter &p,
		const QRect &rect,
		const IconColors &colors,
		Fn<void(QPainter &p, const QRectF &rect)> glyph) {
	auto hq = PainterHighQualityEnabler(p);
	const auto radius = rect.width() * 0.235;
	auto gradient = QLinearGradient(rect.topLeft(), rect.bottomRight());
	gradient.setColorAt(0., colors.top);
	gradient.setColorAt(1., colors.bottom);
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawRoundedRect(rect, radius, radius);
	const auto side = rect.width() * 0.56;
	glyph(p, QRectF(
		rect.x() + (rect.width() - side) / 2.,
		rect.y() + (rect.height() - side) / 2.,
		side,
		side));
}

void PaintColoredIcon(
		QPainter &p,
		const QRect &rect,
		const IconColors &colors,
		const style::icon &icon) {
	PaintColoredIcon(p, rect, colors, [&](QPainter &p, const QRectF &inner) {
		// The largest image there is of the icon, to be scaled down.
		const auto image = icon.instance(Qt::white, 300, true);
		const auto scale = std::min(
			inner.width() / image.width(),
			inner.height() / image.height());
		const auto size = QSizeF(image.size()) * scale;
		p.drawImage(
			QRectF(
				QPointF(
					inner.center().x() - size.width() / 2.,
					inner.center().y() - size.height() / 2.),
				size),
			image);
	});
}

} // namespace RealGram
