/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_update_box.h"

#include "base/call_delayed.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/file_utilities.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/realgram_glyphs.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_installer.h"
#include "realgram/realgram_notice.h"
#include "realgram/realgram_storage.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "realgram/realgram_updates.h"
#include "realgram/recap/recap_pages.h"
#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/main_window.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtGui/QGuiApplication>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainterPath>

namespace RealGram {
namespace {

using Controller = not_null<Window::SessionController*>;
using Step = Updates::Progress::Step;

constexpr auto kFirstLook = 2 * crl::time(1000);
constexpr auto kLookAgain = 60 * crl::time(1000);
// "Later" keeps the window away for this long.
constexpr auto kLater = 24 * 60 * 60;
constexpr auto kButtonHeight = 46;

[[nodiscard]] int Scaled(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QString SeenKey() {
	return u"updates.seen"_q;
}

[[nodiscard]] QString AnnouncedKey() {
	return u"updates.announced"_q;
}

[[nodiscard]] QString PostponedKey() {
	return u"updates.postponed"_q;
}

[[nodiscard]] QString PostponedAtKey() {
	return u"updates.postponedAt"_q;
}

[[nodiscard]] QString Megabytes(int64 size) {
	return Text(u"%1 МБ"_q, u"%1 MB"_q).arg(
		std::max(size / (1024 * 1024), int64(1)));
}

// Without buttons of its own: they are a part of what is in the box.
[[nodiscard]] const style::Box &PlainBox() {
	static const auto result = [] {
		auto st = style::Box(st::defaultBox);
		st.buttonPadding = style::margins(0, 0, 0, Scaled(16));
		st.buttonHeight = 0;
		return st;
	}();
	return result;
}

// A button on RealGram's gradient that fills up while something goes on.
class ProgressButton final : public Ui::AbstractButton {
public:
	explicit ProgressButton(QWidget *parent);

	void setState(const QString &text, float64 progress);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	QString _text;
	float64 _progress = 1.;
	Ui::Animations::Simple _filling;

};

ProgressButton::ProgressButton(QWidget *parent) : AbstractButton(parent) {
	resize(width(), Scaled(kButtonHeight));
}

void ProgressButton::setState(const QString &text, float64 progress) {
	if (_progress != progress) {
		const auto from = _filling.value(_progress);
		_progress = progress;
		if (progress > from) {
			_filling.start([=] { update(); }, from, progress, 250);
		} else {
			_filling.stop();
		}
	}
	_text = text;
	setAccessibleName(text);
	update();
}

void ProgressButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto colors = RealGram::Colors::Violet();
	const auto radius = Scaled(14);
	auto shape = QPainterPath();
	shape.addRoundedRect(QRectF(rect()), radius, radius);
	p.setPen(Qt::NoPen);

	const auto progress = _filling.value(_progress);
	if (progress < 1.) {
		auto track = colors.top;
		track.setAlphaF(0.35);
		p.fillPath(shape, track);
	}
	auto gradient = QLinearGradient(QPointF(), QPointF(width(), height()));
	gradient.setColorAt(0., colors.top);
	gradient.setColorAt(1., colors.bottom);
	p.save();
	if (progress < 1.) {
		p.setClipRect(QRectF(0., 0., width() * progress, height()));
	}
	p.fillPath(shape, gradient);
	p.restore();
	if (!isDisabled() && (isOver() || isDown())) {
		p.fillPath(shape, QColor(255, 255, 255, isDown() ? 48 : 24));
	}
	p.setPen(Qt::white);
	p.setFont(Recap::PageFont(Scaled(15), false));
	p.drawText(rect(), Qt::AlignCenter, _text);
}

// RealGram's emblem on a glow, the name of the version and a line about it.
void AddLogoHero(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		const QString &about) {
	const auto hero = container->add(object_ptr<Ui::RpWidget>(container));
	const auto logo = Scaled(92);
	const auto top = Scaled(34);
	hero->resize(hero->width(), top + logo + Scaled(16));
	hero->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(hero);
		auto hq = PainterHighQualityEnabler(p);
		const auto center = QPointF(hero->width() / 2., top + logo / 2.);
		const auto radius = float64(Scaled(150));
		auto glow = QRadialGradient(center, radius);
		auto color = RealGram::Colors::Violet().top;
		color.setAlphaF(0.42);
		glow.setColorAt(0., color);
		color.setAlphaF(0.);
		glow.setColorAt(1., color);
		const auto ratio = hero->devicePixelRatioF();
		{
			// There is less place under the emblem than the glow takes.
			auto light = QImage(
				(QSizeF(hero->size()) * ratio).toSize(),
				QImage::Format_ARGB32_Premultiplied);
			light.setDevicePixelRatio(ratio);
			light.fill(Qt::transparent);
			auto q = QPainter(&light);
			q.fillRect(hero->rect(), glow);
			auto fade = QLinearGradient(0., center.y(), 0., hero->height());
			fade.setColorAt(0., Qt::black);
			fade.setColorAt(1., Qt::transparent);
			q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
			q.fillRect(hero->rect(), fade);
			q.end();
			p.drawImage(0, 0, light);
		}
		auto image = Window::LogoNoMargin().scaled(
			(QSizeF(logo, logo) * ratio).toSize(),
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation);
		image.setDevicePixelRatio(ratio);
		p.drawImage(
			QPointF(center.x() - logo / 2., center.y() - logo / 2.),
			image);
	}, hero->lifetime());

	const auto name = container->add(
		object_ptr<Ui::RpWidget>(container),
		st::boxRowPadding);
	name->setAccessibleName(title);
	name->resize(name->width(), Scaled(32));
	name->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(name);
		p.setRenderHint(QPainter::TextAntialiasing);
		p.setFont(Recap::PageFont(Scaled(23), true));
		p.setPen(st::windowBoldFg->c);
		p.drawText(name->rect(), Qt::AlignCenter, title);
	}, name->lifetime());
	if (!about.isEmpty()) {
		const auto label = container->add(
			object_ptr<Ui::FlatLabel>(
				container,
				rpl::single(about),
				st::boxLabel),
			st::boxRowPadding + QMargins(0, Scaled(4), 0, 0),
			style::al_top);
		label->setTextColorOverride(st::windowSubTextFg->c);
		label->setTryMakeSimilarLines(true);
	}
	Ui::AddSkip(container, Scaled(14));
}

void AddReleaseItem(
		not_null<Ui::VerticalLayout*> container,
		const Updates::ReleaseItem &item,
		const IconColors &colors) {
	const auto size = Scaled(38);
	const auto left = st::boxRowPadding.left();
	const auto text = left + size + Scaled(14);
	const auto row = container->add(
		object_ptr<Ui::VerticalLayout>(container),
		QMargins(
			text,
			Scaled(8),
			st::boxRowPadding.right(),
			Scaled(8)));
	row->add(object_ptr<Ui::FlatLabel>(
		row,
		rpl::single(tr::bold(item.title)),
		st::boxLabel));
	const auto label = row->add(object_ptr<Ui::FlatLabel>(
		row,
		rpl::single(item.text),
		st::boxLabel));
	label->setTextColorOverride(st::windowSubTextFg->c);

	const auto icon = Ui::CreateChild<Ui::RpWidget>(container.get());
	icon->resize(size, size);
	icon->setAttribute(Qt::WA_TransparentForMouseEvents);
	// A newer version may name an icon that this one does not have.
	const auto glyph = HasGlyph(item.icon) ? item.icon : u"sparkles"_q;
	icon->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(icon);
		PaintColoredIcon(p, icon->rect(), colors, [&](
				QPainter &p,
				const QRectF &inner) {
			PaintGlyph(p, glyph, inner, Qt::white);
		});
	}, icon->lifetime());
	row->geometryValue() | rpl::on_next([=](QRect geometry) {
		icon->move(left, geometry.y() + Scaled(1));
	}, icon->lifetime());
	icon->show();
}

void AddRelease(
		not_null<Ui::VerticalLayout*> container,
		const Updates::Release &release) {
	const auto colors = std::array{
		RealGram::Colors::Violet(),
		RealGram::Colors::Blue(),
		RealGram::Colors::Pink(),
		RealGram::Colors::Orange(),
		RealGram::Colors::Green(),
		RealGram::Colors::Ai(),
	};
	auto index = 0;
	for (const auto &item : release.items) {
		AddReleaseItem(container, item, colors[index++ % colors.size()]);
	}
	Ui::AddSkip(container);
}

void SetupReleaseBox(not_null<Ui::GenericBox*> box) {
	box->setStyle(PlainBox());
	box->setWidth(st::boxWideWidth);
	box->setMaxHeight(Scaled(640));
	box->setNoContentMargin(true);
	box->addTopButton(st::boxTitleClose, [=] { box->closeBox(); });
}

[[nodiscard]] not_null<ProgressButton*> AddBottomButton(
		not_null<Ui::VerticalLayout*> container) {
	const auto padding = st::boxRowPadding;
	return container->add(
		object_ptr<ProgressButton>(container),
		QMargins(padding.left(), Scaled(10), padding.right(), 0));
}

[[nodiscard]] bool Postponed(int number) {
	const auto at = TimeId(Storage::Read(PostponedAtKey()).toInteger());
	return (Storage::Read(PostponedKey()).toInt() == number)
		&& (std::abs(base::unixtime::now() - at) < kLater);
}

void Postpone(int number) {
	Storage::Write(PostponedKey(), number);
	Storage::Write(PostponedAtKey(), base::unixtime::now());
}

// Decides when a window about versions may come up.
class Offering final {
public:
	Offering();

private:
	void look();
	void tellInBackground();
	void showUpdate(Controller controller, int number);

	base::Timer _timer;
	base::weak_qptr<Ui::GenericBox> _shown;
	int _downloading = 0;
	rpl::lifetime _lifetime;

};

Offering::Offering() : _timer([=] { look(); }) {
	Updates::RemoveReplaced();
	Updates::Changes() | rpl::on_next([=] {
		look();
	}, _lifetime);
	Core::App().passcodeLockChanges() | rpl::on_next([=] {
		_timer.callOnce(kFirstLook);
	}, _lifetime);
	// The window put away during the download comes back when it is over.
	Updates::ProgressChanges() | rpl::on_next([=] {
		const auto newer = Updates::Newer();
		const auto number = newer ? newer->release.number : 0;
		const auto step = Updates::CurrentProgress(number).step;
		if (step == Step::Downloading || step == Step::Preparing) {
			_downloading = number;
		} else if (_downloading == number && number && !_shown) {
			_downloading = 0;
			Storage::Remove(PostponedKey());
			look();
		}
	}, _lifetime);
	QObject::connect(
		qGuiApp,
		&QGuiApplication::applicationStateChanged,
		[=](Qt::ApplicationState state) {
			if (state == Qt::ApplicationActive) {
				_timer.callOnce(kFirstLook);
			}
		});
	_timer.callOnce(kFirstLook);
}

void Offering::look() {
	if (Core::Quitting() || _shown || Core::App().passcodeLocked()) {
		return;
	}
	const auto active = (QGuiApplication::applicationState()
		== Qt::ApplicationActive);
	const auto window = Core::App().activePrimaryWindow();
	const auto controller = window ? window->sessionController() : nullptr;
	if (!controller) {
		return;
	} else if (!active) {
		tellInBackground();
		return;
	} else if (controller->isLayerShown()) {
		_timer.callOnce(kLookAgain);
		return;
	}
	const auto &current = Updates::Current();
	const auto seen = Storage::Read(SeenKey()).toInt();
	if (current.number > seen) {
		Storage::Write(SeenKey(), current.number);
		// The first time only this version, after that everything since the
		// last one seen.
		auto releases = std::vector<Updates::Release>();
		for (const auto &release : Updates::Own()) {
			if (release.number > (seen ? seen : (current.number - 1))) {
				releases.push_back(release);
			}
		}
		auto box = Box(WhatsNewBox, releases);
		_shown = base::make_weak(box.data());
		controller->show(std::move(box));
		return;
	}
	const auto newer = Updates::Newer();
	if (newer && !Postponed(newer->release.number)) {
		showUpdate(controller, newer->release.number);
	}
}

void Offering::showUpdate(Controller controller, int number) {
	auto box = Box(UpdateBox);
	_shown = base::make_weak(box.data());
	box->boxClosing() | rpl::on_next([=] {
		Postpone(number);
	}, box->lifetime());
	controller->show(std::move(box));
}

void Offering::tellInBackground() {
	const auto newer = Updates::Newer();
	const auto number = newer ? newer->release.number : 0;
	if (!number || Storage::Read(AnnouncedKey()).toInt() >= number) {
		return;
	}
	Storage::Write(AnnouncedKey(), number);
	ShowNotice(
		Core::App().activePrimaryWindow()->sessionController()
			->session().user(),
		Text(u"Вышел RealGram %1"_q, u"RealGram %1 Is Out"_q).arg(
			newer->release.version),
		newer->release.title);
}

} // namespace

void WhatsNewBox(
		not_null<Ui::GenericBox*> box,
		const std::vector<Updates::Release> &releases) {
	SetupReleaseBox(box);
	const auto container = box->verticalLayout();
	for (const auto &release : releases) {
		AddLogoHero(
			container,
			u"RealGram "_q + release.version,
			release.title);
		AddRelease(container, release);
	}
	const auto bottom = box->setPinnedToBottomContent(
		object_ptr<Ui::VerticalLayout>(box));
	const auto button = AddBottomButton(bottom);
	button->setState(Text(u"Продолжить"_q, u"Continue"_q), 1.);
	button->setClickedCallback([=] { box->closeBox(); });
}

void UpdateBox(not_null<Ui::GenericBox*> box) {
	SetupReleaseBox(box);
	const auto container = box->verticalLayout();
	const auto newer = Updates::Newer();
	if (!newer) {
		AddLogoHero(
			container,
			u"RealGram "_q + Updates::Current().version,
			Text(
				u"Это последняя версия."_q,
				u"This is the latest version."_q));
		return;
	}
	const auto &release = newer->release;
	const auto number = release.number;
	AddLogoHero(
		container,
		Text(u"Вышел RealGram %1"_q, u"RealGram %1 Is Out"_q).arg(
			release.version),
		Text(u"У вас %1 · %2"_q, u"You have %1 · %2"_q).arg(
			Updates::Current().version,
			Megabytes(newer->size)));
	AddRelease(container, release);

	const auto bottom = box->setPinnedToBottomContent(
		object_ptr<Ui::VerticalLayout>(box));
	const auto hint = bottom->add(
		object_ptr<Ui::FlatLabel>(bottom, QString(), st::boxLabel),
		st::boxRowPadding + QMargins(0, Scaled(12), 0, 0),
		style::al_top);
	hint->setTextColorOverride(st::windowSubTextFg->c);
	hint->setTryMakeSimilarLines(true);
	const auto button = AddBottomButton(bottom);
	const auto later = bottom->add(
		object_ptr<Ui::LinkButton>(bottom, QString()),
		QMargins(0, Scaled(12), 0, 0),
		style::al_top);
	later->setClickedCallback([=] { box->closeBox(); });

	const auto refresh = [=] {
		const auto progress = Updates::CurrentProgress(number);
		auto filled = 1.;
		auto title = Text(u"Обновить"_q, u"Update"_q);
		auto put = Text(u"Позже"_q, u"Later"_q);
		auto about = Text(
			u"Чаты и настройки останутся на месте."_q,
			u"Your chats and settings stay in place."_q);
		switch (progress.step) {
		case Step::Idle: break;
		case Step::Downloading:
			filled = progress.percent / 100.;
			title = Text(u"Скачиваю… %1%"_q, u"Downloading… %1%"_q).arg(
				progress.percent);
			put = Text(u"Свернуть"_q, u"Hide"_q);
			about = Text(
				u"Окно можно свернуть. Когда всё скачается, оно появится "
					"снова."_q,
				u"You can hide this window. It comes back when the download "
					"is over."_q);
			break;
		case Step::Preparing:
			title = Text(u"Проверяю файл…"_q, u"Checking the File…"_q);
			put = Text(u"Свернуть"_q, u"Hide"_q);
			break;
		case Step::Ready:
			title = Text(
				u"Перезапустить и обновить"_q,
				u"Restart and Update"_q);
			about = Text(
				u"RealGram закроется и сразу откроется новым."_q,
				u"RealGram closes and opens again, updated."_q);
			break;
		case Step::Failed:
			title = Text(u"Скачать ещё раз"_q, u"Download Again"_q);
			about = Text(u"Не скачалось: "_q, u"Download failed: "_q)
				+ progress.error;
			break;
		case Step::Locked:
			title = Text(
				u"Скачать через браузер"_q,
				u"Download in the Browser"_q);
			about = Text(
				u"Windows не даёт менять файлы в папке программы. Скачайте "
					"архив и замените RealGram.exe сами."_q,
				u"Windows does not let the program's folder be changed. "
					"Download the archive and replace RealGram.exe "
					"yourself."_q);
			break;
		}
		button->setDisabled(progress.step == Step::Downloading
			|| progress.step == Step::Preparing);
		button->setState(title, filled);
		hint->setText(about);
		later->setText(put);
		if (const auto width = bottom->width()) {
			bottom->resizeToWidth(width);
		}
	};
	refresh();
	Updates::ProgressChanges() | rpl::on_next(refresh, box->lifetime());
	button->setClickedCallback([=, available = *newer] {
		switch (Updates::CurrentProgress(number).step) {
		case Step::Idle:
		case Step::Failed: Updates::Download(available); break;
		case Step::Downloading:
		case Step::Preparing: break;
		case Step::Ready:
			crl::on_main(box, [] { Updates::InstallAndRestart(); });
			break;
		case Step::Locked: File::OpenUrl(available.url); break;
		}
	});
}

void UpdatesBox(not_null<Ui::GenericBox*> box, Controller controller) {
	struct State {
		bool checking = false;
		QString error;
		rpl::event_stream<> changes;
	};
	const auto state = box->lifetime().make_state<State>();
	box->setTitle(TextValue(u"Обновления"_q, u"Updates"_q));
	box->setWidth(st::boxWideWidth);
	box->addButton(
		TextValue(u"Готово"_q, u"Done"_q),
		[=] { box->closeBox(); });
	const auto check = [=] {
		state->checking = true;
		state->error = QString();
		state->changes.fire({});
		Updates::Check(crl::guard(box, [=](Updates::CheckResult result) {
			state->checking = false;
			state->error = (result == Updates::CheckResult::Read)
				? QString()
				: (result == Updates::CheckResult::NoNetwork)
				? Text(
					u"Не удалось проверить: нет связи."_q,
					u"Could not check: no connection."_q)
				: Text(
					u"Список версий сейчас недоступен."_q,
					u"The list of versions is not available now."_q);
			state->changes.fire({});
		}));
	};
	AddLogoHero(
		box->verticalLayout(),
		u"RealGram "_q + Updates::Current().version,
		Updates::Current().title);
	AddRefreshed(box, rpl::merge(
		state->changes.events(),
		Updates::Changes()
	), [=](not_null<Ui::VerticalLayout*> container) {
		const auto newer = Updates::Newer();
		if (newer) {
			AddHeader(container, Text(
				u"Доступно обновление"_q,
				u"Update Available"_q));
			AddRow(
				container,
				u"RealGram "_q + newer->release.version,
				[=] { controller->show(Box(UpdateBox)); },
				Megabytes(newer->size));
			AddFooter(container, newer->release.title);
		}
		AddRow(
			container,
			(state->checking
				? Text(u"Проверяю…"_q, u"Checking…"_q)
				: Text(u"Проверить обновления"_q, u"Check for Updates"_q)),
			[=] {
				if (!state->checking) {
					check();
				}
			});
		auto about = state->error;
		if (about.isEmpty() && !state->checking) {
			if (!newer) {
				about = Text(
					u"У вас последняя версия."_q,
					u"You have the latest version."_q);
			}
			if (const auto checked = Updates::CheckedAt()) {
				about += Text(u" Проверено: "_q, u" Checked: "_q)
					+ ShortDate(checked)
					+ '.';
			}
		}
		AddFooter(container, about.trimmed());

		AddHeader(container, Text(u"Что нового"_q, u"What's New"_q));
		for (const auto &release : Updates::Own()) {
			AddRow(
				container,
				u"RealGram "_q + release.version,
				[=] {
					controller->show(Box(
						WhatsNewBox,
						std::vector<Updates::Release>{ release }));
				},
				release.date);
		}
		const auto rules = Updates::RemoteRules();
		if (rules.isEmpty()) {
			Ui::AddSkip(container);
			return;
		}
		AddFooter(container);
		AddHeader(container, Text(
			u"Правила ИИ из интернета"_q,
			u"AI Rules from the Internet"_q));
		AddSwitch(
			container,
			Text(u"Использовать"_q, u"Use Them"_q),
			Updates::UsesRemoteRules(),
			[](bool value) { Updates::SetUsesRemoteRules(value); });
		AddFooter(container, Text(
			u"Улучшения для ИИ, которые приходят без новой версии. "
				"Сейчас:\n"_q,
			u"Improvements for the AI that come without a new version. "
				"Now:\n"_q) + rules);
	});
}

void StartOfferingUpdates() {
	static const auto offering = new Offering();
	(void)offering;
}

} // namespace RealGram
