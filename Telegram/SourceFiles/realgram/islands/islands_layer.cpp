/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#include "realgram/islands/islands_layer.h"

#include "ui/layers/layer_widget.h"

namespace RealGram::Islands {
namespace {

constexpr auto kProperty = "realgram_see_through";

} // namespace

void MarkSeeThrough(not_null<Ui::LayerWidget*> layer) {
	layer->setProperty(kProperty, true);
}

bool SeeThrough(const Ui::LayerWidget *layer) {
	return layer && layer->property(kProperty).toBool();
}

} // namespace RealGram::Islands
