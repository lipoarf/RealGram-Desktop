/*
This file is part of RealGram Desktop, a fork of AyuGram Desktop.

For license and copyright information please follow this link:
https://github.com/lipoarf/RealGram-Desktop/blob/dev/LEGAL
*/
#pragma once

namespace Ui {
class LayerWidget;
class LayerManager;
} // namespace Ui

namespace RealGram::Islands {

// A layer is taken for a solid rectangle: nothing under it is painted, and what
// it leaves unpainted stays black. A layer that is seen through has to say so.
void MarkSeeThrough(not_null<Ui::LayerWidget*> layer);
[[nodiscard]] bool SeeThrough(const Ui::LayerWidget *layer);

} // namespace RealGram::Islands
