// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef SEEN_DIALOGS_SP_RECOLOR_ART_H
#define SEEN_DIALOGS_SP_RECOLOR_ART_H

#include <giomm/liststore.h>
#include <glibmm/refptr.h>
#include <glibmm/ustring.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/listview.h>
#include <gtkmm/notebook.h>
#include <gtkmm/signallistitemfactory.h>
#include <gtkmm/singleselection.h>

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

struct ColorRef
{
    SPObject *item;
    std::string kind;
};

struct ColorPair
{
    Color old_color;
    Color new_color;
};

struct ColorItem : public Glib::Object
{
    Glib::ustring key;
    Glib::ustring old_color;
    Glib::ustring new_color;

    static Glib::RefPtr<ColorItem> create(Glib::ustring const &k, Glib::ustring const &old_c,
                                          Glib::ustring const &new_c)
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
    std::shared_ptr<Colors::ColorSet> _solid_colors;
    std::map<std::string, std::pair<std::vector<ColorRef>, std::optional<ColorPair>>> _selected_colors;
    Inkscape::UI::Widget::ColorNotebook *_color_picker_wdgt = nullptr;
    Gtk::Box *_color_list = nullptr;
    Gtk::ListView *_list_view = nullptr;
    Gtk::Button *_reset = nullptr;
    Gtk::CheckButton *_live_preview = nullptr;
    std::string _current_color_id;
    std::map<std::string, std::pair<Gtk::Button *, Gtk::Button *>> buttons; // color_id :  {original , recolored}
    bool _is_preview = false;

    Glib::RefPtr<Gio::ListStore<ColorItem>> _color_model;
    Glib::RefPtr<Gtk::SignalListItemFactory> _color_factory;
    Glib::RefPtr<Gtk::SingleSelection> _selection_model;

    Gtk::Button *_last_original_button = nullptr;
    Gtk::Button *_last_recolored_button = nullptr;

    std::map<std::string, std::vector<SPStop *>> _gradient_stops;

    Gtk::Notebook *_notebook = nullptr;
    Gtk::Box *_color_wheel_page = nullptr;
    PaintSelector* _paint_selector = nullptr;

    // Gtk::Button *_apply = nullptr;

    Glib::RefPtr<Gtk::Builder> _builder;
    void populateMap(Color color, SPObject *style, std::string kind);
    void collectColors(std::vector<SPObject *> items);
    void extractGradientStops(SPObject *item, std::string kind, bool isFill);
    void extractMeshStops(std::vector<std::vector<SPMeshNode *>> mesh_nodes, SPObject *item, std::string kind);
    void extractItemColors(SPObject *item);
    void extractItemStyle(SPObject *item);
    void extractPatternColors(SPPattern*pattern);
    void extractMarkerColors(Glib::ustring marker ,SPObject *item);
    void generateVisualList();
    void layoutColorPicker(std::shared_ptr<Colors::ColorSet> updated_color = nullptr);
    void colorButtons(Gtk::Button *button, std::string color);
    // void colorBorderOnClick(Gtk::Button *button, bool kind);

    // signals handelrs
    void onOriginalColorClicked(std::string color_id);
    void onResetClicked();
    void onColorPickerChanged();
    void onLivePreviewToggled();
    void lpChecked();
    void revertToOriginalColors(bool is_reset_clicked=false);
    void convertToRecoloredColors();
    // void _onApplyButtonClicked();

    void populateStopsMap(SPStop *stop);
    void recolorStops(std::string old_color, Color new_color);

    void getSelection(std::string color);
    void resetOpacity();

public:
    RecolorArt();
    ~RecolorArt();
    void performUpdate();
    bool isInPreviewMode() { return _is_preview; }
    void setDesktop(SPDesktop *desktop);
    bool selectionSize();
    void setPaintSelector(PaintSelector* ps);
};

} // namespace Widget
} // namespace UI
} // namespace Inkscape

#endif // SEEN_DIALOGS_SP_RECOLOR_ART_H
