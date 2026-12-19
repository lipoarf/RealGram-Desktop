/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_ai_settings.h"

#include "ayu/ui/settings/settings_main.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_auto_reply.h"
#include "realgram/ai/ai_client.h"
#include "realgram/ai/ai_config.h"
#include "realgram/ai/ai_memory.h"
#include "realgram/ai/ai_panel.h"
#include "realgram/realgram_autopilot_box.h"
#include "realgram/realgram_edit_box.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_updates.h"
#include "settings/sections/settings_dictation.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {
namespace {

using namespace Builder;
using RealGram::Text;

constexpr auto kPersonaLimit = 2000;

[[nodiscard]] rpl::producer<QString> Static(
		const QString &russian,
		const QString &english) {
	return rpl::single(Text(russian, english));
}

[[nodiscard]] rpl::producer<QString> ConfigText(
		Fn<QString(const RealGram::Ai::Config &)> text) {
	return rpl::single(rpl::empty) | rpl::then(
		RealGram::Ai::ConfigChanges()
	) | rpl::map([=] {
		return text(RealGram::Ai::CurrentConfig());
	});
}

[[nodiscard]] QString ContextText(int count) {
	return (count == RealGram::Ai::kUnlimitedContext)
		? Text(u"Вся переписка"_q, u"The whole chat"_q)
		: Text(u"%1 сообщений"_q, u"%1 messages"_q).arg(count);
}

[[nodiscard]] QString MaskedKey(const QString &key) {
	return key.isEmpty()
		? Text(u"не задан"_q, u"not set"_q)
		: (u"••••"_q + key.right(4));
}

void AddToggle(
		SectionBuilder &builder,
		const QString &id,
		rpl::producer<QString> title,
		bool value,
		Fn<void(bool)> changed) {
	const auto button = builder.addButton({
		.id = id,
		.title = std::move(title),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(value),
	});
	if (button) {
		button->toggledChanges(
		) | rpl::on_next(changed, button->lifetime());
	}
}

void BuildConnection(SectionBuilder &builder) {
	const auto controller = builder.controller();
	const auto edit = [=](RealGram::EditBoxArgs &&args) {
		controller->show(Box(RealGram::EditBox, std::move(args)));
	};
	builder.addSubsectionTitle(Static(u"Подключение"_q, u"Connection"_q));
	builder.addButton({
		.id = u"realgram/ai/endpoint"_q,
		.title = Static(u"Адрес"_q, u"Address"_q),
		.st = &st::settingsButtonNoIcon,
		.label = ConfigText([](const RealGram::Ai::Config &config) {
			return config.endpoint;
		}),
		.onClick = [=] {
			edit({
				.title = Text(u"Адрес сервиса"_q, u"The service's address"_q),
				.value = RealGram::Ai::CurrentConfig().endpoint,
				.placeholder = RealGram::Ai::DefaultEndpoint(),
				.save = [](const QString &value) {
					RealGram::Ai::UpdateConfig([&](auto &config) {
						config.endpoint = value.trimmed().isEmpty()
							? RealGram::Ai::DefaultEndpoint()
							: value.trimmed();
					});
				},
			});
		},
	});
	builder.addButton({
		.id = u"realgram/ai/model"_q,
		.title = Static(u"Модель"_q, u"Model"_q),
		.st = &st::settingsButtonNoIcon,
		.label = ConfigText([](const RealGram::Ai::Config &config) {
			return config.model;
		}),
		.onClick = [=] {
			edit({
				.title = Text(u"Модель"_q, u"Model"_q),
				.value = RealGram::Ai::CurrentConfig().model,
				.placeholder = RealGram::Ai::DefaultModel(),
				.save = [](const QString &value) {
					RealGram::Ai::UpdateConfig([&](auto &config) {
						config.model = value.trimmed().isEmpty()
							? RealGram::Ai::DefaultModel()
							: value.trimmed();
					});
				},
			});
		},
	});
	builder.addButton({
		.id = u"realgram/ai/key"_q,
		.title = Static(u"Ключ"_q, u"Key"_q),
		.st = &st::settingsButtonNoIcon,
		.label = ConfigText([](const RealGram::Ai::Config &config) {
			return MaskedKey(config.key);
		}),
		.onClick = [=] {
			edit({
				.title = Text(u"Ключ API"_q, u"API key"_q),
				.placeholder = u"sk-…"_q,
				.save = [](const QString &value) {
					if (!value.trimmed().isEmpty()) {
						RealGram::Ai::UpdateConfig([&](auto &config) {
							config.key = value.trimmed();
						});
					}
				},
			});
		},
	});
	builder.addButton({
		.id = u"realgram/ai/test"_q,
		.title = Static(u"Проверить подключение"_q, u"Test Connection"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [=] {
			using namespace RealGram::Ai;
			controller->showToast(Text(u"Проверяю…"_q, u"Checking…"_q));
			const auto request
				= controller->lifetime().make_state<std::unique_ptr<Request>>();
			*request = std::make_unique<Request>(
				CurrentConfig(),
				Request::Args{
					.turns = { Turn{
						.role = Role::User,
						.content = u"Reply with one word: OK"_q,
					} },
					.maxTokens = 1000,
					.done = [=](Answer answer) {
						controller->show(Ui::MakeInformBox(
							answer.error.isEmpty()
								? (Text(
									u"Работает. Ответ модели: "_q,
									u"It works. The model said: "_q)
									+ answer.turn.content)
								: answer.error));
					},
				});
		},
	});
	builder.addSkip();
	builder.addDividerText(Static(
		u"Подойдёт любой сервис с API как у OpenAI. Ключ хранится только на "
			"этом компьютере, в папке tdata рядом с программой."_q,
		u"Any service with an OpenAI-style API will do. The key stays on this "
			"computer, in the tdata folder next to the program."_q));
	builder.addSkip();
}

void BuildBehaviour(SectionBuilder &builder) {
	using namespace RealGram::Ai;

	const auto controller = builder.controller();
	builder.addSubsectionTitle(Static(u"Поведение"_q, u"Behaviour"_q));
	AddToggle(
		builder,
		u"realgram/ai/confirm"_q,
		Static(u"Спрашивать перед отправкой"_q, u"Ask Before Sending"_q),
		CurrentConfig().confirmBeforeSending,
		[](bool value) {
			UpdateConfig([&](Config &config) {
				config.confirmBeforeSending = value;
			});
		});
	AddToggle(
		builder,
		u"realgram/ai/signature"_q,
		Static(
			u"Подпись «ответ ИИ» в автоответах"_q,
			u"Sign Auto-Replies as AI"_q),
		CurrentConfig().autoReplySignature,
		[](bool value) {
			UpdateConfig([&](Config &config) {
				config.autoReplySignature = value;
			});
		});
	builder.addButton({
		.id = u"realgram/ai/context"_q,
		.title = Static(
			u"Сколько ИИ читает сразу"_q,
			u"How Much the AI Reads at Once"_q),
		.st = &st::settingsButtonNoIcon,
		.label = ConfigText([](const Config &config) {
			return ContextText(config.contextMessages);
		}),
		.onClick = [=] {
			controller->show(Box([=](not_null<Ui::GenericBox*> box) {
				auto options = std::vector<QString>();
				for (const auto count : ContextChoices()) {
					options.push_back(ContextText(count));
				}
				const auto i = ranges::find(
					ContextChoices(),
					CurrentConfig().contextMessages);
				SingleChoiceBox(box, {
					.title = Static(
						u"Сколько ИИ читает сразу"_q,
						u"How much the AI reads at once"_q),
					.options = options,
					.initialSelection = int(i - begin(ContextChoices())),
					.callback = [=](int index) {
						UpdateConfig([&](Config &config) {
							config.contextMessages = ContextChoices()[index];
						});
					},
				});
			}));
		},
	});
	builder.addButton({
		.id = u"realgram/ai/instructions"_q,
		.title = Static(u"Ваши инструкции для ИИ"_q, u"Your Instructions"_q),
		.st = &st::settingsButtonNoIcon,
		.label = ConfigText([](const Config &config) {
			return config.persona.trimmed().isEmpty()
				? Text(u"нет"_q, u"none"_q)
				: Text(u"есть"_q, u"set"_q);
		}),
		.onClick = [=] {
			controller->show(Box(RealGram::EditBox, RealGram::EditBoxArgs{
				.title = Text(u"Ваши инструкции"_q, u"Your Instructions"_q),
				.value = CurrentConfig().persona,
				.placeholder = Text(
					u"Например: пиши коротко, без смайликов, на «ты»"_q,
					u"For example: write briefly, informally, no emoji"_q),
				.limit = kPersonaLimit,
				.multiline = true,
				.save = [](const QString &value) {
					UpdateConfig([&](Config &config) {
						config.persona = value;
					});
				},
			}));
		},
	});
	if (!RealGram::Updates::RemoteRules().isEmpty()) {
		AddToggle(
			builder,
			u"realgram/ai/remote_rules"_q,
			Static(
				u"Улучшения правил ИИ из интернета"_q,
				u"AI Rule Fixes from the Internet"_q),
			RealGram::Updates::UsesRemoteRules(),
			[](bool value) { RealGram::Updates::SetUsesRemoteRules(value); });
	}
	builder.addSkip();
	builder.addDividerText(Static(
		u"Остальную переписку ИИ находит сам: читает историю дальше назад и "
			"ищет по словам, людям и датам. Чем больше он читает сразу, тем "
			"дольше первый ответ."_q,
		u"The rest of a chat the AI looks up itself: it reads further back "
			"and searches by words, people and dates. Reading more at once "
			"means a slower first answer."_q));
	builder.addSkip();
}

void BuildMemory(SectionBuilder &builder) {
	using namespace RealGram::Ai;

	const auto controller = builder.controller();
	const auto session = builder.session();
	builder.addSubsectionTitle(Static(
		u"Память и голосовые"_q,
		u"Memory and Voice"_q));
	const auto clear = builder.addButton({
		.id = u"realgram/ai/memory"_q,
		.title = Static(u"Очистить память ИИ"_q, u"Clear the AI's Memory"_q),
		.st = &st::settingsButtonNoIcon,
		.label = rpl::single(QString::number(Memory::Count(session))),
	});
	if (clear) {
		clear->setClickedCallback([=] {
			controller->show(Ui::MakeConfirmBox({
				.text = Text(
					u"Удалить все заметки и описания чатов, которые ИИ "
						"запомнил? Вернуть их нельзя."_q,
					u"Delete every note and chat description the AI has "
						"kept? This cannot be undone."_q),
				.confirmed = [=](Fn<void()> close) {
					Memory::ClearAll(session);
					close();
				},
				.confirmText = tr::lng_box_delete(),
				.confirmStyle = &st::attentionBoxButton,
			}));
		});
	}
	builder.addButton({
		.id = u"realgram/ai/speech"_q,
		.title = Static(
			u"Распознавание голосовых"_q,
			u"Voice Recognition"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [=] {
			controller->show(Box(DictationBox, controller->uiShow()));
		},
	});
	builder.addSkip();
	builder.addDividerText(Static(
		u"Скажите ассистенту «запомни, что…», и он будет учитывать это во "
			"всех ответах. Описание каждого чата он ведёт сам. Голосовые ИИ "
			"слушает через распознавание на этом компьютере; для него нужна "
			"модель речи, она скачивается в «Распознавании голосовых»."_q,
		u"Tell the assistant \"remember that…\" and it keeps it in mind in "
			"every answer. It describes every chat by itself. It listens to "
			"voice messages with the recognition on this computer, which "
			"needs a speech model from \"Voice Recognition\"."_q));
	builder.addSkip();
}

void BuildAutomation(SectionBuilder &builder) {
	using namespace RealGram::Ai;

	const auto controller = builder.controller();
	const auto session = builder.session();
	builder.addSubsectionTitle(Static(u"Автоматика"_q, u"Automation"_q));
	builder.addButton({
		.id = u"realgram/ai/auto_reply"_q,
		.title = Static(
			u"Выключить автоответ везде"_q,
			u"Turn Auto-Reply Off Everywhere"_q),
		.st = &st::settingsButtonNoIcon,
		.label = rpl::single(rpl::empty) | rpl::then(
			AutoReplyChanges()
		) | rpl::map([=] {
			return Text(u"чатов: %1"_q, u"chats: %1"_q).arg(
				AutoReplyCount(session));
		}),
		.onClick = [=] { DisableAllAutoReplies(session); },
	});
	builder.addButton({
		.id = u"realgram/ai/autopilot"_q,
		.title = Static(u"Автопилот канала"_q, u"Channel Autopilot"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [=] {
			controller->show(Box(RealGram::AutopilotBox, controller));
		},
	});
	builder.addSkip();
	const auto status = AutoReply::LastStatus(session);
	builder.addDividerText(rpl::single(Text(
		u"Автоответ включается для личного чата: меню чата или попросите "
			"ассистента. Он отвечает, пока RealGram запущен. Если спрашивают, "
			"не бот ли это, он молчит и зовёт вас."_q,
		u"Auto-reply is turned on per private chat: the chat's menu, or ask "
			"the assistant. It answers while RealGram is running. Asked "
			"whether it is a bot, it stays silent and calls you."_q)
		+ (status.isEmpty()
			? QString()
			: (u"\n\n"_q
				+ Text(u"Последнее: "_q, u"Last: "_q)
				+ status))));
}

const auto kMeta = BuildHelper({
	.id = RealGramAi::Id(),
	.parentId = AyuMain::Id(),
	.title = u"RealGram AI"_q,
	.icon = &st::menuIconBot,
}, [](SectionBuilder &builder) {
	const auto session = builder.session();
	builder.addSkip();
	builder.addButton({
		.id = u"realgram/ai/assistant"_q,
		.title = Static(u"Открыть ИИ-ассистента"_q, u"Open AI Assistant"_q),
		.icon = { &st::menuIconBot },
		.onClick = [=] { RealGram::Ai::ShowAssistant(session); },
	});
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	BuildConnection(builder);
	BuildBehaviour(builder);
	BuildMemory(builder);
	BuildAutomation(builder);
});

} // namespace

rpl::producer<QString> RealGramAi::title() {
	return Static(u"ИИ RealGram"_q, u"RealGram AI"_q);
}

RealGramAi::RealGramAi(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void RealGramAi::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

} // namespace Settings
