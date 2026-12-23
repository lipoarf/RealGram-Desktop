/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/recap/recap_count.h"

#include <QtGui/QImage>

namespace RealGram::Recap {

struct Look {
	QColor top;
	QColor bottom;
	QColor glow;
	QColor secondGlow;
	QColor accent;
};

// One page of the recap, laid out on a canvas of a fixed size: the window
// scales it, and a shared picture is the same canvas on its background.
class Page final {
public:
	static constexpr auto kWidth = 390;
	static constexpr auto kHeight = 693;

	// Paints what is seen so many seconds after the page came.
	void paint(QPainter &p, double time) const;
	// When everything on it is in its place.
	[[nodiscard]] double settled() const;
	[[nodiscard]] const Look &look() const;
	// Whether confetti belongs on it.
	[[nodiscard]] bool festive() const;

private:
	friend class Sheet;

	enum class Entrance {
		Rise,
		Pop,
		// A bar growing from its bottom or its left edge.
		GrowUp,
		GrowRight,
		// It draws its own coming.
		Own,
	};
	struct Element {
		QRectF rect;
		Entrance entrance = Entrance::Rise;
		double delay = 0.;
		Fn<void(QPainter &p, double time)> paint;
	};

	Look _look;
	bool _festive = false;
	std::vector<Element> _elements;

};

struct Pictures {
	// Of the people on the pages.
	std::map<uint64, QImage> people;
	std::map<QString, QImage> emoji;
};

[[nodiscard]] std::vector<Page> MakePages(
	const Year &year,
	const Pictures &pictures,
	bool hideNames);

void PaintBackground(
	QPainter &p,
	const QSizeF &size,
	const Look &look,
	double time);
void PaintConfetti(QPainter &p, const QSizeF &size, double time);

// The page to share, 1080x1920.
[[nodiscard]] QImage MakePicture(const Page &page);

[[nodiscard]] Look CoverLook();
[[nodiscard]] QFont PageFont(int size, bool heavy);

} // namespace RealGram::Recap
