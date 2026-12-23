/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

#include "realgram/realgram_orb.h"

#include <QtCore/QRectF>
#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtGui/QTextLayout>

#include <memory>

namespace RealGram {

// What the window of the talk with the AI shows. It is laid out for a window
// of any size.
class TalkScene final {
public:
	void setStatus(const QString &status);
	void setHeard(const QString &heard);
	void setAnswer(const QString &answer);
	// How much of the answer has been said, all of it when negative.
	void setSaid(int said);
	void setHint(const QString &hint);
	void setButton(const QString &button, bool over);

	void paint(
		QPainter &p,
		const QSizeF &size,
		double scale,
		const Orb &orb,
		double passed);
	[[nodiscard]] QRectF buttonRect() const;

private:
	void layoutAnswer(double width, double scale);
	void paintAnswer(QPainter &p, const QRectF &area, double passed);

	QString _status;
	QString _heard;
	QString _answer;
	QString _hint;
	QString _button;
	bool _buttonOver = false;
	int _said = -1;

	std::unique_ptr<QTextLayout> _layout;
	double _layoutWidth = 0.;
	double _layoutHeight = 0.;
	double _scroll = 0.;
	QRectF _buttonRect;
	QImage _background;

};

} // namespace RealGram
