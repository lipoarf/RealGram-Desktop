/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/realgram_edit_box.h"

#include "lang/lang_keys.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

namespace RealGram {

void EditBox(not_null<Ui::GenericBox*> box, EditBoxArgs &&args) {
	using Mode = Ui::InputField::Mode;

	box->setTitle(rpl::single(args.title));
	box->setWidth(st::boxWideWidth);
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		args.multiline ? st::settingsChatLinkField : st::defaultInputField,
		args.multiline ? Mode::MultiLine : Mode::SingleLine,
		rpl::single(args.placeholder),
		TextWithTags{ args.value }));
	if (args.limit) {
		field->setMaxLength(args.limit);
	}
	if (args.multiline) {
		field->setSubmitSettings(Ui::InputField::SubmitSettings::CtrlEnter);
		field->setMaxHeight(st::boxWideWidth);
	}
	const auto submit = [=, save = args.save] {
		const auto value = field->getLastText();
		const auto weak = base::make_weak(box);
		save(value);
		if (weak) {
			box->closeBox();
		}
	};
	field->submits() | rpl::on_next([=] { submit(); }, field->lifetime());
	box->setFocusCallback([=] { field->setFocusFast(); });
	box->addButton(tr::lng_settings_save(), submit);
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

} // namespace RealGram
