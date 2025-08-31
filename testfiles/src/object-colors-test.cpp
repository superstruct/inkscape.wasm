// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Test the Object Colors Extraction and Data Population  functionality of Recolor Art Widget
 *
 * Authors:
 *   Fatma Omara <ftomara647@gmail.com>
 *
 * Copyright (C) 2025 Authors
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */
#include "src/object-colors.h"

#include <doc-per-case-test.h>
#include <gtest/gtest.h>

#include "object/sp-defs.h"
#include "object/sp-gradient.h"
#include "object/sp-object.h"
#include "object/sp-stop.h"
#include "src/colors/color.h"
#include "src/document.h"
#include "xml/node.h"
#include "xml/repr.h"

using namespace Inkscape;

class ObjectColorSetFixture : public DocPerCaseTest
{
protected:
    std::shared_ptr<ObjectColorSet> set;
    ColorsExtractor extractor;
    Colors::Color c1{0xff0000ff};
    Colors::Color c2{0x00ff00ff};
    Colors::Color c3{0x0000ffff};
    SPObject dummy;
    SPObject dummy2;
    SPObject dummy3;

    ObjectColorSetFixture()
        : set(std::make_shared<ObjectColorSet>())
        , extractor(set)
    {
        DocPerCaseTest::SetUp();
        set->populateMap(c1, &dummy, ObjectStyleType::Fill, "fill");
        set->populateMap(c2, &dummy2, ObjectStyleType::Stroke, "stroke");
        set->populateMap(c3, &dummy3, ObjectStyleType::Pattern, "fill");
    }
};

TEST_F(ObjectColorSetFixture, HandleEmptyObjects)
{
    set->clearData();
    std::vector<SPObject *> empty_vector;
    extractor.collectColors(empty_vector);
    EXPECT_TRUE(set->isSelectedColorsEmpty());
}

TEST_F(ObjectColorSetFixture, HandleNullObjects)
{
    set->clearData();
    std::vector<SPObject *> null_vector{nullptr};
    extractor.collectColors(null_vector);
    EXPECT_TRUE(set->isSelectedColorsEmpty());
}

TEST_F(ObjectColorSetFixture, PopulateAndFindColor)
{
    EXPECT_FALSE(set->isSelectedColorsEmpty());
    EXPECT_EQ(set->getColors().size(), 3);

    auto key = Color(0xff0000ff).toRGBA();
    EXPECT_TRUE(set->findSelectedColor(key));

    EXPECT_EQ(set->getColorIndex(key), 0);
    EXPECT_EQ(set->getColor(0).value().toRGBA(), key);

    auto false_key = Color(0x000000ff).toRGBA();
    EXPECT_FALSE(set->findSelectedColor(false_key));
    EXPECT_EQ(set->getColorIndex(false_key), -1);
}

TEST_F(ObjectColorSetFixture, ClearData)
{
    EXPECT_EQ(set->getColors().size(), 3);

    set->clearData();

    EXPECT_TRUE(set->isSelectedColorsEmpty());
    EXPECT_TRUE(set->isGradientStopsEmpty());
    EXPECT_TRUE(set->isColorWheelColorsMapEmpty());
    EXPECT_TRUE(set->isColorsEmpty());
}

TEST_F(ObjectColorSetFixture, SetAndGetSelectedColors)
{
    Colors::Color new_color(0xff00ffff);
    auto key = Color(0xff0000ff).toRGBA();
    set->setSelectedNewColor(key, new_color);
    EXPECT_EQ(set->getSelectedNewColor(key).value().toRGBA(), new_color.toRGBA());
}

TEST_F(ObjectColorSetFixture, SetSelectedNewColors)
{
    std::vector<Color> colors{Color(0xaaff00ff), Color(0x123456ff), Color(0xaaff44ff)};
    set->setSelectedNewColor(colors);
    std::vector<uint32_t> new_colors;
    for (auto [key, value] : set->getSelectedColorsMap()) {
        new_colors.push_back(value.second.value().new_color.toRGBA());
    }
    std::vector<uint32_t> color{Color(0xaaff00ff).toRGBA(), Color(0x123456ff).toRGBA(), Color(0xaaff44ff).toRGBA()};
    sort(color.begin(), color.end());
    sort(new_colors.begin(), new_colors.end());
    EXPECT_EQ(color, new_colors);
}

TEST_F(ObjectColorSetFixture, PopulateAndChangeGradientStopsWithSPStop)
{
    auto *doc = _doc.get();
    ASSERT_NE(doc, nullptr);

    Inkscape::XML::Document *xml_doc = doc->getReprDoc();
    ASSERT_NE(xml_doc, nullptr);

    Inkscape::XML::Node *grad_node = xml_doc->createElement("svg:linearGradient");
    grad_node->setAttribute("id", "test-gradient");

    doc->getDefs()->getRepr()->appendChild(grad_node);

    Inkscape::XML::Node *stop1_node = xml_doc->createElement("svg:stop");
    stop1_node->setAttribute("offset", "0");
    stop1_node->setAttribute("stop-color", "#ffff00ff");
    stop1_node->setAttribute("stop-opacity", "1");
    grad_node->appendChild(stop1_node);

    Inkscape::XML::Node *stop2_node = xml_doc->createElement("svg:stop");
    stop2_node->setAttribute("offset", "1");
    stop2_node->setAttribute("stop-color", "#00ffffff");
    stop2_node->setAttribute("stop-opacity", "1");
    grad_node->appendChild(stop2_node);

    doc->ensureUpToDate();

    SPGradient *gradient = dynamic_cast<SPGradient *>(doc->getObjectByRepr(grad_node));
    ASSERT_NE(gradient, nullptr);

    SPStop *stop1 = dynamic_cast<SPStop *>(doc->getObjectByRepr(stop1_node));
    SPStop *stop2 = dynamic_cast<SPStop *>(doc->getObjectByRepr(stop2_node));
    ASSERT_NE(stop1, nullptr);
    ASSERT_NE(stop2, nullptr);

    EXPECT_NE(stop1->getRepr(), nullptr);
    EXPECT_NE(stop2->getRepr(), nullptr);

    set->populateStopsMap(stop1);
    set->populateMap(Color(0xffff00ff), gradient, ObjectStyleType::Fill, "stop");
    set->populateMap(Color(0x00ffffff), gradient, ObjectStyleType::Fill, "stop");

    EXPECT_FALSE(set->isGradientStopsEmpty());
    EXPECT_EQ(set->getColors().size(), 5);

    set->recolorStops(Color(0xffff00ff).toRGBA(), Color(0xffff43ff));
    set->recolorStops(Color(0x00ffffff).toRGBA(), Color(0xff2243ff));

    EXPECT_EQ(stop1->getColor().toRGBA(), Color(0xffff43ff).toRGBA());
    EXPECT_EQ(stop2->getColor().toRGBA(), Color(0xff2243ff).toRGBA());
}

TEST_F(ObjectColorSetFixture, ChangeObjectsColors)
{
    set->clearData();
    EXPECT_TRUE(set->isSelectedColorsEmpty());

    auto *doc = _doc.get();
    ASSERT_NE(doc, nullptr);

    Inkscape::XML::Document *xml_doc = doc->getReprDoc();
    ASSERT_NE(xml_doc, nullptr);

    Inkscape::XML::Node *grad_node = xml_doc->createElement("svg:linearGradient");
    grad_node->setAttribute("id", "test-gradient");

    Inkscape::XML::Node *stop1_node = xml_doc->createElement("svg:stop");
    stop1_node->setAttribute("offset", "0");
    stop1_node->setAttribute("stop-color", "#ffA000ff");
    stop1_node->setAttribute("stop-opacity", "1");
    grad_node->appendChild(stop1_node);

    Inkscape::XML::Node *stop2_node = xml_doc->createElement("svg:stop");
    stop2_node->setAttribute("offset", "1");
    stop2_node->setAttribute("stop-color", "#00ffffff");
    stop2_node->setAttribute("stop-opacity", "1");
    grad_node->appendChild(stop2_node);

    doc->ensureUpToDate();

    Inkscape::XML::Node *rect1 = xml_doc->createElement("svg:rect");
    Inkscape::XML::Node *rect2 = xml_doc->createElement("svg:rect");
    Inkscape::XML::Node *rect3 = xml_doc->createElement("svg:rect");
    Inkscape::XML::Node *rect4 = xml_doc->createElement("svg:rect");
    Inkscape::XML::Node *rect5 = xml_doc->createElement("svg:rect");
    Inkscape::XML::Node *rect_with_gradient = xml_doc->createElement("svg:rect");

    rect1->setAttribute("fill", "#ffff00ff");
    rect1->setAttribute("stroke", "#6c7ad2ff");

    rect2->setAttribute("fill", "#6c7ad2ff");
    rect2->setAttribute("stroke", "#ffff00ff");

    rect3->setAttribute("fill", "#ff00d4ff");
    rect3->setAttribute("stroke", "#ff00d4ff");

    rect4->setAttribute("fill", "#ff0000ff");
    rect4->setAttribute("stroke", "#ff70ffff");

    rect5->setAttribute("fill", "#00ff00ff");
    rect5->setAttribute("stroke", "#ba6cd2ff");

    rect_with_gradient->setAttribute("fill", "url(#test-gradient)");

    doc->getDefs()->getRepr()->appendChild(grad_node);

    doc->getDefs()->getRepr()->appendChild(rect1);
    doc->getDefs()->getRepr()->appendChild(rect2);
    doc->getDefs()->getRepr()->appendChild(rect3);
    doc->getDefs()->getRepr()->appendChild(rect4);
    doc->getDefs()->getRepr()->appendChild(rect5);
    doc->getDefs()->getRepr()->appendChild(rect_with_gradient);

    SPObject *r1 = dynamic_cast<SPObject *>(doc->getObjectByRepr(rect1));
    SPObject *r2 = dynamic_cast<SPObject *>(doc->getObjectByRepr(rect2));
    SPObject *r3 = dynamic_cast<SPObject *>(doc->getObjectByRepr(rect3));
    SPObject *r4 = dynamic_cast<SPObject *>(doc->getObjectByRepr(rect4));
    SPObject *r5 = dynamic_cast<SPObject *>(doc->getObjectByRepr(rect5));
    SPObject *rg1 = dynamic_cast<SPObject *>(doc->getObjectByRepr(rect_with_gradient));

    std::vector<SPObject *> vector{r1, r2, r3, r4, r5, rg1};
    extractor.collectColors(vector);
    EXPECT_FALSE(set->isGradientStopsEmpty());
    EXPECT_EQ(set->getColors().size(), 9);

    set->applyNewColorToSelection(Color(0xffff00ff).toRGBA(), Color(0x7e1a9cff));
    EXPECT_EQ(r1->style->fill.getColor().toRGBA(), Color(0x7e1a9cff).toRGBA());
    EXPECT_EQ(r2->style->stroke.getColor().toRGBA(), Color(0x7e1a9cff).toRGBA());

    char const *style1 = rect1->attribute("style");
    char const *style2 = rect2->attribute("style");
    EXPECT_NE(strstr(style1, "fill:#7e1a9cff"), nullptr);
    EXPECT_NE(strstr(style2, "stroke:#7e1a9cff"), nullptr);

}
