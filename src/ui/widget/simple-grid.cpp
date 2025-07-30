// SPDX-License-Identifier: GPL-2.0-or-later

#include "simple-grid.h"
#include <algorithm>
#include <cmath>
#include <glibmm/main.h>
#include <glibmm/priorities.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/enums.h>
#include <gtkmm/scrollbar.h>
#include "forward.h"

namespace Inkscape::UI::Widget {

SimpleGrid::SimpleGrid() {
    set_name("SimpleGrid");

    _wnd.set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::AUTOMATIC);
    _wnd.set_child(_area);
	_wnd.set_expand();
	_wnd.get_vadjustment()->signal_value_changed().connect([this] {
		_area.queue_draw();
	});

    _area.set_draw_func([this](auto ctx, int w, int h){ draw_content(ctx, w, h); });
	_area.add_css_class("active-background");

	connectAfterResize([this](auto width, auto height, auto baseline) {
		resize();
	});
	set_child(_wnd);
}

void SimpleGrid::set_cell_size(int width, int height) {
    auto size = Size {width, height};
    if (_cell_size != size) {
        _cell_size = size;
        invalidate();
    }
}

void SimpleGrid::set_gap(int gap_x, int gap_y) {
	auto gap = Size {gap_x, gap_x};
	if (_gap != gap) {
		_gap = gap;
		invalidate();
	}
}

void SimpleGrid::set_cell_count(std::size_t count) {
	if (_cell_count != count) {
		_cell_count = count;
		invalidate();
	}
}

void SimpleGrid::set_selectable(bool is_selectable) {
	//
}

void SimpleGrid::invalidate() {
    _layout = false;
    if (!_resize) {
        _resize = Glib::signal_idle().connect([this]{
            resize();
            _resize.disconnect();
            return false;
        }, Glib::PRIORITY_HIGH_IDLE);
    }
}

void SimpleGrid::resize() {
    auto alloc = _wnd.get_allocation();
    _layout = calc_layout(alloc.get_width(), alloc.get_height());
    _area.set_size_request(_area_size.x(), _area_size.y());
	// printf("siz: %d x %d\n", _area_size.x(), _area_size.y());
}

void SimpleGrid::draw_content(const Cairo::RefPtr<Cairo::Context>& ctx, int width, int height) {
    if (!_layout) {
        _layout = calc_layout(width, height);
    }
    if (!_layout || !_colrow.x() || !_colrow.y() || !_cell_count || !_cell_pitch.y() || !_cell_pitch.x()) return;

    auto vsb = _wnd.get_vscrollbar();
    auto vert_scroll = vsb ? int(vsb->get_adjustment()->get_value()) : 0;

    auto first_row = vert_scroll / _cell_pitch.y();
	auto last_row = first_row;
    auto dy = vert_scroll % _cell_pitch.y();
    auto from_cell = first_row * _colrow.x();
    auto to_cell = std::min(int(_cell_count) - 1, from_cell + _viewport_rows * _colrow.x() + (dy ? _colrow.x() : 0) - 1);
	// ctx->save();
	// printf("frow: %d\n",first_row);
	// if (first_row > 0) {
		// ctx->translate(0, first_row * _cell_pitch.y());
	// }

    // const firstRow = Math.floor(this._vertScroll / layout.cellHeight);
    // const dy = this._vertScroll % layout.cellHeight;
    // const fromCell = firstRow * layout.columns;
    // const toCell = Math.min(this._cellCount - 1, fromCell + layout.viewportRows * layout.columns + (dy ? layout.columns : 0) - 1);
    const auto columns = _colrow.x();
	auto calc_cell_pos = [this,width,columns](int column) {
		int pitch = _cell_pitch.x();
		int x = 0;
		if (_stretch_cells) {
			// distribute/stretch cells horizontally across entire width leaving no gaps
			// auto w = pitch;
			x = column * width / columns;
			auto next = (column + 1) * width / columns;
			pitch = next - x;
		}
		else {
			// cells from left to right with a possible gap at right
			x = column * _cell_pitch.x();
		}
		return std::make_pair(x, pitch);
	};

    for (int index = from_cell; index <= to_cell; ++index) {
        // int x = 0;
        auto column = index % columns;
    	auto row = index / columns;
        auto [x, pitch] = calc_cell_pos(column);
        // if (_stretch_cells) {
        //     // distribute/stretch cells horizontally across entire width leaving no gaps
        //     x = column * width / columns;
        //     auto next = (column + 1) * width / columns;
        //     pitch = next - x;
        // }
        // else {
        //     // cells from left to right with a possible gap at right
        //     x = column * _cell_pitch.x();
        // }
        int y = row * _cell_pitch.y();
        auto rect = Geom::IntRect::from_xywh(x, y, pitch, _cell_pitch.y());
				// const cell = index - fromCell;
				// let x = 0;
				// let y = 0;
				// let width = 0;
				// if (layout.columns) {
				// 	// distribute/stretch cells horizontally across entire width leaving no gaps
				// 	const w = this._canvas.width / layout.columns;
				// 	const offset = cell % layout.columns;
				// 	x = Math.round(offset * w);
				// 	width = Math.round((offset + 1) * w) - x;
				// 	y = Math.floor(cell / layout.columns) * layout.cellHeight - dy;
				// }
				// return { x, y, width, height: layout.cellHeight, state: index === this._currentCellIndex ? 'selected' : 'normal' };
			// },
    	// printf("r: %d %d %d %d\n", rect.left(), rect.top(), rect.width(), rect.height());
        _draw_cell.emit(ctx, index, rect, index == _selected_cell);

    	last_row = row;
    }

	if (_gap.x() > 0 && _gap.y() > 0) {
		for (int row = first_row + 1; row <= last_row; ++row) {
			int y = row * _cell_pitch.y();
			int x = 0;
			ctx->move_to(x, y);
			ctx->line_to(x + width, y);
			ctx->set_source_rgb(0.9, 0.9, 0.9);
			ctx->set_line_width(1);
			ctx->stroke();
		}

		int y = first_row * _cell_pitch.y();
		int bottom = std::min(last_row + 1, _colrow.y()) * _cell_pitch.y();
		for (int col = 0; col < _colrow.x(); ++col) {

			auto [x, pitch] = calc_cell_pos(col);
			ctx->move_to(x, y);
			ctx->line_to(x, bottom);
			ctx->set_source_rgb(0.9, 0.9, 0.9);
			ctx->set_line_width(1);
			ctx->stroke();
		}
	}

	// printf("\n");
	// ctx->restore();
}

bool SimpleGrid::calc_layout(int width, int height) {
    if (width <= 0 || height <= 0 || _cell_size.x() <= 0 || _cell_size.y() <= 0) {
        _cell_pitch = {};
        _area_size = {};
        _area.set_size_request(0, 0);
        return false;
    }
  
    auto columns = std::max(1, (width + _gap.x()) / (_cell_size.x() + _gap.x()));
    _cell_pitch.x() = _stretch_cells ? width / columns : _cell_size.x() + _gap.x();
    auto rows = static_cast<int>((_cell_count + columns - 1) / columns); // round up
    _cell_pitch.y() = _cell_size.y() + _gap.y();
    _colrow = {columns, rows};
    // layout.cellHeight = this._cellSize.height;

    _area_size = { std::max(_cell_size.x(), width), rows * _cell_pitch.y() };
    _viewport_rows = std::min(rows, (height + _cell_size.y() - 1) / _cell_size.y());

    // this._height = layout.rows * this._cellSize.height;
    // layout.viewportRows = Math.min(layout.rows, ((canvas.height + _cell_size.y() - 1) / _cell_size.y()));
    auto vis_rows = std::min(rows, height / _cell_size.y());
    _viewport_items = (vis_rows ? vis_rows : 1) * _colrow.x();

    return true;

		// const layout = this._layout;
		// const canvas = this._canvas;

		// if (!canvas || !canvas.height || !canvas.width ||
		// 	this._cellCount <= 0 || !this._cellSize || this._cellSize.width <= 0 || this._cellSize.height <= 0) {
		// 	this._height = 0;
		// 	layout.columns = 0;
		// 	layout.rows = 0;
		// 	layout.viewportItems = 0;
		// 	layout.viewportRows = 0;
		// 	this._vertScroll = 0;
		// 	return;
		// }
		// else {
		// 	layout.columns = Math.max(1, Math.trunc((canvas.width + this._gap) / (this._cellSize.width + this._gap)));
		// 	layout.cellWidth = canvas.width / layout.columns;
		// 	layout.rows = Math.ceil(this._cellCount / layout.columns);
		// 	layout.cellHeight = this._cellSize.height;

		// 	this._height = layout.rows * this._cellSize.height;
		// 	layout.viewportRows = Math.min(layout.rows, Math.ceil(canvas.height / this._cellSize.height));
		// 	const visRows = Math.min(layout.rows, Math.floor(canvas.height / this._cellSize.height)) || 1;
		// 	layout.viewportItems = visRows * layout.columns;
		// }

		// canvas.dirty();
}

// class SimpleGridImpl: SimpleGrid {
// }

}
