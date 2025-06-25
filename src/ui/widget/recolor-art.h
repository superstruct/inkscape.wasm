

#ifndef SEEN_DIALOGS_SP_RECOLOR_ART_H
#define SEEN_DIALOGS_SP_RECOLOR_ART_H

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>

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

struct ColorPair
{
    Color old_color;
    Color new_color;
};

class RecolorArt : public Gtk::Box
{
private:
    SPDesktop *_desktop = nullptr;
    std::shared_ptr<Colors::ColorSet> _solid_colors;
    std::map<std::string, std::pair<std::vector<ColorRef>, std::optional<ColorPair>>> _selected_colors;
    Inkscape::UI::Widget::ColorNotebook *_color_picker_wdgt = nullptr;
    Gtk::Box *_color_list = nullptr;
    // Gtk::Button *_apply = nullptr;
    Gtk::Button *_reset = nullptr;
    Gtk::CheckButton *_live_preview = nullptr;
    std::string _current_color_id;
    std::map<std::string, std::pair<Gtk::Button *, Gtk::Button *>> buttons; // color_id :  {original , recolored}
    bool _is_preview = false;
    // sigc::connection _color_changed_connection;

protected:
    Glib::RefPtr<Gtk::Builder> _builder;
    void _populateMap(Color color, SPItem *style, std::string kind);
    void _collectColors(std::vector<SPItem *> items);
    void _extractGradientStops(SPItem *item, std::string kind, bool isFill);
    void _extractItemColors(SPItem *item);
    void _extractItemStyle(SPItem *item);
    void _generateVisualList();
    void _layoutColorPicker(std::shared_ptr<Colors::ColorSet> updated_color = nullptr);
    void _colorButtons(Gtk::Button *button, std::string color);

    // signals handelrs
    void _onOriginalColorClicked(std::string color_id);
    void _onResetClicked();
    void _onColorPickerChanged();
    void _onLivePreviewToggled();
    void _lpChecked();
    void _revertToOriginalColors();
    void _convertToRecoloredColors();
    // void _onApplyButtonClicked();

public:
    RecolorArt();
    ~RecolorArt();
    void performUpdate();
    bool isInPreviewMode() { return _is_preview; }
    void setDesktop(SPDesktop *desktop);
};

} // namespace Widget
} // namespace UI
} // namespace Inkscape

#endif // SEEN_DIALOGS_SP_RECOLOR_ART_H
