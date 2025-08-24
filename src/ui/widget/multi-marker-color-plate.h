// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WIDGET_MULTI_MARKER_COLOR_PLATE_H
#define WIDGET_MULTI_MARKER_COLOR_PLATE_H

#include <giomm/liststore.h>
#include <glibmm/refptr.h>
#include <glibmm/ustring.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/gridview.h>
#include <gtkmm/listview.h>
#include <gtkmm/notebook.h>
#include <gtkmm/scale.h>
#include <gtkmm/signallistitemfactory.h>
#include <gtkmm/singleselection.h>
#include <gtkmm/stack.h>
#include <gtkmm/stackswitcher.h>
#include <gtkmm/togglebutton.h>

#include "canvas.h"
#include "src/colors/color-set.h"
#include "src/colors/manager.h"
#include "style-internal.h"
#include "style.h"
#include "ui/builder-utils.h"
#include "ui/widget/color-page.h"
#include "ui/widget/color-preview.h"
#include "ui/widget/icon-combobox.h"
#include "ui/widget/ink-color-wheel.h"
#include "ui/widget/paint-selector.h"
#include "ui/widget/recolor-art.h"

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
} // namespace Gtk

class SPDesktop;

namespace Inkscape {
namespace UI {
namespace Tools {
class ToolBase;
}

namespace Widget {

class MultiMarkerColorPlate : public Gtk::Box
{
public:
    MultiMarkerColorPlate(std::shared_ptr<Colors::ColorSet> colors);
    ~MultiMarkerColorPlate();
    void setColor(std::vector<Color> &colors) { _color_wheel->setColor(colors); }
    void setLightness(double value)
    {
        _color_wheel->setLightness(value);
        _lightness_bar.set_value(value);
    }

    void setSaturation(double value)
    {
        _color_wheel->setSaturation(value);
        _saturation_bar.set_value(value);
    }
    void setRecolorWidget(RecolorArt *ra) { _ra = ra; }
    Colors::Color getColor() { return _color_wheel->getColor(); }
    std::vector<Color> getColors() { return _color_wheel->getColors(); }
    bool getHueLock() { return _color_wheel->getHueLock(); }
    void toggleHueLock(bool locked) { _color_wheel->toggleHueLock(locked); _hue_lock.set_active(locked);}
    int getActiveIndex() { return _color_wheel->getActiveIndex(); }
    void setActiveIndex(int index) { _color_wheel->setActiveIndex(index); }
    int getHoverIndex() { return _color_wheel->getHoverIndex(); }
    // bool isLightnessChanged(){return _color_wheel->isLightnessChanged();}
    sigc::connection connect_color_hovered(sigc::slot<void()> slot)
    {
        return _color_wheel->connect_color_hovered(slot);
    }
    sigc::connection connect_color_changed(sigc::slot<void()> slot)
    {
        return _color_wheel->connect_color_changed(slot);
    }
    void changeColor(int index, Color color)
    {
        _color_wheel->changeColor(index, color);
        _color_wheel_preview->setRgba32(color.toRGBA());
        _specific_colors->set(color);
    }

private:
    MultiMarkerWheel *_color_wheel = nullptr;
    Gtk::Image*_lightness_icon = Gtk::make_managed<Gtk::Image>();
    // Gtk::Label *_lightness_label = Gtk::make_managed<Gtk::Label>("Lightness : ");
    Gtk::Box *_lightness_box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
    Glib::RefPtr<Gtk::Adjustment> adjustment = Gtk::Adjustment::create(100.0, 0.0, 100.0, 1.0, 10.0);
    Gtk::Scale &_lightness_bar;

    Gtk::Image*_saturation_icon = Gtk::make_managed<Gtk::Image>();
    Gtk::Box *_saturation_box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
    Glib::RefPtr<Gtk::Adjustment> _saturation_adjustment = Gtk::Adjustment::create(100.0, 0.0, 100.0, 1.0, 10.0);
    Gtk::Scale &_saturation_bar;

    Gtk::ToggleButton &_hue_lock;
    ColorPreview *_color_wheel_preview = nullptr;
    Manager *manager = &Manager::get();
    Gtk::Grid *_grid = nullptr;
    std::shared_ptr<Colors::ColorSet> _specific_colors;
    std::vector<std::unique_ptr<ColorPageChannel>> _channels;
    Gtk::Image *_hue_lock_image = nullptr;
    IconComboBox *_spaces_combo = nullptr;
    Gtk::Stack *_spaces_stack = nullptr;
    Gtk::StackSwitcher *_switcher = nullptr;
    RecolorArt* _ra = nullptr; 
    Gtk::Button* _reset = nullptr;
    std::map<int, std::pair<std::string, std::shared_ptr<Colors::ColorSet>>> _color_sets;
    sigc::connection _specific_colors_changed ; 
    void _addPageForSpace(std::shared_ptr<Colors::Space::AnySpace> space, int page_num);
    void _createSlidersForSpace(std::shared_ptr<Colors::Space::AnySpace> space,
                                std::shared_ptr<Colors::ColorSet> &colors, int index);
};

} // namespace Widget
} // namespace UI
} // namespace Inkscape

#endif // WIDGET_MULTI_MARKER_COLOR_PLATE_H
