/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_showcase.h"

#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_chat_filters.h"
#include "data/data_drafts.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "mainwindow.h"
#include "realgram/profile/profile_box.h"
#include "realgram/profile/profile_card.h"
#include "realgram/realgram_recap.h"
#include "realgram/realgram_themes.h"
#include "realgram/realgram_themes_box.h"
#include "ui/layers/generic_box.h"
#include "ui/ui_utility.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtCore/QDir>

namespace RealGram::Showcase {
namespace {

constexpr auto kSelfId = 1000;
constexpr auto kStepDelay = crl::time(1200);

struct Line {
	bool out = false;
	QString text;
};

struct Chat {
	QString name;
	int minutesAgo = 0;
	int unread = 0;
	std::vector<Line> lines;
};

[[nodiscard]] std::vector<Chat> Chats() {
	return {
		{ u"Анна Смирнова"_q, 2, 0, {
			{ true, u"Доброе утро"_q },
			{ false, u"Доброе! Как выходные?"_q },
			{ true, u"Отлично, катались на лыжах до самого вечера"_q },
			{ false, u"Завидую. Я весь день разбирала шкаф"_q },
			{ false, u"Зато нашла старые фотографии, потом покажу"_q },
			{ true, u"Жду!"_q },
			{ false, u"Привет! Ты уже видел, каким стал RealGram?"_q },
			{ true, u"Нет ещё, а что там?"_q },
			{ false, u"Всё в островках: список чатов, сам чат, поле ввода. "
				"Выглядит так, будто это телефон, только большой."_q },
			{ false, u"И углы у всего мягкие"_q },
			{ true, u"Покажи"_q },
			{ true, u"О, это правда красиво. Шапка теперь висит над обоями, "
				"и сообщения уходят под неё плавно."_q },
			{ false, u"Вот и я о том же. Поставила себе вчера, "
				"возвращаться не хочется."_q },
			{ true, u"Ставлю"_q },
			{ false, u"Напиши потом, как тебе"_q },
			{ true, u"Обязательно!"_q },
		} },
		{ u"Михаил"_q, 14, 3, {
			{ true, u"Во сколько встречаемся?"_q },
			{ false, u"Давай в семь у входа"_q },
			{ false, u"Билеты у меня"_q },
			{ false, u"Не опаздывай"_q },
		} },
		{ u"Мама"_q, 38, 1, {
			{ false, u"Не забудь шапку, сегодня холодно"_q },
		} },
		{ u"Павел Орлов"_q, 95, 0, {
			{ true, u"Отправил документы, посмотри, пожалуйста"_q },
		} },
		{ u"Катя"_q, 180, 12, {
			{ false, u"Смотри, какой закат был вчера над рекой"_q },
		} },
		{ u"Дмитрий Волков"_q, 60 * 7, 0, {
			{ false, u"Созвон переносится на четверг"_q },
		} },
		{ u"Ольга"_q, 60 * 26, 0, {
			{ true, u"Спасибо за помощь!"_q },
		} },
		{ u"Игорь"_q, 60 * 30, 0, {
			{ false, u"Завтра буду в городе, увидимся?"_q },
		} },
		{ u"Света Белова"_q, 60 * 52, 0, {
			{ false, u"Рецепт отправила, там всё просто"_q },
		} },
		{ u"Тренер"_q, 60 * 80, 0, {
			{ false, u"В субботу начинаем на час раньше"_q },
		} },
	};
}

[[nodiscard]] MTPUser MakeUser(int64 id, const QString &name, bool self) {
	using Flag = MTPDuser::Flag;
	const auto parts = name.split(' ');
	return MTP_user(
		MTP_flags(Flag::f_first_name
			| Flag::f_last_name
			| Flag::f_access_hash
			| Flag::f_status
			| Flag::f_phone
			| (self ? Flag::f_self : Flag::f_contact)),
		MTP_long(id),
		MTP_long(id),
		MTP_string(parts.front()),
		MTP_string(parts.size() > 1 ? parts.back() : QString()),
		MTPstring(), // username
		MTP_string("70000000000"),
		MTPUserProfilePhoto(),
		MTP_userStatusOnline(MTP_int(base::unixtime::now() + 3600)),
		MTP_int(0), // bot info version
		MTPVector<MTPRestrictionReason>(),
		MTPstring(), // bot placeholder
		MTPstring(), // lang code
		MTPEmojiStatus(),
		MTPVector<MTPUsername>(),
		MTPRecentStory(),
		MTPPeerColor(), // color
		MTPPeerColor(), // profile_color
		MTPint(), // bot_active_users
		MTPlong(), // bot_verification_icon
		MTPlong(), // send_paid_messages_stars
		MTPlong()); // linked_community_id
}

[[nodiscard]] MTPMessage MakeMessage(
		int id,
		int64 person,
		const Line &line,
		TimeId date) {
	using Flag = MTPDmessage::Flag;
	return MTP_message(
		MTP_flags(Flag::f_from_id | (line.out ? Flag::f_out : Flag())),
		MTP_int(id),
		MTP_peerUser(MTP_long(line.out ? int64(kSelfId) : person)),
		MTPint(), // from_boosts_applied
		MTPstring(), // from_rank
		MTP_peerUser(MTP_long(person)),
		MTPPeer(), // saved_peer_id
		MTPMessageFwdHeader(),
		MTPlong(), // via_bot_id
		MTPlong(), // via_business_bot_id
		MTPPeer(), // guestchat_via_from
		MTPMessageReplyHeader(),
		MTP_int(date),
		MTP_string(line.text),
		MTP_messageMediaEmpty(),
		MTPReplyMarkup(),
		MTPVector<MTPMessageEntity>(),
		MTPint(), // views
		MTPint(), // forwards
		MTPMessageReplies(),
		MTPint(), // edit_date
		MTPstring(), // post_author
		MTPlong(), // grouped_id
		MTPMessageReactions(),
		MTPVector<MTPRestrictionReason>(),
		MTPint(), // ttl_period
		MTPint(), // quick_reply_shortcut_id
		MTPlong(), // effect
		MTPFactCheck(),
		MTPint(), // report_delivery_until_date
		MTPlong(), // paid_message_stars
		MTPSuggestedPost(),
		MTPint(), // schedule_repeat_period
		MTPstring(), // summary_from_language
		MTPRichMessage());
}

[[nodiscard]] MTPDialogFilter MakeFolder(
		int id,
		const QString &name,
		const QString &icon,
		MTPDdialogFilter::Flag flags) {
	return MTP_dialogFilter(
		MTP_flags(flags | MTPDdialogFilter::Flag::f_emoticon),
		MTP_int(id),
		MTP_textWithEntities(
			MTP_string(name),
			MTP_vector<MTPMessageEntity>()),
		MTP_string(icon),
		MTP_int(0),
		MTP_vector<MTPInputPeer>(),
		MTP_vector<MTPInputPeer>(),
		MTP_vector<MTPInputPeer>());
}

class Show final : public base::has_weak_ptr {
public:
	explicit Show(QString folder);

	void start();

private:
	void fill();
	void next();
	void take(const QString &name);
	void resize(int width, int height);

	[[nodiscard]] not_null<Window::Controller*> window() const;
	[[nodiscard]] Window::SessionController *controller() const;
	[[nodiscard]] not_null<History*> chat(int index) const;

	const QString _folder;
	std::vector<Fn<void()>> _steps;
	std::vector<not_null<History*>> _chats;
	int _step = 0;
	int _taken = 0;

};

Show::Show(QString folder) : _folder(std::move(folder)) {
	QDir().mkpath(_folder);
}

not_null<Window::Controller*> Show::window() const {
	return Core::App().activePrimaryWindow();
}

Window::SessionController *Show::controller() const {
	return window()->sessionController();
}

not_null<History*> Show::chat(int index) const {
	return _chats[index];
}

void Show::start() {
	Core::App().settings().setDesktopNotify(false);
	Core::App().settings().setSoundNotify(false);
	Core::App().settings().setSystemDarkModeEnabled(false);
	Core::App().settings().setThirdSectionInfoEnabled(false);
	Core::App().domain().active().createSession(
		MakeUser(kSelfId, u"Моё Имя"_q, true));

	const auto night = [=] {
		Window::Theme::ToggleNightMode();
		Window::Theme::KeepApplied();
	};
	const auto open = [=](int index) {
		controller()->showPeerHistory(
			chat(index),
			Window::SectionShow::Way::ClearStack,
			ShowAtTheEndMsgId);
	};
	const auto look = [=](const QString &theme) {
		_steps.push_back([=] {
			controller()->closeThirdSection();
			resize(1100, 760);
		});
		_steps.push_back([=] { take(theme + u"-chat"_q); open(1); });
		_steps.push_back([=] {
			take(theme + u"-reply"_q);
			open(0);
			controller()->searchInChat(chat(0));
		});
		_steps.push_back([=] {
			take(theme + u"-search"_q);
			controller()->searchMessages(QString(), Dialogs::Key());
			open(2);
			open(0);
		});
		_steps.push_back([=] { controller()->showSettings(); });
		_steps.push_back([=] {
			take(theme + u"-settings"_q);
			window()->hideSettingsAndLayer(anim::type::instant);
			ShowRecap(controller());
		});
		_steps.push_back([=] {
			take(theme + u"-recap"_q);
			window()->hideSettingsAndLayer(anim::type::instant);
			window()->widget()->showMainMenu();
		});
		_steps.push_back([=] {
			take(theme + u"-menu"_q);
			window()->hideSettingsAndLayer(anim::type::instant);
			Core::App().settings().setThirdSectionInfoEnabled(true);
			resize(1400, 800);
			controller()->resizeForThirdSection();
			controller()->updateColumnLayout();
		});
		_steps.push_back([=] {
			take(theme + u"-profile"_q);
			Core::App().settings().setThirdSectionInfoEnabled(false);
			controller()->closeThirdSection();
			open(0);
			resize(480, 800);
		});
		_steps.push_back([=] {
			take(theme + u"-narrow-chat"_q);
			controller()->showPeerHistory(
				PeerId(0),
				Window::SectionShow::Way::ClearStack,
				ShowAtUnreadMsgId);
		});
		_steps.push_back([=] { take(theme + u"-narrow-list"_q); });
	};
	const auto profiles = [=] {
		using namespace Profile;
		const auto cards = std::vector<Card>{
			{},
			{ .scene = Scene::Mountains, .frame = Frame::Gold },
			{ .scene = Scene::Neon, .frame = Frame::Neon },
			{ .scene = Scene::Sakura, .frame = Frame::Sakura },
			{ .frame = Frame::Fire },
		};
		for (auto i = 0, count = int(cards.size()); i != count; ++i) {
			const auto card = cards[i];
			_steps.push_back([=] {
				window()->hideSettingsAndLayer(anim::type::instant);
				SetCard(chat(i)->peer, card);
				controller()->showPeerInfo(chat(i)->peer);
			});
			_steps.push_back([=] { take(u"person-%1"_q.arg(i)); });
		}
		_steps.push_back([=] {
			window()->hideSettingsAndLayer(anim::type::instant);
			SetCard(controller()->session().user(), {
				.scene = Scene::Aurora,
				.frame = Frame::Rainbow,
			});
			window()->widget()->showMainMenu();
		});
		_steps.push_back([=] {
			take(u"own-menu"_q);
			window()->hideSettingsAndLayer(anim::type::instant);
			controller()->showPeerInfo(controller()->session().user());
		});
		_steps.push_back([=] {
			take(u"own-profile"_q);
			window()->hideSettingsAndLayer(anim::type::instant);
			controller()->show(Box(DesignBox, controller()));
		});
		_steps.push_back([=] { take(u"design"_q); });
	};
	_steps.push_back([=] { fill(); resize(1240, 800); });
	_steps.push_back([=] { take(u"empty"_q); open(0); });
	look(Window::Theme::IsNightMode() ? u"night"_q : u"day"_q);
	_steps.push_back(night);
	_steps.push_back([=] { open(0); });
	look(Window::Theme::IsNightMode() ? u"day"_q : u"night"_q);
	for (const auto &theme : PictureThemes()) {
		_steps.push_back([=] {
			resize(1100, 760);
			open(0);
			ApplyTheme(controller(), theme);
		});
		_steps.push_back([=] { take(u"theme-"_q + theme.id); });
	}
	_steps.push_back([=] {
		resize(900, 860);
		controller()->show(Box(ThemesBox, controller()));
	});
	_steps.push_back([=] {
		take(u"themes-dark"_q);
		window()->hideSettingsAndLayer(anim::type::instant);
		ApplyTheme(controller(), ColorThemes().back());
	});
	profiles();
	_steps.push_back([=] {
		window()->hideSettingsAndLayer(anim::type::instant);
		if (Window::Theme::IsNightMode()) {
			night();
		}
	});
	_steps.push_back([=] {
		controller()->show(Box(ThemesBox, controller()));
	});
	_steps.push_back([=] {
		take(u"themes-light"_q);
		window()->hideSettingsAndLayer(anim::type::instant);
	});
	profiles();
	_steps.push_back([=] { Core::Quit(); });
	next();
}

void Show::next() {
	base::call_delayed(kStepDelay, this, [=] {
		if (_step >= int(_steps.size())) {
			return;
		}
		LOG(("RealGram Showcase: step %1 of %2.").arg(_step).arg(
			_steps.size()));
		_steps[_step++]();
		next();
	});
}

void Show::take(const QString &name) {
	const auto path = _folder + u"/%1-%2.png"_q.arg(
		QString::number(++_taken).rightJustified(2, '0'),
		name);
	const auto widget = window()->widget();
	Ui::SendPendingMoveResizeEvents(widget.get());
	const auto image = Ui::GrabWidgetToImage(widget.get());
	LOG(("RealGram Showcase: %1, %2x%3, %4.").arg(
		path,
		QString::number(image.width()),
		QString::number(image.height()),
		image.save(path) ? u"saved"_q : u"not saved"_q));
}

void Show::resize(int width, int height) {
	const auto widget = window()->widget();
	const auto size = QSize(
		style::ConvertScale(width),
		style::ConvertScale(height));
	widget->showNormal();
	// Or Windows does not let it be larger than the screen.
	widget->setMaximumSize(size);
	widget->resize(size);
}

void Show::fill() {
	const auto session = window()->maybeSession();
	if (!session) {
		LOG(("RealGram Showcase: no session."));
		Core::Quit();
		return;
	}
	auto &data = session->data();
	auto id = 100;
	auto person = int64(kSelfId);
	for (const auto &one : Chats()) {
		++person;
		data.processUser(MakeUser(person, one.name, false));
		const auto history = data.history(peerFromUser(UserId(person)));
		history->clearFolder();
		auto left = int(one.lines.size());
		for (const auto &line : one.lines) {
			--left;
			// As from the server: a chat does not show the local ones.
			data.addNewMessage(
				MakeMessage(
					++id,
					person,
					line,
					base::unixtime::now() - (one.minutesAgo + left) * 60),
				MessageFlags(),
				NewMessageType::Unread);
		}
		history->markLoadedAtTop();
		history->applyDialogFields(
			nullptr,
			one.unread,
			one.unread ? (id - 1) : id,
			id);
		_chats.push_back(history);
	}
	data.chatsListDone(nullptr);

	using Flag = MTPDdialogFilter::Flag;
	data.chatsFilters().setPreloaded(QVector<MTPDialogFilter>{
		MTP_dialogFilterDefault(),
		MakeFolder(2, u"Личные"_q, u"\xD83D\xDC64"_q, Flag::f_contacts),
		MakeFolder(3, u"Группы"_q, u"\xD83D\xDC65"_q, Flag::f_groups),
		MakeFolder(4, u"Каналы"_q, u"\xD83D\xDCE2"_q, Flag::f_broadcasts),
	}, false);

	// A chat with an answer being written in two lines.
	auto draft = std::make_unique<Data::Draft>();
	draft->date = base::unixtime::now();
	draft->textWithTags.text = u"Буду без опозданий.\nЗайти за тобой?"_q;
	draft->reply = FullReplyTo{ chat(1)->lastMessage()->fullId() };
	chat(1)->setLocalDraft(std::move(draft));
}

} // namespace

void StartIfAsked() {
	const auto folder = qEnvironmentVariable("REALGRAM_SHOWCASE");
	if (folder.isEmpty()) {
		return;
	}
	const auto &domain = Core::App().domain();
	if (!domain.started() || domain.accounts().size() != 1) {
		return;
	}
	const auto &account = domain.active();
	if (account.sessionExists()) {
		return;
	}
	static auto Now = std::unique_ptr<Show>();
	Now = std::make_unique<Show>(folder);
	Now->start();
}

} // namespace RealGram::Showcase
