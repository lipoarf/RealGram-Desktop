/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/unique_qptr.h"

class QPainter;

namespace Ui {
class RpWidget;
} // namespace Ui

namespace RealGram::Islands {

// Paints what is behind an island, in the coordinates of the island's parent.
using Behind = Fn<void(QPainter &p, QRect clip)>;

// Makes the corners of whatever is in a rectangle of the parent round and
// draws a thin line around it. The widgets in there know nothing about it: the
// frame is made of small pieces over the corners and the sides, so scrolling
// what is inside costs what it did.
class Frame final {
public:
	enum class Kind {
		Still, // Behind is always the same, so the corners are painted once.
		Alive, // Behind may change with any repaint, like a wallpaper does.
	};

	Frame(not_null<QWidget*> parent, int radius, Kind kind, Behind behind);
	~Frame();

	void setGeometry(QRect island);
	[[nodiscard]] QRect geometry() const;
	void setVisible(bool visible);
	void raise();

private:
	void refresh();
	void updatePieces();
	[[nodiscard]] QImage cornerImage(QRect corner) const;

	const not_null<QWidget*> _parent;
	const int _radius = 0;
	const Kind _kind = Kind::Still;
	const Behind _behind;

	QRect _island;
	bool _visible = true;
	std::array<base::unique_qptr<Ui::RpWidget>, 4> _corners;
	std::array<base::unique_qptr<Ui::RpWidget>, 4> _sides;
	std::array<QImage, 4> _cache;
	int _cachePalette = -1;

};

// The highlight of a button fills all of it. This paints over what is around a
// smaller rectangle with round corners, so only that stays highlighted.
void RoundHighlight(
	not_null<Ui::RpWidget*> button,
	const style::color &around,
	QMargins margins,
	int radius);

} // namespace RealGram::Islands
