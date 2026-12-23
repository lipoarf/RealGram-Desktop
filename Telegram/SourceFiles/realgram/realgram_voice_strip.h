/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "ui/effects/animations.h"
#include "ui/rp_widget.h"
#include "ui/widgets/shadow.h"

namespace RealGram {

enum class Voice;

// The voices a recording can be given, in a capsule above the recording bar,
// the chosen one on its own colour. A click on the chosen voice takes it off.
class VoiceStrip final : public Ui::RpWidget {
public:
	explicit VoiceStrip(QWidget *parent);

	// The capsule's lower left corner, and the width it may take.
	void place(QPoint bottomLeft, int available);
	void toggle(bool shown);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Item {
		Voice voice = {};
		QString title;
		int titleWidth = 0;
	};
	struct Place {
		float64 left = 0.;
		float64 width = 0.;
		float64 title = 0.;
	};

	[[nodiscard]] std::vector<Place> countPlaces() const;
	[[nodiscard]] std::vector<Place> shownPlaces() const;
	[[nodiscard]] int capsuleWidth() const;
	[[nodiscard]] int itemAt(QPoint point) const;
	void moveTo(std::vector<Place> places, bool animated);
	void refreshGeometry();
	void setOver(int index);

	const std::vector<Item> _items;
	Ui::BoxShadow _shadow;
	QMargins _extend;
	std::vector<Place> _from;
	std::vector<Place> _to;
	int _previous = 0;
	int _chosen = 0;
	QPoint _bottomLeft;
	int _available = 0;
	int _over = -1;
	int _pressed = -1;
	bool _shown = false;
	Ui::Animations::Simple _moveAnimation;
	Ui::Animations::Simple _showAnimation;

};

} // namespace RealGram
