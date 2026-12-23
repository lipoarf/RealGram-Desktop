/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "sections_gap.h"

#include "ui/painter.h"

#include <QtGui/QPainterPath>

namespace RealGram::Islands {
namespace {

auto Radius = 0;
auto Reach = 0;

} // namespace

void SetSectionsRounding(int radius, int reach) {
	Radius = radius;
	Reach = reach;
}

bool PaintSectionsGap(
		QPainter &p,
		const QRect &gap,
		const QBrush &brush,
		bool cardAbove,
		bool cardBelow) {
	const auto cards = (cardAbove ? 1 : 0) + (cardBelow ? 1 : 0);
	if (!Radius || !cards || gap.height() <= cards * Reach) {
		return false;
	}
	// The cards are left out, and not painted: the background of what is
	// around is not known here.
	const auto card = 4. * Radius;
	const auto full = QRectF(gap);
	auto path = QPainterPath();
	path.setFillRule(Qt::OddEvenFill);
	path.addRect(full);
	if (cardAbove) {
		path.addRoundedRect(
			QRectF(full.x(), full.y() + Reach - card, full.width(), card),
			Radius,
			Radius);
	}
	if (cardBelow) {
		path.addRoundedRect(
			QRectF(
				full.x(),
				full.y() + full.height() - Reach,
				full.width(),
				card),
			Radius,
			Radius);
	}
	p.save();
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setClipRect(gap, Qt::IntersectClip);
		p.setPen(Qt::NoPen);
		p.setBrush(brush);
		p.drawPath(path);
	}
	p.restore();
	return true;
}

} // namespace RealGram::Islands
