/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_autopilot_box.h"

#include "base/unixtime.h"
#include "boxes/peer_list_box.h"
#include "boxes/peer_list_controllers.h"
#include "data/data_channel.h"
#include "data/data_peer.h"
#include "data/data_thread.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "realgram/ai/ai_autopilot.h"
#include "realgram/ai/ai_chat.h"
#include "realgram/realgram_edit_box.h"
#include "realgram/realgram_text.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"

namespace RealGram {
namespace {

using Ai::Autopilot;
using Ai::ChannelPlan;
using Ai::Post;

constexpr auto kTopicLimit = 4000;
constexpr auto kStyleLimit = 1000;
constexpr auto kPostLimit = 3500;
constexpr auto kSentShown = 10;

[[nodiscard]] rpl::producer<QString> Static(
		const QString &russian,
		const QString &english) {
	return rpl::single(Text(russian, english));
}

[[nodiscard]] rpl::producer<QString> PlanText(
		not_null<Autopilot*> autopilot,
		not_null<PeerData*> channel,
		Fn<QString(const ChannelPlan &)> text) {
	return rpl::single(rpl::empty) | rpl::then(
		autopilot->changes()
	) | rpl::map([=] {
		const auto plan = autopilot->plan(channel);
		return plan ? text(*plan) : QString();
	}) | rpl::distinct_until_changed();
}

[[nodiscard]] TextWithEntities PostText(const Post &post) {
	auto result = TextWithEntities{ Ai::PostDateText(post.date) };
	if (!post.options.isEmpty()) {
		result.append(Text(u" · опрос"_q, u" · poll"_q));
	} else if (!post.title.isEmpty()) {
		result.append(u" · "_q + post.title);
	}
	result.append(u"\n\n"_q).append(Ai::ParseMarkdown(post.text));
	for (const auto &option : post.options) {
		result.append(u"\n○ "_q + option);
	}
	return result;
}

void FillPosts(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		not_null<Autopilot*> autopilot,
		not_null<PeerData*> channel) {
	const auto plan = autopilot->plan(channel);
	if (!plan) {
		return;
	}
	const auto addButton = [=](const QString &text, Fn<void()> callback) {
		Settings::AddButtonWithIcon(
			container,
			rpl::single(text),
			st::settingsButtonNoIcon
		)->setClickedCallback([=] {
			crl::on_main(container, callback);
		});
	};
	const auto addText = [=](const Post &post) {
		const auto label = container->add(
			object_ptr<Ui::FlatLabel>(
				container,
				rpl::single(PostText(post)),
				st::boxLabel),
			st::boxRowPadding);
		label->setSelectable(true);
	};
	const auto drafts = plan->drafts();
	if (!drafts.empty()) {
		addButton(
			Text(u"Одобрить все (%1)"_q, u"Approve All (%1)"_q).arg(
				drafts.size()),
			[=] { autopilot->publishAll(channel); });
	}
	for (const auto &post : drafts) {
		const auto id = post.id;
		Ui::AddSkip(container);
		Ui::AddDivider(container);
		Ui::AddSkip(container);
		addText(post);
		Ui::AddSkip(container);
		if (post.date > base::unixtime::now() + 60) {
			addButton(
				Text(u"Одобрить на %1"_q, u"Approve for %1"_q).arg(
					Ai::PostDateText(post.date)),
				[=] { autopilot->publish(channel, id, false); });
		}
		addButton(
			Text(u"Опубликовать сейчас"_q, u"Publish Now"_q),
			[=] { autopilot->publish(channel, id, true); });
		addButton(Text(u"Изменить"_q, u"Edit"_q), [=] {
			controller->show(Box(EditBox, EditBoxArgs{
				.title = Text(u"Пост"_q, u"Post"_q),
				.value = post.text,
				.limit = kPostLimit,
				.multiline = true,
				.save = [=](const QString &value) {
					const auto trimmed = value.trimmed();
					if (trimmed.isEmpty()) {
						return;
					}
					autopilot->update(channel, [&](ChannelPlan &plan) {
						const auto i = ranges::find(
							plan.posts,
							id,
							&Post::id);
						if (i != end(plan.posts) && !i->sent) {
							i->text = trimmed;
						}
					});
				},
			}));
		});
		addButton(
			Text(u"Переписать по-другому"_q, u"Write It Another Way"_q),
			[=] { autopilot->rewrite(channel, id); });
		addButton(Text(u"Удалить"_q, u"Delete"_q), [=] {
			autopilot->update(channel, [&](ChannelPlan &plan) {
				const auto i = ranges::find(plan.posts, id, &Post::id);
				if (i != end(plan.posts) && !i->sent) {
					plan.posts.erase(i);
				}
			});
		});
	}

	auto sent = std::vector<Post>();
	for (const auto &post : plan->posts | ranges::views::reverse) {
		if (post.sent && int(sent.size()) < kSentShown) {
			sent.push_back(post);
		}
	}
	if (!sent.empty()) {
		Ui::AddSkip(container);
		Ui::AddDivider(container);
		Ui::AddSkip(container);
		Ui::AddSubsectionTitle(container, Static(
			u"Запланированы и вышли"_q,
			u"Scheduled and Published"_q));
	}
	for (const auto &post : sent) {
		addText(post);
		Ui::AddSkip(container);
	}
	if (drafts.empty() && sent.empty()) {
		container->add(
			object_ptr<Ui::FlatLabel>(
				container,
				Static(u"Постов пока нет."_q, u"No posts yet."_q),
				st::boxLabel),
			st::boxRowPadding);
	}
}

void PostsBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		not_null<Autopilot*> autopilot,
		not_null<PeerData*> channel) {
	box->setTitle(Static(u"Посты"_q, u"Posts"_q));
	box->setWidth(st::boxWideWidth);
	const auto content = box->verticalLayout();
	rpl::single(rpl::empty) | rpl::then(
		autopilot->changes()
	) | rpl::on_next([=] {
		content->clear();
		FillPosts(content, controller, autopilot, channel);
		content->resizeToWidth(st::boxWideWidth);
	}, box->lifetime());
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void ChooseBox(
		not_null<Window::SessionController*> controller,
		const QString &title,
		const std::vector<int> &values,
		const QString &suffix,
		int current,
		Fn<void(int)> chosen) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		auto options = std::vector<QString>();
		for (const auto value : values) {
			options.push_back(QString::number(value) + suffix);
		}
		const auto i = ranges::find(values, current);
		SingleChoiceBox(box, {
			.title = rpl::single(title),
			.options = options,
			.initialSelection = (i != end(values))
				? int(i - begin(values))
				: 0,
			.callback = [=](int index) { chosen(values[index]); },
		});
	}));
}

void ChannelBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		not_null<Autopilot*> autopilot,
		not_null<PeerData*> channel) {
	const auto plan = autopilot->plan(channel);
	if (!plan) {
		return;
	}
	box->setTitle(rpl::single(channel->name()));
	box->setWidth(st::boxWideWidth);
	const auto content = box->verticalLayout();
	const auto update = [=](Fn<void(ChannelPlan&)> change) {
		autopilot->update(channel, change);
	};
	const auto addToggle = [=](
			rpl::producer<QString> title,
			bool value,
			Fn<void(bool)> changed) {
		const auto button = Settings::AddButtonWithIcon(
			content,
			std::move(title),
			st::settingsButtonNoIcon);
		button->toggleOn(rpl::single(value));
		button->toggledChanges(
		) | rpl::on_next(changed, button->lifetime());
	};
	const auto addButton = [=](
			rpl::producer<QString> title,
			rpl::producer<QString> label,
			Fn<void()> callback) {
		Settings::AddButtonWithLabel(
			content,
			std::move(title),
			std::move(label),
			st::settingsButtonNoIcon
		)->setClickedCallback(callback);
	};

	addToggle(
		Static(u"Автопилот"_q, u"Autopilot"_q),
		plan->enabled,
		[=](bool value) {
			update([=](ChannelPlan &plan) { plan.enabled = value; });
			if (value) {
				autopilot->write(channel, true);
			}
		});
	addButton(
		Static(u"Написать посты на неделю"_q, u"Write the Week's Posts"_q),
		rpl::single(QString()),
		[=] { autopilot->write(channel, true); });
	addButton(
		Static(u"Посты"_q, u"Posts"_q),
		PlanText(autopilot, channel, [](const ChannelPlan &plan) {
			const auto count = plan.drafts().size();
			return count
				? Text(u"ждут вас: %1"_q, u"waiting: %1"_q).arg(count)
				: QString();
		}),
		[=] {
			controller->show(Box(PostsBox, controller, autopilot, channel));
		});
	Ui::AddSkip(content);
	Ui::AddDividerText(
		content,
		PlanText(autopilot, channel, [](const ChannelPlan &plan) {
			return plan.status.isEmpty()
				? Text(
					u"Расскажите ниже, о чём канал, и включите автопилот."_q,
					u"Say below what the channel is about and turn the "
						"autopilot on."_q)
				: (Text(u"Последнее: "_q, u"Last: "_q) + plan.status);
		}));
	Ui::AddSkip(content);

	const auto addText = [=](
			const QString &title,
			const QString &placeholder,
			int limit,
			QString ChannelPlan::*field) {
		addButton(
			rpl::single(title),
			PlanText(autopilot, channel, [=](const ChannelPlan &plan) {
				return (plan.*field).trimmed().isEmpty()
					? Text(u"не задано"_q, u"not set"_q)
					: Text(u"задано"_q, u"set"_q);
			}),
			[=] {
				const auto plan = autopilot->plan(channel);
				if (!plan) {
					return;
				}
				controller->show(Box(EditBox, EditBoxArgs{
					.title = title,
					.value = plan->*field,
					.placeholder = placeholder,
					.limit = limit,
					.multiline = true,
					.save = [=](const QString &value) {
						update([&](ChannelPlan &plan) {
							plan.*field = value;
						});
					},
				}));
			});
	};
	addText(
		Text(u"О чём канал"_q, u"What It Is About"_q),
		Text(
			u"О чём канал, для кого, какие факты использовать"_q,
			u"What it is about, for whom, which facts to use"_q),
		kTopicLimit,
		&ChannelPlan::topic);
	addText(
		Text(u"Стиль"_q, u"Style"_q),
		Text(
			u"Например: на «ты», коротко, с юмором"_q,
			u"For example: informal, short, with humour"_q),
		kStyleLimit,
		&ChannelPlan::style);
	addToggle(
		Static(u"Канал о RealGram"_q, u"About RealGram"_q),
		plan->aboutRealGram,
		[=](bool value) {
			update([=](ChannelPlan &plan) { plan.aboutRealGram = value; });
		});
	Ui::AddSkip(content);
	Ui::AddDividerText(content, Static(
		u"ИИ пишет только по фактам, которые вы дали, и ничего не "
			"выдумывает. Для канала о RealGram он сам знает, что нового в "
			"каждой версии."_q,
		u"The AI writes only from the facts you gave and makes nothing up. "
			"For a channel about RealGram it knows what is new in every "
			"version."_q));
	Ui::AddSkip(content);

	addButton(
		Static(u"Постов в неделю"_q, u"Posts a Week"_q),
		PlanText(autopilot, channel, [](const ChannelPlan &plan) {
			return QString::number(plan.postsPerWeek);
		}),
		[=] {
			if (const auto plan = autopilot->plan(channel)) {
				ChooseBox(
					controller,
					Text(u"Постов в неделю"_q, u"Posts a Week"_q),
					{ 2, 3, 5, 7, 14 },
					QString(),
					plan->postsPerWeek,
					[=](int value) {
						update([=](ChannelPlan &plan) {
							plan.postsPerWeek = value;
						});
					});
			}
		});
	addButton(
		Static(u"Время"_q, u"Time"_q),
		PlanText(autopilot, channel, [](const ChannelPlan &plan) {
			return QString::number(plan.hour) + u":00"_q;
		}),
		[=] {
			if (const auto plan = autopilot->plan(channel)) {
				ChooseBox(
					controller,
					Text(u"Когда выходят посты"_q, u"When Posts Go Out"_q),
					{ 9, 12, 15, 18, 20, 21 },
					u":00"_q,
					plan->hour,
					[=](int value) {
						update([=](ChannelPlan &plan) { plan.hour = value; });
					});
			}
		});
	addToggle(
		Static(u"Карточка с заголовком"_q, u"Picture with a Headline"_q),
		plan->makesCards,
		[=](bool value) {
			update([=](ChannelPlan &plan) { plan.makesCards = value; });
		});
	addToggle(
		Static(u"Опросы"_q, u"Polls"_q),
		plan->makesPolls,
		[=](bool value) {
			update([=](ChannelPlan &plan) { plan.makesPolls = value; });
		});
	addToggle(
		Static(
			u"Публиковать без моего одобрения"_q,
			u"Publish Without Asking Me"_q),
		plan->publishesItself,
		[=](bool value) {
			update([=](ChannelPlan &plan) { plan.publishesItself = value; });
			if (value) {
				controller->show(Ui::MakeInformBox(Text(
					u"Посты будут выходить в канале без вашей проверки. ИИ "
						"пишет только по фактам, которые вы дали, но может "
						"ошибиться."_q,
					u"Posts will go out in the channel without your look at "
						"them. The AI writes only from the facts you gave, "
						"but it can be wrong."_q)));
			}
		});
	Ui::AddSkip(content);
	Ui::AddDividerText(content, Static(
		u"Одобренные посты уходят в отложенные сообщения канала, там их "
			"можно изменить или отменить. Telegram публикует их сам, даже "
			"если компьютер выключен."_q,
		u"Approved posts go into the channel's scheduled messages, where you "
			"can change or cancel them. Telegram publishes them by itself, "
			"even with the computer off."_q));
	Ui::AddSkip(content);
	Settings::AddButtonWithIcon(
		content,
		Static(
			u"Убрать канал из автопилота"_q,
			u"Remove the Channel from the Autopilot"_q),
		st::settingsAttentionButton
	)->setClickedCallback([=] {
		const auto weak = base::make_weak(box);
		controller->show(Ui::MakeConfirmBox({
			.text = Text(
				u"Убрать канал из автопилота? Посты, которые ещё не "
					"одобрены, удалятся, а запланированные останутся в "
					"канале."_q,
				u"Remove the channel from the autopilot? Posts that are not "
					"approved yet are deleted, scheduled ones stay in the "
					"channel."_q),
			.confirmed = [=](Fn<void()> close) {
				autopilot->remove(channel);
				close();
				if (const auto strong = weak.get()) {
					strong->closeBox();
				}
			},
			.confirmText = Text(u"Убрать"_q, u"Remove"_q),
			.confirmStyle = &st::attentionBoxButton,
		}));
	});
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

void ChooseChannel(
		not_null<Window::SessionController*> controller,
		not_null<Autopilot*> autopilot) {
	const auto weak = std::make_shared<base::weak_qptr<PeerListBox>>();
	auto chosen = [=](not_null<Data::Thread*> thread) {
		const auto channel = thread->peer();
		autopilot->add(channel);
		if (const auto strong = weak->get()) {
			strong->closeBox();
		}
		controller->show(Box(ChannelBox, controller, autopilot, channel));
	};
	auto filter = [](not_null<Data::Thread*> thread) {
		const auto channel = thread->peer()->asBroadcast();
		return channel && channel->canPostMessages();
	};
	auto init = [](not_null<PeerListBox*> box) {
		box->setTitle(Static(u"Ваш канал"_q, u"Your Channel"_q));
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	};
	auto list = std::make_unique<ChooseRecipientBoxController>(
		&controller->session(),
		std::move(chosen),
		std::move(filter));
	auto box = Box<PeerListBox>(std::move(list), std::move(init));
	*weak = box.data();
	controller->show(std::move(box));
}

} // namespace

void AutopilotBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	box->setTitle(Static(u"Автопилот канала"_q, u"Channel Autopilot"_q));
	box->setWidth(st::boxWideWidth);
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	const auto found = Autopilot::For(&controller->session());
	if (!found) {
		return;
	}
	const auto autopilot = not_null<Autopilot*>(found);
	const auto list = box->verticalLayout()->add(
		object_ptr<Ui::VerticalLayout>(box->verticalLayout()));
	rpl::single(rpl::empty) | rpl::then(
		autopilot->changes()
	) | rpl::on_next([=] {
		list->clear();
		for (const auto &channel : autopilot->channels()) {
			const auto plan = autopilot->plan(channel);
			const auto drafts = plan->drafts().size();
			Settings::AddButtonWithLabel(
				list,
				rpl::single(channel->name()),
				rpl::single(drafts
					? Text(u"ждут вас: %1"_q, u"waiting: %1"_q).arg(drafts)
					: plan->enabled
					? Text(u"работает"_q, u"on"_q)
					: Text(u"выключен"_q, u"off"_q)),
				st::settingsButtonNoIcon
			)->setClickedCallback([=] {
				controller->show(
					Box(ChannelBox, controller, autopilot, channel));
			});
		}
		list->resizeToWidth(st::boxWideWidth);
	}, box->lifetime());
	Settings::AddButtonWithIcon(
		box->verticalLayout(),
		Static(u"Добавить канал"_q, u"Add a Channel"_q),
		st::settingsButtonNoIcon
	)->setClickedCallback([=] { ChooseChannel(controller, autopilot); });
	Ui::AddSkip(box->verticalLayout());
	Ui::AddDividerText(box->verticalLayout(), Static(
		u"ИИ ведёт канал за вас: придумывает и пишет посты на неделю вперёд, "
			"рисует к ним карточки и ставит в отложенные. Новые посты он "
			"пишет, пока RealGram запущен."_q,
		u"The AI runs a channel for you: it thinks up and writes posts for "
			"the week ahead, makes their pictures and schedules them. It "
			"writes new posts while RealGram is running."_q));
}

} // namespace RealGram
