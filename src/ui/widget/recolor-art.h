// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef WIDGET_RECOLOR_ART_H
#define WIDGET_RECOLOR_ART_H
/*
 *
 * Authors:
 *   Fatma Omara <ftomara647@gmail.com>
 *
 * Copyright (C) 2025 authors
 *
 */
#include <giomm/liststore.h>
#include <glibmm/refptr.h>
#include <glibmm/ustring.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/scale.h>
#include <gtkmm/togglebutton.h>
#include <gtkmm/listview.h>
#include <gtkmm/gridview.h>
#include <gtkmm/notebook.h>
#include <gtkmm/signallistitemfactory.h>
#include <gtkmm/singleselection.h>
#include "ui/builder-utils.h"

#include "canvas.h"
#include "style-internal.h"
#include "style.h"
#include "ui/widget/paint-selector.h"
#include "ui/widget/ink-color-wheel.h"
#include "src/colors/color-set.h"
#include "src/object-colors.h"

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
class ListStore;
class Notebook;
} // namespace Gtk

class SPDesktop;

namespace Inkscape {
namespace UI {
namespace Tools {
class ToolBase;
}

namespace Widget {
class ColorNotebook;
class MultiMarkerColorPlate;


struct ColorItem : public Glib::Object
{
    uint32_t key;
    Color old_color = Color(0x00000000);
    Color new_color = Color(0x00000000);

    static Glib::RefPtr<ColorItem> create(uint32_t const& k, Color const& old_c, Color const& new_c)
    {
        auto item = Glib::make_refptr_for_instance<ColorItem>(new ColorItem());
        item->key = k;
        item->old_color = old_c;
        item->new_color = new_c;
        return item;
    }
};

class RecolorArt : public Gtk::Box
{
private:
    SPDesktop *_desktop = nullptr;
    Glib::RefPtr<Gtk::Builder> _builder = create_builder("widget-recolor.ui");
    Gtk::Notebook &_notebook;
    Gtk::Box &_color_wheel_page;
    PaintSelector *_paint_selector;
    std::shared_ptr<Colors::ColorSet> _solid_colors = std::make_shared<Colors::ColorSet>();
    sigc::connection _solid_color_changed ; 
    Gtk::Box &_color_list ;
    Gtk::Button &_reset;
    Gtk::CheckButton &_live_preview;
    Inkscape::UI::Widget::ColorNotebook *_color_picker_wdgt = nullptr ;
    Gtk::ListView *_list_view = nullptr;
    uint32_t _current_color_id;
    bool _is_preview = false;

    Glib::RefPtr<Gio::ListStore<ColorItem>> _color_model;
    Glib::RefPtr<Gtk::SignalListItemFactory> _color_factory;
    Glib::RefPtr<Gtk::SingleSelection> _selection_model;

    std::shared_ptr<ObjectColorSet> _manager = std::make_shared<ObjectColorSet>();;
    std::unique_ptr<ColorsExtractor> _extractor = std::make_unique<ColorsExtractor>(_manager);;

    MultiMarkerColorPlate *_color_wheel = nullptr;
    
    int colors_index=0;
    bool _is_updating = false;
    bool _is_wheel_page = false;

    void generateVisualList();
    void layoutColorPicker(std::shared_ptr<Colors::ColorSet> updated_color = nullptr);
    void colorButtons(Gtk::Box *button, Color color, bool is_original = false);

    // signals handelrs
    void onOriginalColorClicked(uint32_t color_id);
    void onColorPickerChanged(Color color=Color(0x00000000) , bool wheel = false);
    void onLivePreviewToggled();
    void lpChecked(Color color=Color(0x00000000) , bool wheel = false);
    void setUpTypeBox(Gtk::Box *box, Color color);
    void updateColorModel(std::vector<Colors::Color> new_colors = std::vector<Colors::Color>{});
    std::pair<Glib::RefPtr<ColorItem>,guint> findColorItemByKey(const uint32_t& key);

public:
    RecolorArt();
    ~RecolorArt();
    void performUpdate();
    bool isInPreviewMode() { return _is_preview; }
    void setDesktop(SPDesktop *desktop);
    void setPaintSelector(PaintSelector *ps);
    void onResetClicked();
};

} // namespace Widget
} // namespace UI
} // namespace Inkscape

#endif // WIDGET_RECOLOR_ART_H
