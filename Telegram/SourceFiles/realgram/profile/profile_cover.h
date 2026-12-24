/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "realgram/profile/profile_code.h"
#include "ui/userpic_view.h"

class PeerData;

namespace Ui {
class RpWidget;
} // namespace Ui

namespace RealGram::Profile {

// A banner with its live part and its shade, kept for the size it is in.
class Banner final {
public:
	void set(Scene scene);
	void set(const QImage &picture);
	[[nodiscard]] bool empty() const;
	[[nodiscard]] bool live() const;

	// The upper left corner is in the beginning of the painter's coordinates.
	void paint(QPainter &p, QSize size, double seconds);

	// What is behind the letters.
	[[nodiscard]] QColor edge();

private:
	void refresh();
	void prepare(QSize size);

	Scene _scene = Scene::None;
	QImage _picture;
	QImage _still;
	QSize _size;
	double _shade = 1.;
	std::optional<QColor> _edge;

};

// The upper part of a profile: a person's banner and frame, or a soft glow in
// the colours of the picture for everybody else.
class Cover final {
public:
	struct Descriptor {
		not_null<Ui::RpWidget*> parent;
		not_null<PeerData*> peer;
		Fn<bool()> paused;
		Fn<QRect()> frameArea;
		bool glow = false;
	};
	explicit Cover(Descriptor &&descriptor);

	// The person's own banner goes before the colours Telegram has for them,
	// and the glow only when there are none.
	[[nodiscard]] bool banner() const;
	[[nodiscard]] bool glow() const;
	[[nodiscard]] bool hasFrame() const;
	[[nodiscard]] QColor edge();

	// Its look is another one now.
	[[nodiscard]] rpl::producer<> changes() const;

	void paint(QPainter &p, QSize size);
	void paintFrame(
		QPainter &p,
		const QRectF &userpic,
		double radius,
		bool stories);
	[[nodiscard]] static int FrameExtent(int userpic);

	// RealGram's emblem by the picture of those who have a card.
	void paintMark(QPainter &p, const QRectF &userpic);

private:
	void refresh();
	void refreshGlow();
	void refreshTimer();
	void tick();
	[[nodiscard]] bool allowed() const;

	const not_null<Ui::RpWidget*> _parent;
	const not_null<PeerData*> _peer;
	const Fn<bool()> _paused;
	const Fn<QRect()> _frameArea;
	const bool _hasGlow = false;

	Card _card;
	Banner _banner;
	Ui::PeerUserpicView _userpicView;
	std::vector<QColor> _glowColors;
	QImage _glowCache;
	QImage _mark;

	base::Timer _timer;
	crl::time _last = 0;
	double _seconds = 0.;

	rpl::event_stream<> _changes;
	rpl::lifetime _pictureLifetime;
	rpl::lifetime _lifetime;

};

} // namespace RealGram::Profile
