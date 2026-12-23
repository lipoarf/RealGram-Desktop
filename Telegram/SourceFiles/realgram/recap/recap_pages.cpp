/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/recap/recap_pages.h"

#include "realgram/realgram_glyphs.h"
#include "realgram/realgram_text.h"

#include <QtCore/QDateTime>
#include <QtCore/QLocale>
#include <QtGui/QFontMetricsF>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <cmath>

namespace RealGram::Recap {
namespace {

constexpr auto kPi = 3.14159265358979;
constexpr auto kSide = 28.;
constexpr auto kInner = 334.;
constexpr auto kHalf = 161.;
constexpr auto kGap = 12.;
constexpr auto kComing = 0.75;
constexpr auto kCounting = 1.4;
constexpr auto kNever = 1000.;
constexpr auto kConfetti = 70;

enum class Weight {
	Medium,
	Semibold,
	Bold,
	Heavy,
};

[[nodiscard]] const std::vector<Look> &Looks() {
	static const auto result = [] {
		const auto look = [](
				QRgb top,
				QRgb bottom,
				QRgb glow,
				QRgb secondGlow,
				QRgb accent) {
			return Look{
				QColor(top),
				QColor(bottom),
				QColor(glow),
				QColor(secondGlow),
				QColor(accent),
			};
		};
		return std::vector<Look>{
			look(0x2a0f6b, 0x0a0524, 0xa24bff, 0xff4fa3, 0xffc2f0),
			look(0x0b2f7a, 0x050b2b, 0x2f8bff, 0x22e0d0, 0x9be7ff),
			look(0x6b1530, 0x1f0614, 0xff5a5f, 0xffa63d, 0xffd29b),
			look(0x5a1270, 0x18052b, 0xff3fb4, 0x7a5cff, 0xffb3e6),
			look(0x064d47, 0x021a22, 0x17d6a1, 0x2c9dff, 0xa5ffd9),
			look(0x1a1f5e, 0x070824, 0x6a6bff, 0xff8a3d, 0xffd98a),
			look(0x0a3f66, 0x04122b, 0x18b7ff, 0x9a5cff, 0xa8e4ff),
			look(0x6e2a08, 0x220a05, 0xff8a1f, 0xff3f7f, 0xffe08a),
			look(0x37106e, 0x0e0428, 0x8a4bff, 0x23c7ff, 0xd9c2ff),
		};
	}();
	return result;
}

[[nodiscard]] QColor White(double alpha = 1.) {
	auto result = QColor(255, 255, 255);
	result.setAlphaF(alpha);
	return result;
}

[[nodiscard]] QColor WithAlpha(QColor color, double alpha) {
	color.setAlphaF(alpha);
	return color;
}

[[nodiscard]] QFont MakeFont(int size, Weight weight) {
	auto result = QFont(u"Segoe UI"_q);
	result.setPixelSize(std::max(size, 1));
	result.setWeight((weight == Weight::Heavy)
		? QFont::Black
		: (weight == Weight::Bold)
		? QFont::Bold
		: (weight == Weight::Semibold)
		? QFont::DemiBold
		: QFont::Medium);
	// The page is scaled, so letters must not snap to the pixels of the
	// canvas.
	result.setHintingPreference(QFont::PreferNoHinting);
	result.setStyleStrategy(QFont::PreferAntialias);
	return result;
}

[[nodiscard]] QString Number(int64 value) {
	auto result = QString::number(value);
	for (auto i = int(result.size()) - 3; i > 0; i -= 3) {
		result.insert(i, QChar(0xA0));
	}
	return result;
}

// "1 чат", "2 чата", "5 чатов".
[[nodiscard]] QString Plural(
		int64 value,
		const QString &one,
		const QString &few,
		const QString &many,
		const QString &english) {
	const auto tens = value % 100;
	const auto ones = value % 10;
	return Text((tens >= 11 && tens <= 14)
		? many
		: (ones == 1)
		? one
		: (ones >= 2 && ones <= 4)
		? few
		: many, english);
}

[[nodiscard]] QString MessagesWord(int64 value) {
	return Plural(
		value,
		u"сообщение"_q,
		u"сообщения"_q,
		u"сообщений"_q,
		u"messages"_q);
}

[[nodiscard]] QString Duration(int seconds) {
	const auto minutes = std::max(1, seconds / 60);
	return (minutes >= 60)
		? Text(u"%1 ч %2 мин"_q, u"%1 h %2 min"_q).arg(
			minutes / 60).arg(minutes % 60)
		: Text(u"%1 мин"_q, u"%1 min"_q).arg(minutes);
}

[[nodiscard]] QLocale Locale() {
	return QLocale(Text(u"ru_RU"_q, u"en_US"_q));
}

[[nodiscard]] QString DateText(const QDate &date) {
	return Locale().toString(date, Text(u"d MMMM"_q, u"MMMM d"_q));
}

[[nodiscard]] double EaseOut(double value) {
	return 1. - std::pow(1. - std::clamp(value, 0., 1.), 3.);
}

[[nodiscard]] double EaseOutBack(double value) {
	const auto shifted = std::clamp(value, 0., 1.) - 1.;
	const auto overshoot = 1.9;
	return 1.
		+ (overshoot + 1.) * shifted * shifted * shifted
		+ overshoot * shifted * shifted;
}

[[nodiscard]] QStringList Wrap(
		const QString &text,
		const QFontMetricsF &metrics,
		double width,
		int limit) {
	auto result = QStringList();
	auto line = QString();
	const auto words = text.split(' ');
	for (auto i = 0; i != int(words.size()); ++i) {
		const auto longer = line.isEmpty()
			? words[i]
			: (line + ' ' + words[i]);
		if (line.isEmpty() || metrics.horizontalAdvance(longer) <= width) {
			line = longer;
			continue;
		} else if (limit && result.size() + 1 == limit) {
			// All the rest goes into the last line, cut short.
			line += ' ' + words.mid(i).join(' ');
			break;
		}
		result.push_back(line);
		line = words[i];
	}
	result.push_back(line);
	for (auto &one : result) {
		one = metrics.elidedText(one, Qt::ElideRight, width);
	}
	return result;
}

} // namespace

// Puts things on a page.
class Sheet final {
public:
	using Painted = Fn<void(QPainter &p, double time)>;
	using Entrance = Page::Entrance;
	using Pane = std::shared_ptr<std::vector<Painted>>;

	Sheet(Page &page, const Look &look, bool festive) : _page(page) {
		_page._look = look;
		_page._festive = festive;
	}

	struct TextArgs {
		QString text;
		double y = 0.;
		int size = 0;
		Weight weight = Weight::Bold;
		QColor color = White();
		Qt::Alignment align = Qt::AlignLeft;
		double x = kSide;
		double width = kInner;
		// Zero is as many as it takes. A single line gets smaller to fit.
		int lines = 0;
		double delay = 0.;
		Entrance entrance = Entrance::Rise;
		Pane in = nullptr;
		// Counts up from zero to this instead of the text.
		std::optional<int> number;
		QString suffix;
	};
	struct Placed {
		double width = 0.;
		double height = 0.;
	};

	[[nodiscard]] QColor accent() const {
		return _page._look.accent;
	}
	[[nodiscard]] QColor bottom() const {
		return _page._look.bottom;
	}

	Placed text(TextArgs args) {
		if (args.number) {
			args.text = Number(*args.number) + args.suffix;
		}
		auto size = args.size;
		auto font = MakeFont(size, args.weight);
		auto metrics = QFontMetricsF(font);
		if (args.lines == 1) {
			const auto smallest = std::max(1, size * 7 / 10);
			while (size > smallest
				&& metrics.horizontalAdvance(args.text) > args.width) {
				font = MakeFont(--size, args.weight);
				metrics = QFontMetricsF(font);
			}
		}
		const auto lines = Wrap(args.text, metrics, args.width, args.lines);
		auto used = 0.;
		for (const auto &line : lines) {
			used = std::max(used, metrics.horizontalAdvance(line));
		}
		// The lines stand closer than the font itself would put them. What
		// got smaller stays in the middle of its place.
		const auto step = size * 1.2;
		const auto baseline = (args.size - size) * 0.6 + size * 0.98;
		const auto height = args.size * 1.2 + (lines.size() - 1) * step;
		const auto rect = QRectF(args.x, args.y, args.width, height);
		const auto paint = [=, color = args.color, align = args.align](
				QPainter &p,
				double time) {
			p.setFont(font);
			p.setPen(color);
			auto y = baseline;
			for (const auto &full : lines) {
				const auto line = (args.number && time < kCounting)
					? (Number(int64(*args.number
						* (1. - std::pow(1. - time / kCounting, 4.))))
						+ args.suffix)
					: full;
				const auto width = QFontMetricsF(font).horizontalAdvance(
					line);
				const auto left = (align & Qt::AlignHCenter)
					? (rect.width() - width) / 2.
					: (align & Qt::AlignRight)
					? (rect.width() - width)
					: 0.;
				p.drawText(QPointF(left, y), line);
				y += step;
			}
		};
		place(args.in, rect, args.entrance, args.delay, paint);
		return { used, height };
	}

	void heading(const QString &text) {
		this->text({
			.text = text,
			.y = 26.,
			.size = 22,
			.weight = Weight::Semibold,
			.color = accent(),
		});
	}

	// A pane of frosted glass, what is put in it moves with it.
	Pane card(const QRectF &rect, double delay, double radius = 26.) {
		auto pane = std::make_shared<std::vector<Painted>>();
		add(rect, Entrance::Rise, delay, [=](QPainter &p, double time) {
			auto gradient = QLinearGradient(
				0.,
				0.,
				rect.width() * 0.4,
				rect.height());
			gradient.setColorAt(0., White(0.17));
			gradient.setColorAt(1., White(0.08));
			p.setPen(QPen(White(0.2), 0.8));
			p.setBrush(gradient);
			p.drawRoundedRect(
				QRectF(0., 0., rect.width(), rect.height()),
				radius,
				radius);
			for (const auto &paint : *pane) {
				p.save();
				paint(p, time);
				p.restore();
			}
		});
		return pane;
	}

	void glyph(
			const QString &name,
			double size,
			const QPointF &center,
			const Pane &in,
			std::optional<QColor> color = {}) {
		const auto rect = QRectF(
			center.x() - size / 2.,
			center.y() - size / 2.,
			size,
			size);
		const auto painted = color.value_or(accent());
		place(in, rect, Entrance::Rise, 0., [=](QPainter &p, double) {
			PaintGlyph(p, name, QRectF(0., 0., size, size), painted);
		});
	}

	// An icon, a number and what it counts.
	void statCard(
			const QRectF &rect,
			const QString &icon,
			const QString &value,
			const QString &caption,
			double delay) {
		const auto pane = card(rect, delay);
		glyph(icon, 25., { 29., 29. }, pane);
		text({
			.text = value,
			.y = 46.,
			.size = 27,
			.weight = Weight::Heavy,
			.x = 16.,
			.width = rect.width() - 32.,
			.lines = 1,
			.in = pane,
		});
		text({
			.text = caption,
			.y = 82.,
			.size = 13,
			.weight = Weight::Medium,
			.color = White(0.75),
			.x = 16.,
			.width = rect.width() - 28.,
			.lines = 2,
			.in = pane,
		});
	}

	void bar(
			const QRectF &rect,
			const QColor &color,
			double delay,
			Entrance entrance,
			std::optional<double> radius = {}) {
		const auto round = radius.value_or(
			std::min(rect.width(), rect.height()) / 2.);
		add(rect, entrance, delay, [=](QPainter &p, double) {
			p.setPen(Qt::NoPen);
			p.setBrush(color);
			p.drawRoundedRect(
				QRectF(0., 0., rect.width(), rect.height()),
				round,
				round);
		});
	}

	// A part of a circle from its top, clockwise.
	void arc(
			const QPointF &center,
			double radius,
			double share,
			const QColor &color,
			double width,
			std::optional<double> delay) {
		add(canvas(), Entrance::Own, delay.value_or(0.), [=](
				QPainter &p,
				double time) {
			const auto shown = delay
				? EaseOut((time - *delay) / 0.9)
				: 1.;
			if (shown <= 0.) {
				return;
			}
			p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
			p.setBrush(Qt::NoBrush);
			p.drawArc(
				QRectF(
					center.x() - radius,
					center.y() - radius,
					2 * radius,
					2 * radius),
				90 * 16,
				-int(std::round(360 * 16 * share * shown)));
		});
	}

	void line(
			const QPointF &from,
			const QPointF &till,
			const QColor &color,
			double width,
			double delay) {
		add(canvas(), Entrance::Own, delay, [=](QPainter &p, double time) {
			const auto shown = EaseOut((time - delay) / 0.9);
			if (shown <= 0.) {
				return;
			}
			p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
			p.drawLine(from, from + (till - from) * shown);
		});
	}

	// A round picture of a person, or a letter when there is none.
	void avatar(
			const QImage &image,
			const QString &letter,
			const QRectF &rect,
			double delay) {
		const auto glow = _page._look.glow;
		const auto second = _page._look.secondGlow;
		add(rect, Entrance::Pop, delay, [=](QPainter &p, double) {
			const auto circle = QRectF(0., 0., rect.width(), rect.height());
			auto path = QPainterPath();
			path.addEllipse(circle);
			auto gradient = QLinearGradient(
				circle.topLeft(),
				circle.bottomRight());
			gradient.setColorAt(0., glow);
			gradient.setColorAt(1., second);
			p.fillPath(path, gradient);
			if (image.isNull()) {
				const auto size = int(rect.width() * 0.44);
				p.setFont(MakeFont(size, Weight::Heavy));
				p.setPen(White());
				p.drawText(circle, Qt::AlignCenter, letter);
			} else {
				auto brush = QBrush(image);
				const auto scale = rect.width() / image.width();
				brush.setTransform(QTransform::fromScale(scale, scale));
				p.setPen(Qt::NoPen);
				p.setBrush(brush);
				p.drawEllipse(circle);
			}
			p.setPen(QPen(White(0.9), 2.5));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(circle);
		});
	}

	void picture(const QImage &image, const QRectF &rect, double delay) {
		add(rect, Entrance::Pop, delay, [=](QPainter &p, double) {
			p.drawImage(
				QRectF(0., 0., rect.width(), rect.height()),
				image);
		});
	}

	// Large letters of a line only.
	void outline(
			const QString &text,
			double y,
			int size,
			const QColor &color,
			double delay) {
		const auto font = MakeFont(size, Weight::Heavy);
		auto path = QPainterPath();
		path.addText(QPointF(), font, text);
		const auto box = path.boundingRect();
		path.translate(
			(Page::kWidth - box.width()) / 2. - box.x(),
			-box.y());
		add(
			QRectF(0., y, Page::kWidth, box.height()),
			Entrance::Rise,
			delay,
			[=](QPainter &p, double) {
				p.setPen(QPen(color, 1.6));
				p.setBrush(Qt::NoBrush);
				p.drawPath(path);
			});
	}
	void solid(const QString &text, double y, int size, double delay) {
		const auto font = MakeFont(size, Weight::Heavy);
		auto path = QPainterPath();
		path.addText(QPointF(), font, text);
		const auto box = path.boundingRect();
		path.translate(
			(Page::kWidth - box.width()) / 2. - box.x(),
			-box.y());
		add(
			QRectF(0., y, Page::kWidth, box.height()),
			Entrance::Rise,
			delay,
			[=](QPainter &p, double) { p.fillPath(path, White()); });
	}

private:
	[[nodiscard]] static QRectF canvas() {
		return QRectF(0., 0., Page::kWidth, Page::kHeight);
	}

	void add(
			const QRectF &rect,
			Entrance entrance,
			double delay,
			Painted paint) {
		_page._elements.push_back({ rect, entrance, delay, paint });
	}

	void place(
			const Pane &in,
			const QRectF &rect,
			Entrance entrance,
			double delay,
			Painted paint) {
		if (!in) {
			add(rect, entrance, delay, std::move(paint));
			return;
		}
		in->push_back([=](QPainter &p, double time) {
			p.translate(rect.topLeft());
			paint(p, time);
		});
	}

	Page &_page;

};

void Page::paint(QPainter &p, double time) const {
	for (const auto &element : _elements) {
		const auto passed = (time - element.delay) / kComing;
		p.save();
		if (element.entrance != Entrance::Own) {
			if (passed <= 0.) {
				p.restore();
				continue;
			}
			p.setOpacity(p.opacity() * std::clamp(passed * 2.2, 0., 1.));
		}
		p.translate(element.rect.topLeft());
		const auto width = element.rect.width();
		const auto height = element.rect.height();
		const auto shown = EaseOut(passed);
		switch (element.entrance) {
		case Entrance::Rise:
			p.translate(0., 34. * (1. - shown));
			break;
		case Entrance::Pop: {
			const auto scale = 0.3 + 0.7 * EaseOutBack(passed);
			p.translate(width / 2., height / 2.);
			p.scale(scale, scale);
			p.translate(-width / 2., -height / 2.);
		} break;
		case Entrance::GrowUp:
			p.translate(0., height);
			p.scale(1., std::max(shown, 0.02));
			p.translate(0., -height);
			break;
		case Entrance::GrowRight:
			p.scale(std::max(shown, 0.02), 1.);
			break;
		case Entrance::Own:
			p.translate(-element.rect.topLeft());
			break;
		}
		element.paint(p, time);
		p.restore();
	}
}

double Page::settled() const {
	auto result = kCounting;
	for (const auto &element : _elements) {
		result = std::max(result, element.delay + 1.);
	}
	return result;
}

const Look &Page::look() const {
	return _look;
}

bool Page::festive() const {
	return _festive;
}

std::vector<Page> MakePages(
		const Year &year,
		const Pictures &pictures,
		bool hideNames) {
	using Entrance = Sheet::Entrance;
	const auto dim = White(0.75);
	const auto center = Qt::AlignHCenter;

	const auto placeOf = [&](uint64 peer) {
		const auto i = ranges::find(year.chats, peer, &Chat::peer);
		return int(i - begin(year.chats)) + 1;
	};
	const auto nameOf = [&](uint64 peer, const QString &name) {
		return hideNames
			? Text(u"Собеседник %1"_q, u"Person %1"_q).arg(placeOf(peer))
			: name;
	};
	const auto letterOf = [&](uint64 peer, const QString &name) {
		return hideNames
			? QString::number(placeOf(peer))
			: name.left(1).toUpper();
	};
	const auto imageOf = [&](uint64 peer) {
		const auto i = pictures.people.find(peer);
		return (hideNames || i == end(pictures.people))
			? QImage()
			: i->second;
	};
	auto emoji = std::vector<Counted>();
	for (const auto &item : year.emoji) {
		if (pictures.emoji.contains(item.text)) {
			emoji.push_back(item);
		}
	}

	auto result = std::vector<Page>();
	result.reserve(16);
	const auto add = [&](bool festive = false) {
		const auto &looks = Looks();
		const auto &look = looks[result.size() % looks.size()];
		result.emplace_back();
		return Sheet(result.back(), look, festive);
	};

	const auto hour = year.busiestHour().value_or(18);
	const auto [persona, personaIcon] = (hour >= 22 || hour <= 3)
		? std::pair(Text(u"Ночная сова"_q, u"Night Owl"_q), u"moon"_q)
		: (hour <= 8)
		? std::pair(Text(u"Ранняя пташка"_q, u"Early Bird"_q), u"sunrise"_q)
		: (hour <= 15)
		? std::pair(Text(u"Дневной человек"_q, u"Day Person"_q), u"sun"_q)
		: std::pair(
			Text(u"Вечерний человек"_q, u"Evening Person"_q),
			u"sunset"_q);
	const auto total = year.total();

	// The cover: the year echoing down the page.
	{
		auto page = add(true);
		const auto text = QString::number(year.year);
		for (auto i = 0; i != 4; ++i) {
			page.outline(
				text,
				86. + i * 80.,
				138,
				WithAlpha(page.accent(), 0.2 + i * 0.17),
				i * 0.09);
		}
		page.solid(text, 86. + 4 * 80., 138, 0.36);
		page.text({
			.text = Text(
				u"Мой год в\u00A0Telegram"_q,
				u"My Year in\u00A0Telegram"_q),
			.y = 560.,
			.size = 31,
			.weight = Weight::Heavy,
			.align = center,
			.lines = 1,
			.delay = 0.55,
		});
		page.text({
			.text = u"RealGram"_q,
			.y = 608.,
			.size = 17,
			.weight = Weight::Semibold,
			.color = dim,
			.align = center,
			.delay = 0.65,
		});
	}

	// How much in all.
	{
		auto page = add();
		page.heading(Text(u"За этот год у меня"_q, u"This year I had"_q));
		page.text({
			.y = 72.,
			.size = 84,
			.weight = Weight::Heavy,
			.lines = 1,
			.delay = 0.1,
			.number = total,
		});
		page.text({
			.text = Plural(
				total,
				u"сообщение в личных чатах"_q,
				u"сообщения в личных чатах"_q,
				u"сообщений в личных чатах"_q,
				u"messages in private chats"_q),
			.y = 184.,
			.size = 25,
			.lines = 1,
			.delay = 0.2,
		});
		const auto share = year.sent() / double(std::max(1, total));
		const auto percent = int(std::round(share * 100.));
		const auto sent = std::clamp(
			(kInner - 4.) * share,
			26.,
			kInner - 30.);
		page.bar(
			QRectF(kSide, 258., sent, 22.),
			page.accent(),
			0.35,
			Entrance::GrowRight);
		page.bar(
			QRectF(kSide + sent + 4., 258., kInner - sent - 4., 22.),
			White(0.28),
			0.45,
			Entrance::GrowRight);
		page.text({
			.text = Text(u"Отправлено %1%"_q, u"Sent %1%"_q).arg(percent),
			.y = 289.,
			.size = 17,
			.weight = Weight::Semibold,
			.color = page.accent(),
			.delay = 0.45,
		});
		page.text({
			.text = Text(u"%1% получено"_q, u"%1% received"_q).arg(
				100 - percent),
			.y = 289.,
			.size = 17,
			.weight = Weight::Semibold,
			.color = dim,
			.align = Qt::AlignRight,
			.delay = 0.45,
		});
		const auto people = int(year.chats.size());
		const auto perDay = year.activeDays ? (total / year.activeDays) : 0;
		const auto sheets = std::max(int64(1), year.characters / 1800);
		const auto right = kSide + kHalf + kGap;
		page.statCard(
			QRectF(kSide, 350., kHalf, 128.),
			u"people"_q,
			Number(people),
			Plural(
				people,
				u"человек в чатах"_q,
				u"человека в чатах"_q,
				u"человек в чатах"_q,
				u"people I talked to"_q),
			0.55);
		page.statCard(
			QRectF(right, 350., kHalf, 128.),
			u"bubble"_q,
			Number(perDay),
			Text(
				u"в среднем за день общения"_q,
				u"on an average day of talk"_q),
			0.62);
		page.statCard(
			QRectF(kSide, 490., kHalf, 128.),
			u"calendar"_q,
			Number(year.activeDays),
			Plural(
				year.activeDays,
				u"день с сообщениями"_q,
				u"дня с сообщениями"_q,
				u"дней с сообщениями"_q,
				u"days with messages"_q),
			0.69);
		page.statCard(
			QRectF(right, 490., kHalf, 128.),
			u"book"_q,
			Number(sheets),
			Plural(
				sheets,
				u"книжная страница моего текста"_q,
				u"книжные страницы моего текста"_q,
				u"книжных страниц моего текста"_q,
				u"book pages of my text"_q),
			0.76);
	}

	// The year month by month.
	if (const auto busiest = year.busiestMonth()) {
		auto page = add();
		const auto most = year.months[*busiest];
		auto name = Locale().standaloneMonthName(*busiest + 1);
		name = name.left(1).toUpper() + name.mid(1);
		page.heading(Text(
			u"Самый живой месяц"_q,
			u"The liveliest month"_q));
		page.text({
			.text = name,
			.y = 58.,
			.size = 62,
			.weight = Weight::Heavy,
			.lines = 1,
			.delay = 0.1,
		});
		page.text({
			.text = Number(most) + ' ' + MessagesWord(most),
			.y = 144.,
			.size = 22,
			.weight = Weight::Semibold,
			.color = dim,
			.delay = 0.18,
		});
		page.card(QRectF(kSide - 8., 200., kInner + 16., 286.), 0.2);
		const auto step = kInner / 12.;
		const auto floor = 446.;
		for (auto i = 0; i != 12; ++i) {
			const auto height = std::max(
				12.,
				216. * year.months[i] / double(most));
			const auto x = kSide + i * step + 3.5;
			const auto delay = 0.3 + i * 0.045;
			const auto chosen = (i == *busiest);
			page.bar(
				QRectF(x, floor - height, step - 7., height),
				chosen ? page.accent() : White(0.34),
				delay,
				Entrance::GrowUp,
				8.);
			page.text({
				.text = Locale().standaloneMonthName(
					i + 1).left(1).toUpper(),
				.y = 453.,
				.size = 13,
				.color = chosen ? White() : dim,
				.align = center,
				.x = x - 4.,
				.width = step + 1.,
				.lines = 1,
				.delay = delay,
			});
		}
		if (year.busiestDayCount) {
			const auto pane = page.card(
				QRectF(kSide - 8., 502., kInner + 16., 112.),
				0.8);
			page.glyph(u"flame"_q, 40., { 44., 56. }, pane);
			page.text({
				.text = Text(
					u"Самый жаркий день"_q,
					u"The hottest day"_q),
				.y = 17.,
				.size = 14,
				.weight = Weight::Medium,
				.color = dim,
				.x = 82.,
				.width = 252.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = DateText(year.busiestDay),
				.y = 36.,
				.size = 25,
				.weight = Weight::Heavy,
				.x = 82.,
				.width = 252.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = Number(year.busiestDayCount)
					+ ' '
					+ MessagesWord(year.busiestDayCount),
				.y = 71.,
				.size = 15,
				.weight = Weight::Semibold,
				.color = page.accent(),
				.x = 82.,
				.width = 252.,
				.lines = 1,
				.in = pane,
			});
		}
	}

	// A podium of the people.
	if (!year.chats.empty()) {
		auto page = add();
		page.heading(Text(u"Мои люди года"_q, u"My people of the year"_q));
		const auto count = std::min(int(year.chats.size()), 5);
		struct Column {
			int place = 0;
			double height = 0.;
			double avatar = 0.;
		};
		const auto columns = std::array<Column, 3>{ {
			{ 1, 128., 76. },
			{ 0, 186., 98. },
			{ 2, 92., 70. },
		} };
		const auto width = 104.;
		const auto floor = 446.;
		for (auto i = 0; i != 3; ++i) {
			const auto &column = columns[i];
			if (column.place >= count) {
				continue;
			}
			const auto &chat = year.chats[column.place];
			const auto x = kSide + i * (width + 11.);
			const auto delay = 0.55 - column.place * 0.18;
			const auto top = floor - column.height;
			const auto first = !column.place;
			page.bar(
				QRectF(x, top, width, column.height),
				(first
					? WithAlpha(page.accent(), 0.9)
					: White((column.place == 1) ? 0.3 : 0.2)),
				delay,
				Entrance::GrowUp,
				20.);
			page.text({
				.text = QString::number(column.place + 1),
				.y = floor - 64.,
				.size = 46,
				.weight = Weight::Heavy,
				.color = first ? page.bottom() : White(),
				.align = center,
				.x = x,
				.width = width,
				.lines = 1,
				.delay = delay + 0.15,
			});
			page.text({
				.text = nameOf(chat.peer, chat.name),
				.y = top - 48.,
				.size = 16,
				.align = center,
				.x = x - 4.,
				.width = width + 8.,
				.lines = 1,
				.delay = delay + 0.2,
			});
			page.text({
				.text = Number(chat.count),
				.y = top - 26.,
				.size = 14,
				.weight = Weight::Semibold,
				.color = page.accent(),
				.align = center,
				.x = x,
				.width = width,
				.lines = 1,
				.delay = delay + 0.25,
			});
			page.avatar(
				imageOf(chat.peer),
				letterOf(chat.peer, chat.name),
				QRectF(
					x + (width - column.avatar) / 2.,
					top - 58. - column.avatar,
					column.avatar,
					column.avatar),
				delay + 0.2);
		}
		for (auto i = 3; i < count; ++i) {
			const auto &chat = year.chats[i];
			const auto y = 466. + (i - 3) * 76.;
			const auto delay = 0.8 + (i - 3) * 0.1;
			const auto pane = page.card(
				QRectF(kSide, y, kInner, 66.),
				delay,
				22.);
			page.text({
				.text = QString::number(i + 1),
				.y = 19.,
				.size = 22,
				.weight = Weight::Heavy,
				.color = page.accent(),
				.align = center,
				.x = 8.,
				.width = 34.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = nameOf(chat.peer, chat.name),
				.y = 22.,
				.size = 18,
				.x = 104.,
				.width = 142.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = Number(chat.count),
				.y = 23.,
				.size = 16,
				.weight = Weight::Semibold,
				.color = dim,
				.align = Qt::AlignRight,
				.x = 248.,
				.width = 70.,
				.lines = 1,
				.in = pane,
			});
			page.avatar(
				imageOf(chat.peer),
				letterOf(chat.peer, chat.name),
				QRectF(kSide + 48., y + 11., 44., 44.),
				delay + 0.1);
		}
	}

	// Who writes first.
	const auto started = year.startedByUser + year.startedByOthers;
	if (started >= 5) {
		auto page = add();
		const auto share = year.startedByUser / double(started);
		const auto percent = int(std::round(share * 100.));
		const auto middle = QPointF(195., 256.);
		page.heading(Text(u"Кто пишет первым"_q, u"Who writes first"_q));
		page.arc(middle, 130., 1., White(0.14), 30., {});
		if (share > 0.) {
			page.arc(middle, 130., share, page.accent(), 30., 0.25);
		}
		page.text({
			.y = 209.,
			.size = 76,
			.weight = Weight::Heavy,
			.align = center,
			.x = 90.,
			.width = 210.,
			.lines = 1,
			.delay = 0.1,
			.number = percent,
			.suffix = u"%"_q,
		});
		page.text({
			.text = Text(
				u"разговоров начинаю я"_q,
				u"of talks start with me"_q),
			.y = 420.,
			.size = 27,
			.weight = Weight::Heavy,
			.align = center,
			.lines = 1,
			.delay = 0.4,
		});
		page.text({
			.text = (percent >= 60)
				? Text(
					u"Без меня все бы молчали"_q,
					u"Without me it would be quiet"_q)
				: (percent <= 40)
				? Text(
					u"Мне чаще пишут сами"_q,
					u"People mostly write to me first"_q)
				: Text(
					u"Почти поровну, всё честно"_q,
					u"About half and half, fair enough"_q),
			.y = 460.,
			.size = 18,
			.weight = Weight::Medium,
			.color = dim,
			.align = center,
			.delay = 0.5,
		});
		page.statCard(
			QRectF(kSide, 512., kHalf, 124.),
			u"arrow-out"_q,
			Number(year.startedByUser),
			Plural(
				year.startedByUser,
				u"раз начинаю я"_q,
				u"раза начинаю я"_q,
				u"раз начинаю я"_q,
				u"times I began"_q),
			0.6);
		page.statCard(
			QRectF(kSide + kHalf + kGap, 512., kHalf, 124.),
			u"arrow-in"_q,
			Number(year.startedByOthers),
			Plural(
				year.startedByOthers,
				u"раз начинают мне"_q,
				u"раза начинают мне"_q,
				u"раз начинают мне"_q,
				u"times they began"_q),
			0.67);
	}

	// A day as a clock.
	if (const auto busiest = year.busiestHour()) {
		auto page = add();
		const auto clock = [](int hour) {
			return u"%1:00"_q.arg(hour % 24, 2, 10, QChar('0'));
		};
		page.heading(Text(u"Мои сутки"_q, u"My day"_q));
		page.text({
			.text = persona,
			.y = 58.,
			.size = 42,
			.weight = Weight::Heavy,
			.lines = 1,
			.delay = 0.1,
		});
		page.text({
			.text = Text(
				u"Чаще всего пишу с %1 до %2"_q,
				u"I write most from %1 to %2"_q
			).arg(clock(*busiest), clock(*busiest + 3)),
			.y = 120.,
			.size = 18,
			.weight = Weight::Semibold,
			.color = dim,
			.lines = 1,
			.delay = 0.18,
		});
		const auto middle = QPointF(195., 366.);
		const auto highest = std::max(1, *std::max_element(
			year.hours.begin(),
			year.hours.end()));
		// Midnight is on top.
		const auto point = [&](int hour, double radius) {
			const auto angle = (hour / 24. - 0.25) * 2. * kPi;
			return middle + QPointF(
				std::cos(angle) * radius,
				std::sin(angle) * radius);
		};
		for (auto i = 0; i != 24; ++i) {
			const auto length = 6. + 78. * year.hours[i] / highest;
			page.line(
				point(i, 62.),
				point(i, 62. + length),
				(((i - *busiest + 24) % 24 < 3)
					? page.accent()
					: White(0.4)),
				11.,
				0.25 + i * 0.03);
		}
		for (const auto i : { 0, 6, 12, 18 }) {
			const auto where = point(i, 168.);
			page.text({
				.text = u"%1"_q.arg(i, 2, 10, QChar('0')),
				.y = where.y() - 10.,
				.size = 16,
				.color = dim,
				.align = center,
				.x = where.x() - 20.,
				.width = 40.,
				.lines = 1,
				.delay = 0.4,
			});
		}
		const auto emblem = page.card(
			QRectF(middle.x() - 40., middle.y() - 40., 80., 80.),
			0.3,
			40.);
		page.glyph(personaIcon, 42., { 40., 40. }, emblem);

		const auto most = std::max_element(
			year.weekdays.begin(),
			year.weekdays.end());
		if (*most > 0) {
			const auto pane = page.card(
				QRectF(kSide, 566., kInner, 66.),
				0.9,
				22.);
			page.glyph(u"calendar"_q, 28., { 34., 33. }, pane);
			page.text({
				.text = Text(u"Любимый день: "_q, u"Favourite day: "_q)
					+ Locale().standaloneDayName(
						int(most - year.weekdays.begin()) + 1),
				.y = 21.,
				.size = 19,
				.x = 64.,
				.width = kInner - 80.,
				.lines = 1,
				.in = pane,
			});
		}
	}

	// What was sent besides words.
	struct Media {
		QString icon;
		int count = 0;
		QString caption;
	};
	auto media = std::vector<Media>();
	const auto addMedia = [&](
			const QString &icon,
			int count,
			const QString &caption) {
		if (count > 0) {
			media.push_back({ icon, count, caption });
		}
	};
	addMedia(u"mic"_q, year.voices, Plural(
		year.voices,
		u"голосовое"_q,
		u"голосовых"_q,
		u"голосовых"_q,
		u"voice messages"_q) + u", "_q + Duration(year.voiceSeconds));
	addMedia(u"round"_q, year.rounds, Plural(
		year.rounds,
		u"кружок"_q,
		u"кружка"_q,
		u"кружков"_q,
		u"video messages"_q));
	addMedia(u"photo"_q, year.photos, Plural(
		year.photos,
		u"фотография"_q,
		u"фотографии"_q,
		u"фотографий"_q,
		u"photos"_q));
	addMedia(u"smile"_q, year.stickers, Plural(
		year.stickers,
		u"стикер"_q,
		u"стикера"_q,
		u"стикеров"_q,
		u"stickers"_q));
	addMedia(u"gif"_q, year.gifs, Text(u"GIF"_q, u"GIFs"_q));
	addMedia(u"film"_q, year.videos, Text(u"видео"_q, u"videos"_q));
	addMedia(u"phone"_q, year.calls, Plural(
		year.calls,
		u"звонок"_q,
		u"звонка"_q,
		u"звонков"_q,
		u"calls"_q) + u", "_q + Duration(year.callSeconds));
	addMedia(u"wand"_q, year.automatic, Plural(
		year.automatic,
		u"ответ написал ИИ"_q,
		u"ответа написал ИИ"_q,
		u"ответов написал ИИ"_q,
		u"answers by the AI"_q));
	if (media.size() >= 2) {
		auto page = add();
		page.heading(Text(u"Не только слова"_q, u"Not only words"_q));
		page.text({
			.text = Text(u"Чем я делюсь"_q, u"What I share"_q),
			.y = 58.,
			.size = 42,
			.weight = Weight::Heavy,
			.lines = 1,
			.delay = 0.1,
		});
		for (auto i = 0; i != int(media.size()); ++i) {
			page.statCard(
				QRectF(
					kSide + (i % 2) * (kHalf + kGap),
					140. + (i / 2) * 134.,
					kHalf,
					124.),
				media[i].icon,
				Number(media[i].count),
				media[i].caption,
				0.2 + i * 0.08);
		}
	}

	// Words and emoji.
	if (year.words.size() >= 3 || !emoji.empty()) {
		auto page = add();
		page.heading(Text(u"Мои слова года"_q, u"My words of the year"_q));
		auto y = 66.;
		for (auto i = 0; i != std::min(int(year.words.size()), 7); ++i) {
			const auto &word = year.words[i];
			const auto size = int(60. - i * 6.4);
			const auto placed = page.text({
				.text = word.text,
				.y = y,
				.size = size,
				.weight = Weight::Heavy,
				.color = (i % 2) ? page.accent() : White(),
				.width = kInner - 64.,
				.lines = 1,
				.delay = 0.1 + i * 0.08,
			});
			page.text({
				.text = QString(QChar(0xD7)) + Number(word.count),
				.y = y + placed.height / 2. - 8.,
				.size = 16,
				.weight = Weight::Semibold,
				.color = dim,
				.x = kSide + placed.width + 10.,
				.width = 60.,
				.lines = 1,
				.delay = 0.2 + i * 0.08,
			});
			y += placed.height - 1.;
		}
		if (!emoji.empty()) {
			const auto top = std::max(y + 22., 496.);
			const auto count = std::min(int(emoji.size()), 5);
			const auto step = kInner / count;
			page.card(QRectF(kSide, top, kInner, 126.), 0.7);
			for (auto i = 0; i != count; ++i) {
				const auto x = kSide + i * step;
				page.picture(
					pictures.emoji.find(emoji[i].text)->second,
					QRectF(x + (step - 50.) / 2., top + 24., 50., 50.),
					0.8 + i * 0.07);
				page.text({
					.text = Number(emoji[i].count),
					.y = top + 87.,
					.size = 15,
					.weight = Weight::Semibold,
					.color = dim,
					.align = center,
					.x = x,
					.width = step,
					.lines = 1,
					.delay = 0.85 + i * 0.07,
				});
			}
		}
	}

	// Records.
	if (year.longest.count || year.streak.days) {
		auto page = add();
		page.heading(Text(u"Рекорды года"_q, u"Records of the year"_q));
		auto y = 78.;
		const auto record = [&](
				const QString &icon,
				const QString &title,
				uint64 peer,
				const QString &name,
				double nameTop,
				double delay) {
			const auto pane = page.card(
				QRectF(kSide - 8., y, kInner + 16., 258.),
				delay,
				32.);
			page.glyph(icon, 32., { 38., 40. }, pane);
			page.text({
				.text = title,
				.y = 29.,
				.size = 17,
				.weight = Weight::Semibold,
				.color = dim,
				.x = 66.,
				.width = 260.,
				.lines = 1,
				.in = pane,
			});
			page.avatar(
				imageOf(peer),
				letterOf(peer, name),
				QRectF(kSide + 14., y + 184., 48., 48.),
				delay + 0.25);
			page.text({
				.text = nameOf(peer, name),
				.y = nameTop,
				.size = 18,
				.x = 84.,
				.width = 238.,
				.lines = 1,
				.in = pane,
			});
			return pane;
		};
		if (const auto &longest = year.longest; longest.count) {
			const auto pane = record(
				u"hourglass"_q,
				Text(u"Самый длинный разговор"_q, u"The longest talk"_q),
				longest.peer,
				longest.name,
				186.,
				0.15);
			page.text({
				.text = Duration(int(longest.till - longest.from)),
				.y = 72.,
				.size = 48,
				.weight = Weight::Heavy,
				.x = 22.,
				.width = kInner - 28.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = Number(longest.count) + ' ' + Plural(
					longest.count,
					u"сообщение почти без пауз"_q,
					u"сообщения почти без пауз"_q,
					u"сообщений почти без пауз"_q,
					u"messages, hardly a pause"_q),
				.y = 138.,
				.size = 17,
				.weight = Weight::Semibold,
				.color = page.accent(),
				.x = 22.,
				.width = kInner - 28.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = DateText(QDateTime::fromSecsSinceEpoch(
					longest.from).date()),
				.y = 210.,
				.size = 14,
				.weight = Weight::Medium,
				.color = dim,
				.x = 84.,
				.width = 238.,
				.lines = 1,
				.in = pane,
			});
			y += 274.;
		}
		if (const auto &streak = year.streak; streak.days) {
			const auto pane = record(
				u"flame"_q,
				Text(u"Дней подряд на связи"_q, u"Days in a row in touch"_q),
				streak.peer,
				streak.name,
				197.,
				0.35);
			page.text({
				.y = 56.,
				.size = 92,
				.weight = Weight::Heavy,
				.color = page.accent(),
				.x = 22.,
				.width = kInner - 28.,
				.lines = 1,
				.in = pane,
				.number = streak.days,
			});
		}
	}

	// The year on one poster.
	{
		auto page = add(true);
		page.text({
			.text = QString::number(year.year),
			.y = 16.,
			.size = 108,
			.weight = Weight::Heavy,
			.color = page.accent(),
			.align = center,
			.lines = 1,
		});
		const auto badge = page.card(
			QRectF(65., 158., 260., 46.),
			0.12,
			23.);
		page.glyph(personaIcon, 24., { 30., 23. }, badge);
		page.text({
			.text = persona,
			.y = 12.,
			.size = 18,
			.align = center,
			.x = 48.,
			.width = 184.,
			.lines = 1,
			.in = badge,
		});
		page.statCard(
			QRectF(kSide, 224., kHalf, 124.),
			u"bubbles"_q,
			Number(total),
			MessagesWord(total),
			0.2);
		page.statCard(
			QRectF(kSide + kHalf + kGap, 224., kHalf, 124.),
			u"calendar"_q,
			Number(year.activeDays),
			Plural(
				year.activeDays,
				u"день на связи"_q,
				u"дня на связи"_q,
				u"дней на связи"_q,
				u"days in touch"_q),
			0.27);
		if (!year.chats.empty()) {
			const auto &first = year.chats.front();
			const auto pane = page.card(
				QRectF(kSide, 360., kInner, 92.),
				0.34);
			page.avatar(
				imageOf(first.peer),
				letterOf(first.peer, first.name),
				QRectF(kSide + 16., 376., 60., 60.),
				0.45);
			page.text({
				.text = Text(u"Человек года"_q, u"Person of the year"_q),
				.y = 19.,
				.size = 14,
				.weight = Weight::Medium,
				.color = dim,
				.x = 92.,
				.width = kInner - 108.,
				.lines = 1,
				.in = pane,
			});
			page.text({
				.text = nameOf(first.peer, first.name),
				.y = 39.,
				.size = 24,
				.weight = Weight::Heavy,
				.x = 92.,
				.width = kInner - 108.,
				.lines = 1,
				.in = pane,
			});
		}
		const auto hasWord = !year.words.empty();
		const auto width = (hasWord && !emoji.empty()) ? kHalf : kInner;
		const auto fact = [&](double x, const QString &caption) {
			const auto pane = page.card(QRectF(x, 464., width, 104.), 0.41);
			page.text({
				.text = caption,
				.y = 17.,
				.size = 14,
				.weight = Weight::Medium,
				.color = dim,
				.x = 16.,
				.width = width - 32.,
				.lines = 1,
				.in = pane,
			});
			return pane;
		};
		if (hasWord) {
			const auto pane = fact(
				kSide,
				Text(u"Слово года"_q, u"Word of the year"_q));
			page.text({
				.text = year.words.front().text,
				.y = 44.,
				.size = 26,
				.weight = Weight::Heavy,
				.x = 16.,
				.width = width - 32.,
				.lines = 1,
				.in = pane,
			});
		}
		if (!emoji.empty()) {
			const auto x = hasWord ? (kSide + kHalf + kGap) : kSide;
			fact(x, Text(u"Эмодзи года"_q, u"Emoji of the year"_q));
			for (auto i = 0; i != std::min(int(emoji.size()), 3); ++i) {
				page.picture(
					pictures.emoji.find(emoji[i].text)->second,
					QRectF(x + 16. + i * 44., 464. + 48., 36., 36.),
					0.55 + i * 0.07);
			}
		}
		page.text({
			.text = Text(
				u"Итоги года в RealGram"_q,
				u"Year in Review, RealGram"_q),
			.y = 604.,
			.size = 17,
			.weight = Weight::Semibold,
			.color = dim,
			.align = center,
			.delay = 0.6,
		});
	}
	return result;
}

void PaintBackground(
		QPainter &p,
		const QSizeF &size,
		const Look &look,
		double time) {
	const auto width = size.width();
	const auto height = size.height();
	const auto rect = QRectF(QPointF(), size);
	auto gradient = QLinearGradient(width * 0.3, 0., width * 0.7, height);
	gradient.setColorAt(0., look.top);
	gradient.setColorAt(1., look.bottom);
	p.fillRect(rect, gradient);

	struct Glow {
		QPointF center;
		QPointF shift;
		QColor color;
		double strength = 0.;
	};
	const auto glows = std::array<Glow, 3>{ {
		{ { 0.95, 0.08 }, { -0.23, 0.10 }, look.glow, 0.6 },
		{ { 0.02, 0.62 }, { 0.28, -0.12 }, look.secondGlow, 0.6 },
		{ { 0.90, 0.98 }, { -0.20, -0.13 }, look.glow, 0.35 },
	} };
	for (auto i = 0; i != 3; ++i) {
		const auto &glow = glows[i];
		// There and back again.
		const auto phase = (1. - std::cos(kPi * time / (6. + i * 1.5))) / 2.;
		const auto center = QPointF(
			(glow.center.x() + glow.shift.x() * phase) * width,
			(glow.center.y() + glow.shift.y() * phase) * height);
		auto radial = QRadialGradient(center, width * 0.75);
		radial.setColorAt(0., WithAlpha(glow.color, glow.strength));
		radial.setColorAt(0.5, WithAlpha(glow.color, 0.18));
		radial.setColorAt(1., WithAlpha(glow.color, 0.));
		p.fillRect(rect, radial);
	}
}

void PaintConfetti(QPainter &p, const QSizeF &size, double time) {
	const auto colors = std::array<QColor, 5>{ {
		QColor(0xff, 0x5f, 0xa8),
		QColor(0xff, 0xd1, 0x66),
		QColor(0x4d, 0xe1, 0xff),
		QColor(0x9b, 0x7b, 0xff),
		QColor(0x6e, 0xf3, 0xa5),
	} };
	const auto unit = size.width() / Page::kWidth;
	p.setPen(Qt::NoPen);
	for (auto i = 0; i != kConfetti; ++i) {
		// Numbers from 0 to 1 that look random and are always the same.
		const auto random = [&](int salt) {
			const auto value = std::sin(i * 12.9898 + salt * 78.233)
				* 43758.5453;
			return value - std::floor(value);
		};
		const auto life = 5. + random(1) * 4.;
		const auto start = random(2) * life;
		if (time < start) {
			continue;
		}
		const auto passed = std::fmod(time - start, life) / life;
		const auto x = (random(3) + 0.06 * std::sin(
			time * (1. + random(4)) + i)) * size.width();
		const auto y = -20. * unit + passed * (size.height() + 40. * unit);
		p.save();
		p.translate(x, y);
		p.rotate(random(5) * 360. + time * (random(6) - 0.5) * 260.);
		p.scale(1., std::cos(time * (2. + 3. * random(7)) + i));
		p.setOpacity(p.opacity() * (0.95 - 0.5 * passed));
		p.setBrush(colors[i % 5]);
		const auto width = (7. + 4. * random(8)) * unit;
		p.drawRoundedRect(
			QRectF(-width / 2., -width * 0.3, width, width * 0.6),
			1.6 * unit,
			1.6 * unit);
		p.restore();
	}
}

QImage MakePicture(const Page &page) {
	auto result = QImage(1080, 1920, QImage::Format_RGB32);
	auto p = QPainter(&result);
	p.setRenderHints(QPainter::Antialiasing
		| QPainter::TextAntialiasing
		| QPainter::SmoothPixmapTransform);
	PaintBackground(p, result.size(), page.look(), 0.);
	const auto scale = result.width() / double(Page::kWidth);
	p.scale(scale, scale);
	page.paint(p, kNever);
	return result;
}

Look CoverLook() {
	return Looks().front();
}

QFont PageFont(int size, bool heavy) {
	return MakeFont(size, heavy ? Weight::Heavy : Weight::Semibold);
}

} // namespace RealGram::Recap
