

#ifndef SEEN_DIALOGS_SP_RECOLOR_ART_H
#define SEEN_DIALOGS_SP_RECOLOR_ART_H

#include <gtkmm/box.h>

#include "ui/widget/paint-selector.h"

using namespace Inkscape::Colors;

namespace Inkscape::Colors {
class Color;
class ColorSet;
namespace Space {
class AnySpace;
}
} // namespace Inkscape::Colors

namespace Gtk {
class Widget;
class Builder;
} // namespace Gtk

class SPDesktop;

namespace Inkscape {
namespace UI {
namespace Tools {
class ToolBase;
}

namespace Widget {
class ColorNotebook;

class RecolorArt : public Gtk::Box
{
private:
    SPDesktop *_desktop = nullptr;
    std::shared_ptr<Colors::ColorSet> _solid_colors;
    Inkscape::UI::Widget::ColorNotebook *_colorPickerWdgt = nullptr;

protected:
    Glib::RefPtr<Gtk::Builder> _builder;
    void _layoutColorPicker();

public:
    RecolorArt();
    ~RecolorArt();

    void performUpdate();
    void setDesktop(SPDesktop *desktop);
};

} // namespace Widget
} // namespace UI
} // namespace Inkscape

#endif // SEEN_DIALOGS_SP_RECOLOR_ART_H
