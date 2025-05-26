

#ifndef SEEN_DIALOGS_SP_RECOLOR_ART_H
#define SEEN_DIALOGS_SP_RECOLOR_ART_H

#include <gtkmm/box.h>

#include "canvas.h"
#include "style-internal.h"
#include "style.h"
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

struct ColorRef
{
    SPItem *item;
    std::string kind;
};

class RecolorArt : public Gtk::Box
{
private:
    SPDesktop *_desktop = nullptr;
    std::shared_ptr<Colors::ColorSet> _solid_colors;
    std::map<std::string, std::pair<std::vector<ColorRef>, std::optional<Color>>> _selected_colors;
    Inkscape::UI::Widget::ColorNotebook *_colorPickerWdgt = nullptr;
    Gtk::Box *_colorList = nullptr;

protected:
    Glib::RefPtr<Gtk::Builder> _builder;
    void _populateMap(Color color, SPItem *style, std::string kind);
    void _collectColors(std::vector<SPItem *> items);
    void _extractGradientStops(SPItem *item, std::string kind, bool isFill);
    void _extractItemColors(SPItem *item);
    void _extractItemStyle(SPItem *item);
    void _generateVisualList();
    void _layoutColorPicker();
    void _colorButtons(Gtk::Button *button, std::string color, std::string id);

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
