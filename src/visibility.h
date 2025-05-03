// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef INKSCAPE_VISIBILITY_H
#define INKSCAPE_VISIBILITY_H

#ifdef _WIN32
#define INK_IMPORT __declspec(dllimport)
#define INK_EXPORT __declspec(dllexport)
#else
#define INK_IMPORT __attribute__((visibility("default")))
#define INK_EXPORT __attribute__((visibility("default")))
#endif

#endif // INKSCAPE_VISIBILITY_H
