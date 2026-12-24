/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/profile/profile_scenes.h"

#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>

namespace RealGram::Profile {
namespace {

constexpr auto kPi = 3.14159265358979323846;
constexpr auto kTau = 2. * kPi;
constexpr auto kReach = 0.17;
constexpr auto kSample = 48;

[[nodiscard]] QColor Rgb(uint32_t value, double opacity = 1.) {
	auto result = QColor::fromRgb(QRgb(0xFF000000U | value));
	result.setAlphaF(std::clamp(opacity, 0., 1.));
	return result;
}

[[nodiscard]] QColor WithOpacity(QColor color, double opacity) {
	color.setAlphaF(std::clamp(opacity, 0., 1.));
	return color;
}

void Glow(
		QPainter &p,
		QPointF center,
		double radius,
		const QColor &color,
		double opacity) {
	auto gradient = QRadialGradient(center, radius);
	gradient.setColorAt(0., WithOpacity(color, opacity));
	gradient.setColorAt(0.4, WithOpacity(color, opacity * 0.45));
	gradient.setColorAt(1., WithOpacity(color, 0.));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(center, radius, radius);
}

// The line around a picture, walked by its length: a picture may be round
// or have round corners only, and what is on the line must know its way.
class Line final {
public:
	Line(const QRectF &picture, double radius, double away)
	: _rect(picture.marginsAdded({ away, away, away, away }))
	, _radius(std::min(
		radius + away,
		std::min(_rect.width(), _rect.height()) / 2.)) {
		_path.addRoundedRect(_rect, _radius, _radius);
		_length = _path.length();
	}

	[[nodiscard]] const QPainterPath &path() const {
		return _path;
	}
	[[nodiscard]] double length() const {
		return _length;
	}
	[[nodiscard]] QPointF center() const {
		return _rect.center();
	}

	// From the middle of the upper side, clockwise.
	[[nodiscard]] QPointF at(double part) const {
		const auto side = std::max(_rect.width() - 2. * _radius, 0.);
		const auto fall = std::max(_rect.height() - 2. * _radius, 0.);
		const auto arc = _radius * kPi / 2.;
		const auto full = 2. * side + 2. * fall + 4. * arc;
		auto left = (part - std::floor(part)) * full;
		const auto turn = [&](QPointF middle, double from) {
			const auto angle = from + left / std::max(_radius, 0.001);
			return middle
				+ QPointF(std::cos(angle), std::sin(angle)) * _radius;
		};
		const auto x1 = _rect.left() + _radius;
		const auto x2 = _rect.right() - _radius;
		const auto y1 = _rect.top() + _radius;
		const auto y2 = _rect.bottom() - _radius;
		if (left < side / 2.) {
			return { _rect.center().x() + left, _rect.top() };
		}
		left -= side / 2.;
		if (left < arc) {
			return turn({ x2, y1 }, -kPi / 2.);
		}
		left -= arc;
		if (left < fall) {
			return { _rect.right(), y1 + left };
		}
		left -= fall;
		if (left < arc) {
			return turn({ x2, y2 }, 0.);
		}
		left -= arc;
		if (left < side) {
			return { x2 - left, _rect.bottom() };
		}
		left -= side;
		if (left < arc) {
			return turn({ x1, y2 }, kPi / 2.);
		}
		left -= arc;
		if (left < fall) {
			return { _rect.left(), y2 - left };
		}
		left -= fall;
		if (left < arc) {
			return turn({ x1, y1 }, kPi);
		}
		left -= arc;
		return { x1 + left, _rect.top() };
	}

	// Away from the picture.
	[[nodiscard]] QPointF out(double part) const {
		const auto way = at(part + 0.002) - at(part - 0.002);
		const auto length = std::hypot(way.x(), way.y());
		return (length > 0.)
			? QPointF(way.y(), -way.x()) / length
			: QPointF(0., -1.);
	}

private:
	QRectF _rect;
	double _radius = 0.;
	double _length = 0.;
	QPainterPath _path;

};

void Stroke(
		QPainter &p,
		const Line &line,
		const QBrush &brush,
		double width) {
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(brush, width));
	p.drawPath(line.path());
}

[[nodiscard]] QConicalGradient Turning(
		const Line &line,
		const std::vector<QColor> &colors,
		double turn) {
	auto result = QConicalGradient(
		line.center(),
		-360. * (turn - std::floor(turn)));
	for (auto i = 0; i <= int(colors.size()); ++i) {
		result.setColorAt(
			i / double(colors.size()),
			colors[i % colors.size()]);
	}
	return result;
}

void Petal(QPainter &p, double size) {
	auto path = QPainterPath();
	path.moveTo(0., 0.);
	path.cubicTo(
		-size * 0.75, -size * 0.35,
		-size * 0.5, -size * 1.05,
		-size * 0.12, -size);
	path.lineTo(0., -size * 0.8);
	path.lineTo(size * 0.12, -size);
	path.cubicTo(
		size * 0.5, -size * 1.05,
		size * 0.75, -size * 0.35,
		0., 0.);
	auto gradient = QLinearGradient(0., 0., 0., -size);
	gradient.setColorAt(0., Rgb(0xF27FAE));
	gradient.setColorAt(0.5, Rgb(0xFFCBDF));
	gradient.setColorAt(1., Rgb(0xFFF3F8));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawPath(path);
}

void Flower(QPainter &p, QPointF center, double size, double angle) {
	p.save();
	p.translate(center);
	p.rotate(angle);
	for (auto i = 0; i != 5; ++i) {
		Petal(p, size);
		p.rotate(72.);
	}
	p.setBrush(Rgb(0xE0487F));
	p.drawEllipse(QPointF(), size * 0.17, size * 0.17);
	p.restore();
}

void Leaf(QPainter &p, QPointF foot, QPointF way, double size) {
	p.save();
	p.translate(foot);
	p.rotate(std::atan2(way.y(), way.x()) * 180. / kPi);
	auto path = QPainterPath();
	path.moveTo(0., 0.);
	path.quadTo(size * 0.42, -size * 0.42, size, 0.);
	path.quadTo(size * 0.42, size * 0.42, 0., 0.);
	auto gradient = QLinearGradient(0., 0., size, 0.);
	gradient.setColorAt(0., Rgb(0xC48A2C));
	gradient.setColorAt(0.6, Rgb(0xFFE08C));
	gradient.setColorAt(1., Rgb(0xFFF6CF));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawPath(path);
	p.restore();
}

} // namespace

double FrameReach() {
	return kReach;
}

void PaintFrame(
		QPainter &p,
		const QRectF &picture,
		double radius,
		Frame frame,
		double seconds) {
	if (frame == Frame::None || picture.isEmpty()) {
		return;
	}
	const auto unit = picture.width() / 80.;
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	const auto line = [&](double away) {
		return Line(picture, radius, away * unit);
	};
	// Only outside: the picture itself stays clean.
	const auto soft = [&](double away, const QColor &color, double opacity) {
		const auto steps = 12;
		for (auto i = 0; i != steps; ++i) {
			const auto wide = 1. + 0.72 * i;
			Stroke(
				p,
				line(away - 1.2 + wide / 2.),
				WithOpacity(color, opacity * 0.13),
				wide * unit);
		}
	};
	switch (frame) {
	case Frame::None: break;
	case Frame::Violet: {
		const auto way = line(4.5);
		soft(4.5, Rgb(0x8E5CFF), 0.8);
		Stroke(p, way, Turning(way, {
			Rgb(0x8E5CFF),
			Rgb(0xFF6FC4),
			Rgb(0x5C8DFF),
		}, seconds * 0.12), 3. * unit);
	} break;
	case Frame::Neon: {
		const auto way = line(5.);
		const auto beat = 0.8 + 0.2 * std::sin(seconds * 2.6);
		soft(5., Rgb(0x23E7FF), beat);
		Stroke(p, way, Rgb(0x23E7FF), 2.6 * unit);
		Stroke(p, way, Rgb(0xE9FEFF), 1.1 * unit);
	} break;
	case Frame::Gold: {
		const auto way = line(4.5);
		soft(4.5, Rgb(0xFFB93D), 0.4);
		Stroke(p, way, Turning(way, {
			Rgb(0x9A661B),
			Rgb(0xFFF2BE),
			Rgb(0xC98A2B),
			Rgb(0xFFE08C),
			Rgb(0x8A5A18),
			Rgb(0xFFF7D6),
			Rgb(0xD59B38),
		}, seconds * 0.08), 3.4 * unit);
		Stroke(p, line(7.6), Rgb(0xFFE7A6, 0.75), 0.8 * unit);
	} break;
	case Frame::Rainbow: {
		const auto way = line(4.8);
		Stroke(p, way, Turning(way, {
			Rgb(0xFF4D6D),
			Rgb(0xFF9F43),
			Rgb(0xFFE14D),
			Rgb(0x4DE38A),
			Rgb(0x3FC8FF),
			Rgb(0x7B6BFF),
			Rgb(0xE05CFF),
		}, seconds * 0.2), 3.6 * unit);
	} break;
	case Frame::Fire: {
		const auto way = line(3.2);
		soft(3.2, Rgb(0xFF6A1F), 0.7);
		const auto tongues = 46;
		for (auto layer = 0; layer != 2; ++layer) {
			p.setPen(Qt::NoPen);
			p.setBrush(layer ? Rgb(0xFFD257) : Rgb(0xFF6A24));
			for (auto i = 0; i != tongues; ++i) {
				const auto part = (i + 0.5 * layer) / double(tongues);
				const auto wave = 0.5
					+ 0.32 * std::sin(seconds * 6.1 + i * 2.3)
					+ 0.18 * std::sin(seconds * 9.7 + i * 5.1);
				const auto tall = (layer ? 3.4 : 5.2) * unit
					+ (layer ? 3. : 4.4) * unit * wave;
				const auto foot = way.at(part);
				const auto out = way.out(part);
				const auto side = QPointF(-out.y(), out.x()) * (3.2 * unit);
				const auto lean = side
					* (0.7 * std::sin(seconds * 4. + i * 1.7));
				auto path = QPainterPath();
				path.moveTo(foot + side);
				path.quadTo(
					foot + side * 0.8 + out * tall * 0.45,
					foot + out * tall + lean);
				path.quadTo(
					foot - side * 0.8 + out * tall * 0.45,
					foot - side);
				path.closeSubpath();
				p.drawPath(path);
			}
		}
		Stroke(p, line(2.6), Rgb(0xFFF0B0), 1.6 * unit);
	} break;
	case Frame::Ice: {
		const auto way = line(3.6);
		soft(3.6, Rgb(0x7FD4FF), 0.6);
		const auto count = 30;
		for (auto i = 0; i != count; ++i) {
			const auto part = i / double(count);
			const auto long_ = (i % 3) ? 0.55 : 1.;
			const auto light = 0.7
				+ 0.3 * std::sin(seconds * 1.8 + i * 2.1);
			const auto foot = way.at(part);
			const auto out = way.out(part);
			const auto side = QPointF(-out.y(), out.x()) * (2. * unit);
			const auto top = foot + out * (8.6 * long_ * unit);
			auto gradient = QLinearGradient(foot, top);
			gradient.setColorAt(0., Rgb(0x8FD8FF, 0.95));
			gradient.setColorAt(1., Rgb(0xFFFFFF, light));
			p.setPen(Qt::NoPen);
			p.setBrush(gradient);
			p.drawPolygon(QPolygonF({ foot + side, top, foot - side }));
		}
		Stroke(p, way, Rgb(0xDDF4FF), 2. * unit);
	} break;
	case Frame::Sakura: {
		const auto way = line(4.);
		Stroke(p, way, Rgb(0x8A5570), 1.8 * unit);
		const auto count = 11;
		for (auto i = 0; i != count; ++i) {
			const auto part = i / double(count) + 0.03;
			const auto sway = 9. * std::sin(seconds * 1.1 + i * 1.9);
			const auto size = ((i % 3) ? 5. : 7.4) * unit;
			Flower(p, way.at(part), size, i * 40. + sway);
		}
	} break;
	case Frame::Orbit: {
		const auto way = line(5.4);
		Stroke(p, way, Rgb(0xFFFFFF, 0.35), 1. * unit);
		const auto moons = std::array<std::pair<QColor, double>, 3>{ {
			{ Rgb(0xFFC56B), 3.5 },
			{ Rgb(0x6FE0FF), 2.7 },
			{ Rgb(0xD58BFF), 2.2 },
		} };
		for (auto i = 0; i != int(moons.size()); ++i) {
			const auto &[color, size] = moons[i];
			const auto part = seconds * 0.11 + i / double(moons.size());
			for (auto tail = 16; tail > 0; --tail) {
				const auto light = 1. - tail / 17.;
				p.setPen(Qt::NoPen);
				p.setBrush(WithOpacity(color, 0.5 * light * light));
				const auto dot = size * unit * (0.3 + 0.6 * light);
				p.drawEllipse(way.at(part - tail * 0.0085), dot, dot);
			}
			Glow(p, way.at(part), size * 2.4 * unit, color, 0.8);
			p.setBrush(color);
			p.drawEllipse(way.at(part), size * unit, size * unit);
			p.setBrush(Rgb(0xFFFFFF, 0.8));
			p.drawEllipse(
				way.at(part) - QPointF(size, size) * 0.3 * unit,
				size * 0.3 * unit,
				size * 0.3 * unit);
		}
	} break;
	case Frame::Pulse: {
		Stroke(p, line(3.4), Rgb(0xFFFFFF, 0.95), 1.8 * unit);
		for (auto i = 0; i != 3; ++i) {
			const auto part = seconds * 0.42 + i / 3.;
			const auto wave = part - std::floor(part);
			Stroke(
				p,
				line(3.4 + 9.4 * wave),
				Rgb(0xFFFFFF, 0.65 * (1. - wave)),
				1.6 * unit);
		}
	} break;
	case Frame::Garland: {
		const auto way = line(5.);
		Stroke(p, way, Rgb(0x1E5B3C), 1.5 * unit);
		const auto colors = std::array<uint32_t, 5>{ {
			0xFF4D5E, 0xFFD24D, 0x4DE08A, 0x4DB8FF, 0xFF7BD0,
		} };
		const auto count = 20;
		for (auto i = 0; i != count; ++i) {
			const auto part = i / double(count);
			const auto color = Rgb(colors[i % colors.size()]);
			const auto light = std::pow(
				0.5 + 0.5 * std::sin(seconds * 2.4 + (i % 4) * kTau / 4.),
				1.5);
			const auto center = way.at(part) + way.out(part) * (1.8 * unit);
			Glow(p, center, 7. * unit, color, 0.25 + 0.65 * light);
			p.setPen(Qt::NoPen);
			p.setBrush(color.lighter(100 + int(45 * light)));
			p.drawEllipse(center, 2.4 * unit, 2.4 * unit);
			p.setBrush(Rgb(0xFFFFFF, 0.35 + 0.6 * light));
			p.drawEllipse(
				center - QPointF(0.7, 0.8) * unit,
				0.8 * unit,
				0.8 * unit);
		}
	} break;
	case Frame::Laurel: {
		const auto way = line(4.2);
		Stroke(p, line(2.4), Rgb(0xFFE39A), 1.3 * unit);
		const auto count = 13;
		for (auto side = 0; side != 2; ++side) {
			const auto sign = side ? 1. : -1.;
			for (auto i = 0; i != count; ++i) {
				const auto part = 0.5 + sign * (0.025 + 0.41 * i / count);
				const auto out = way.out(part);
				const auto along = QPointF(-out.y(), out.x()) * sign;
				const auto size = (9.4 - 0.32 * i) * unit
					* (1. + 0.04 * std::sin(seconds * 1.6 + i));
				Leaf(p, way.at(part), out * 0.72 + along * 0.9, size);
			}
		}
	} break;
	}
	p.restore();
}

QColor EdgeColor(const QImage &picture) {
	if (picture.isNull()) {
		return QColor(0x40, 0x40, 0x50);
	}
	const auto small = picture.scaled(
		kSample,
		kSample,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_RGB32);
	auto r = 0.;
	auto g = 0.;
	auto b = 0.;
	auto count = 0;
	// The letters and the buttons are in the lower half.
	for (auto y = kSample / 2; y != kSample; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(small.constScanLine(y));
		for (auto x = 0; x != kSample; ++x) {
			r += qRed(line[x]);
			g += qGreen(line[x]);
			b += qBlue(line[x]);
			++count;
		}
	}
	auto result = QColor(int(r / count), int(g / count), int(b / count));
	const auto light = result.lightnessF();
	if (light > 0.40) {
		result.setHslF(
			std::max(result.hslHueF(), 0.f),
			result.hslSaturationF(),
			0.40f);
	}
	return result;
}

double ShadeFor(const QImage &picture) {
	if (picture.isNull()) {
		return 1.;
	}
	const auto small = picture.scaled(
		kSample,
		kSample,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_RGB32);
	auto sum = 0.;
	auto count = 0;
	for (auto y = kSample / 2; y != kSample; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(small.constScanLine(y));
		for (auto x = 0; x != kSample; ++x) {
			sum += (0.299 * qRed(line[x])
				+ 0.587 * qGreen(line[x])
				+ 0.114 * qBlue(line[x])) / 255.;
			++count;
		}
	}
	return std::clamp(0.35 + (sum / count - 0.2) * 1.6, 0.35, 1.);
}

std::vector<QColor> ColorsAround(const QColor &color) {
	const auto gray = (color.hslSaturationF() < 0.12f);
	const auto hue = gray ? 0.72 : double(std::max(color.hslHueF(), 0.f));
	const auto strength = gray
		? 0.16
		: std::clamp(double(color.hslSaturationF()), 0.35, 0.72);
	const auto make = [&](double shift, double light) {
		const auto turned = hue + shift + 1.;
		return QColor::fromHslF(
			float(turned - std::floor(turned)),
			float(strength),
			float(light));
	};
	return {
		make(0., 0.40),
		make(0.07, 0.30),
		make(-0.08, 0.34),
		make(0.02, 0.18),
	};
}

std::vector<QColor> PictureColors(const QImage &picture) {
	if (picture.isNull()) {
		return ColorsAround(QColor(0x7B, 0x5C, 0xFF));
	}
	const auto small = picture.scaled(
		kSample,
		kSample,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_ARGB32);
	struct Sum {
		double weight = 0.;
		double saturation = 0.;
		double sin = 0.;
		double cos = 0.;
	};
	auto sums = std::array<Sum, 12>();
	auto colored = 0.;
	auto all = 0.;
	for (auto y = 0; y != kSample; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(small.constScanLine(y));
		for (auto x = 0; x != kSample; ++x) {
			const auto color = QColor::fromRgb(line[x]);
			if (qAlpha(line[x]) < 128) {
				continue;
			}
			const auto saturation = double(color.hslSaturationF());
			const auto light = double(color.lightnessF());
			const auto weight = saturation * (1. - std::abs(light * 2. - 1.));
			all += 1.;
			if (weight < 0.06) {
				continue;
			}
			const auto hue = double(std::max(color.hslHueF(), 0.f));
			auto &sum = sums[std::min(int(hue * sums.size()), 11)];
			sum.weight += weight;
			sum.saturation += saturation * weight;
			sum.sin += std::sin(hue * kTau) * weight;
			sum.cos += std::cos(hue * kTau) * weight;
			colored += weight;
		}
	}
	if (all <= 0. || colored < all * 0.03) {
		// A black and white picture stays such.
		return ColorsAround(QColor(0x60, 0x60, 0x68));
	}
	auto order = std::array<int, 12>();
	for (auto i = 0; i != int(order.size()); ++i) {
		order[i] = i;
	}
	std::sort(begin(order), end(order), [&](int a, int b) {
		return sums[a].weight > sums[b].weight;
	});
	const auto hueOf = [&](const Sum &sum) {
		const auto hue = std::atan2(sum.sin, sum.cos) / kTau;
		return hue - std::floor(hue);
	};
	const auto &first = sums[order[0]];
	const auto &next = sums[order[1]];
	const auto strength = std::clamp(
		first.saturation / first.weight,
		0.30,
		0.70);
	const auto main = hueOf(first);
	const auto other = (next.weight > first.weight * 0.25)
		? hueOf(next)
		: (main + 0.07);
	const auto make = [&](double hue, double light) {
		const auto turned = hue + 1.;
		return QColor::fromHslF(
			float(turned - std::floor(turned)),
			float(strength),
			float(light));
	};
	return {
		make(main, 0.40),
		make(other, 0.32),
		make(main - 0.06, 0.34),
		make(main + 0.02, 0.18),
	};
}

void PaintGlow(
		QPainter &p,
		const QRectF &rect,
		const std::vector<QColor> &colors) {
	if (colors.size() < 4 || rect.isEmpty()) {
		return;
	}
	auto gradient = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	gradient.setColorAt(0., colors[0]);
	gradient.setColorAt(1., colors[3]);
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setClipRect(rect, Qt::IntersectClip);
	p.fillRect(rect, gradient);
	const auto at = [&](double x, double y) {
		return QPointF(
			rect.x() + rect.width() * x,
			rect.y() + rect.height() * y);
	};
	const auto size = std::max(rect.width(), rect.height());
	Glow(p, at(0.08, 0.15), size * 0.55, colors[1], 0.9);
	Glow(p, at(0.95, 0.35), size * 0.60, colors[2], 0.9);
	Glow(p, at(0.5, 0.28), size * 0.30, colors[0].lighter(135), 0.55);
	p.restore();
}

} // namespace RealGram::Profile
