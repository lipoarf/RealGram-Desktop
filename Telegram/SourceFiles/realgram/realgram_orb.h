/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include <QtGui/QColor>

class QPainter;

namespace RealGram {

// The AI as a glowing drop that moves with a voice.
struct Orb {
	// How loud it is, 0 to 1.
	double level = 0.;
	double time = 0.;
	// 0 when it rests, 1 when it is at work.
	double activity = 0.;
};
void PaintOrb(
	QPainter &p,
	const QPointF &center,
	double radius,
	const Orb &orb);

} // namespace RealGram
