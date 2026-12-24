/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/profile/profile_box.h"

#include "ayu/ui/ayu_userpic.h"
#include "base/timer.h"
#include "core/file_utilities.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/profile/profile_card.h"
#include "realgram/profile/profile_cover.h"
#include "realgram/profile/profile_picture.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "settings/sections/settings_information.h"
#include "ui/abstract_button.h"
#include "ui/effects/animation_value.h"
#include "ui/image/image_prepare.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/userpic_view.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

namespace RealGram::Profile {
namespace {

constexpr auto kFrameTime = crl::time(40);
constexpr auto kMoment = 5.2;

// A whole city does not fit into a small picture.
constexpr auto kTileUnits = 170.;

constexpr auto kSourceSide = 2560;
constexpr auto kUserpicSide = 160;

[[nodiscard]] QString SceneName(Scene scene) {
	switch (scene) {
	case Scene::None: return Text(u"нет"_q, u"none"_q);
	case Scene::Silk: return Text(u"шёлк"_q, u"silk"_q);
	case Scene::Aurora: return Text(u"сияние"_q, u"aurora"_q);
	case Scene::Mountains: return Text(u"горы"_q, u"mountains"_q);
	case Scene::Ocean: return Text(u"океан"_q, u"ocean"_q);
	case Scene::Neon: return Text(u"ретровейв"_q, u"retrowave"_q);
	case Scene::Space: return Text(u"космос"_q, u"space"_q);
	case Scene::Sakura: return Text(u"сакура"_q, u"sakura"_q);
	case Scene::Snow: return Text(u"снегопад"_q, u"snowfall"_q);
	case Scene::City: return Text(u"мегаполис"_q, u"city"_q);
	case Scene::Rain: return Text(u"дождь"_q, u"rain"_q);
	case Scene::Fireflies: return Text(u"светлячки"_q, u"fireflies"_q);
	case Scene::Desert: return Text(u"пустыня"_q, u"desert"_q);
	case Scene::Clouds: return Text(u"облака"_q, u"clouds"_q);
	case Scene::Embers: return Text(u"искры"_q, u"embers"_q);
	case Scene::Depth: return Text(u"глубина"_q, u"depth"_q);
	case Scene::Gold: return Text(u"золото"_q, u"gold"_q);
	case Scene::Contours: return Text(u"рельеф"_q, u"contours"_q);
	case Scene::Hologram: return Text(u"перелив"_q, u"iridescence"_q);
	case Scene::Cubes: return Text(u"кубы"_q, u"cubes"_q);
	case Scene::Meteors: return Text(u"звездопад"_q, u"meteors"_q);
	case Scene::Hearts: return Text(u"сердца"_q, u"hearts"_q);
	case Scene::Fireworks: return Text(u"салют"_q, u"fireworks"_q);
	case Scene::Lava: return Text(u"лава"_q, u"lava"_q);
	case Scene::Code: return Text(u"код"_q, u"code"_q);
	}
	return QString();
}

[[nodiscard]] QString FrameName(Frame frame) {
	switch (frame) {
	case Frame::None: return Text(u"нет"_q, u"none"_q);
	case Frame::Violet: return Text(u"сияние"_q, u"glow"_q);
	case Frame::Neon: return Text(u"неон"_q, u"neon"_q);
	case Frame::Gold: return Text(u"золото"_q, u"gold"_q);
	case Frame::Rainbow: return Text(u"радуга"_q, u"rainbow"_q);
	case Frame::Fire: return Text(u"огонь"_q, u"fire"_q);
	case Frame::Ice: return Text(u"лёд"_q, u"ice"_q);
	case Frame::Sakura: return Text(u"сакура"_q, u"sakura"_q);
	case Frame::Orbit: return Text(u"орбита"_q, u"orbit"_q);
	case Frame::Pulse: return Text(u"пульс"_q, u"pulse"_q);
	case Frame::Garland: return Text(u"гирлянда"_q, u"garland"_q);
	case Frame::Laurel: return Text(u"лавр"_q, u"laurel"_q);
	}
	return QString();
}

// A picture from a file: what of it is seen may be moved by the mouse.
struct Own {
	QImage source;
	QImage picture;
	double shift = 0.5;
	bool chosen = false;

	[[nodiscard]] QSizeF part() const {
		const auto size = QSizeF(source.size());
		const auto full = QSizeF(PictureSize());
		const auto scale = std::min(
			size.width() / full.width(),
			size.height() / full.height());
		return full * scale;
	}
	[[nodiscard]] QSizeF spare() const {
		return source.isNull()
			? QSizeF()
			: (QSizeF(source.size()) - part());
	}
	[[nodiscard]] bool movable() const {
		const auto left = spare();
		return (left.width() > 1.) || (left.height() > 1.);
	}
	void cut() {
		if (source.isNull()) {
			return;
		}
		const auto left = spare();
		const auto from = QPointF(left.width(), left.height()) * shift;
		picture = source.copy(
			QRectF(from, part()).toRect()
		).scaled(
			PictureSize(),
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation);
	}
};

struct State {
	explicit State(Fn<void()> tick) : timer(std::move(tick)) {
	}

	rpl::variable<Scene> scene;
	rpl::variable<Frame> frame;
	rpl::variable<bool> useOwn;
	Card saved;
	Own own;
	Banner banner;
	rpl::event_stream<> ownChanged;

	Ui::PeerUserpicView userpicView;
	QImage userpic;

	base::Timer timer;
	crl::time last = 0;
	double seconds = kMoment;
	bool saving = false;
};

[[nodiscard]] QImage Userpic(
		not_null<PeerData*> peer,
		Ui::PeerUserpicView &view) {
	return PeerData::GenerateUserpicImage(peer, view, kUserpicSide);
}

void PaintRing(QPainter &p, const QRectF &rect, double radius) {
	p.setPen(QPen(st::windowActiveTextFg->c, style::ConvertFloatScale(2.)));
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(rect, radius, radius);
}

// A picture that shows how the profile is going to look.
not_null<Ui::RpWidget*> AddPreview(
		not_null<Ui::VerticalLayout*> container,
		not_null<UserData*> self,
		not_null<State*> state) {
	const auto side = st::boxRowPadding.left() - style::ConvertScale(6);
	const auto result = container->add(
		object_ptr<Ui::RpWidget>(container),
		QMargins(side, 0, side, 0));
	result->resize(result->width(), style::ConvertScale(196));
	result->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(result);
		auto hq = PainterHighQualityEnabler(p);
		const auto radius = style::ConvertFloatScale(16.);
		auto path = QPainterPath();
		path.addRoundedRect(result->rect(), radius, radius);
		p.save();
		p.setClipPath(path, Qt::IntersectClip);
		if (state->banner.empty()) {
			PaintGlow(p, result->rect(), PictureColors(state->userpic));
		} else {
			state->banner.paint(p, result->size(), state->seconds);
		}
		p.restore();

		const auto photo = style::ConvertFloatScale(80.);
		const auto userpic = QRectF(
			(result->width() - photo) / 2.,
			style::ConvertFloatScale(28.),
			photo,
			photo);
		p.drawImage(userpic, state->userpic);
		PaintFrame(
			p,
			userpic,
			AyuUserpic::ComputeRadiusF(photo),
			state->frame.current(),
			state->seconds);

		p.setPen(Qt::white);
		p.setFont(st::boxTitleFont);
		const auto nameTop = style::ConvertScale(128);
		p.drawText(
			QRect(0, nameTop, result->width(), st::boxTitleFont->height),
			st::boxTitleFont->elided(
				self->name(),
				result->width() - style::ConvertScale(32)),
			style::al_top);
		p.setPen(QColor(255, 255, 255, 190));
		p.setFont(st::normalFont);
		p.drawText(
			QRect(
				0,
				nameTop + st::boxTitleFont->height + style::ConvertScale(2),
				result->width(),
				st::normalFont->height),
			tr::lng_status_online(tr::now),
			style::al_top);
	}, result->lifetime());

	// The own picture follows the mouse.
	struct Drag {
		std::optional<QPoint> from;
		double shift = 0.;
	};
	const auto drag = result->lifetime().make_state<Drag>();
	const auto movable = [=] {
		return state->useOwn.current() && state->own.movable();
	};
	result->setMouseTracking(true);
	result->events() | rpl::on_next([=](not_null<QEvent*> e) {
		const auto type = e->type();
		if (type == QEvent::MouseButtonPress && movable()) {
			const auto mouse = static_cast<QMouseEvent*>(e.get());
			if (mouse->button() == Qt::LeftButton) {
				drag->from = mouse->pos();
				drag->shift = state->own.shift;
			}
		} else if (type == QEvent::MouseButtonRelease) {
			drag->from = std::nullopt;
		} else if (type == QEvent::MouseMove) {
			result->setCursor(movable()
				? style::cur_sizeall
				: style::cur_default);
			if (!drag->from) {
				return;
			}
			const auto spare = state->own.spare();
			const auto wide = (spare.width() > spare.height());
			const auto delta = static_cast<QMouseEvent*>(e.get())->pos()
				- *drag->from;
			const auto scale = state->own.part().height()
				/ result->height();
			const auto moved = (wide ? delta.x() : delta.y()) * scale;
			state->own.shift = std::clamp(
				drag->shift - moved
					/ (wide ? spare.width() : spare.height()),
				0.,
				1.);
			state->own.cut();
			state->ownChanged.fire({});
		}
	}, result->lifetime());
	return result;
}

void SetupSceneTile(
		not_null<Ui::AbstractButton*> button,
		Fn<void(QPainter &p, const QRectF &card)> paint,
		rpl::producer<bool> chosen,
		rpl::producer<> updates) {
	const auto selected = button->lifetime().make_state<bool>();
	std::move(chosen) | rpl::on_next([=](bool value) {
		*selected = value;
		button->update();
	}, button->lifetime());
	std::move(updates) | rpl::on_next([=] {
		button->update();
	}, button->lifetime());
	button->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(button);
		auto hq = PainterHighQualityEnabler(p);
		const auto skip = style::ConvertFloatScale(5.);
		const auto card = QRectF(button->rect()).marginsRemoved(
			{ skip, skip, skip, skip });
		const auto radius = style::ConvertFloatScale(10.);
		if (*selected) {
			const auto away = style::ConvertFloatScale(3.5);
			PaintRing(
				p,
				card.marginsAdded({ away, away, away, away }),
				radius + away);
		}
		auto path = QPainterPath();
		path.addRoundedRect(card, radius, radius);
		p.setClipPath(path, Qt::IntersectClip);
		paint(p, card);
	}, button->lifetime());
}

void PaintNothing(QPainter &p, const QRectF &card) {
	p.fillRect(card, st::windowBgOver->c);
	const auto half = style::ConvertFloatScale(9.);
	const auto center = card.center();
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(st::windowSubTextFg->c, style::ConvertFloatScale(2.)));
	p.drawEllipse(center, half, half);
	const auto away = half * 0.7;
	p.drawLine(
		center - QPointF(away, -away),
		center + QPointF(away, -away));
}

void PaintPlus(QPainter &p, const QRectF &card) {
	p.fillRect(card, st::windowBgOver->c);
	const auto half = style::ConvertFloatScale(8.);
	const auto center = card.center();
	auto pen = QPen(st::windowActiveTextFg->c, style::ConvertFloatScale(2.4));
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	p.drawLine(center - QPointF(half, 0), center + QPointF(half, 0));
	p.drawLine(center - QPointF(0, half), center + QPointF(0, half));
}

void ChooseOwn(
		not_null<Ui::GenericBox*> box,
		Fn<void(QImage)> chosen) {
	FileDialog::GetOpenPath(
		box.get(),
		tr::lng_choose_image(tr::now),
		FileDialog::ImagesOrAllFilter(),
		crl::guard(box, [=](const FileDialog::OpenResult &result) {
			if (result.paths.isEmpty() && result.remoteContent.isEmpty()) {
				return;
			}
			auto read = Images::Read({
				.path = (result.paths.isEmpty()
					? QString()
					: result.paths.front()),
				.content = result.remoteContent,
				.forceOpaque = true,
			}).image;
			if (read.isNull()) {
				box->showToast(Text(
					u"Не получилось открыть эту картинку"_q,
					u"This picture could not be opened"_q));
				return;
			}
			if (std::max(read.width(), read.height()) > kSourceSide) {
				read = read.scaled(
					QSize(kSourceSide, kSourceSide),
					Qt::KeepAspectRatio,
					Qt::SmoothTransformation);
			}
			chosen(std::move(read));
		}));
}

void OfferBio(
		not_null<Window::SessionController*> controller,
		const QString &text) {
	ShowConfirm(
		controller,
		text,
		Text(u"Открыть «О себе»"_q, u"Open Bio"_q),
		[=] {
			controller->hideLayer();
			controller->showSettings(::Settings::InformationId());
		});
}

void ShowError(
		not_null<Window::SessionController*> controller,
		const SaveResult &result) {
	using Error = SaveError;
	const auto self = controller->session().user();
	if (result.error == Error::TooLong) {
		OfferBio(controller, Text(
			u"Отметка об оформлении хранится в конце раздела «О себе», и "
			"сейчас она туда не помещается. Сократите текст на %1."_q.arg(
				Counted(
					result.extra,
					{ u"символ"_q, u"символа"_q, u"символов"_q },
					{ u"character"_q, u"characters"_q })),
			u"The design is kept at the end of your Bio, and there is no "
			"place for it now. Make the text shorter by %1."_q.arg(
				Counted(
					result.extra,
					{ u"символ"_q, u"символа"_q, u"символов"_q },
					{ u"character"_q, u"characters"_q }))));
	} else if (result.error == Error::Lost && self->about().isEmpty()) {
		OfferBio(controller, Text(
			u"Telegram не сохраняет отметку, пока раздел «О себе» пуст. "
			"Напишите там хотя бы слово и сохраните оформление ещё раз."_q,
			u"Telegram does not keep the design while your Bio is empty. "
			"Write at least a word there and save the design again."_q));
	} else if (result.error == Error::Lost) {
		controller->showToast(Text(
			u"Telegram не сохранил оформление. Попробуйте ещё раз позже."_q,
			u"Telegram has not kept the design. Try again later."_q));
	} else if (result.type.startsWith(u"FLOOD_WAIT"_q)) {
		controller->showToast(Text(
			u"Слишком много попыток. Подождите немного."_q,
			u"Too many attempts. Wait a little."_q));
	} else {
		controller->showToast(Text(
			u"Не получилось сохранить. %1"_q,
			u"Could not save. %1"_q).arg(result.type).trimmed());
	}
}

} // namespace

void DesignBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(TextValue(u"Оформление профиля"_q, u"Profile Design"_q));
	box->setWidth(st::boxWideWidth);

	const auto session = &controller->session();
	const auto self = session->user();
	const auto container = box->verticalLayout();
	const auto tick = box->lifetime().make_state<Fn<void()>>();
	const auto state = box->lifetime().make_state<State>([=] { (*tick)(); });
	state->saved = CardOf(self);
	state->scene = state->saved.scene;
	state->frame = state->saved.frame;
	state->useOwn = (state->saved.picture != 0);
	state->userpic = Userpic(self, state->userpicView);
	if (const auto number = state->saved.picture) {
		const auto load = [=] {
			if (!state->own.chosen) {
				state->own.picture = LookupPicture(self, number);
				state->ownChanged.fire({});
			}
		};
		load();
		PictureLoads(self, number) | rpl::on_next(load, box->lifetime());
	}

	const auto preview = AddPreview(container, self, state);
	const auto refresh = [=] {
		if (state->useOwn.current() && !state->own.picture.isNull()) {
			state->banner.set(state->own.picture);
		} else {
			state->banner.set(state->scene.current());
		}
		preview->update();
	};
	rpl::merge(
		state->scene.value() | rpl::to_empty,
		state->frame.changes() | rpl::to_empty,
		state->useOwn.changes() | rpl::to_empty,
		state->ownChanged.events()
	) | rpl::on_next(refresh, box->lifetime());
	*tick = [=] {
		const auto now = crl::now();
		state->seconds += std::min(now - state->last, 5 * kFrameTime) / 1000.;
		state->last = now;
		preview->update();
	};
	if (!anim::Disabled() && !PowerSaving::On(PowerSaving::kAnimations)) {
		state->last = crl::now();
		state->timer.callEach(kFrameTime);
	}
	session->downloaderTaskFinished() | rpl::on_next([=] {
		state->userpic = Userpic(self, state->userpicView);
	}, box->lifetime());

	const auto hint = container->add(
		object_ptr<Ui::SlideWrap<Ui::FlatLabel>>(
			container,
			object_ptr<Ui::FlatLabel>(
				container,
				TextValue(
					u"Потяните картинку мышью, чтобы выбрать место"_q,
					u"Drag the picture to choose what is seen"_q),
				st::boxDividerLabel),
			QMargins(
				st::boxRowPadding.left(),
				style::ConvertScale(8),
				st::boxRowPadding.right(),
				0)));
	hint->toggleOn(rpl::merge(
		state->useOwn.value() | rpl::to_empty,
		state->ownChanged.events()
	) | rpl::map([=] {
		return state->useOwn.current() && state->own.movable();
	}));
	hint->finishAnimating();
	Ui::AddSkip(container, style::ConvertScale(8));

	const auto titled = [=](
			const QString &russian,
			const QString &english,
			rpl::producer<QString> name) {
		return std::move(name) | rpl::map([=](const QString &name) {
			return Text(russian, english) + u": "_q + name;
		});
	};
	Ui::AddSubsectionTitle(container, titled(
		u"Баннер"_q,
		u"Banner"_q,
		rpl::combine(
			state->scene.value(),
			state->useOwn.value()
		) | rpl::map([=](Scene scene, bool own) {
			return own
				? Text(u"своя картинка"_q, u"your picture"_q)
				: SceneName(scene);
		})));
	const auto side = st::boxRowPadding.left() - style::ConvertScale(6);
	const auto &scenes = Scenes();
	auto tiles = AddTiles(container, {
		.count = int(scenes.size()) + 2,
		.columns = 4,
		.height = style::ConvertScale(60),
		.skip = style::ConvertScale(2),
		.side = side - style::ConvertScale(5),
	});
	const auto chooseScene = [=](Scene scene) {
		state->useOwn = false;
		state->scene = scene;
	};
	const auto isScene = [=](Scene scene) {
		return rpl::combine(
			state->scene.value(),
			state->useOwn.value(),
			[=](Scene now, bool own) { return !own && (now == scene); });
	};
	tiles[0]->setAccessibleName(Text(u"Без баннера"_q, u"No Banner"_q));
	SetupSceneTile(
		tiles[0],
		PaintNothing,
		isScene(Scene::None),
		rpl::never<>());
	tiles[0]->setClickedCallback([=] { chooseScene(Scene::None); });

	tiles[1]->setAccessibleName(Text(u"Своя картинка"_q, u"Your Picture"_q));
	SetupSceneTile(tiles[1], [=](QPainter &p, const QRectF &card) {
		const auto &picture = state->own.picture;
		if (picture.isNull()) {
			PaintPlus(p, card);
			return;
		}
		const auto width = picture.height() * card.width() / card.height();
		p.drawImage(card, picture, QRectF(
			(picture.width() - width) / 2.,
			0.,
			width,
			picture.height()));
	}, state->useOwn.value(), state->ownChanged.events());
	tiles[1]->setClickedCallback([=] {
		if (!state->own.picture.isNull() && !state->useOwn.current()) {
			state->useOwn = true;
			return;
		}
		ChooseOwn(box, [=](QImage picture) {
			state->own = Own{ .source = std::move(picture), .chosen = true };
			state->own.cut();
			state->useOwn = true;
			state->ownChanged.fire({});
			box->scrollToY(0);
		});
	});
	for (auto i = 0, count = int(scenes.size()); i != count; ++i) {
		const auto scene = scenes[i];
		const auto button = tiles[i + 2];
		const auto cache = button->lifetime().make_state<QImage>();
		button->setAccessibleName(SceneName(scene));
		SetupSceneTile(button, [=](QPainter &p, const QRectF &card) {
			if (cache->isNull()) {
				const auto ratio = style::DevicePixelRatio();
				*cache = QImage(
					(card.size() * ratio).toSize(),
					QImage::Format_RGB32);
				cache->fill(Qt::black);
				auto q = QPainter(cache);
				const auto rect = QRectF(cache->rect());
				PaintScene(q, rect, scene, kTileUnits);
				PaintSceneLive(q, rect, scene, kMoment, kTileUnits);
			}
			p.drawImage(card, *cache);
		}, isScene(scene), rpl::never<>());
		button->setClickedCallback([=] { chooseScene(scene); });
	}
	Ui::AddSkip(container, style::ConvertScale(12));

	Ui::AddSubsectionTitle(container, titled(
		u"Рамка"_q,
		u"Frame"_q,
		state->frame.value() | rpl::map([=](Frame frame) {
			return FrameName(frame);
		})));
	const auto &frames = Frames();
	tiles = AddTiles(container, {
		.count = int(frames.size()) + 1,
		.columns = 6,
		.height = style::ConvertScale(58),
		.side = side - style::ConvertScale(5),
	});
	for (auto i = 0, count = int(frames.size()) + 1; i != count; ++i) {
		const auto frame = i ? frames[i - 1] : Frame::None;
		const auto button = tiles[i];
		const auto selected = button->lifetime().make_state<bool>();
		button->setAccessibleName(FrameName(frame));
		state->frame.value() | rpl::on_next([=](Frame now) {
			*selected = (now == frame);
			button->update();
		}, button->lifetime());
		button->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(button);
			auto hq = PainterHighQualityEnabler(p);
			const auto size = style::ConvertFloatScale(33.);
			const auto userpic = QRectF(
				(button->width() - size) / 2.,
				(button->height() - size) / 2.,
				size,
				size);
			if (*selected) {
				const auto away = style::ConvertFloatScale(8.);
				const auto radius = style::ConvertFloatScale(13.);
				p.setPen(Qt::NoPen);
				p.setBrush(st::windowBgRipple);
				p.drawRoundedRect(
					userpic.marginsAdded({ away, away, away, away }),
					radius,
					radius);
			}
			p.drawImage(userpic, state->userpic);
			PaintFrame(
				p,
				userpic,
				AyuUserpic::ComputeRadiusF(size),
				frame,
				kMoment);
		}, button->lifetime());
		button->setClickedCallback([=] { state->frame = frame; });
	}

	AddFooter(container, Text(
		u"Баннер и рамку видят только пользователи RealGram, в обычном "
		"Telegram ваш профиль не меняется. RealGram узнаёт об оформлении по "
		"невидимой отметке в конце раздела «О себе»: она занимает там 7 "
		"символов, а со своей картинкой 13.\n\n"
		"Своя картинка хранится в Telegram как набор стикеров, и открыть её "
		"может любой, у кого есть ссылка на этот набор."_q,
		u"Only the people who use RealGram see the banner and the frame: in "
		"ordinary Telegram your profile stays the same. RealGram knows about "
		"the design from an invisible mark at the end of your Bio, which "
		"takes 7 characters there, or 13 with your own picture.\n\n"
		"Your own picture is kept in Telegram as a sticker set, and anyone "
		"who has the link to the set can open it."_q));

	AddHeader(container, Text(u"Чужие профили"_q, u"Other Profiles"_q));
	AddSwitch(
		container,
		Text(u"Показывать баннеры и рамки"_q, u"Show Banners and Frames"_q),
		ShowBanners(),
		SetShowBanners);
	AddSwitch(
		container,
		Text(u"Фон в цвет аватара"_q, u"Background from the Picture"_q),
		ShowGlow(),
		SetShowGlow);
	Ui::AddSkip(container, style::ConvertScale(6));

	const auto finish = [=](const Card &card) {
		if (state->saved.picture && state->saved.picture != card.picture) {
			DeletePicture(session, state->saved.picture);
		}
		controller->showToast(card.empty()
			? Text(u"Оформление убрано"_q, u"The design is removed"_q)
			: Text(
				u"Готово. Теперь ваш профиль так видят все, у кого "
				"RealGram."_q,
				u"Done. This is how everyone with RealGram sees your "
				"profile now."_q));
		box->closeBox();
	};
	const auto button = box->lifetime().make_state<
		QPointer<Ui::RoundButton>>();
	const auto setSaving = [=](bool saving) {
		state->saving = saving;
		if (const auto raw = button->data()) {
			raw->setDisabled(saving);
			raw->setText(saving
				? TextValue(u"Сохраняю…"_q, u"Saving…"_q)
				: rpl::producer<QString>(tr::lng_settings_save()));
		}
	};
	const auto save = [=](const Card &card, bool uploaded) {
		Save(session, card, crl::guard(box, [=](SaveResult result) {
			setSaving(false);
			if (!result.error) {
				finish(card);
				return;
			} else if (uploaded) {
				DeletePicture(session, card.picture);
			}
			ShowError(controller, result);
		}));
	};
	*button = box->addButton(tr::lng_settings_save(), [=] {
		if (state->saving) {
			return;
		}
		const auto own = state->useOwn.current();
		const auto upload = own && state->own.chosen;
		auto card = Card{
			.scene = own ? Scene::None : state->scene.current(),
			.frame = state->frame.current(),
			.picture = !own
				? 0
				: upload
				? NewPictureNumber()
				: state->saved.picture,
		};
		if (card == state->saved) {
			box->closeBox();
			return;
		}
		const auto extra = ExtraLength(session, self->about(), card);
		if (extra) {
			ShowError(controller, {
				.error = SaveError::TooLong,
				.extra = extra,
			});
			return;
		}
		setSaving(true);
		if (!upload) {
			save(card, false);
			return;
		}
		UploadPicture(
			session,
			card.picture,
			state->own.picture,
			crl::guard(box, [=] { save(card, true); }),
			crl::guard(box, [=](QString type) {
				setSaving(false);
				ShowError(controller, {
					.error = SaveError::Failed,
					.type = type,
				});
			}));
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

void FillMenu(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		const Ui::Menu::MenuCallback &addAction) {
	if (peer->isSelf()) {
		addAction(
			Text(u"Оформление профиля"_q, u"Profile Design"_q),
			[=] { controller->show(Box(DesignBox, controller)); },
			&st::menuIconPalette);
		return;
	} else if (CardOf(peer).empty() || !ShowBanners()) {
		return;
	}
	const auto hidden = IsHidden(peer);
	addAction(
		hidden
			? Text(u"Показать баннер"_q, u"Show the Banner"_q)
			: Text(u"Скрыть баннер"_q, u"Hide the Banner"_q),
		[=] { SetHidden(peer, !hidden); },
		&st::menuIconPalette);
}

} // namespace RealGram::Profile
