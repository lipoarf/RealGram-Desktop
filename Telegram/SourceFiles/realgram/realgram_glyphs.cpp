/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_glyphs.h"

#include <QtGui/QPainter>
#include <QtSvg/QSvgRenderer>

namespace RealGram {
namespace {

// Each on a 24x24 canvas, lines two units wide.
[[nodiscard]] const std::map<QString, const char*> &Shapes() {
	static const auto result = std::map<QString, const char*>{
		{ u"people"_q, R"(<circle cx="9" cy="8" r="3.6"/><path d="M2.5 19.5c0-3.6 2.9-5.9 6.5-5.9s6.5 2.3 6.5 5.9M15.6 4.7a3.6 3.6 0 0 1 0 6.6M17.8 14c2.3.8 3.7 2.8 3.7 5.5"/>)" },
		{ u"bubble"_q, R"(<path d="M12 4c5 0 8.5 3.2 8.5 7.3S17 18.6 12 18.6c-.9 0-1.8-.1-2.6-.3l-4.6 2 1-3.6c-1.5-1.4-2.3-3.3-2.3-5.4C3.5 7.2 7 4 12 4z"/>)" },
		{ u"bubbles"_q, R"(<path d="M9.5 3.5c4 0 6.8 2.4 6.8 5.6s-2.8 5.6-6.8 5.6c-.7 0-1.4-.1-2-.2l-3.6 1.6.8-2.9c-1.2-1-1.9-2.5-1.9-4.1 0-3.2 2.7-5.6 6.7-5.6z"/><path d="M19 10.4c1.5 1 2.4 2.4 2.4 4.1 0 1.3-.5 2.5-1.5 3.4l.6 2.4-3-1.3c-.6.1-1.1.2-1.7.2-1.8 0-3.4-.6-4.5-1.6"/>)" },
		{ u"calendar"_q, R"(<rect x="3.5" y="5" width="17" height="15.5" rx="3.2"/><path d="M3.5 10.2h17M8 2.8v4M16 2.8v4"/>)" },
		{ u"book"_q, R"(<path d="M12 6.5C10.3 5.1 7.8 4.5 3.5 4.5V18c4.3 0 6.8.6 8.5 2 1.7-1.4 4.2-2 8.5-2V4.5c-4.3 0-6.8.6-8.5 2zM12 6.5V20"/>)" },
		{ u"flame"_q, R"(<path d="M12.5 2.5c.6 3.5-1.6 5-3.2 7C7.8 11.3 6 13 6 15.6c0 3.4 2.7 5.9 6 5.9s6-2.5 6-5.9c0-2.4-1.2-4.1-2.2-5.4-.4 1.3-1.1 2.1-2 2.6.6-3.8-.2-7.5-1.3-10.3z"/>)" },
		{ u"moon"_q, R"(<path d="M20 14.2A8.5 8.5 0 0 1 9.8 4 8.5 8.5 0 1 0 20 14.2zM17.5 3v4.4M15.3 5.2h4.4"/>)" },
		{ u"sun"_q, R"(<circle cx="12" cy="12" r="4.2"/><path d="M12 2.5v2M12 19.5v2M2.5 12h2M19.5 12h2M5.3 5.3l1.4 1.4M17.3 17.3l1.4 1.4M18.7 5.3l-1.4 1.4M6.7 17.3l-1.4 1.4"/>)" },
		{ u"sunrise"_q, R"(<path d="M2.5 19h19M6.5 19a5.5 5.5 0 0 1 11 0M12 3v6M9.3 5.6L12 3l2.7 2.6M4 11.6l1.6 1.3M20 11.6l-1.6 1.3"/>)" },
		{ u"sunset"_q, R"(<path d="M2.5 19h19M6.5 19a5.5 5.5 0 0 1 11 0M12 3v6M9.3 6.4L12 9l2.7-2.6M4 11.6l1.6 1.3M20 11.6l-1.6 1.3"/>)" },
		{ u"arrow-out"_q, R"(<circle cx="12" cy="12" r="9"/><path d="M9 15l6-6M9.8 9H15v5.2"/>)" },
		{ u"arrow-in"_q, R"(<circle cx="12" cy="12" r="9"/><path d="M15 9l-6 6M14.2 15H9V9.8"/>)" },
		{ u"mic"_q, R"(<rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5.5 11.5a6.5 6.5 0 0 0 13 0M12 18v3"/>)" },
		{ u"round"_q, R"(<circle cx="12" cy="12" r="9"/><path d="M10 8.6v6.8l5.4-3.4z"/>)" },
		{ u"photo"_q, R"(<rect x="3" y="4.5" width="18" height="15" rx="3.2"/><circle cx="8.6" cy="9.6" r="1.5"/><path d="M3.5 17l5-4.4 3.4 3 3.6-4.1 5 5"/>)" },
		{ u"smile"_q, R"(<circle cx="12" cy="12" r="9"/><path d="M8 14c.9 1.6 2.3 2.4 4 2.4s3.1-.8 4-2.4M9 9.2v.5M15 9.2v.5"/>)" },
		{ u"gif"_q, R"(<rect x="3" y="4" width="18" height="13" rx="3.2"/><path d="M8.5 20.5h7M12 7l1.1 2.4 2.4 1.1-2.4 1.1L12 14l-1.1-2.4-2.4-1.1 2.4-1.1z"/>)" },
		{ u"film"_q, R"(<rect x="3" y="4.5" width="18" height="15" rx="3.2"/><path d="M7.8 4.5v15M16.2 4.5v15M3 9.5h4.8M3 14.5h4.8M16.2 9.5H21M16.2 14.5H21"/>)" },
		{ u"phone"_q, R"(<path d="M6.2 3.5h2.4c.5 0 .9.3 1 .8l.9 3.4c.1.4 0 .8-.3 1.1l-1.8 1.6a13 13 0 0 0 5.2 5.2l1.6-1.8c.3-.3.7-.4 1.1-.3l3.4.9c.5.1.8.5.8 1v2.4c0 1.5-1.3 2.7-2.8 2.7C10.3 20.5 3.5 13.7 3.5 6.3c0-1.5 1.2-2.8 2.7-2.8z"/>)" },
		{ u"wand"_q, R"(<path d="M4 20L14 10M17 3.5l1 2.5 2.5 1L18 8l-1 2.5L16 8l-2.5-1L16 6zM7.5 3.5v4M5.5 5.5h4M18.5 14v4M16.5 16h4"/>)" },
		{ u"hourglass"_q, R"(<path d="M6.5 3.5h11M6.5 20.5h11M8 3.5c0 4.6 4 5 4 8.5s-4 3.9-4 8.5M16 3.5c0 4.6-4 5-4 8.5s4 3.9 4 8.5"/>)" },
		{ u"close"_q, R"(<path d="M6 6l12 12M18 6L6 18"/>)" },
		{ u"more"_q, R"(<path d="M5.5 12h.01M12 12h.01M18.5 12h.01"/>)" },
		{ u"left"_q, R"(<path d="M14.5 5.5L8 12l6.5 6.5"/>)" },
		{ u"right"_q, R"(<path d="M9.5 5.5L16 12l-6.5 6.5"/>)" },
		{ u"share"_q, R"(<path d="M12 3.5v11M8 7l4-3.7L16 7M7 11H6.2C5 11 4 12 4 13.2v5.1c0 1.2 1 2.2 2.2 2.2h11.6c1.2 0 2.2-1 2.2-2.2v-5.1C20 12 19 11 17.8 11H17"/>)" },
		{ u"download"_q, R"(<path d="M12 3.5v11.5M7.5 10.8L12 15.2l4.5-4.4M4 18v.5c0 1.1.9 2 2 2h12c1.1 0 2-.9 2-2V18"/>)" },
		{ u"copy"_q, R"(<rect x="8.5" y="8.5" width="12" height="12" rx="2.8"/><path d="M15.5 5.5c0-1.1-.9-2-2-2h-8c-1.1 0-2 .9-2 2v8c0 1.1.9 2 2 2"/>)" },
		{ u"refresh"_q, R"(<path d="M20 11.5a8 8 0 1 0-2.2 6M20 4.5v7h-7"/>)" },
		{ u"eye"_q, R"(<path d="M2.5 12C4.6 7.8 8 5.5 12 5.5s7.4 2.3 9.5 6.5c-2.1 4.2-5.5 6.5-9.5 6.5S4.6 16.2 2.5 12z"/><circle cx="12" cy="12" r="2.9"/>)" },
		{ u"eye-off"_q, R"(<path d="M9.3 5.9c.9-.3 1.8-.4 2.7-.4 4 0 7.4 2.3 9.5 6.5-.7 1.5-1.6 2.7-2.6 3.7M6.3 7.3C4.8 8.4 3.5 10 2.5 12c2.1 4.2 5.5 6.5 9.5 6.5 1.7 0 3.3-.4 4.7-1.2M3.5 3.5l17 17M10 10a2.9 2.9 0 0 0 4 4"/>)" },
		{ u"sparkles"_q, R"(<path d="M10 4.5l1.9 4.6 4.6 1.9-4.6 1.9L10 17.5l-1.9-4.6L3.5 11l4.6-1.9zM18 3v4M16 5h4M18.5 15.5v4M16.5 17.5h4"/>)" },
		{ u"person"_q, R"(<circle cx="12" cy="8" r="4"/><path d="M4.5 20.5c0-4 3.3-6.5 7.5-6.5s7.5 2.5 7.5 6.5"/>)" },
		{ u"translate"_q, R"(<path d="M3.5 6h10M8.5 3.5V6M11.5 6c-.8 3.8-3.5 7-7.5 8.5M6 9c1.2 2.2 3 3.9 5.5 5M11.5 20.5L16 10.5l4.5 10M13 17.3h6"/>)" },
		{ u"bell"_q, R"(<path d="M6 10a6 6 0 0 1 12 0c0 5 2 6.5 2 6.5H4S6 15 6 10zM10 20c.5.6 1.2.9 2 .9s1.5-.3 2-.9"/>)" },
		{ u"memory"_q, R"(<path d="M9.5 4A3 3 0 0 0 6.6 7a3.3 3.3 0 0 0-2.1 5.3A3.4 3.4 0 0 0 6.5 18 3 3 0 0 0 12 18.5v-12A2.5 2.5 0 0 0 9.5 4zM14.5 4A3 3 0 0 1 17.4 7a3.3 3.3 0 0 1 2.1 5.3A3.4 3.4 0 0 1 17.5 18 3 3 0 0 1 12 18.5"/>)" },
		{ u"trash"_q, R"(<path d="M4 6.5h16M9 6.5V5c0-.8.7-1.5 1.5-1.5h3c.8 0 1.5.7 1.5 1.5v1.5M6 6.5l.9 12c.1 1.1 1 2 2.1 2h6c1.1 0 2-.9 2.1-2l.9-12M10 11v5M14 11v5"/>)" },
		{ u"box"_q, R"(<path d="M3.5 8.5L12 4l8.5 4.5v7.5L12 20.5 3.5 16zM3.5 8.5L12 13l8.5-4.5M12 13v7.5"/>)" },
		{ u"pin"_q, R"(<path d="M9 3.5h6l-.6 6.5 3.1 3.5H6.5L9.6 10zM12 13.5v7"/>)" },
		{ u"shield"_q, R"(<path d="M12 3l7.5 2.8v5.7c0 4.5-3 7.7-7.5 9.5-4.5-1.8-7.5-5-7.5-9.5V5.8zM8.7 12l2.4 2.4 4.3-4.6"/>)" },
		{ u"bolt"_q, R"(<path d="M13 3L5 13.5h6L10.5 21 19 10.3h-6.2z"/>)" },
	};
	return result;
}

} // namespace

void PaintGlyph(
		QPainter &p,
		const QString &name,
		const QRectF &rect,
		const QColor &color) {
	static auto cache = std::map<
		std::pair<QString, QRgb>,
		std::unique_ptr<QSvgRenderer>>();
	const auto i = Shapes().find(name);
	if (i == end(Shapes())) {
		return;
	}
	auto &renderer = cache[{ name, color.rgb() }];
	if (!renderer) {
		renderer = std::make_unique<QSvgRenderer>(QByteArray(
			"<svg viewBox=\"0 0 24 24\" xmlns=\"http://www.w3.org/2000/svg\">"
			"<g fill=\"none\" stroke-width=\"2\" stroke-linecap=\"round\" "
			"stroke-linejoin=\"round\" stroke=\"")
			+ color.name().toLatin1()
			+ "\">"
			+ i->second
			+ "</g></svg>");
	}
	const auto opacity = p.opacity();
	p.setOpacity(opacity * color.alphaF());
	renderer->render(&p, rect);
	p.setOpacity(opacity);
}

bool HasGlyph(const QString &name) {
	return Shapes().contains(name);
}

} // namespace RealGram
