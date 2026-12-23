/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_talk.h"

#include "base/timer.h"
#include "core/application.h"
#include "data/data_audio_msg_id.h"
#include "main/main_session.h"
#include "media/audio/media_audio_capture.h"
#include "media/audio/media_audio_capture_common.h"
#include "media/player/media_player_instance.h"
#include "realgram/ai/ai_chat.h"
#include "realgram/ai/ai_config.h"
#include "realgram/realgram_speaker.h"
#include "realgram/realgram_talk_scene.h"
#include "realgram/realgram_text.h"
#include "settings/sections/settings_dictation.h"
#include "speech/speech_catalog.h"
#include "speech/speech_recognizer.h"
#include "speech/speech_settings.h"
#include "speech/speech_store.h"
#include "ui/effects/animations.h"
#include "ui/emoji_config.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/layer_widget.h"
#include "window/window_session_controller.h"

#include <cmath>

namespace RealGram {
namespace {

using Controller = not_null<Window::SessionController*>;

// A phrase ends with a pause this long.
constexpr auto kPause = crl::time(1400);
constexpr auto kQuiet = crl::time(900);
// In a noisy room it is the words that tell.
constexpr auto kNoisyPause = crl::time(3000);
constexpr auto kPatience = 20 * crl::time(1000);
constexpr auto kFinishing = 10 * crl::time(1000);
constexpr auto kTick = crl::time(50);
constexpr auto kLoudest = 1800.;
constexpr auto kLoud = 0.22;
constexpr auto kMaxStep = crl::time(100);

// The answer with spaces for what is no good aloud. The places of the words
// stay the same, so the one being said can be shown.
[[nodiscard]] QString Spoken(const QString &text) {
	auto result = text;
	const auto wipe = [&](int from, int till) {
		for (auto i = from; i != till; ++i) {
			result[i] = ' ';
		}
	};
	for (auto i = 0; i < text.size();) {
		const auto start = text.constData() + i;
		auto length = 0;
		if (text[i].isSpace()) {
			++i;
		} else if (!text[i].isDigit()
			&& Ui::Emoji::Find(start, text.constEnd(), &length)
			&& length > 0) {
			wipe(i, i + length);
			i += length;
		} else if (QStringView(u"*#_`|~<>•").contains(text[i])) {
			wipe(i, i + 1);
			++i;
		} else if (i == 0 || text[i - 1].isSpace()) {
			auto till = i;
			while (till < text.size() && !text[till].isSpace()) {
				++till;
			}
			if (QStringView(text).mid(i, till - i).contains(u"://"_q)) {
				wipe(i, till);
				i = till;
			} else {
				++i;
			}
		} else {
			++i;
		}
	}
	return result;
}

[[nodiscard]] bool HasWords(const QString &text) {
	return ranges::any_of(text, [](QChar ch) {
		return ch.isLetterOrNumber();
	});
}

class TalkLayer final : public Ui::LayerWidget {
public:
	explicit TalkLayer(Controller controller);
	~TalkLayer();

	void parentResized() override;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;

private:
	enum class State {
		Resting,
		Listening,
		// The last words of the phrase are being made out.
		Finishing,
		Thinking,
		Speaking,
	};

	void setState(State state);
	void setStatus(const QString &status);
	void setOver(bool over);
	void tapped();

	void listen();
	[[nodiscard]] QString whyNotListen();
	void rest(const QString &why = QString());
	void startCapture();
	void stopCapture();
	void dropRecognizer();
	void endPhrase();
	void phraseReady();

	void chatChanged();
	void answered(const QString &answer);
	void tick();
	void animate(crl::time now);

	const Controller _controller;
	const not_null<Ai::Chat*> _chat;

	Speaker _speaker;
	std::unique_ptr<Speech::Recognizer> _recognizer;
	bool _capturing = false;
	int _stopping = 0;

	State _state = State::Resting;
	bool _needsModel = false;
	crl::time _since = 0;
	crl::time _changedAt = 0;
	crl::time _loudAt = 0;
	QString _heard;

	TalkScene _scene;
	Orb _orb;
	double _level = 0.;
	crl::time _last = 0;
	double _passed = 0.;
	bool _over = false;
	bool _pressed = false;
	bool _pressedButton = false;

	base::Timer _timer;
	Ui::Animations::Basic _animation;
	rpl::lifetime _captureLifetime;

};

TalkLayer::TalkLayer(Controller controller)
: _controller(controller)
, _chat(Ai::Chat::Get(&controller->session(), nullptr))
, _timer([=] { tick(); })
, _animation([=](crl::time now) { animate(now); return true; }) {
	setMouseTracking(true);
	setFocusPolicy(Qt::StrongFocus);
	setCursor(style::cur_pointer);
	setAccessibleName(TalkTitle());

	_scene.setHint(Text(
		u"Нажмите на окно или пробел, чтобы перебить ИИ, закончить фразу "
			"или начать заново. Разговор сохраняется в чате с ИИ."_q,
		u"Click the window or press Space to interrupt the AI, end a phrase "
			"or start again. The conversation is kept in the AI chat."_q));
	setOver(false);

	_chat->changes() | rpl::on_next([=] {
		chatChanged();
	}, lifetime());
	::Media::Capture::instance()->startedChanges(
	) | rpl::on_next([=](bool started) {
		if (!started && _stopping > 0) {
			--_stopping;
		}
	}, lifetime());
	Core::App().passcodeLockChanges() | rpl::on_next([=](bool locked) {
		if (locked) {
			rest();
		}
	}, lifetime());
	rpl::merge(
		Core::App().speechCatalog().updates(),
		Core::App().speechCatalog().store().installedChanges(),
		Speech::LiveTextEnabledChanges() | rpl::to_empty
	) | rpl::on_next([=] {
		if (_needsModel && whyNotListen().isEmpty()) {
			rest();
		}
	}, lifetime());

	const auto player = ::Media::Player::instance();
	player->pause(AudioMsgId::Type::Song);
	player->pause(AudioMsgId::Type::Voice);

	_last = crl::now();
	_timer.callEach(kTick);
	_animation.start();
	listen();
}

TalkLayer::~TalkLayer() {
	stopCapture();
}

void TalkLayer::parentResized() {
	setGeometry(QRect(QPoint(), parentWidget()->size()));
}

void TalkLayer::setState(State state) {
	_state = state;
	_since = crl::now();
	switch (state) {
	case State::Resting:
		setStatus(_needsModel
			? Text(u"Нужно распознавание речи"_q, u"Speech Is Not Set Up"_q)
			: Text(u"Нажмите, чтобы говорить"_q, u"Click to Talk"_q));
		break;
	case State::Listening:
		setStatus(Text(u"Слушаю"_q, u"Listening"_q));
		break;
	case State::Finishing:
	case State::Thinking:
		setStatus(Text(u"Думаю…"_q, u"Thinking…"_q));
		break;
	case State::Speaking:
		setStatus(Text(u"Отвечаю"_q, u"Answering"_q));
		break;
	}
}

void TalkLayer::setStatus(const QString &status) {
	_scene.setStatus(status);
}

void TalkLayer::setOver(bool over) {
	_over = over;
	_scene.setButton(Text(u"Закончить"_q, u"Finish"_q), over);
}

void TalkLayer::tapped() {
	switch (_state) {
	case State::Resting:
		if (_needsModel) {
			_controller->show(
				Box(Settings::DictationBox, _controller->uiShow()),
				Ui::LayerOption::KeepOther);
		} else {
			listen();
		}
		break;
	case State::Speaking:
		listen();
		break;
	case State::Listening:
		if (_heard.isEmpty()) {
			rest();
		} else {
			endPhrase();
		}
		break;
	case State::Finishing:
	case State::Thinking:
		break;
	}
}

QString TalkLayer::whyNotListen() {
	const auto capture = ::Media::Capture::instance();
	_needsModel = false;
	if (!Ai::CurrentConfig().ready()) {
		return Text(
			u"ИИ не настроен: добавьте ключ в настройках ИИ."_q,
			u"The AI is not set up: add a key in AI Settings."_q);
	} else if (!Speech::Recognizer::Ready(&_controller->session())) {
		_needsModel = true;
		return Text(
			u"Чтобы слышать вас, нужна модель распознавания речи. Речь "
				"распознаётся на этом компьютере. Нажмите, чтобы включить "
				"распознавание и скачать модель."_q,
			u"To hear you, a speech recognition model is needed. Speech is "
				"recognized on this computer. Click to turn recognition on "
				"and download the model."_q);
	}
	if (!capture->available()) {
		capture->check();
	}
	if (!capture->available()) {
		return Text(
			u"Микрофон не найден. Подключите его и нажмите ещё раз."_q,
			u"No microphone was found. Connect one and click again."_q);
	} else if (capture->started() && !_capturing && !_stopping) {
		return Text(
			u"Микрофон занят: идёт запись голосового сообщения."_q,
			u"The microphone is busy: a voice message is being recorded."_q);
	}
	return QString();
}

void TalkLayer::listen() {
	_speaker.stop();
	stopCapture();
	if (const auto why = whyNotListen(); !why.isEmpty()) {
		rest(why);
		return;
	}
	_heard = QString();
	_scene.setHeard(QString());
	_scene.setAnswer(QString());
	_scene.setSaid(-1);
	_changedAt = _loudAt = crl::now();
	startCapture();
	setState(State::Listening);
}

void TalkLayer::rest(const QString &why) {
	_speaker.stop();
	stopCapture();
	if (!why.isEmpty()) {
		_scene.setHeard(QString());
		_scene.setAnswer(why);
	} else if (_state == State::Resting) {
		_scene.setAnswer(QString());
	}
	_scene.setSaid(-1);
	setState(State::Resting);
}

void TalkLayer::startCapture() {
	const auto session = &_controller->session();
	_recognizer = std::make_unique<Speech::Recognizer>(session);
	_recognizer->updates() | rpl::on_next([=] {
		// The recognizer is not to be destroyed by its own event.
		crl::on_main(this, [=] {
			if (_state == State::Finishing
				&& _recognizer
				&& _recognizer->finished()) {
				phraseReady();
			}
		});
	}, _captureLifetime);

	const auto capture = ::Media::Capture::instance();
	capture->start(nullptr, _recognizer->tap(), false);
	_capturing = true;
	_recognizer->lock();
	capture->updated(
	) | rpl::on_next_error([=](const ::Media::Capture::Update &update) {
		const auto level = std::min(update.level / kLoudest, 1.);
		_level = level;
		if (level > kLoud) {
			_loudAt = crl::now();
		}
	}, [=](::Media::Capture::Error) {
		crl::on_main(this, [=] {
			rest(Text(
				u"Не получается записать звук. Проверьте микрофон и доступ "
					"к нему: Параметры ▸ Конфиденциальность ▸ Микрофон."_q,
				u"The sound cannot be recorded. Check the microphone and the "
					"access to it: Settings ▸ Privacy ▸ Microphone."_q));
		});
	}, _captureLifetime);
}

void TalkLayer::stopCapture() {
	if (_capturing) {
		_capturing = false;
		++_stopping;
		::Media::Capture::instance()->stop();
	}
	_level = 0.;
	dropRecognizer();
}

void TalkLayer::dropRecognizer() {
	_captureLifetime.destroy();
	_recognizer = nullptr;
}

void TalkLayer::endPhrase() {
	if (_state != State::Listening) {
		return;
	}
	setState(State::Finishing);
	if (_capturing) {
		_capturing = false;
		++_stopping;
		::Media::Capture::instance()->stop();
	}
	_level = 0.;
	_recognizer->stop();
}

void TalkLayer::phraseReady() {
	const auto text = _recognizer->text().trimmed();
	dropRecognizer();
	if (text.isEmpty()) {
		listen();
		return;
	}
	_heard = text;
	_scene.setHeard(text);
	setState(State::Thinking);
	_chat->send(text);
}

void TalkLayer::chatChanged() {
	if (_state != State::Thinking) {
		// What came after the talk was interrupted is in the chat.
		return;
	}
	const auto &entries = _chat->entries();
	if (entries.empty()) {
		rest();
		return;
	}
	const auto &last = entries.back();
	if (last.status) {
		setStatus(last.text);
	} else if (!last.user) {
		_scene.setAnswer(Ai::ParseMarkdown(last.text).text);
		if (!_chat->busy()) {
			answered(last.text);
		}
	}
}

void TalkLayer::answered(const QString &answer) {
	const auto spoken = Spoken(Ai::ParseMarkdown(answer).text);
	if (!HasWords(spoken)) {
		listen();
	} else if (!_speaker.canSpeak(spoken)) {
		// It is to be read, so the talk waits.
		setState(State::Resting);
		setStatus(IsRussianText(spoken)
			? Text(
				u"В Windows нет русского голоса"_q,
				u"Windows Has No Russian Voice"_q)
			: Text(
				u"В Windows нет английского голоса"_q,
				u"Windows Has No English Voice"_q));
	} else {
		_scene.setSaid(0);
		setState(State::Speaking);
		_speaker.speak(spoken);
	}
}

void TalkLayer::tick() {
	const auto now = crl::now();
	switch (_state) {
	case State::Listening: {
		const auto text = _recognizer->text().trimmed();
		if (_heard != text) {
			_heard = text;
			_changedAt = now;
			_scene.setHeard(text);
		}
		if (_recognizer->state() == Speech::Recognizer::State::Unavailable) {
			rest(Text(
				u"Распознавание речи сейчас не работает."_q,
				u"Speech recognition does not work just now."_q));
		} else if (text.isEmpty()) {
			if (now - _since > kPatience) {
				rest();
			}
		} else if ((now - _changedAt > kPause && now - _loudAt > kQuiet)
			|| (now - _changedAt > kNoisyPause)) {
			endPhrase();
		}
	} break;
	case State::Finishing:
		if (_recognizer->finished() || now - _since > kFinishing) {
			phraseReady();
		}
		break;
	case State::Speaking:
		if (_speaker.speaking()) {
			_scene.setSaid(_speaker.position());
			// Said with an even voice, it would hardly move.
			_level = std::min(_speaker.level() * 3., 1.);
		} else {
			listen();
		}
		break;
	case State::Resting:
	case State::Thinking:
		break;
	}
}

void TalkLayer::animate(crl::time now) {
	const auto passed = std::clamp(now - _last, crl::time(), kMaxStep)
		/ 1000.;
	_last = now;
	_passed += passed;
	const auto toward = [&](double &value, double target, double speed) {
		value += (target - value) * (1. - std::exp(-passed * speed));
	};
	_orb.time += passed;
	toward(_orb.level, _level, (_level > _orb.level) ? 18. : 6.);
	toward(_orb.activity, (_state == State::Resting) ? 0. : 1., 4.);
	update();
}

void TalkLayer::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	_scene.paint(
		p,
		size(),
		style::ConvertFloatScale(1.),
		_orb,
		base::take(_passed));
}

void TalkLayer::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		_pressed = true;
		_pressedButton = _scene.buttonRect().contains(e->position());
	}
}

void TalkLayer::mouseMoveEvent(QMouseEvent *e) {
	setOver(_scene.buttonRect().contains(e->position()));
}

void TalkLayer::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton || !base::take(_pressed)) {
		return;
	}
	const auto button = _scene.buttonRect().contains(e->position());
	if (button != _pressedButton) {
		return;
	} else if (button) {
		closeLayer();
	} else {
		tapped();
	}
}

void TalkLayer::leaveEventHook(QEvent *e) {
	setOver(false);
}

void TalkLayer::keyPressEvent(QKeyEvent *e) {
	const auto key = e->key();
	if (key != Qt::Key_Space
		&& key != Qt::Key_Return
		&& key != Qt::Key_Enter) {
		e->ignore();
	} else if (!e->isAutoRepeat()) {
		tapped();
	}
}

} // namespace

void ShowTalk(Controller controller) {
	controller->showLayer(
		std::make_unique<TalkLayer>(controller),
		Ui::LayerOption::KeepOther);
}

QString TalkTitle() {
	return Text(u"Говорить с ИИ"_q, u"Talk to the AI"_q);
}

} // namespace RealGram
