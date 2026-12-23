/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_orb.h"

#include "realgram/realgram_glyphs.h"

#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>

#include <array>
#include <cmath>

namespace RealGram {
namespace {

constexpr auto kPi = 3.14159265358979;
constexpr auto kPoints = 72;

struct Petal {
	QColor color;
	double speed = 0.;
	double phase = 0.;
	int waves = 0;
	double turn = 0.;
};

[[nodiscard]] QColor WithAlpha(QColor color, double alpha) {
	color.setAlphaF(std::clamp(alpha, 0., 1.));
	return color;
}

// A circle whose edge runs in waves.
[[nodiscard]] QPainterPath Shape(
		const QPointF &center,
		double radius,
		double depth,
		const Petal &petal,
		double time) {
	auto points = std::array<QPointF, kPoints>();
	for (auto i = 0; i != kPoints; ++i) {
		const auto angle = 2. * kPi * i / kPoints;
		const auto wave = std::sin(
			petal.waves * angle + petal.phase + time * petal.speed)
			+ 0.6 * std::sin((petal.waves + 1) * angle
				- petal.phase
				- time * petal.speed * 0.7);
		const auto r = radius * (1. + depth * wave);
		points[i] = center + QPointF(
			r * std::cos(angle + petal.turn),
			r * std::sin(angle + petal.turn));
	}
	// Smooth through the middles of the sides.
	auto result = QPainterPath();
	result.moveTo((points[kPoints - 1] + points[0]) / 2.);
	for (auto i = 0; i != kPoints; ++i) {
		result.quadTo(
			points[i],
			(points[i] + points[(i + 1) % kPoints]) / 2.);
	}
	result.closeSubpath();
	return result;
}

} // namespace

void PaintOrb(
		QPainter &p,
		const QPointF &center,
		double radius,
		const Orb &orb) {
	const auto level = std::clamp(orb.level, 0., 1.);
	const auto breath = 0.5 + 0.5 * std::sin(orb.time * 1.7);
	const auto violet = QColor(156, 92, 255);
	const auto blue = QColor(64, 156, 255);
	const auto pink = QColor(255, 92, 178);

	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);

	const auto spread = radius * (1.75 + 0.55 * level + 0.08 * breath);
	auto glow = QRadialGradient(center, spread);
	glow.setColorAt(0., WithAlpha(violet, 0.55 + 0.25 * level));
	glow.setColorAt(0.55, WithAlpha(violet, 0.2 + 0.15 * level));
	glow.setColorAt(1., WithAlpha(violet, 0.));
	p.setBrush(glow);
	p.drawEllipse(center, spread, spread);

	const auto petals = std::array{
		Petal{ blue, 1.1, 0.4, 3, orb.time * 0.21 },
		Petal{ pink, -1.4, 2.1, 4, -orb.time * 0.17 },
		Petal{ violet, 0.9, 4.2, 2, orb.time * 0.13 },
	};
	const auto depth = 0.018
		+ 0.022 * orb.activity
		+ 0.075 * level;
	p.setCompositionMode(QPainter::CompositionMode_Screen);
	for (auto i = 0; i != int(petals.size()); ++i) {
		const auto &petal = petals[i];
		const auto size = radius * (1.02 + 0.05 * i + 0.16 * level);
		const auto path = Shape(center, size, depth, petal, orb.time);
		auto fill = QLinearGradient(
			center - QPointF(size, size),
			center + QPointF(size, size));
		fill.setColorAt(0., WithAlpha(petal.color, 0.75));
		fill.setColorAt(1., WithAlpha(petal.color, 0.12));
		p.setBrush(fill);
		p.drawPath(path);
	}
	p.setCompositionMode(QPainter::CompositionMode_SourceOver);

	const auto core = radius * (0.86 + 0.04 * level);
	auto body = QRadialGradient(
		center - QPointF(core * 0.35, core * 0.45),
		core * 1.7);
	body.setColorAt(0., QColor(190, 140, 255));
	body.setColorAt(0.45, QColor(122, 66, 236));
	body.setColorAt(1., QColor(52, 22, 140));
	p.setBrush(body);
	p.drawEllipse(center, core, core);
	auto shine = QLinearGradient(
		center - QPointF(0., core),
		center + QPointF(0., core * 0.2));
	shine.setColorAt(0., QColor(255, 255, 255, 84));
	shine.setColorAt(1., QColor(255, 255, 255, 0));
	p.setBrush(shine);
	p.drawEllipse(
		center - QPointF(0., core * 0.36),
		core * 0.74,
		core * 0.56);

	const auto side = core * (1.05 + 0.08 * level);
	PaintGlyph(
		p,
		QStringLiteral("sparkles"),
		QRectF(
			center - QPointF(side / 2., side / 2.),
			QSizeF(side, side)),
		Qt::white);
	p.restore();
}

} // namespace RealGram
