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
#include <functional>

namespace RealGram::Profile {
namespace {

constexpr auto kPi = 3.14159265358979323846;
constexpr auto kTau = 2. * kPi;

// The same numbers every time, for every thing its own.
[[nodiscard]] double Random(int index, int salt) {
	auto value = uint32_t(index) * 374761393U + uint32_t(salt) * 668265263U;
	value = (value ^ (value >> 13)) * 1274126177U;
	value ^= (value >> 16);
	return (value & 0xFFFFFFU) / double(0x1000000);
}

[[nodiscard]] double Fract(double value) {
	return value - std::floor(value);
}

[[nodiscard]] QColor Rgb(uint32_t value, double opacity = 1.) {
	auto result = QColor::fromRgb(QRgb(0xFF000000U | value));
	result.setAlphaF(std::clamp(opacity, 0., 1.));
	return result;
}

[[nodiscard]] QColor Mix(const QColor &a, const QColor &b, double part) {
	const auto mix = [&](double x, double y) {
		return std::clamp(x + (y - x) * part, 0., 1.);
	};
	return QColor::fromRgbF(
		mix(a.redF(), b.redF()),
		mix(a.greenF(), b.greenF()),
		mix(a.blueF(), b.blueF()),
		mix(a.alphaF(), b.alphaF()));
}

[[nodiscard]] QColor WithOpacity(QColor color, double opacity) {
	color.setAlphaF(std::clamp(opacity, 0., 1.));
	return color;
}

using Stops = std::vector<std::pair<double, QColor>>;

void FillDown(QPainter &p, const QRectF &rect, const Stops &stops) {
	auto gradient = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	for (const auto &[at, color] : stops) {
		gradient.setColorAt(at, color);
	}
	p.fillRect(rect, gradient);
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
	gradient.setColorAt(0.7, WithOpacity(color, opacity * 0.13));
	gradient.setColorAt(1., WithOpacity(color, 0.));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(center, radius, radius);
}

void Dot(QPainter &p, QPointF center, double radius, const QColor &color) {
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawEllipse(center, radius, radius);
}

// A smooth line that never repeats within a banner.
[[nodiscard]] double Wander(double x, int salt) {
	const auto phase = [&](int index) {
		return Random(index, salt) * kTau;
	};
	return (std::sin(x * 1.00 + phase(1)) * 0.50)
		+ (std::sin(x * 2.17 + phase(2)) * 0.27)
		+ (std::sin(x * 4.31 + phase(3)) * 0.14)
		+ (std::sin(x * 8.93 + phase(4)) * 0.09);
}

// The same, but with sharp tops.
[[nodiscard]] double Ridge(double x, int salt) {
	const auto triangle = [&](double value, int index) {
		const auto part = Fract(value + Random(index, salt));
		return 1. - std::abs(part * 2. - 1.);
	};
	return triangle(x * 0.31, 1) * 0.56
		+ triangle(x * 0.83, 2) * 0.27
		+ triangle(x * 2.10, 3) * 0.12
		+ triangle(x * 5.30, 4) * 0.05;
}

struct Place {
	QRectF rect;
	double unit = 1.;

	Place(const QRectF &rect, double units)
	: rect(rect)
	, unit(rect.height() / units) {
	}

	// Across from 0 to 1, down from 0 to 1.
	[[nodiscard]] QPointF at(double x, double y) const {
		return {
			rect.x() + rect.width() * x,
			rect.y() + rect.height() * y,
		};
	}
	[[nodiscard]] double width() const {
		return rect.width() / unit;
	}
	[[nodiscard]] double height() const {
		return rect.height() / unit;
	}
	// How many things to scatter: a wide banner takes more of them.
	[[nodiscard]] int count(int normal) const {
		const auto times = (width() / 400.)
			* std::sqrt(height() / kSceneUnits);
		return std::clamp(int(normal * times), normal / 2, normal * 4);
	}
};

[[nodiscard]] QPainterPath Land(
		const Place &place,
		Fn<double(double)> top) {
	auto path = QPainterPath();
	const auto &rect = place.rect;
	path.moveTo(rect.bottomLeft());
	const auto step = 2.5 * place.unit;
	for (auto x = 0.; x < rect.width() + step; x += step) {
		path.lineTo(
			rect.x() + x,
			rect.y() + rect.height() * top(x / place.unit));
	}
	path.lineTo(rect.bottomRight() + QPointF(step, 0.));
	path.closeSubpath();
	return path;
}

void Stars(
		QPainter &p,
		const Place &place,
		int normal,
		int salt,
		double till) {
	for (auto i = 0, count = place.count(normal); i != count; ++i) {
		const auto y = std::pow(Random(i, salt + 1), 1.3) * till;
		const auto size = 0.4 + std::pow(Random(i, salt + 2), 3.) * 0.8;
		Dot(
			p,
			place.at(Random(i, salt), y),
			size * place.unit,
			Rgb(0xFFFFFF, 0.25 + 0.55 * Random(i, salt + 3)));
	}
}

// Some of the stars are bright and shine now more, now less.
void Twinkle(
		QPainter &p,
		const Place &place,
		int normal,
		int salt,
		double till,
		double seconds) {
	for (auto i = 0, count = place.count(normal); i != count; ++i) {
		const auto speed = 0.12 + 0.16 * Random(i, salt + 4);
		const auto wave = std::sin(
			(seconds * speed + Random(i, salt + 5)) * kTau);
		const auto light = std::pow(0.5 + 0.5 * wave, 2.);
		if (light < 0.02) {
			continue;
		}
		const auto center = place.at(
			Random(i, salt),
			Random(i, salt + 1) * till);
		const auto size = (0.8 + 0.9 * Random(i, salt + 2)) * place.unit;
		Glow(p, center, size * 5., Rgb(0xDCE6FF), 0.45 * light);
		Dot(p, center, size * 0.75, Rgb(0xFFFFFF, light));
		const auto ray = size * 4.2 * light;
		p.setPen(QPen(Rgb(0xFFFFFF, 0.5 * light), 0.5 * place.unit));
		p.drawLine(center - QPointF(ray, 0), center + QPointF(ray, 0));
		p.drawLine(center - QPointF(0, ray), center + QPointF(0, ray));
	}
}

void Moon(QPainter &p, const Place &place, QPointF center, double size) {
	const auto radius = size * place.unit;
	Glow(p, center, radius * 5., Rgb(0xC9D6FF), 0.35);
	auto gradient = QRadialGradient(
		center - QPointF(radius, radius) * 0.3,
		radius * 1.7);
	gradient.setColorAt(0., Rgb(0xFFFDF2));
	gradient.setColorAt(1., Rgb(0xC3CCE8));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(center, radius, radius);
	const auto craters = std::array<std::array<double, 3>, 4>{ {
		{ { -0.30, -0.15, 0.20 } },
		{ { 0.25, 0.30, 0.26 } },
		{ { 0.36, -0.32, 0.13 } },
		{ { -0.20, 0.46, 0.12 } },
	} };
	for (const auto &[x, y, part] : craters) {
		Dot(
			p,
			center + QPointF(x, y) * radius,
			part * radius,
			Rgb(0x9AA6CC, 0.35));
	}
}

[[nodiscard]] QPainterPath Pine(QPointF foot, double height) {
	auto path = QPainterPath();
	const auto width = height * 0.46;
	const auto floors = 4;
	path.moveTo(foot.x(), foot.y() - height);
	const auto side = [&](double sign) {
		for (auto i = 0; i != floors; ++i) {
			const auto from = (i + 1) / double(floors);
			const auto outer = width * 0.5 * (0.32 + 0.68 * from);
			const auto y = foot.y() - height * (1. - from * 0.94);
			path.lineTo(foot.x() + sign * outer, y);
			if (i + 1 != floors) {
				path.lineTo(
					foot.x() + sign * outer * 0.52,
					y - height * 0.02);
			}
		}
	};
	side(1.);
	path.lineTo(foot.x() + width * 0.06, foot.y() - height * 0.06);
	path.lineTo(foot.x() + width * 0.06, foot.y() + height * 0.1);
	path.lineTo(foot.x() - width * 0.06, foot.y() + height * 0.1);
	path.lineTo(foot.x() - width * 0.06, foot.y() - height * 0.06);
	path.closeSubpath();
	auto mirrored = QPainterPath();
	mirrored.moveTo(foot.x(), foot.y() - height);
	for (auto i = 0; i != floors; ++i) {
		const auto from = (i + 1) / double(floors);
		const auto outer = width * 0.5 * (0.32 + 0.68 * from);
		const auto y = foot.y() - height * (1. - from * 0.94);
		mirrored.lineTo(foot.x() - outer, y);
		if (i + 1 != floors) {
			mirrored.lineTo(foot.x() - outer * 0.52, y - height * 0.02);
		}
	}
	mirrored.lineTo(foot.x(), foot.y() - height * 0.06);
	mirrored.closeSubpath();
	path.setFillRule(Qt::WindingFill);
	path.addPath(mirrored);
	return path;
}

[[nodiscard]] QPainterPath HeartPath(QPointF center, double size) {
	auto path = QPainterPath();
	const auto x = center.x();
	const auto y = center.y();
	path.moveTo(x, y + size * 0.9);
	path.cubicTo(
		x - size * 1.5, y - size * 0.1,
		x - size * 0.8, y - size * 1.1,
		x, y - size * 0.35);
	path.cubicTo(
		x + size * 0.8, y - size * 1.1,
		x + size * 1.5, y - size * 0.1,
		x, y + size * 0.9);
	return path;
}

[[nodiscard]] QPainterPath PetalPath(double size) {
	auto path = QPainterPath();
	path.moveTo(0., size);
	path.cubicTo(
		-size * 0.95, size * 0.25,
		-size * 0.65, -size * 0.85,
		-size * 0.16, -size * 0.92);
	path.lineTo(0., -size * 0.68);
	path.lineTo(size * 0.16, -size * 0.92);
	path.cubicTo(
		size * 0.65, -size * 0.85,
		size * 0.95, size * 0.25,
		0., size);
	return path;
}

void Blossom(QPainter &p, QPointF center, double size, double angle) {
	p.save();
	p.translate(center);
	p.rotate(angle);
	const auto petal = PetalPath(size * 0.5);
	for (auto i = 0; i != 5; ++i) {
		p.save();
		p.rotate(i * 72.);
		p.translate(0., -size * 0.55);
		auto gradient = QLinearGradient(0., size * 0.5, 0., -size * 0.5);
		gradient.setColorAt(0., Rgb(0xF27FAE));
		gradient.setColorAt(0.55, Rgb(0xFFD0E2));
		gradient.setColorAt(1., Rgb(0xFFF1F6));
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		p.drawPath(petal);
		p.restore();
	}
	Dot(p, {}, size * 0.13, Rgb(0xE0487F));
	for (auto i = 0; i != 5; ++i) {
		const auto turn = (i + 0.5) * kTau / 5.;
		Dot(
			p,
			QPointF(std::cos(turn), std::sin(turn)) * size * 0.28,
			size * 0.05,
			Rgb(0xFFE08A));
	}
	p.restore();
}

// ---------------------------------------------------------------- Scenes

void PaintSilk(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x2A1466) },
		{ 0.5, Rgb(0x5B33C9) },
		{ 1., Rgb(0x2B1159) },
	});
	Glow(p, place.at(0.18, 0.1), 190. * place.unit, Rgb(0xB06BFF), 0.6);
	Glow(p, place.at(0.92, 0.55), 170. * place.unit, Rgb(0xFF5FA8), 0.4);
	Glow(p, place.at(0.7, 0.), 140. * place.unit, Rgb(0x4F7DFF), 0.5);
	const auto folds = 15;
	for (auto i = 0; i != folds; ++i) {
		const auto part = i / double(folds - 1);
		const auto top = [&](double x) {
			const auto bend = std::sin(x * 0.0125 + part * 2.4)
				* (0.17 - 0.09 * part)
				+ std::sin(x * 0.006 + part * 4.1 + 1.) * 0.11;
			return -0.05 + part * 1.05 + bend;
		};
		const auto path = Land(place, top);
		const auto bounds = path.boundingRect();
		auto gradient = QLinearGradient(
			bounds.topLeft(),
			bounds.topLeft() + QPointF(0., 62. * place.unit));
		const auto light = 0.10 + 0.13 * std::abs(std::sin(part * 7.));
		gradient.setColorAt(0., Rgb(0xFFFFFF, light));
		gradient.setColorAt(0.25, Rgb(0xC9A6FF, light * 0.45));
		gradient.setColorAt(1., Rgb(0x180A3D, 0.16));
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		p.drawPath(path);
	}
}

void PaintAurora(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x050A1E) },
		{ 0.55, Rgb(0x0A2440) },
		{ 1., Rgb(0x0E3B47) },
	});
	Stars(p, place, 90, 20, 0.7);
	struct Ribbon {
		double base;
		double reach;
		QColor low;
		QColor high;
		double opacity;
	};
	const auto ribbons = std::array<Ribbon, 4>{ {
		{ 0.46, 0.44, Rgb(0x7B5CFF), Rgb(0xD15CFF), 0.42 },
		{ 0.58, 0.50, Rgb(0x1FE6A8), Rgb(0x3C7DFF), 0.55 },
		{ 0.72, 0.42, Rgb(0x4BFFB0), Rgb(0x1FA9C9), 0.50 },
		{ 0.84, 0.30, Rgb(0xA4FF9E), Rgb(0x1CC7A0), 0.30 },
	} };
	auto salt = 30;
	const auto step = 1.5 * place.unit;
	p.setRenderHint(QPainter::Antialiasing, false);
	for (const auto &ribbon : ribbons) {
		++salt;
		for (auto x = 0.; x < place.rect.width(); x += step) {
			const auto units = x / place.unit;
			const auto y = ribbon.base + 0.13 * Wander(units * 0.021, salt);
			const auto rays = 0.55
				+ 0.45 * std::sin(units * 0.33 + 5. * Wander(units * 0.05, 7));
			const auto shine = 0.45 + 0.55 * std::pow(
				0.5 + 0.5 * Wander(units * 0.017 + 9., salt + 50),
				1.2);
			const auto height = ribbon.reach * (0.6 + 0.4 * rays);
			const auto bottom = place.rect.y() + place.rect.height() * y;
			const auto top = bottom - place.rect.height() * height;
			auto gradient = QLinearGradient(0., bottom, 0., top);
			const auto opacity = ribbon.opacity * shine;
			gradient.setColorAt(0., WithOpacity(ribbon.low, 0.));
			gradient.setColorAt(0.07, WithOpacity(ribbon.low, opacity));
			gradient.setColorAt(
				0.4,
				WithOpacity(ribbon.high, opacity * (0.35 + 0.3 * rays)));
			gradient.setColorAt(1., WithOpacity(ribbon.high, 0.));
			p.fillRect(
				QRectF(place.rect.x() + x, top, step, bottom - top),
				gradient);
		}
	}
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setPen(Qt::NoPen);
	p.setBrush(Rgb(0x061826));
	p.drawPath(Land(place, [](double x) {
		return 0.98 - 0.16 * Ridge(x * 0.02, 8);
	}));
}

void PaintMountains(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x2C2A6B) },
		{ 0.3, Rgb(0x7A4C9E) },
		{ 0.55, Rgb(0xE9818F) },
		{ 0.75, Rgb(0xFFC48F) },
		{ 1., Rgb(0xFFD9A8) },
	});
	Stars(p, place, 40, 60, 0.3);
	const auto sun = place.at(0.8, 0.44);
	Glow(p, sun, 150. * place.unit, Rgb(0xFFE3A6), 0.75);
	Dot(p, sun, 17. * place.unit, Rgb(0xFFF4D6));
	struct Layer {
		double base;
		double reach;
		double wide;
		QColor top;
		QColor bottom;
	};
	const auto layers = std::array<Layer, 4>{ {
		{ 0.80, 0.42, 0.0105, Rgb(0xB0709F), Rgb(0xE59AA0) },
		{ 0.90, 0.40, 0.0140, Rgb(0x74498A), Rgb(0xB56F97) },
		{ 1.00, 0.36, 0.0190, Rgb(0x46306F), Rgb(0x6F4684) },
		{ 1.06, 0.26, 0.0270, Rgb(0x21193F), Rgb(0x2F2352) },
	} };
	auto salt = 70;
	for (const auto &layer : layers) {
		++salt;
		const auto path = Land(place, [&](double x) {
			return layer.base - layer.reach * Ridge(x * layer.wide, salt);
		});
		auto gradient = QLinearGradient(
			path.boundingRect().topLeft(),
			place.rect.bottomLeft());
		gradient.setColorAt(0., layer.top);
		gradient.setColorAt(1., layer.bottom);
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		p.drawPath(path);
	}
}

void PaintOcean(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x123A7A) },
		{ 0.3, Rgb(0x3F7FC4) },
		{ 0.5, Rgb(0xF6B48F) },
		{ 0.62, Rgb(0xFFDCA0) },
		{ 1., Rgb(0x123E6B) },
	});
	const auto sun = place.at(0.2, 0.5);
	Glow(p, sun, 150. * place.unit, Rgb(0xFFE6B0), 0.8);
	Dot(p, sun, 20. * place.unit, Rgb(0xFFF6DC));
	p.setBrush(Qt::NoBrush);
	for (auto i = 0; i != 5; ++i) {
		const auto center = place.at(
			0.5 + 0.45 * Random(i, 81),
			0.1 + 0.22 * Random(i, 82));
		const auto size = (4. + 4. * Random(i, 83)) * place.unit;
		auto path = QPainterPath();
		path.moveTo(center + QPointF(-size, -size * 0.25));
		path.quadTo(center + QPointF(-size * 0.4, -size * 0.6), center);
		path.quadTo(
			center + QPointF(size * 0.4, -size * 0.6),
			center + QPointF(size, -size * 0.25));
		p.setPen(QPen(
			Rgb(0xFFFFFF, 0.75),
			1.1 * place.unit,
			Qt::SolidLine,
			Qt::RoundCap));
		p.drawPath(path);
	}
}

void LiveOcean(QPainter &p, const Place &place, double seconds) {
	const auto colors = std::array<QColor, 5>{ {
		Rgb(0x3F86BF, 0.85),
		Rgb(0x2A70B0, 0.88),
		Rgb(0x1D5A9C, 0.90),
		Rgb(0x154684, 0.93),
		Rgb(0x0E3469, 0.96),
	} };
	for (auto i = 0; i != int(colors.size()); ++i) {
		const auto speed = (0.35 + 0.12 * i) * ((i % 2) ? 1. : -1.);
		const auto path = Land(place, [&](double x) {
			const auto wave = std::sin(x * (0.040 - 0.004 * i)
				+ seconds * speed
				+ i * 1.9);
			const auto small = std::sin(x * 0.083 - seconds * speed * 1.7 + i);
			return 0.62 + 0.085 * i + 0.022 * wave + 0.008 * small;
		});
		p.setPen(QPen(
			Rgb(0xFFFFFF, 0.28 - 0.04 * i),
			0.9 * place.unit));
		p.setBrush(colors[i]);
		p.drawPath(path);
	}
	// The sun on the water.
	for (auto i = 0; i != 9; ++i) {
		const auto sway = std::sin(seconds * (0.9 + 0.13 * i) + i * 1.7);
		const auto center = place.at(0.2, 0.64 + 0.038 * i)
			+ QPointF(sway * 4. * place.unit, 0.);
		const auto half = (17. - 1.1 * i + 4. * sway) * place.unit;
		p.setPen(QPen(
			Rgb(0xFFE7B8, 0.55 - 0.045 * i),
			1.7 * place.unit,
			Qt::SolidLine,
			Qt::RoundCap));
		p.drawLine(center - QPointF(half, 0.), center + QPointF(half, 0.));
	}
}

void PaintNeon(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x0D0628) },
		{ 0.4, Rgb(0x3B0F63) },
		{ 0.68, Rgb(0xC92A8C) },
		{ 0.685, Rgb(0x12052E) },
		{ 1., Rgb(0x1D0745) },
	});
	Stars(p, place, 60, 90, 0.45);
	// The sun rises right behind the person.
	const auto center = place.at(0.5, 0.42);
	const auto radius = 88. * place.unit;
	Glow(p, center, radius * 2.1, Rgb(0xFF4FA0), 0.5);
	p.save();
	auto cut = QPainterPath();
	cut.addRect(QRectF(
		place.rect.topLeft(),
		QPointF(place.rect.right(), place.at(0., 0.68).y())));
	auto stripes = QPainterPath();
	for (auto i = 0; i != 7; ++i) {
		const auto y = center.y() + radius * (0.08 + 0.145 * i);
		stripes.addRect(QRectF(
			center.x() - radius,
			y,
			2. * radius,
			(1.4 + 1.1 * i) * place.unit));
	}
	p.setClipPath(cut.subtracted(stripes), Qt::IntersectClip);
	auto gradient = QLinearGradient(
		center - QPointF(0., radius),
		center + QPointF(0., radius));
	gradient.setColorAt(0., Rgb(0xFFE66B));
	gradient.setColorAt(0.5, Rgb(0xFF7A5C));
	gradient.setColorAt(1., Rgb(0xFF2E97));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(center, radius, radius);
	p.restore();
	p.setBrush(Rgb(0x1B0A3D));
	p.setPen(QPen(Rgb(0x35E0FF, 0.6), 0.9 * place.unit));
	p.save();
	p.setClipRect(QRectF(
		place.rect.topLeft(),
		QPointF(place.rect.right(), place.at(0., 0.685).y())),
		Qt::IntersectClip);
	const auto middle = place.width() / 2.;
	p.drawPath(Land(place, [&](double x) {
		const auto away = std::clamp((std::abs(x - middle) - 85.) / 90., 0., 1.);
		return 0.70 - 0.30 * away * Ridge(x * 0.032, 17);
	}));
	p.restore();
}

void LiveNeon(QPainter &p, const Place &place, double seconds) {
	const auto horizon = place.at(0., 0.685).y();
	const auto bottom = place.rect.bottom();
	const auto height = bottom - horizon;
	const auto middle = place.rect.center().x();
	const auto color = Rgb(0x35E0FF);
	p.save();
	p.setClipRect(
		QRectF(
			QPointF(place.rect.x(), horizon),
			place.rect.bottomRight()),
		Qt::IntersectClip);
	const auto lines = int(place.width() / 26.) + 14;
	for (auto i = -lines; i <= lines; ++i) {
		const auto far = middle + i * 9. * place.unit;
		const auto near = middle + i * 46. * place.unit;
		auto gradient = QLinearGradient(0., horizon, 0., bottom);
		gradient.setColorAt(0., WithOpacity(color, 0.15));
		gradient.setColorAt(1., WithOpacity(color, 0.6));
		p.setPen(QPen(QBrush(gradient), 0.9 * place.unit));
		p.drawLine(QPointF(far, horizon), QPointF(near, bottom));
	}
	const auto shift = Fract(seconds * 0.35);
	for (auto i = 0; i != 11; ++i) {
		const auto depth = (i + shift) / 10.;
		const auto y = horizon + height * std::pow(depth, 2.4);
		p.setPen(QPen(
			WithOpacity(color, 0.12 + 0.5 * std::min(depth, 1.)),
			(0.6 + 0.8 * depth) * place.unit));
		p.drawLine(
			QPointF(place.rect.x(), y),
			QPointF(place.rect.right(), y));
	}
	p.restore();
	p.setPen(QPen(Rgb(0x9CF3FF, 0.9), 1.1 * place.unit));
	p.drawLine(
		QPointF(place.rect.x(), horizon),
		QPointF(place.rect.right(), horizon));
	Twinkle(p, place, 5, 95, 0.35, seconds);
}

void PaintSpace(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x070617) },
		{ 0.6, Rgb(0x140E33) },
		{ 1., Rgb(0x0B0A20) },
	});
	const auto clouds = std::array<std::pair<QPointF, QColor>, 7>{ {
		{ { 0.12, 0.30 }, Rgb(0x7A2BFF) },
		{ { 0.26, 0.52 }, Rgb(0xE0409A) },
		{ { 0.40, 0.24 }, Rgb(0x3547E8) },
		{ { 0.56, 0.62 }, Rgb(0x9A34E0) },
		{ { 0.70, 0.34 }, Rgb(0xFF6A5C) },
		{ { 0.86, 0.66 }, Rgb(0x2E8BFF) },
		{ { 0.05, 0.88 }, Rgb(0x2AB6D9) },
	} };
	for (auto i = 0; i != int(clouds.size()); ++i) {
		const auto &[at, color] = clouds[i];
		Glow(
			p,
			place.at(at.x(), at.y()),
			(95. + 60. * Random(i, 101)) * place.unit,
			color,
			0.42);
	}
	Stars(p, place, 170, 103, 1.);
	const auto center = place.at(0.86, 0.27);
	const auto radius = 25. * place.unit;
	const auto ring = [&](bool front) {
		p.save();
		p.translate(center);
		p.rotate(-20.);
		p.setClipRect(front
			? QRectF(-radius * 3., 0., radius * 6., radius * 2.)
			: QRectF(-radius * 3., -radius * 2., radius * 6., radius * 2.),
			Qt::IntersectClip);
		p.setBrush(Qt::NoBrush);
		for (auto i = 0; i != 5; ++i) {
			const auto wide = radius * (1.42 + 0.14 * i);
			p.setPen(QPen(
				Rgb((i % 2) ? 0xFFD9A8 : 0xE8A7FF, 0.75 - 0.11 * i),
				2.4 * place.unit));
			p.drawEllipse(QPointF(), wide, wide * 0.27);
		}
		p.restore();
	};
	ring(false);
	auto gradient = QRadialGradient(
		center - QPointF(radius, radius) * 0.45,
		radius * 1.9);
	gradient.setColorAt(0., Rgb(0xFFD7A3));
	gradient.setColorAt(0.4, Rgb(0xF0749B));
	gradient.setColorAt(1., Rgb(0x3A1B6B));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(center, radius, radius);
	ring(true);
}

void PaintSakura(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x8E7BD6) },
		{ 0.45, Rgb(0xE79AC6) },
		{ 0.8, Rgb(0xFFC3D4) },
		{ 1., Rgb(0xF29DB9) },
	});
	Glow(p, place.at(0.72, 0.4), 150. * place.unit, Rgb(0xFFF0D9), 0.55);
	p.setPen(Qt::NoPen);
	p.setBrush(Rgb(0xB57BB5, 0.5));
	p.drawPath(Land(place, [](double x) {
		return 0.99 - 0.34 * Ridge(x * 0.0115, 5);
	}));
	p.setBrush(Rgb(0x9A639F, 0.55));
	p.drawPath(Land(place, [](double x) {
		return 1.05 - 0.27 * Ridge(x * 0.017, 6);
	}));
	const auto branch = [&](
			QPointF from,
			double side,
			double length,
			int salt) {
		const auto u = place.unit;
		auto points = std::vector<QPointF>{ from };
		for (auto i = 1; i <= 9; ++i) {
			const auto part = i / 9.;
			points.push_back(from + QPointF(
				side * length * part,
				(24. * part + 9. * std::sin(part * 5. + salt)) * 1.) * u);
		}
		for (auto i = 1; i != int(points.size()); ++i) {
			p.setPen(QPen(
				Rgb(0x55324C),
				(5.2 - 0.48 * i) * u,
				Qt::SolidLine,
				Qt::RoundCap));
			p.drawLine(points[i - 1], points[i]);
			if (i % 2) {
				const auto twig = points[i] + QPointF(
					side * (9. + 8. * Random(i, salt)),
					(Random(i, salt + 1) > 0.4 ? 15. : -13.)) * u;
				p.setPen(QPen(
					Rgb(0x55324C),
					1.5 * u,
					Qt::SolidLine,
					Qt::RoundCap));
				p.drawLine(points[i], twig);
				Blossom(
					p,
					twig,
					(9. + 4. * Random(i, salt + 2)) * u,
					360. * Random(i, salt + 3));
			}
			for (auto j = 0; j != 2; ++j) {
				const auto index = i * 3 + j;
				Blossom(
					p,
					points[i] + QPointF(
						Random(index, salt + 4) - 0.5,
						Random(index, salt + 5) - 0.5) * 22. * u,
					(8. + 6. * Random(index, salt + 6)) * u,
					360. * Random(index, salt + 7));
			}
		}
	};
	branch(place.rect.topLeft() + QPointF(-6., 10.) * place.unit, 1., 118., 120);
	branch(place.rect.topRight() + QPointF(6., 34.) * place.unit, -1., 84., 133);
}

void LivePetals(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(26); i != count; ++i) {
		const auto speed = 0.045 + 0.05 * Random(i, 141);
		const auto fall = Fract(Random(i, 142) + seconds * speed);
		const auto sway = std::sin(seconds * (0.7 + Random(i, 143)) + i);
		const auto x = Fract(Random(i, 144) + 0.12 * fall + 0.02 * sway);
		p.save();
		p.translate(place.at(x, -0.06 + 1.12 * fall));
		p.rotate(360. * Random(i, 145) + 50. * sway + 90. * fall);
		p.scale(0.55 + 0.45 * std::abs(std::cos(seconds + i)), 1.);
		p.setPen(Qt::NoPen);
		p.setBrush(Rgb((i % 3) ? 0xFFE3EE : 0xFFB9D2, 0.9));
		p.drawPath(PetalPath((2.8 + 2.4 * Random(i, 146)) * place.unit));
		p.restore();
	}
}

void PaintSnow(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x0C1A45) },
		{ 0.5, Rgb(0x274B8A) },
		{ 0.85, Rgb(0x7FA6D9) },
		{ 1., Rgb(0xAAC6E8) },
	});
	Stars(p, place, 70, 150, 0.45);
	Moon(p, place, place.at(0.15, 0.24), 15.);
	const auto forest = [&](
			double base,
			double wide,
			int salt,
			double size,
			const QColor &tree,
			const QColor &snow) {
		const auto top = [=](double x) {
			return base + 0.05 * Wander(x * wide, salt);
		};
		const auto count = int(place.width() / (size * 0.42));
		for (auto i = 0; i <= count; ++i) {
			const auto x = (i + Random(i, salt + 1) * 0.8) * size * 0.42;
			const auto height = size * (0.6 + 0.6 * Random(i, salt + 2));
			const auto foot = QPointF(
				place.rect.x() + x * place.unit,
				place.rect.y()
					+ place.rect.height() * top(x)
					+ 2. * place.unit);
			auto gradient = QLinearGradient(
				foot - QPointF(0., height * place.unit),
				foot);
			gradient.setColorAt(0., Mix(tree, Rgb(0xFFFFFF), 0.55));
			gradient.setColorAt(0.6, tree);
			p.setPen(Qt::NoPen);
			p.setBrush(gradient);
			p.drawPath(Pine(foot, height * place.unit));
		}
		p.setPen(Qt::NoPen);
		p.setBrush(snow);
		p.drawPath(Land(place, top));
	};
	forest(0.70, 0.018, 160, 27., Rgb(0x5B82B8), Rgb(0x9DBBE0));
	forest(0.80, 0.022, 170, 38., Rgb(0x2F5488), Rgb(0xC4D8EF));
	forest(0.92, 0.015, 180, 54., Rgb(0x173560), Rgb(0xE6F0FA));
}

void LiveSnow(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(70); i != count; ++i) {
		const auto near = Random(i, 191);
		const auto speed = 0.04 + 0.075 * near;
		const auto fall = Fract(Random(i, 192) + seconds * speed);
		const auto sway = std::sin(seconds * (0.4 + near) + i * 2.1);
		const auto x = Fract(Random(i, 193) + 0.015 * sway + 0.05 * fall);
		Dot(
			p,
			place.at(x, -0.03 + 1.06 * fall),
			(0.7 + 1.9 * near * near) * place.unit,
			Rgb(0xFFFFFF, 0.45 + 0.5 * near));
	}
}

void Houses(
		QPainter &p,
		const Place &place,
		double floor,
		double low,
		double high,
		const QColor &wall,
		const QColor &window,
		double lit,
		int salt) {
	auto x = -6. * Random(0, salt);
	for (auto i = 0; x < place.width(); ++i) {
		const auto wide = 16. + 18. * Random(i, salt + 1);
		const auto tall = low + (high - low) * std::pow(Random(i, salt + 2), 1.4);
		const auto box = QRectF(
			place.rect.x() + x * place.unit,
			place.rect.y() + place.rect.height() * (floor - tall),
			(wide + 0.6) * place.unit,
			place.rect.height() * (tall + 1. - floor) + 1.);
		auto gradient = QLinearGradient(box.topLeft(), box.bottomLeft());
		gradient.setColorAt(0., Mix(wall, Rgb(0xFFFFFF), 0.07));
		gradient.setColorAt(1., wall);
		p.fillRect(box, gradient);
		if (Random(i, salt + 3) > 0.62) {
			p.fillRect(
				QRectF(
					box.center().x() - 0.6 * place.unit,
					box.y() - 11. * place.unit,
					1.2 * place.unit,
					11. * place.unit),
				wall);
			Dot(
				p,
				QPointF(box.center().x(), box.y() - 11. * place.unit),
				1.3 * place.unit,
				Rgb(0xFF5C6E));
		}
		if (lit > 0.) {
			const auto columns = int((wide - 5.) / 4.6);
			const auto rows = int(box.height() / place.unit / 6.);
			for (auto row = 0; row < rows; ++row) {
				for (auto column = 0; column < columns; ++column) {
					const auto index = i * 977 + row * 31 + column;
					if (Random(index, salt + 4) > lit) {
						continue;
					}
					p.fillRect(
						QRectF(
							box.x() + (3. + column * 4.6) * place.unit,
							box.y() + (4. + row * 6.) * place.unit,
							2.3 * place.unit,
							3.1 * place.unit),
						WithOpacity(
							window,
							0.35 + 0.6 * Random(index, salt + 5)));
				}
			}
		}
		x += wide + 0.5;
	}
}

void PaintCity(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x0B0E2B) },
		{ 0.5, Rgb(0x33246B) },
		{ 0.8, Rgb(0x9A3F86) },
		{ 1., Rgb(0xF07C6C) },
	});
	Stars(p, place, 80, 200, 0.5);
	Moon(p, place, place.at(0.83, 0.22), 14.);
	p.setPen(Qt::NoPen);
	Houses(p, place, 0.90, 0.16, 0.48, Rgb(0x4A2C78), {}, 0., 210);
	Houses(p, place, 0.98, 0.12, 0.52, Rgb(0x2A1B57), Rgb(0xFFC98A), 0.22, 220);
	Houses(p, place, 1.04, 0.10, 0.44, Rgb(0x120D30), Rgb(0xFFE0A0), 0.38, 230);
}

void PaintRain(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x101A2C) },
		{ 0.5, Rgb(0x1E3350) },
		{ 1., Rgb(0x2B3A5C) },
	});
	const auto lights = std::array<uint32_t, 5>{ {
		0xFFB35C, 0xFF5C7A, 0x5CB8FF, 0xFFE08A, 0x7DFFD0,
	} };
	for (auto i = 0, count = place.count(46); i != count; ++i) {
		const auto center = place.at(
			Random(i, 241),
			0.38 + 0.62 * std::pow(Random(i, 242), 0.7));
		const auto radius = (5. + 17. * Random(i, 243)) * place.unit;
		const auto color = Rgb(lights[i % lights.size()]);
		const auto opacity = 0.10 + 0.24 * Random(i, 244);
		auto gradient = QRadialGradient(center, radius);
		gradient.setColorAt(0., WithOpacity(color, opacity * 0.8));
		gradient.setColorAt(0.86, WithOpacity(color, opacity));
		gradient.setColorAt(1., WithOpacity(color, 0.));
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		p.drawEllipse(center, radius, radius);
	}
}

void LiveRain(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(80); i != count; ++i) {
		const auto near = Random(i, 251);
		const auto fall = Fract(
			Random(i, 252) + seconds * (0.75 + 0.75 * near));
		const auto head = place.at(
			Fract(Random(i, 253) - 0.05 * fall),
			-0.12 + 1.24 * fall);
		const auto tail = head
			+ QPointF(2.2, -(11. + 15. * near)) * place.unit;
		auto gradient = QLinearGradient(tail, head);
		gradient.setColorAt(0., Rgb(0xCFE4FF, 0.));
		gradient.setColorAt(1., Rgb(0xCFE4FF, 0.22 + 0.4 * near));
		p.setPen(QPen(
			QBrush(gradient),
			(0.6 + 0.7 * near) * place.unit,
			Qt::SolidLine,
			Qt::RoundCap));
		p.drawLine(tail, head);
	}
}

void PaintFireflies(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x071C22) },
		{ 0.45, Rgb(0x0F4640) },
		{ 0.8, Rgb(0x2E7D5B) },
		{ 1., Rgb(0x123D33) },
	});
	Glow(p, place.at(0.5, 0.62), 210. * place.unit, Rgb(0xA8F0A0), 0.35);
	Stars(p, place, 40, 260, 0.35);
	const auto trees = [&](
			double base,
			double size,
			const QColor &color,
			int salt) {
		const auto step = size * 0.3;
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		for (auto i = 0; i * step < place.width() + size; ++i) {
			const auto x = (i + 0.7 * Random(i, salt)) * step;
			const auto height = size * (0.65 + 0.55 * Random(i, salt + 1));
			p.drawPath(Pine(
				QPointF(
					place.rect.x() + x * place.unit,
					place.rect.y() + place.rect.height() * base),
				height * place.unit));
		}
		p.fillRect(
			QRectF(
				QPointF(
					place.rect.x(),
					place.rect.y() + place.rect.height() * base),
				place.rect.bottomRight()),
			color);
	};
	trees(0.80, 74., Rgb(0x2B6D57, 0.75), 270);
	trees(0.92, 98., Rgb(0x15493F, 0.92), 280);
	trees(1.04, 118., Rgb(0x08272A), 290);
}

void LiveFireflies(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(24); i != count; ++i) {
		const auto phase = Random(i, 301) * kTau;
		const auto light = std::pow(
			0.5 + 0.5 * std::sin(seconds * (0.7 + Random(i, 302)) + phase),
			1.6);
		const auto center = place.at(
			Random(i, 303) + 0.035 * std::sin(seconds * 0.31 + phase),
			0.3 + 0.62 * Random(i, 304)
				+ 0.05 * std::cos(seconds * 0.43 + phase * 2.));
		Glow(p, center, 11. * place.unit, Rgb(0xE9FF7A), 0.7 * light);
		Dot(p, center, 1.5 * place.unit, Rgb(0xFBFFD6, 0.25 + 0.75 * light));
	}
}

void PaintDesert(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x6A3FA0) },
		{ 0.3, Rgb(0xE0637E) },
		{ 0.6, Rgb(0xFFA765) },
		{ 1., Rgb(0xFFD08A) },
	});
	const auto sun = place.at(0.24, 0.42);
	Glow(p, sun, 170. * place.unit, Rgb(0xFFF0B8), 0.7);
	Dot(p, sun, 30. * place.unit, Rgb(0xFFF3CC));
	struct Dune {
		double base;
		double reach;
		double wide;
		QColor light;
		QColor dark;
	};
	const auto dunes = std::array<Dune, 4>{ {
		{ 0.66, 0.06, 0.013, Rgb(0xF08A5C), Rgb(0xC45A52) },
		{ 0.75, 0.09, 0.011, Rgb(0xE8744F), Rgb(0xA8434A) },
		{ 0.86, 0.09, 0.014, Rgb(0xC9563F), Rgb(0x7E2D3E) },
		{ 0.98, 0.09, 0.012, Rgb(0x9C3A38), Rgb(0x4F1B30) },
	} };
	auto salt = 310;
	for (const auto &dune : dunes) {
		++salt;
		const auto top = [&](double x) {
			const auto turn = x * dune.wide + Random(1, salt) * kTau;
			// One side of a dune is longer than the other.
			const auto skew = std::sin(turn + 0.55 * std::sin(turn));
			return dune.base - dune.reach * skew;
		};
		const auto path = Land(place, top);
		auto gradient = QLinearGradient(
			path.boundingRect().topLeft(),
			path.boundingRect().topLeft() + QPointF(0., 78. * place.unit));
		gradient.setColorAt(0., dune.light);
		gradient.setColorAt(1., dune.dark);
		p.setPen(QPen(Rgb(0xFFE3B0, 0.35), 0.9 * place.unit));
		p.setBrush(gradient);
		p.drawPath(path);
	}
}

void Cloud(
		QPainter &p,
		QPointF center,
		double size,
		double opacity,
		int salt) {
	for (auto layer = 0; layer != 2; ++layer) {
		const auto color = layer ? Rgb(0xFFFFFF) : Rgb(0xA9C4EA);
		const auto drop = layer ? 0. : 0.2;
		for (auto i = 0; i != 9; ++i) {
			const auto part = i / 8. * 2. - 1.;
			const auto radius = size
				* (0.72 - 0.42 * part * part + 0.16 * Random(i, salt));
			const auto at = center + QPointF(
				part * size * 1.5,
				size * (drop - 0.14 * (1. - part * part)
					+ 0.12 * Random(i, salt + 1)));
			auto gradient = QRadialGradient(at, radius);
			gradient.setColorAt(0., WithOpacity(color, opacity));
			gradient.setColorAt(0.62, WithOpacity(color, opacity * 0.85));
			gradient.setColorAt(1., WithOpacity(color, 0.));
			p.setPen(Qt::NoPen);
			p.setBrush(gradient);
			p.drawEllipse(at, radius, radius * 0.8);
		}
	}
}

void PaintClouds(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x2C6FD1) },
		{ 0.55, Rgb(0x6BAEF0) },
		{ 1., Rgb(0xA9D4F5) },
	});
	Glow(p, place.at(0.88, 0.04), 170. * place.unit, Rgb(0xFFF7D9), 0.8);
	Dot(p, place.at(0.88, 0.04), 19. * place.unit, Rgb(0xFFFBEA));
}

void LiveClouds(QPainter &p, const Place &place, double seconds) {
	const auto count = place.count(7);
	for (auto i = 0; i != count; ++i) {
		const auto near = i / double(count);
		const auto x = Fract(
			0.1 + i * 0.618 + seconds * (0.0025 + 0.004 * near));
		Cloud(
			p,
			place.at(-0.25 + 1.5 * x, 0.16 + 0.78 * near),
			(17. + 17. * near) * place.unit,
			0.55 + 0.35 * near,
			340 + i * 3);
	}
}

void PaintEmbers(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x140609) },
		{ 0.55, Rgb(0x43100F) },
		{ 1., Rgb(0xA62B12) },
	});
	Glow(p, place.at(0.22, 1.08), 190. * place.unit, Rgb(0xFF7A1F), 0.75);
	Glow(p, place.at(0.80, 1.12), 210. * place.unit, Rgb(0xFF4A1A), 0.7);
	Glow(p, place.at(0.52, 1.15), 170. * place.unit, Rgb(0xFFC24A), 0.6);
}

void LiveEmbers(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(52); i != count; ++i) {
		const auto speed = 0.07 + 0.13 * Random(i, 361);
		const auto rise = Fract(Random(i, 362) + seconds * speed);
		const auto sway = std::sin(seconds * (0.8 + Random(i, 363)) + i * 1.3);
		const auto center = place.at(
			Random(i, 364) + 0.02 * sway + 0.05 * rise * Random(i, 365),
			1.04 - 1.05 * rise);
		const auto light = (1. - rise)
			* (0.7 + 0.3 * std::sin(seconds * 7. + i * 3.));
		const auto size = (0.8 + 1.7 * Random(i, 366)) * place.unit;
		Glow(p, center, size * 5.5, Rgb(0xFF7A2A), 0.65 * light);
		Dot(p, center, size * (0.6 + 0.4 * light), Rgb(0xFFDE9C, light));
	}
}

void PaintDepth(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x35B8C9) },
		{ 0.35, Rgb(0x147DA6) },
		{ 0.75, Rgb(0x0B3F70) },
		{ 1., Rgb(0x07224A) },
	});
	p.setPen(Qt::NoPen);
	p.setBrush(Rgb(0x0B355F, 0.85));
	p.drawPath(Land(place, [](double x) {
		return 1. - 0.10 * (1. + Wander(x * 0.024, 12));
	}));
	for (auto i = 0, count = place.count(16); i != count; ++i) {
		const auto foot = place.at(
			(i + 0.8 * Random(i, 371)) / count,
			1.02);
		const auto tall = (30. + 52. * Random(i, 372)) * place.unit;
		auto path = QPainterPath();
		path.moveTo(foot);
		path.cubicTo(
			foot + QPointF(-0.2 * tall, -0.33 * tall),
			foot + QPointF(0.2 * tall, -0.66 * tall),
			foot + QPointF(0.05 * tall, -tall));
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(
			Rgb((i % 2) ? 0x0E5C63 : 0x0A4660),
			(2.4 + 2.6 * Random(i, 373)) * place.unit,
			Qt::SolidLine,
			Qt::RoundCap));
		p.drawPath(path);
	}
}

void LiveDepth(QPainter &p, const Place &place, double seconds) {
	p.setPen(Qt::NoPen);
	for (auto i = 0; i != 7; ++i) {
		const auto sway = std::sin(seconds * (0.16 + 0.05 * i) + i * 2.);
		const auto top = place.at((i + 0.5) / 7., -0.02)
			+ QPointF(9. * sway, 0.) * place.unit;
		const auto wide = (9. + 9. * Random(i, 381)) * place.unit;
		const auto lean = (34. + 14. * sway) * place.unit;
		const auto tall = place.rect.height() * (0.72 + 0.2 * Random(i, 382));
		auto path = QPainterPath();
		path.moveTo(top - QPointF(wide * 0.4, 0.));
		path.lineTo(top + QPointF(wide * 0.4, 0.));
		path.lineTo(top + QPointF(lean + wide * 1.7, tall));
		path.lineTo(top + QPointF(lean - wide * 1.2, tall));
		path.closeSubpath();
		auto gradient = QLinearGradient(top, top + QPointF(0., tall));
		gradient.setColorAt(0., Rgb(0xE9FFFF, 0.24 + 0.06 * sway));
		gradient.setColorAt(1., Rgb(0xE9FFFF, 0.));
		p.setBrush(gradient);
		p.drawPath(path);
	}
	for (auto i = 0, count = place.count(26); i != count; ++i) {
		const auto rise = Fract(
			Random(i, 391) + seconds * (0.05 + 0.07 * Random(i, 392)));
		const auto center = place.at(
			Random(i, 393) + 0.012 * std::sin(seconds * 1.4 + i),
			1.05 - 1.1 * rise);
		const auto size = (1.4 + 4. * std::pow(Random(i, 394), 2.))
			* place.unit;
		p.setPen(QPen(Rgb(0xE6FFFF, 0.6), 0.7 * place.unit));
		p.setBrush(Rgb(0xD6FBFF, 0.14));
		p.drawEllipse(center, size, size);
		Dot(
			p,
			center - QPointF(size, size) * 0.36,
			size * 0.22,
			Rgb(0xFFFFFF, 0.85));
	}
}

void PaintGold(QPainter &p, const Place &place) {
	auto gradient = QLinearGradient(
		place.rect.topLeft(),
		place.rect.bottomRight());
	gradient.setColorAt(0., Rgb(0x17130F));
	gradient.setColorAt(0.5, Rgb(0x2A2119));
	gradient.setColorAt(1., Rgb(0x0E0B09));
	p.fillRect(place.rect, gradient);
	Glow(p, place.at(0.8, 0.2), 170. * place.unit, Rgb(0xC98B2E), 0.28);
	auto metal = QLinearGradient(
		place.rect.topLeft(),
		place.rect.topRight());
	metal.setColorAt(0., Rgb(0x8A5A1C));
	metal.setColorAt(0.22, Rgb(0xFFE9A8));
	metal.setColorAt(0.45, Rgb(0xB57A28));
	metal.setColorAt(0.7, Rgb(0xFFF3C4));
	metal.setColorAt(1., Rgb(0x94601D));
	p.setBrush(Qt::NoBrush);
	const auto lines = 30;
	for (auto i = 0; i != lines; ++i) {
		const auto part = i / double(lines - 1);
		auto path = QPainterPath();
		for (auto x = -4.; x <= place.width() + 4.; x += 4.) {
			const auto squeeze = 0.16 + 0.84 * std::pow(
				std::abs(std::sin(x * 0.0085 + 0.5)),
				1.1);
			const auto y = 0.55
				+ 0.20 * std::sin(x * 0.012 + 0.8)
				+ (part - 0.5) * 0.95 * squeeze;
			const auto at = QPointF(
				place.rect.x() + x * place.unit,
				place.rect.y() + place.rect.height() * y);
			(x < 0.) ? path.moveTo(at) : path.lineTo(at);
		}
		p.setOpacity(0.22 + 0.6 * std::pow(std::sin(part * kPi), 2.));
		p.setPen(QPen(QBrush(metal), 0.85 * place.unit));
		p.drawPath(path);
	}
	p.setOpacity(1.);
}

void LiveGold(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(20); i != count; ++i) {
		const auto light = std::pow(
			0.5 + 0.5 * std::sin(
				seconds * (0.8 + Random(i, 401)) + kTau * Random(i, 402)),
			4.);
		const auto center = place.at(
			Random(i, 403),
			Fract(Random(i, 404) - seconds * 0.008));
		const auto size = (0.9 + 1.3 * Random(i, 405)) * place.unit;
		Glow(p, center, size * 6., Rgb(0xFFD98A), 0.6 * light);
		Dot(p, center, size * 0.7, Rgb(0xFFF6D8, 0.2 + 0.8 * light));
	}
}

void PaintContours(QPainter &p, const Place &place) {
	auto gradient = QLinearGradient(
		place.rect.topLeft(),
		place.rect.bottomRight());
	gradient.setColorAt(0., Rgb(0x0E2A33));
	gradient.setColorAt(0.5, Rgb(0x123F46));
	gradient.setColorAt(1., Rgb(0x0B2030));
	p.fillRect(place.rect, gradient);
	const auto height = [&](double x, double y) {
		return std::sin(x * 0.018 + 1.3) * std::cos(y * 0.027 + 0.4)
			+ 0.6 * std::sin(x * 0.031 - y * 0.022 + 2.)
			+ 0.32 * std::cos(x * 0.052 + y * 0.047);
	};
	const auto step = 4.;
	const auto columns = int(place.width() / step) + 1;
	const auto rows = int(place.height() / step) + 1;
	auto heights = std::vector<double>((columns + 1) * (rows + 1));
	for (auto row = 0; row <= rows; ++row) {
		for (auto column = 0; column <= columns; ++column) {
			heights[row * (columns + 1) + column] = height(
				column * step,
				row * step);
		}
	}
	for (auto level = 0; level != 15; ++level) {
		const auto value = -1.6 + level * 0.23;
		const auto strong = !(level % 5);
		p.setPen(QPen(
			strong ? Rgb(0x7DF0D2, 0.75) : Rgb(0x5FD3C2, 0.34),
			(strong ? 1.1 : 0.7) * place.unit));
		auto lines = QVector<QLineF>();
		for (auto row = 0; row != rows; ++row) {
			for (auto column = 0; column != columns; ++column) {
				const auto x = column * step;
				const auto y = row * step;
				const auto corners = std::array<QPointF, 4>{ {
					{ x, y },
					{ x + step, y },
					{ x + step, y + step },
					{ x, y + step },
				} };
				const auto first = row * (columns + 1) + column;
				const auto levels = std::array<double, 4>{ {
					heights[first],
					heights[first + 1],
					heights[first + columns + 2],
					heights[first + columns + 1],
				} };
				auto cross = std::array<QPointF, 4>();
				auto found = 0;
				for (auto i = 0; i != 4; ++i) {
					const auto &a = corners[i];
					const auto &b = corners[(i + 1) % 4];
					const auto from = levels[i] - value;
					const auto till = levels[(i + 1) % 4] - value;
					if ((from < 0.) != (till < 0.)) {
						cross[found++] = place.rect.topLeft()
							+ (a + (b - a) * (from / (from - till)))
								* place.unit;
					}
				}
				for (auto i = 0; i + 1 < found; i += 2) {
					lines.push_back(QLineF(cross[i], cross[i + 1]));
				}
			}
		}
		p.drawLines(lines);
	}
}

void LiveContours(QPainter &p, const Place &place, double seconds) {
	// A light goes over the map.
	const auto x = -0.3 + 1.6 * Fract(seconds * 0.05);
	p.save();
	p.setCompositionMode(QPainter::CompositionMode_Plus);
	Glow(
		p,
		place.at(x, 0.5 + 0.2 * std::sin(seconds * 0.3)),
		130. * place.unit,
		Rgb(0x2FA08C),
		0.34);
	p.restore();
}

void PaintHologram(QPainter &p, const Place &place) {
	auto gradient = QLinearGradient(
		place.rect.topLeft(),
		place.rect.bottomRight());
	gradient.setColorAt(0., Rgb(0x7FA8FF));
	gradient.setColorAt(0.25, Rgb(0xC79BFF));
	gradient.setColorAt(0.5, Rgb(0xFF9FCB));
	gradient.setColorAt(0.75, Rgb(0xFFD59A));
	gradient.setColorAt(1., Rgb(0x8FF0D8));
	p.fillRect(place.rect, gradient);
	const auto spots = std::array<std::pair<QPointF, uint32_t>, 6>{ {
		{ { 0.05, 0.9 }, 0x5CE8FF },
		{ { 0.30, 0.1 }, 0x8F7BFF },
		{ { 0.55, 0.8 }, 0xFF6FB5 },
		{ { 0.72, 0.2 }, 0xFFE48A },
		{ { 0.95, 0.6 }, 0x6FFFC8 },
		{ { 0.45, 0.45 }, 0xFFFFFF },
	} };
	for (const auto &[at, color] : spots) {
		Glow(
			p,
			place.at(at.x(), at.y()),
			125. * place.unit,
			Rgb(color),
			0.62);
	}
	p.save();
	p.setClipRect(place.rect, Qt::IntersectClip);
	for (auto i = 0, count = int(place.width() / 34.) + 9; i != count; ++i) {
		const auto x = place.rect.x() + (i * 34. - 130.) * place.unit;
		auto path = QPainterPath();
		path.moveTo(x, place.rect.bottom());
		path.lineTo(x + 130. * place.unit, place.rect.y());
		path.lineTo(x + 146. * place.unit, place.rect.y());
		path.lineTo(x + 16. * place.unit, place.rect.bottom());
		path.closeSubpath();
		p.setPen(Qt::NoPen);
		p.setBrush(Rgb(0xFFFFFF, 0.05 + 0.10 * Random(i, 411)));
		p.drawPath(path);
	}
	p.restore();
}

void LiveHologram(QPainter &p, const Place &place, double seconds) {
	const auto lean = 130. * place.unit;
	const auto wide = 90. * place.unit;
	const auto full = place.rect.width() + lean + 2. * wide;
	const auto x = place.rect.x() - lean - wide + full * Fract(seconds * 0.11);
	auto gradient = QLinearGradient(
		QPointF(x, 0.),
		QPointF(x + wide, wide * 0.45));
	gradient.setColorAt(0., Rgb(0xFFFFFF, 0.));
	gradient.setColorAt(0.5, Rgb(0xFFFFFF, 0.34));
	gradient.setColorAt(1., Rgb(0xFFFFFF, 0.));
	p.save();
	p.setClipRect(place.rect, Qt::IntersectClip);
	p.translate(0., place.rect.bottom());
	p.shear(-lean / place.rect.height(), 0.);
	p.fillRect(
		QRectF(x, -place.rect.height(), wide * 1.4, place.rect.height()),
		gradient);
	p.restore();
}

void PaintCubes(QPainter &p, const Place &place) {
	p.fillRect(place.rect, Rgb(0x23145C));
	const auto side = 25. * place.unit;
	const auto half = side * std::sqrt(3.) / 2.;
	const auto rows = int(place.rect.height() / (side * 1.5)) + 3;
	const auto columns = int(place.rect.width() / (half * 2.)) + 3;
	for (auto row = -1; row != rows; ++row) {
		for (auto column = -1; column != columns; ++column) {
			const auto center = place.rect.topLeft() + QPointF(
				(column * 2 + ((row & 1) ? 1 : 0)) * half,
				row * side * 1.5);
			const auto across = std::clamp(
				(center.x() - place.rect.x()) / place.rect.width(),
				0.,
				1.);
			const auto down = std::clamp(
				(center.y() - place.rect.y()) / place.rect.height(),
				0.,
				1.);
			const auto base = Mix(
				Mix(Rgb(0x7B5CFF), Rgb(0xFF5FA2), across),
				Rgb(0x1E1450),
				0.25 + 0.5 * down);
			const auto lift = 0.22 * (Random(row * 71 + column, 421) - 0.5);
			const auto shade = [&](double part) {
				return (part >= 0.)
					? Mix(base, Rgb(0xFFFFFF), part)
					: Mix(base, Rgb(0x000000), -part);
			};
			const auto corner = [&](int index) {
				const auto turn = (index * 60. - 90.) * kPi / 180.;
				return center
					+ QPointF(std::cos(turn), std::sin(turn)) * side;
			};
			const auto face = [&](int from, double part) {
				p.setPen(QPen(shade(part + lift), 0.5 * place.unit));
				p.setBrush(shade(part + lift));
				p.drawPolygon(QPolygonF({
					center,
					corner(from),
					corner(from + 1),
					corner(from + 2),
				}));
			};
			face(5, 0.26);
			face(1, -0.10);
			face(3, -0.38);
		}
	}
}

void LiveCubes(QPainter &p, const Place &place, double seconds) {
	// The tops of some cubes light up.
	const auto side = 25. * place.unit;
	const auto half = side * std::sqrt(3.) / 2.;
	const auto rows = int(place.rect.height() / (side * 1.5)) + 2;
	const auto columns = int(place.rect.width() / (half * 2.)) + 2;
	p.setPen(Qt::NoPen);
	for (auto row = 0; row != rows; ++row) {
		for (auto column = 0; column != columns; ++column) {
			const auto index = row * 71 + column;
			const auto light = std::pow(
				std::max(std::sin(
					seconds * 0.7 + kTau * Random(index, 431)), 0.),
				6.) * 0.42;
			if (light < 0.02) {
				continue;
			}
			const auto center = place.rect.topLeft() + QPointF(
				(column * 2 + ((row & 1) ? 1 : 0)) * half,
				row * side * 1.5);
			p.setBrush(Rgb(0xFFFFFF, light));
			p.drawPolygon(QPolygonF({
				center,
				center + QPointF(-half, -side / 2.),
				center + QPointF(0., -side),
				center + QPointF(half, -side / 2.),
			}));
		}
	}
}

void PaintMeteors(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x0A0B2E) },
		{ 0.5, Rgb(0x1E2A6B) },
		{ 0.85, Rgb(0x4C5BB0) },
		{ 1., Rgb(0x6F78C4) },
	});
	Stars(p, place, 150, 440, 0.85);
	p.setPen(Qt::NoPen);
	p.setBrush(Rgb(0x232B66, 0.9));
	p.drawPath(Land(place, [](double x) {
		return 0.99 - 0.20 * Ridge(x * 0.015, 24);
	}));
	p.setBrush(Rgb(0x10143C));
	p.drawPath(Land(place, [](double x) {
		return 1.04 - 0.17 * Ridge(x * 0.023, 25);
	}));
}

void LiveMeteors(QPainter &p, const Place &place, double seconds) {
	Twinkle(p, place, 7, 450, 0.6, seconds);
	const auto count = place.count(6);
	for (auto i = 0; i != count; ++i) {
		const auto period = 3.4 + 3. * Random(i, 461);
		const auto turn = seconds / period + Random(i, 462);
		const auto part = Fract(turn) / 0.28;
		if (part >= 1.) {
			continue;
		}
		const auto round = int(std::floor(turn));
		const auto from = place.at(
			0.12 + 1.05 * Random(round * 13 + i, 463),
			-0.05 + 0.4 * Random(round * 13 + i, 464));
		const auto way = QPointF(-0.86, 0.5);
		const auto head = from + way * (150. * part * place.unit);
		const auto length = 62. * place.unit * std::sin(part * kPi);
		const auto light = std::sin(part * kPi);
		auto gradient = QLinearGradient(head, head - way * length);
		gradient.setColorAt(0., Rgb(0xFFFFFF, light));
		gradient.setColorAt(1., Rgb(0x9FC0FF, 0.));
		p.setPen(QPen(
			QBrush(gradient),
			1.7 * place.unit,
			Qt::SolidLine,
			Qt::RoundCap));
		p.drawLine(head, head - way * length);
		Glow(p, head, 8. * place.unit, Rgb(0xDCE8FF), 0.8 * light);
	}
}

void PaintHearts(QPainter &p, const Place &place) {
	auto gradient = QLinearGradient(
		place.rect.topLeft(),
		place.rect.bottomRight());
	gradient.setColorAt(0., Rgb(0x7A1452));
	gradient.setColorAt(0.5, Rgb(0xD62E6C));
	gradient.setColorAt(1., Rgb(0xFF6F6B));
	p.fillRect(place.rect, gradient);
	Glow(p, place.at(0.2, 0.15), 160. * place.unit, Rgb(0xFF8FC0), 0.45);
	Glow(p, place.at(0.85, 0.8), 170. * place.unit, Rgb(0xFFC08A), 0.4);
	for (auto i = 0, count = place.count(12); i != count; ++i) {
		p.save();
		p.translate(place.at(Random(i, 471), Random(i, 472)));
		p.rotate(50. * (Random(i, 473) - 0.5));
		p.setPen(Qt::NoPen);
		p.setBrush(Rgb(0xFFFFFF, 0.05 + 0.05 * Random(i, 474)));
		p.drawPath(HeartPath({}, (14. + 26. * Random(i, 475)) * place.unit));
		p.restore();
	}
}

void LiveHearts(QPainter &p, const Place &place, double seconds) {
	for (auto i = 0, count = place.count(24); i != count; ++i) {
		const auto rise = Fract(
			Random(i, 481) + seconds * (0.045 + 0.05 * Random(i, 482)));
		const auto sway = std::sin(seconds * (0.6 + Random(i, 483)) + i);
		const auto size = (3. + 6. * std::pow(Random(i, 484), 1.6))
			* place.unit;
		const auto light = std::min({ rise * 6., (1. - rise) * 3., 1. });
		p.save();
		p.translate(place.at(
			Random(i, 485) + 0.018 * sway,
			1.06 - 1.12 * rise));
		p.rotate(14. * sway);
		auto gradient = QLinearGradient(0., -size, 0., size);
		gradient.setColorAt(0., Rgb(0xFFFFFF, 0.95 * light));
		gradient.setColorAt(1., Rgb(0xFFB3CE, 0.8 * light));
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		p.drawPath(HeartPath({}, size));
		p.restore();
	}
}

void PaintFireworks(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x060820) },
		{ 0.6, Rgb(0x161C4F) },
		{ 1., Rgb(0x3B2A6E) },
	});
	Stars(p, place, 60, 490, 0.6);
	p.setPen(Qt::NoPen);
	Houses(p, place, 1.02, 0.08, 0.28, Rgb(0x0A0A24), Rgb(0xFFD68A), 0.35, 500);
}

void LiveFireworks(QPainter &p, const Place &place, double seconds) {
	const auto colors = std::array<uint32_t, 6>{ {
		0xFF5C7A, 0xFFD45C, 0x5CE0FF, 0xA77BFF, 0x7DFF9E, 0xFF8A3D,
	} };
	const auto count = place.count(6);
	for (auto i = 0; i != count; ++i) {
		const auto period = 2.7 + 1.1 * Random(i, 511);
		const auto turn = seconds / period + Random(i, 512);
		const auto part = Fract(turn);
		const auto round = int(std::floor(turn)) * 17 + i;
		// The middle is behind the person's picture.
		const auto side = (i % 2) ? 0.62 : 0.04;
		const auto center = place.at(
			side + 0.34 * Random(round, 513),
			0.12 + 0.42 * Random(round, 514));
		const auto color = Rgb(colors[(round * 7 + i) % colors.size()]);
		if (part < 0.25) {
			const auto rise = part / 0.25;
			const auto y = place.rect.bottom()
				+ (center.y() - place.rect.bottom())
					* (1. - std::pow(1. - rise, 2.));
			const auto head = QPointF(center.x(), y);
			auto gradient = QLinearGradient(
				head,
				head + QPointF(0., 24. * place.unit));
			gradient.setColorAt(0., Rgb(0xFFF1C9, 0.9));
			gradient.setColorAt(1., Rgb(0xFFF1C9, 0.));
			p.setPen(QPen(QBrush(gradient), 1.3 * place.unit));
			p.drawLine(head, head + QPointF(0., 24. * place.unit));
			continue;
		}
		const auto open = (part - 0.25) / 0.75;
		const auto reach = (30. + 20. * Random(round, 515))
			* place.unit
			* (1. - std::pow(1. - open, 3.));
		const auto light = std::pow(1. - open, 1.2);
		Glow(p, center, reach * 1.5 + 1., color, 0.4 * light);
		const auto rays = 22;
		for (auto ray = 0; ray != rays; ++ray) {
			const auto angle = (ray + Random(round, 516)) * kTau / rays;
			const auto length = reach
				* (0.72 + 0.28 * Random(ray + round, 517));
			const auto drop = QPointF(0., 15. * open * open * place.unit);
			const auto way = QPointF(std::cos(angle), std::sin(angle));
			const auto end = center + way * length + drop;
			const auto start = center + way * length * (0.45 + 0.4 * open)
				+ drop * 0.7;
			auto gradient = QLinearGradient(start, end);
			gradient.setColorAt(0., WithOpacity(color, 0.));
			gradient.setColorAt(1., WithOpacity(color, light));
			p.setPen(QPen(
				QBrush(gradient),
				1.2 * place.unit,
				Qt::SolidLine,
				Qt::RoundCap));
			p.drawLine(start, end);
			Dot(p, end, 1.1 * place.unit, Rgb(0xFFFFFF, light));
		}
	}
}

void PaintLava(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x3A0D6E) },
		{ 0.5, Rgb(0x7A1C8E) },
		{ 1., Rgb(0x24084F) },
	});
}

void LiveLava(QPainter &p, const Place &place, double seconds) {
	const auto colors = std::array<uint32_t, 5>{ {
		0xFF8A3D, 0xFF4F8B, 0xFFC247, 0xF0468C, 0xA94BFF,
	} };
	for (auto i = 0, count = place.count(13); i != count; ++i) {
		const auto phase = Random(i, 521) * kTau;
		const auto wave = std::sin(seconds * (0.11 + 0.1 * Random(i, 522)) + phase);
		const auto center = place.at(
			(i + 0.5) / count + 0.05 * std::sin(seconds * 0.17 + phase * 2.),
			0.52 + 0.56 * wave);
		const auto wide = (19. + 25. * Random(i, 523)) * place.unit;
		const auto tall = wide * (1.05 + 0.32 * std::cos(seconds * 0.22 + phase));
		const auto color = Rgb(colors[i % colors.size()]);
		Glow(p, center, wide * 1.9, color, 0.34);
		auto gradient = QRadialGradient(
			center - QPointF(wide * 0.3, tall * 0.4),
			wide * 1.6);
		gradient.setColorAt(0., Mix(color, Rgb(0xFFFFFF), 0.45));
		gradient.setColorAt(0.5, color);
		gradient.setColorAt(1., Mix(color, Rgb(0x5A0E5E), 0.55));
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		p.drawEllipse(center, wide, tall);
	}
}

void PaintCode(QPainter &p, const Place &place) {
	FillDown(p, place.rect, {
		{ 0., Rgb(0x020B08) },
		{ 0.6, Rgb(0x04231A) },
		{ 1., Rgb(0x020E0B) },
	});
	Glow(p, place.at(0.5, 0.4), 180. * place.unit, Rgb(0x16B37A), 0.25);
}

void LiveCode(QPainter &p, const Place &place, double seconds) {
	// Letters of no language: a few dots of a small grid each.
	const auto cell = QSizeF(9., 11.) * place.unit;
	const auto dot = 1.55 * place.unit;
	const auto columns = int(place.rect.width() / cell.width()) + 1;
	const auto rows = int(place.rect.height() / cell.height()) + 1;
	const auto length = 13;
	p.setPen(Qt::NoPen);
	for (auto column = 0; column != columns; ++column) {
		const auto speed = 3.4 + 5.2 * Random(column, 531);
		const auto way = rows + length + int(12 * Random(column, 532));
		const auto head = std::fmod(
			seconds * speed + way * Random(column, 533),
			double(way));
		for (auto row = 0; row != rows; ++row) {
			const auto behind = head - row;
			if (behind < 0. || behind >= length) {
				continue;
			}
			const auto light = std::pow(1. - behind / length, 1.5);
			const auto color = (behind < 1.)
				? Rgb(0xE8FFF4, 0.95)
				: Rgb(0x2BE38F, 0.8 * light);
			const auto change = int(seconds * 1.5 + Random(row, column));
			const auto letter = row * 53 + column * 7 + change * 991;
			const auto corner = place.rect.topLeft() + QPointF(
				column * cell.width(),
				row * cell.height());
			for (auto i = 0; i != 15; ++i) {
				if (Random(letter * 15 + i, 534) > 0.5) {
					p.fillRect(
						QRectF(
							corner.x() + (i % 3) * dot * 1.15,
							corner.y() + (i / 3) * dot * 1.15,
							dot,
							dot),
						color);
				}
			}
		}
	}
}

} // namespace

const std::vector<Scene> &Scenes() {
	static const auto result = std::vector<Scene>{
		Scene::Silk,
		Scene::Aurora,
		Scene::Mountains,
		Scene::Snow,
		Scene::Fireworks,
		Scene::Space,
		Scene::Meteors,
		Scene::City,
		Scene::Neon,
		Scene::Ocean,
		Scene::Depth,
		Scene::Sakura,
		Scene::Hearts,
		Scene::Fireflies,
		Scene::Rain,
		Scene::Clouds,
		Scene::Desert,
		Scene::Embers,
		Scene::Lava,
		Scene::Gold,
		Scene::Hologram,
		Scene::Cubes,
		Scene::Contours,
		Scene::Code,
	};
	return result;
}

const std::vector<Frame> &Frames() {
	static const auto result = std::vector<Frame>{
		Frame::Violet,
		Frame::Neon,
		Frame::Gold,
		Frame::Rainbow,
		Frame::Garland,
		Frame::Ice,
		Frame::Sakura,
		Frame::Fire,
		Frame::Orbit,
		Frame::Pulse,
		Frame::Laurel,
	};
	return result;
}

bool Known(Scene scene) {
	const auto &list = Scenes();
	return std::find(begin(list), end(list), scene) != end(list);
}

bool Known(Frame frame) {
	const auto &list = Frames();
	return std::find(begin(list), end(list), frame) != end(list);
}

void PaintScene(
		QPainter &p,
		const QRectF &rect,
		Scene scene,
		double units) {
	if (rect.isEmpty()) {
		return;
	}
	const auto place = Place(rect, units);
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setClipRect(rect, Qt::IntersectClip);
	switch (scene) {
	case Scene::None: break;
	case Scene::Silk: PaintSilk(p, place); break;
	case Scene::Aurora: PaintAurora(p, place); break;
	case Scene::Mountains: PaintMountains(p, place); break;
	case Scene::Ocean: PaintOcean(p, place); break;
	case Scene::Neon: PaintNeon(p, place); break;
	case Scene::Space: PaintSpace(p, place); break;
	case Scene::Sakura: PaintSakura(p, place); break;
	case Scene::Snow: PaintSnow(p, place); break;
	case Scene::City: PaintCity(p, place); break;
	case Scene::Rain: PaintRain(p, place); break;
	case Scene::Fireflies: PaintFireflies(p, place); break;
	case Scene::Desert: PaintDesert(p, place); break;
	case Scene::Clouds: PaintClouds(p, place); break;
	case Scene::Embers: PaintEmbers(p, place); break;
	case Scene::Depth: PaintDepth(p, place); break;
	case Scene::Gold: PaintGold(p, place); break;
	case Scene::Contours: PaintContours(p, place); break;
	case Scene::Hologram: PaintHologram(p, place); break;
	case Scene::Cubes: PaintCubes(p, place); break;
	case Scene::Meteors: PaintMeteors(p, place); break;
	case Scene::Hearts: PaintHearts(p, place); break;
	case Scene::Fireworks: PaintFireworks(p, place); break;
	case Scene::Lava: PaintLava(p, place); break;
	case Scene::Code: PaintCode(p, place); break;
	}
	p.restore();
}

void PaintSceneLive(
		QPainter &p,
		const QRectF &rect,
		Scene scene,
		double seconds,
		double units) {
	if (rect.isEmpty()) {
		return;
	}
	const auto place = Place(rect, units);
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setClipRect(rect, Qt::IntersectClip);
	switch (scene) {
	case Scene::None: break;
	case Scene::Silk: Twinkle(p, place, 7, 541, 0.9, seconds); break;
	case Scene::Aurora: Twinkle(p, place, 10, 551, 0.5, seconds); break;
	case Scene::Mountains: Twinkle(p, place, 6, 561, 0.25, seconds); break;
	case Scene::Ocean: LiveOcean(p, place, seconds); break;
	case Scene::Neon: LiveNeon(p, place, seconds); break;
	case Scene::Space: Twinkle(p, place, 14, 571, 0.95, seconds); break;
	case Scene::Sakura: LivePetals(p, place, seconds); break;
	case Scene::Snow: LiveSnow(p, place, seconds); break;
	case Scene::City: Twinkle(p, place, 9, 581, 0.35, seconds); break;
	case Scene::Rain: LiveRain(p, place, seconds); break;
	case Scene::Fireflies: LiveFireflies(p, place, seconds); break;
	case Scene::Desert: Twinkle(p, place, 5, 591, 0.2, seconds); break;
	case Scene::Clouds: LiveClouds(p, place, seconds); break;
	case Scene::Embers: LiveEmbers(p, place, seconds); break;
	case Scene::Depth: LiveDepth(p, place, seconds); break;
	case Scene::Gold: LiveGold(p, place, seconds); break;
	case Scene::Contours: LiveContours(p, place, seconds); break;
	case Scene::Hologram: LiveHologram(p, place, seconds); break;
	case Scene::Cubes: LiveCubes(p, place, seconds); break;
	case Scene::Meteors: LiveMeteors(p, place, seconds); break;
	case Scene::Hearts: LiveHearts(p, place, seconds); break;
	case Scene::Fireworks: LiveFireworks(p, place, seconds); break;
	case Scene::Lava: LiveLava(p, place, seconds); break;
	case Scene::Code: LiveCode(p, place, seconds); break;
	}
	p.restore();
}

void PaintShade(QPainter &p, const QRectF &rect, double strength) {
	const auto shade = [&](double opacity) {
		return Rgb(0x000000, opacity * strength);
	};
	FillDown(p, rect, {
		{ 0., shade(0.12) },
		{ 0.3, shade(0.08) },
		{ 0.52, shade(0.38) },
		{ 1., shade(0.48) },
	});
}

} // namespace RealGram::Profile
