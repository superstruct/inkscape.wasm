#include "recolor-art.h"

#include <glibmm/i18n.h>
#include <gtkmm/grid.h>

#include "actions/actions-tools.h"
#include "desktop-style.h"
#include "desktop.h"
#include "document-undo.h"
#include "document.h"
#include "gradient-chemistry.h"
#include "object/sp-defs.h"
#include "object/sp-linear-gradient.h"
#include "object/sp-mesh-gradient.h"
#include "object/sp-object.h"
#include "object/sp-pattern.h"
#include "object/sp-radial-gradient.h"
#include "object/sp-stop.h"
#include "object/sp-text.h"
#include "object/sp-use.h"
#include "pattern-manipulation.h"
#include "selection.h"
#include "style.h"
#include "ui/builder-utils.h"
#include "ui/dialog/dialog-base.h"
#include "ui/icon-names.h"
#include "ui/widget/color-notebook.h"

namespace Inkscape {
namespace UI {
namespace Widget {

RecolorArt::RecolorArt()
    : Gtk::Box()
    , _builder(create_builder("recolor-art.glade"))
    , _solid_colors(std::make_shared<Colors::ColorSet>())

{
    set_name("RecolorArt");
    append(get_widget<Gtk::Box>(_builder, "recolor-art"));
    _solid_colors->set(Color(0x000000ff));
    _layoutColorPicker();
}
RecolorArt::~RecolorArt() {}

void RecolorArt::setDesktop(SPDesktop *desktop)
{
    if (_desktop != desktop) {
        _desktop = desktop;
    }
    g_message("setDesktop\n");
}
void RecolorArt::_layoutColorPicker()
{
    _colorPickerWdgt = Gtk::make_managed<ColorNotebook>(_solid_colors);
    _colorPickerWdgt->set_visible(true);
    _colorPickerWdgt->set_label(_("<b>Selected Color</b>"));

    auto container = _builder->get_widget<Gtk::Box>("color-picker");
    if (container) {
        container->append(*_colorPickerWdgt);
    } else {
        g_warning("color picker not found");
    }
}

void RecolorArt::performUpdate()
{
    g_message("Performing Update\n");
}
} // namespace Widget
} // namespace UI
} // namespace Inkscape