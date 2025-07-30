// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef SIMPLE_GRID_HEADER
#define SIMPLE_GRID_HEADER

#include <gtkmm/drawingarea.h>
#include <gtkmm/scrolledwindow.h>

#include "bin.h"
#include "2geom/int-point.h"
#include "2geom/int-rect.h"
// #include "forward.h"

namespace Inkscape::UI::Widget {

// Simple "virtual" grid that arranges rectangular cells in columns and rows
// and delegates cell ownership and drawing to a client 

class SimpleGrid: public Bin {
public:
    SimpleGrid();

    // establish the size of all cells
    void set_cell_size(int width, int height);
    // set column and row cell gap
    void set_gap(int gap_x, int gap_y);
    // if fixed, all cells have the same size
    void set_fixed_size(bool fixed);
    // if true, cells will be stretched to fill up available space
    void set_cell_stretch(bool stretch);
    // total number of cells to present in a grid
    void set_cell_count(std::size_t count);
    // should cells be selectable?
    void set_selectable(bool is_selectable);
    // cell has been modified, redraw
    void cell_changed(std::size_t index);
    // repaint the entire grid after cells have changed
    void invalidate();
    //

    // register callback to draw cells
    sigc::connection connect_draw(sigc::slot<void (const Cairo::RefPtr<Cairo::Context>& ctx, std::uint32_t, const Geom::IntRect&, bool)> callback) {
        return _draw_cell.connect(callback);
    }

private:
    sigc::signal<void (const Cairo::RefPtr<Cairo::Context>& ctx, std::uint32_t, const Geom::IntRect&, bool)> _draw_cell;
    sigc::signal<void (std::uint32_t)> _get_tooltip;
    sigc::signal<void (std::uint32_t)> _cell_clicked;

    void draw_content(const Cairo::RefPtr<Cairo::Context>& ctx, int width, int height);
    bool calc_layout(int width, int height);
    void resize();

    Gtk::ScrolledWindow _wnd;
    Gtk::DrawingArea _area;

    using Size = Geom::IntPoint;
    Size _cell_size;  // requested cell size
    Size _gap;        // requested gap
    std::size_t _cell_count = 0; // requested number of cells in a grid
    int _selected_cell = -1;
    // layout
    Size _colrow;     // calculated number of columns and rows
    Size _cell_pitch; // calculated cell pitch
    int _viewport_rows = 0;  // number of visible rows
    int _viewport_items = 0; // number of visible items
    bool _layout = false;
    bool _stretch_cells = true;
    Size _area_size;
    sigc::scoped_connection _resize;
};

} // namespace

#endif
