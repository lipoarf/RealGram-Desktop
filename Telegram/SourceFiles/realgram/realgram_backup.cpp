/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_backup.h"

#include "ayu/ayu_settings.h"
#include "core/application.h"
#include "core/file_utilities.h"
#include "lang/lang_keys.h"
#include "realgram/realgram_icons.h"
#include "realgram/realgram_storage.h"
#include "realgram/realgram_text.h"
#include "realgram/realgram_ui.h"
#include "settings.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QDate>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace RealGram {
namespace Backup {
namespace {

constexpr auto kMaxSize = 50 * 1024 * 1024;

const auto kFormat = u"RealGram for Windows backup"_q;
const auto kConfigKey = u"ai.config"_q;

[[nodiscard]] QString SettingsPath() {
	return cWorkingDir() + u"tdata/ayu_settings.json"_q;
}

// Not the talks with the assistant, not what other people wrote or said, not
// what belongs to this copy of the program only.
[[nodiscard]] bool IsKept(const QString &key) {
	static const auto kSkipped = QStringList{
		u"ai.chat"_q,
		u"ai.heard."_q,
		u"ai.journal."_q,
		u"ai.replies."_q,
		u"ai.card."_q,
		u"ai.watchdog.hits."_q,
		u"recap."_q,
		u"storage.clearedAt."_q,
		u"updates."_q,
	};
	return ranges::none_of(kSkipped, [&](const QString &prefix) {
		return key.startsWith(prefix);
	});
}

[[nodiscard]] QJsonObject WithoutSecrets(QJsonObject config) {
	config.remove(u"key"_q);
	config.remove(u"endpoint"_q);
	return config;
}

} // namespace

QByteArray Make() {
	auto values = QJsonObject();
	for (const auto &key : Storage::Keys(QString())) {
		if (IsKept(key)) {
			const auto value = Storage::Read(key);
			values.insert(key, (key == kConfigKey)
				? QJsonValue(WithoutSecrets(value.toObject()))
				: value);
		}
	}
	auto settings = QJsonObject();
	AyuSettings::save();
	auto file = QFile(SettingsPath());
	if (file.open(QIODevice::ReadOnly)) {
		settings = QJsonDocument::fromJson(file.readAll()).object();
	}
	return QJsonDocument(QJsonObject{
		{ u"format"_q, kFormat },
		{ u"version"_q, 1 },
		{ u"values"_q, values },
		{ u"settings"_q, settings },
	}).toJson(QJsonDocument::Indented);
}

bool Restore(const QByteArray &bytes) {
	const auto data = QJsonDocument::fromJson(bytes).object();
	if (data.value(u"format"_q).toString() != kFormat) {
		return false;
	}
	const auto values = data.value(u"values"_q).toObject();
	const auto config = Storage::Read(kConfigKey).toObject();
	for (const auto &key : Storage::Keys(QString())) {
		if (IsKept(key) && !values.contains(key)) {
			Storage::Remove(key);
		}
	}
	for (auto i = values.begin(); i != values.end(); ++i) {
		if (!IsKept(i.key())) {
			continue;
		} else if (i.key() != kConfigKey) {
			Storage::Write(i.key(), i.value());
			continue;
		}
		auto updated = WithoutSecrets(i.value().toObject());
		for (const auto &field : { u"key"_q, u"endpoint"_q }) {
			if (config.contains(field)) {
				updated.insert(field, config.value(field));
			}
		}
		Storage::Write(kConfigKey, updated);
	}
	const auto settings = data.value(u"settings"_q).toObject();
	if (!settings.isEmpty()) {
		auto file = QSaveFile(SettingsPath());
		if (file.open(QIODevice::WriteOnly)) {
			file.write(QJsonDocument(settings).toJson());
			if (file.commit()) {
				AyuSettings::load();
			}
		}
	}
	return true;
}

} // namespace Backup

namespace {

using Controller = not_null<Window::SessionController*>;

void Save(Controller controller, QPointer<QWidget> parent) {
	const auto name = u"RealGram-%1.json"_q.arg(
		QDate::currentDate().toString(Qt::ISODate));
	const auto write = [=](QString &&path) {
		if (path.isEmpty()) {
			return;
		}
		const auto bytes = Backup::Make();
		auto file = QSaveFile(path);
		const auto saved = file.open(QIODevice::WriteOnly)
			&& (file.write(bytes) == bytes.size())
			&& file.commit();
		controller->showToast(saved
			? Text(u"Копия сохранена."_q, u"The backup is saved."_q)
			: Text(
				u"Не получилось записать файл."_q,
				u"Could not write the file."_q));
	};
	FileDialog::GetWritePath(
		parent,
		Text(u"Сохранить копию"_q, u"Save the Backup"_q),
		u"JSON (*.json)"_q,
		name,
		crl::guard(controller, write));
}

void Open(Controller controller, QPointer<QWidget> parent) {
	const auto read = [=](FileDialog::OpenResult &&result) {
		auto bytes = result.remoteContent;
		if (!result.paths.isEmpty()) {
			auto file = QFile(result.paths.front());
			if (file.size() <= Backup::kMaxSize
				&& file.open(QIODevice::ReadOnly)) {
				bytes = file.readAll();
			}
		}
		if (!Backup::Restore(bytes)) {
			controller->show(Ui::MakeInformBox(Text(
				u"Это не копия RealGram."_q,
				u"This is not a RealGram backup."_q)));
			return;
		}
		controller->show(Ui::MakeConfirmBox({
			.text = Text(
				u"Восстановлено. Чтобы всё применилось, RealGram нужно "
					"перезапустить. Ключ ИИ остался прежним."_q,
				u"Restored. RealGram has to restart for all of it to apply. "
					"The AI key stayed as it was."_q),
			.confirmed = [] { Core::Restart(); },
			.confirmText = Text(u"Перезапустить"_q, u"Restart"_q),
		}));
	};
	FileDialog::GetOpenPath(
		parent,
		Text(u"Выберите копию RealGram"_q, u"Choose a RealGram Backup"_q),
		u"JSON (*.json)"_q,
		crl::guard(controller, read));
}

} // namespace

void BackupBox(not_null<Ui::GenericBox*> box, Controller controller) {
	box->setTitle(TextValue(u"Резервная копия"_q, u"Backup"_q));
	box->setWidth(st::boxWideWidth);
	const auto container = box->verticalLayout();
	AddHero(container, Colors::Blue(), st::menuIconExport, Text(
		u"Настройки и память ИИ одним файлом."_q,
		u"Settings and the AI's memory in one file."_q));
	const auto parent = QPointer<QWidget>(box.get());
	AddIconRow(
		container,
		st::menuIconDownload,
		Text(u"Сохранить в файл"_q, u"Save to a File"_q),
		[=] { Save(controller, parent); });
	AddIconRow(
		container,
		st::menuIconRestore,
		Text(u"Восстановить из файла"_q, u"Restore from a File"_q),
		[=] {
			ShowConfirm(controller, Text(
				u"Нынешние настройки RealGram и память ИИ заменятся теми, что "
					"в файле. Вместе с ними вернутся включённые автоответы и "
					"автопилот. Берите только свой файл."_q,
				u"RealGram's present settings and the AI's memory will be "
					"replaced by the file's. The auto-replies and the "
					"autopilot that were on come back with them. Use only "
					"your own file."_q),
				Text(u"Выбрать файл"_q, u"Choose a File"_q),
				[=] { Open(controller, parent); });
		});
	AddFooter(container, Text(
		u"В файле: настройки RealGram, память ИИ и ваши инструкции, чаты с "
			"автоответом и переводом, автопилот. Пригодится при переезде на "
			"другой компьютер.\n\nНет в файле: ключа и адреса ИИ, разговоров "
			"с ассистентом, удалённых сообщений и правок.\n\nВ памяти ИИ есть "
			"личное: не отправляйте файл посторонним."_q,
		u"In the file: RealGram's settings, the AI's memory and your "
			"instructions, the chats with auto-reply and translation, the "
			"autopilot. Handy when you move to another computer.\n\nNot in "
			"it: the AI's key and address, talks with the assistant, deleted "
			"messages and edits.\n\nThe AI's memory is personal: do not send "
			"the file to strangers."_q));
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace RealGram
